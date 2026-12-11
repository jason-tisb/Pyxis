#include "vibration_algorithm.h"
#include "vibration_register_encoding.h"

#include <stddef.h>

_Static_assert(VIB_MONITOR_STABLE_FRAMES > 0U && VIB_MONITOR_STABLE_FRAMES <= UINT8_MAX,
               "Stable frame count must fit its counter");
_Static_assert(VIB_MONITOR_PERSIST_FRAMES > 0U && VIB_MONITOR_PERSIST_FRAMES <= UINT8_MAX,
               "Persistence frame count must fit its counter");
_Static_assert(VIB_MONITOR_TREND_WINDOW_FRAMES > 0U && VIB_MONITOR_TREND_WINDOW_FRAMES <= UINT8_MAX,
               "Trend window frame count must fit its counter");
_Static_assert(VIB_MONITOR_BASELINE_FRAMES > 0U && VIB_MONITOR_BASELINE_FRAMES <= UINT16_MAX,
               "Baseline frame count must fit its counter");

#if FFT_LENGTH == 16
static const arm_cfft_instance_f32* fft_instance = &arm_cfft_sR_f32_len16;
#elif FFT_LENGTH == 32
static const arm_cfft_instance_f32* fft_instance = &arm_cfft_sR_f32_len32;
#elif FFT_LENGTH == 64
static const arm_cfft_instance_f32* fft_instance = &arm_cfft_sR_f32_len64;
#elif FFT_LENGTH == 128
static const arm_cfft_instance_f32* fft_instance = &arm_cfft_sR_f32_len128;
#elif FFT_LENGTH == 256
static const arm_cfft_instance_f32* fft_instance = &arm_cfft_sR_f32_len256;
#elif FFT_LENGTH == 512
static const arm_cfft_instance_f32* fft_instance = &arm_cfft_sR_f32_len512;
#elif FFT_LENGTH == 1024
static const arm_cfft_instance_f32* fft_instance = &arm_cfft_sR_f32_len1024;
#elif FFT_LENGTH == 2048
static const arm_cfft_instance_f32* fft_instance = &arm_cfft_sR_f32_len2048;
#elif FFT_LENGTH == 4096
static const arm_cfft_instance_f32* fft_instance = &arm_cfft_sR_f32_len4096;
#else
    #error "Invalid FFT_LENGTH defined"
#endif

typedef struct {
    float unbalance_threshold;
    float misalignment_threshold;
    float looseness_threshold;
    float bearing_threshold_mg; /* Single-sided envelope peak amplitude. */
    float gearmesh_threshold;
    float failure_weight;
} VibrationProfileRule_t;

typedef struct {
    float vel_time[FFT_LENGTH];
    float disp_time[FFT_LENGTH];
    float acc_mag[FFT_LENGTH];
    float vel_mag[FFT_LENGTH];
    float env_time[FFT_LENGTH];
    float env_mag[FFT_LENGTH];
    float cep_input[FFT_LENGTH];
    float cep_mag[FFT_LENGTH];
    float fft_buffer[FFT_LENGTH * 2U];
    float peak_work_mag[QUANTITY_USED_FFT_SAMPLE];
    uint16_t peak_work_bins[QUANTITY_USED_FFT_SAMPLE];
} VibrationAnalysisWorkspace_t;

float32_t g_gear_teeth = 0.0f;
static VibrationAnalysisWorkspace_t g_vibration_workspace;

static float clampf_local(float value, float min_value, float max_value)
{
    if (value < min_value) return min_value;
    if (value > max_value) return max_value;
    return value;
}

static float sample_kurtosis(const float *x, uint16_t n)
{
    float mean = 0.0f;
    float m2 = 0.0f;
    float m4 = 0.0f;

    for (uint16_t i = 0; i < n; ++i) {
        mean += x[i];
    }
    mean /= (float)n;

    for (uint16_t i = 0; i < n; ++i) {
        float d = x[i] - mean;
        float d2 = d * d;
        m2 += d2;
        m4 += d2 * d2;
    }

    m2 /= (float)n;
    m4 /= (float)n;
    return (m2 > 0.0f) ? (m4 / (m2 * m2)) : 0.0f;
}

static float mean_in_band(const float *spec, float f1, float f2)
{
    int start_bin = (int)floorf(f1 / BIN_WIDTH);
    int end_bin = (int)ceilf(f2 / BIN_WIDTH);
    float sum = 0.0f;
    int count = 0;

    if (start_bin < 0) start_bin = 0;
    if (end_bin > (FFT_LENGTH / 2)) end_bin = FFT_LENGTH / 2;
    for (int i = start_bin; i <= end_bin; ++i) {
        sum += spec[i];
        ++count;
    }
    return (count > 0) ? (sum / (float)count) : 0.0f;
}

static float peak_near_frequency(const float *spec, float target_hz, int window_bins)
{
    int center = (int)lroundf(target_hz / BIN_WIDTH);
    int start = center - window_bins;
    int end = center + window_bins;
    float peak = 0.0f;

    if (start < 0) start = 0;
    if (end > (FFT_LENGTH / 2)) end = FFT_LENGTH / 2;
    for (int i = start; i <= end; ++i) {
        if (spec[i] > peak) {
            peak = spec[i];
        }
    }
    return peak;
}

static float order_peak(const float *spec, float shaft_freq_hz, float order)
{
    return peak_near_frequency(spec, shaft_freq_hz * order, 1);
}

static bool bearing_frequency_resolved(float frequency_hz)
{
    /* Keep the +/-1-bin search clear of DC and below Nyquist. */
    return isfinite(frequency_hz) && frequency_hz >= (3.0f * BIN_WIDTH) &&
           frequency_hz <= ((FS * 0.5f) - BIN_WIDTH);
}

static bool bearing_peak_above_background(const float *env_mag, float frequency_hz,
                                          float peak, float threshold)
{
    float background = 0.0f;
    uint16_t count = 0U;

    if (!bearing_frequency_resolved(frequency_hz) || peak <= threshold) {
        return false;
    }

    int center = (int)lroundf(frequency_hz / BIN_WIDTH);
    /* Exclude the peak and its leakage skirt; compare nearby positive bins. */
    for (int offset = -6; offset <= 6; ++offset) {
        int bin = center + offset;
        if ((offset <= -3 || offset >= 3) && bin > 0 && bin <= (int)(FFT_LENGTH / 2U)) {
            background += env_mag[bin];
            ++count;
        }
    }
    return count > 0U && peak > (3.0f * background / (float)count);
}

static void bearing_frequencies(const VibrationAnalysisContext_t *ctx,
                                float shaft_freq_hz, float frequencies[4])
{
    if (ctx == NULL || ctx->config == NULL) {
        frequencies[0] = g_bpfo;
        frequencies[1] = g_bpfi;
        frequencies[2] = g_bsf;
        frequencies[3] = g_ftf;
        return;
    }

    const VibConfig_t *cfg = ctx->config;
    if (cfg->bearing_ball_count < 3U || cfg->bearing_ball_count > 32U ||
        !isfinite(cfg->bearing_ball_size_mm) || cfg->bearing_ball_size_mm <= 0.0f ||
        !isfinite(cfg->bearing_pitch_diameter_mm) ||
        cfg->bearing_pitch_diameter_mm <= cfg->bearing_ball_size_mm ||
        !isfinite(cfg->bearing_alpha_angle_deg) || cfg->bearing_alpha_angle_deg < 0.0f ||
        cfg->bearing_alpha_angle_deg > 90.0f || !isfinite(shaft_freq_hz) || shaft_freq_hz <= 0.0f) {
        memset(frequencies, 0, 4U * sizeof(float));
        return;
    }

    /* Use this frame's speed, including tach updates, without changing globals. */
    float ratio = cfg->bearing_ball_size_mm / cfg->bearing_pitch_diameter_mm;
    float contact = ratio * cosf(cfg->bearing_alpha_angle_deg * (PI / 180.0f));
    frequencies[0] = 0.5f * (float)cfg->bearing_ball_count * shaft_freq_hz * (1.0f - contact);
    frequencies[1] = 0.5f * (float)cfg->bearing_ball_count * shaft_freq_hz * (1.0f + contact);
    frequencies[2] = shaft_freq_hz * (1.0f - contact * contact) / (2.0f * ratio);
    frequencies[3] = 0.5f * shaft_freq_hz * (1.0f - contact);
}

static void fft_magnitude_from_time(const float *input, float *output, float *fft_buffer)
{
    for (uint16_t i = 0; i < FFT_LENGTH; ++i) {
        fft_buffer[2U * i] = input[i];
        fft_buffer[(2U * i) + 1U] = 0.0f;
    }

#if defined(VB001)
    arm_cfft_f32(fft_instance, fft_buffer, 0U, 1U);
    arm_cmplx_mag_f32(fft_buffer, output, FFT_LENGTH);
#else
    memset(output, 0, sizeof(float) * FFT_LENGTH);
#endif
}

static float velocity_from_acceleration_fft(VibrationAnalysisWorkspace_t *workspace,
                                            const VibConfig_t *cfg)
{
    float low_hz = 10.0f;
    float high_hz = FS * 0.5f;
    float hf_energy = 0.0f;
    float *fft = workspace->fft_buffer;
#if !defined(VB001)
    memset(fft, 0, sizeof(workspace->fft_buffer));
#endif
    if (cfg != NULL && cfg->filter_low_pass_hz > cfg->filter_high_pass_hz) {
        low_hz = fmaxf(low_hz, (float)cfg->filter_high_pass_hz);
        high_hz = fminf(high_hz, (float)cfg->filter_low_pass_hz);
    }

    memset(workspace->vel_mag, 0, sizeof(workspace->vel_mag));
    memset(workspace->disp_time, 0, sizeof(workspace->disp_time));
    fft[0] = fft[1] = fft[FFT_LENGTH] = fft[FFT_LENGTH + 1U] = 0.0f;
    for (uint16_t i = 1U; i < FFT_LENGTH / 2U; ++i) {
        float freq = (float)i * BIN_WIDTH;
        float omega = 2.0f * PI * freq;
        float re = fft[2U * i];
        float im = fft[2U * i + 1U];
        float acc_peak_g = workspace->acc_mag[i] * (2.0f / (float)FFT_LENGTH);
        float scale = 9806.65f / omega; /* g -> mm/s^2, then divide by j*omega. */
        if (freq < low_hz || freq > high_hz) {
            re = im = 0.0f;
            acc_peak_g = 0.0f;
        }
        workspace->vel_mag[i] = acc_peak_g * scale;
        if (freq >= 2000.0f && freq <= 8000.0f) {
            hf_energy += 0.5f * acc_peak_g * acc_peak_g;
        }
        /* Temporarily store the positive-frequency displacement coefficients. */
        workspace->disp_time[2U * i] = -re * scale / omega;
        workspace->disp_time[2U * i + 1U] = -im * scale / omega;
        fft[2U * i] = im * scale;
        fft[2U * i + 1U] = -re * scale;
        fft[2U * (FFT_LENGTH - i)] = fft[2U * i];
        fft[2U * (FFT_LENGTH - i) + 1U] = -fft[2U * i + 1U];
    }
#if defined(VB001)
    /* CMSIS inverse FFT includes 1/N; the resulting waveform is already mm/s. */
    arm_cfft_f32(fft_instance, fft, 1U, 1U);
    for (uint16_t i = 0U; i < FFT_LENGTH; ++i) workspace->vel_time[i] = fft[2U * i];
    memset(fft, 0, sizeof(workspace->fft_buffer));
    for (uint16_t i = 1U; i < FFT_LENGTH / 2U; ++i) {
        fft[2U * i] = workspace->disp_time[2U * i];
        fft[2U * i + 1U] = workspace->disp_time[2U * i + 1U];
        fft[2U * (FFT_LENGTH - i)] = fft[2U * i];
        fft[2U * (FFT_LENGTH - i) + 1U] = -fft[2U * i + 1U];
    }
    arm_cfft_f32(fft_instance, fft, 1U, 1U);
    for (uint16_t i = 0U; i < FFT_LENGTH; ++i) workspace->disp_time[i] = fft[2U * i];
#else
    memset(workspace->vel_time, 0, sizeof(workspace->vel_time));
    memset(workspace->disp_time, 0, sizeof(workspace->disp_time));
#endif
    return sqrtf(hf_energy);
}

static void envelope_signal(const float *input, float *env_signal)
{
    for (uint16_t i = 0; i < FFT_LENGTH; ++i) {
        env_signal[i] = fabsf(input[i]);
    }
}

static float sideband_density(const float *spec, float shaft_freq_hz)
{
    float carrier = order_peak(spec, shaft_freq_hz, 1.0f);
    float sideband = 0.0f;
    int carrier_bin = (int)lroundf(shaft_freq_hz / BIN_WIDTH);
    int used_bins[8];
    unsigned used_count = 0U;

    if (carrier < VIB_DIAGNOSTIC_MIN_VELOCITY_MM_S ||
        !bearing_frequency_resolved(shaft_freq_hz)) return 0.0f;

    for (uint16_t k = 1; k <= 4U; ++k) {
        for (int direction = -1; direction <= 1; direction += 2) {
            int center = (int)lroundf(shaft_freq_hz *
                (1.0f + (float)direction * 0.05f * (float)k) / BIN_WIDTH);
            /* An overlapping search cannot distinguish a sideband from 1x. */
            if (center >= carrier_bin - 2 && center <= carrier_bin + 2) continue;
            float peak = 0.0f;
            int peak_bin = -1;
            for (int bin = center - 1; bin <= center + 1; ++bin) {
                if (bin > 0 && bin < (int)(FFT_LENGTH / 2U) && spec[bin] > peak) {
                    peak = spec[bin];
                    peak_bin = bin;
                }
            }
            bool already_used = false;
            for (unsigned i = 0U; i < used_count; ++i) {
                if (used_bins[i] == peak_bin) already_used = true;
            }
            if (peak_bin >= 0 && !already_used) {
                used_bins[used_count++] = peak_bin;
                sideband += peak;
            }
        }
    }

    return (carrier > 0.0f) ? (sideband / carrier) : 0.0f;
}

static float harmonic_consistency(const VibrationAnalysisResult_t *result)
{
    float harmonics[6] = {
        result->order_1,
        result->order_2,
        result->order_3,
        result->order_4,
        result->order_5,
        result->order_6
    };
    float reference = harmonics[0];
    float score = 0.0f;

    if (reference <= 0.0f) {
        return 0.0f;
    }

    for (uint16_t i = 1; i < 6U; ++i) {
        float normalized = harmonics[i] / reference;
        float expected = 1.0f / (float)(i + 1U);
        score += 1.0f - clampf_local(fabsf(normalized - expected), 0.0f, 1.0f);
    }

    return score / 5.0f;
}

static float peak_density_and_sort(const float *vel_mag,
                                   VibrationAnalysisWorkspace_t *workspace,
                                   USHORT *sorted_bins,
                                   USHORT *sorted_magnitudes)
{
    float mean_value = 0.0f;
    float std_value = 0.0f;
    uint16_t peaks = 0U;
    float *work_mag = workspace->peak_work_mag;
    uint16_t *work_bins = workspace->peak_work_bins;

    arm_mean_f32(vel_mag, QUANTITY_USED_FFT_SAMPLE, &mean_value);
    arm_std_f32(vel_mag, QUANTITY_USED_FFT_SAMPLE, &std_value);

    for (uint16_t i = 0; i < QUANTITY_USED_FFT_SAMPLE; ++i) {
        work_mag[i] = vel_mag[i];
        work_bins[i] = (uint16_t)((float)i * BIN_WIDTH);
        if (vel_mag[i] > (mean_value + (2.5f * std_value))) {
            ++peaks;
        }
    }

    for (uint16_t i = 0; i < QUANTITY_USED_FFT_SAMPLE; ++i) {
        for (uint16_t j = 0; j + 1U < QUANTITY_USED_FFT_SAMPLE - i; ++j) {
            if (work_mag[j] < work_mag[j + 1U]) {
                float tmp_mag = work_mag[j];
                uint16_t tmp_bin = work_bins[j];
                work_mag[j] = work_mag[j + 1U];
                work_bins[j] = work_bins[j + 1U];
                work_mag[j + 1U] = tmp_mag;
                work_bins[j + 1U] = tmp_bin;
            }
        }
    }

    for (uint16_t i = 0; i < ((RESULT_DATA_PER_AXIS - 10U) / 2U); ++i) {
        sorted_bins[i] = (USHORT)work_bins[i];
        sorted_magnitudes[i] = PyxisVibration_EncodeU16(work_mag[i], PYXIS_VIB_VELOCITY_COUNTS_PER_MM_S);
    }

    return (float)peaks / (float)QUANTITY_USED_FFT_SAMPLE;
}

static float cepstrum_peak(const float *vel_mag,
                           float shaft_freq_hz,
                           VibrationAnalysisWorkspace_t *workspace)
{
    uint16_t target_bin;

    for (uint16_t i = 0; i < FFT_LENGTH; ++i) {
        workspace->cep_input[i] = logf(vel_mag[i] + 1.0e-6f);
    }

    fft_magnitude_from_time(workspace->cep_input, workspace->cep_mag, workspace->fft_buffer);
    target_bin = (shaft_freq_hz > 0.0f) ? (uint16_t)clampf_local((FS / shaft_freq_hz), 1.0f, (float)(FFT_LENGTH / 2U)) : 1U;
    return workspace->cep_mag[target_bin];
}

static float spectral_kurtosis_estimate(const float *vel_mag)
{
    float band_energy[16];

    for (uint16_t band = 0; band < 16U; ++band) {
        uint16_t start = (band * QUANTITY_USED_FFT_SAMPLE) / 16U;
        uint16_t end = ((band + 1U) * QUANTITY_USED_FFT_SAMPLE) / 16U;
        float sum = 0.0f;
        for (uint16_t i = start; i < end; ++i) {
            sum += vel_mag[i];
        }
        band_energy[band] = sum;
    }

    return sample_kurtosis(band_energy, 16U);
}

static VibrationProfileRule_t profile_rule(uint8_t profile)
{
    switch ((VibrationMachineProfile_t)profile) {
        case VIB_MACHINE_PROFILE_MOTOR:
            return (VibrationProfileRule_t){2.2f, 1.4f, 0.9f, 0.8f, 0.8f, 1.0f};
        case VIB_MACHINE_PROFILE_PUMP:
            return (VibrationProfileRule_t){2.5f, 1.6f, 1.0f, 0.9f, 1.0f, 1.1f};
        case VIB_MACHINE_PROFILE_FAN:
            return (VibrationProfileRule_t){2.0f, 1.3f, 0.8f, 0.8f, 0.7f, 0.9f};
        case VIB_MACHINE_PROFILE_COMPRESSOR:
            return (VibrationProfileRule_t){2.8f, 1.8f, 1.2f, 1.0f, 1.2f, 1.2f};
        case VIB_MACHINE_PROFILE_GEARBOX:
            return (VibrationProfileRule_t){2.5f, 1.7f, 1.1f, 1.0f, 0.7f, 1.3f};
        case VIB_MACHINE_PROFILE_GENERIC:
        default:
            return (VibrationProfileRule_t){2.5f, 1.5f, 1.0f, 0.8f, 0.8f, 1.0f};
    }
}

static uint32_t iso_analysis(float rms)
{
    if (rms <= ISO_LEVEL_LOW) return 1U;
    if (rms <= ISO_LEVEL_MEDIUM) return 2U;
    if (rms <= ISO_LEVEL_HIGH) return 3U;
    return 4U;
}

static void monitor_alarm(VibrationMonitorState_t *state, uint32_t flag,
                           bool set, bool clear, uint8_t *set_frames, uint8_t *clear_frames)
{
    *set_frames = set ? (uint8_t)(*set_frames + (*set_frames < VIB_MONITOR_PERSIST_FRAMES)) : 0U;
    *clear_frames = clear ? (uint8_t)(*clear_frames + (*clear_frames < VIB_MONITOR_PERSIST_FRAMES)) : 0U;
    if (*set_frames >= VIB_MONITOR_PERSIST_FRAMES) state->flags |= flag;
    if (*clear_frames >= VIB_MONITOR_PERSIST_FRAMES) state->flags &= ~flag;
}

static bool trend_rising(const float values[4], float minimum_increase)
{
    return values[1] > 1.05f * values[0] && values[2] > 1.05f * values[1] &&
           values[3] > 1.05f * values[2] &&
           values[3] > VIB_MONITOR_TREND_SET_RATIO * values[0] &&
           values[3] - values[0] >= minimum_increase;
}

static void monitor_clear_relative(VibrationMonitorState_t *state)
{
    state->flags &= ~(VIB_FLAG_HIGH_FREQUENCY_ELEVATED | VIB_FLAG_SUSTAINED_DETERIORATION);
    state->hf_set_frames = state->hf_clear_frames = state->deterioration_clear_frames = 0U;
    state->trend_frames = state->trend_windows = 0U;
    state->trend_vel_sum = state->trend_hf_sum = 0.0f;
}

static void monitor_update(const VibrationAnalysisContext_t *ctx, VibrationAnalysisResult_t *result)
{
    if (ctx == NULL || ctx->monitor == NULL) return;
    VibrationMonitorState_t *state = ctx->monitor;
    if (state->axis != result->axis) {
        memset(state, 0, sizeof(*state));
        state->axis = result->axis;
    }
    float speed = result->shaft_freq_hz;
    bool tach_stable = ctx->tach_state == NULL || ctx->tach_state->valid == 0U ||
        (isfinite(ctx->tach_state->quality) && ctx->tach_state->quality >=
         ((ctx->config != NULL) ? ctx->config->tach_quality_threshold : 0.55f));
    bool stable = isfinite(speed) && speed > 0.0f && tach_stable &&
                  isfinite(result->vel_rms) && isfinite(result->hf_acc_rms_g) &&
                  state->previous_speed_hz > 0.0f &&
                  fabsf(speed - state->previous_speed_hz) <= VIB_MONITOR_SPEED_TOLERANCE * state->previous_speed_hz &&
                  fabsf(speed - state->stable_speed_hz) <= VIB_MONITOR_SPEED_TOLERANCE * state->stable_speed_hz;
    state->previous_speed_hz = speed;
    if (!stable) {
        state->stable_frames = 0U;
        state->stable_speed_hz = speed;
        state->velocity_set_frames = state->velocity_clear_frames = 0U;
        state->flags = 0U;
        monitor_clear_relative(state);
        if (state->baseline_frames < VIB_MONITOR_BASELINE_FRAMES) {
            state->baseline_frames = 0U;
            state->learning_vel_sum = state->learning_hf_sum = 0.0f;
        }
        return;
    }
    if (state->stable_frames < VIB_MONITOR_STABLE_FRAMES) ++state->stable_frames;
    if (state->stable_frames < VIB_MONITOR_STABLE_FRAMES) return;

    monitor_alarm(state, VIB_FLAG_EXCESSIVE_VELOCITY,
                  result->vel_rms > ISO_LEVEL_MEDIUM, result->vel_rms < 0.8f * ISO_LEVEL_MEDIUM,
                  &state->velocity_set_frames, &state->velocity_clear_frames);

    if (state->baseline_frames < VIB_MONITOR_BASELINE_FRAMES) {
        bool healthy = result->vel_rms <= ISO_LEVEL_MEDIUM &&
            (result->vel_rms >= VIB_DIAGNOSTIC_MIN_VELOCITY_MM_S ||
             result->hf_acc_rms_g >= VIB_DIAGNOSTIC_MIN_ACCEL_RMS_G) &&
            (result->fault_flags & (VIB_FLAG_EXCESSIVE_ACCELERATION | VIB_FLAG_IMPULSIVE_VIBRATION)) == 0U;
        bool same_speed = state->baseline_frames == 0U ||
            fabsf(speed - state->baseline_speed_hz) <= VIB_MONITOR_SPEED_TOLERANCE * state->baseline_speed_hz;
        if (!healthy || !same_speed) {
            state->baseline_frames = 0U;
            state->learning_vel_sum = state->learning_hf_sum = 0.0f;
        } else {
            if (state->baseline_frames == 0U) state->baseline_speed_hz = speed;
            state->learning_vel_sum += result->vel_rms;
            state->learning_hf_sum += result->hf_acc_rms_g;
            if (++state->baseline_frames == VIB_MONITOR_BASELINE_FRAMES) {
                state->baseline_vel_rms = state->learning_vel_sum / (float)VIB_MONITOR_BASELINE_FRAMES;
                state->baseline_hf_rms_g = state->learning_hf_sum / (float)VIB_MONITOR_BASELINE_FRAMES;
            }
        }
    } else if (fabsf(speed - state->baseline_speed_hz) > VIB_MONITOR_SPEED_TOLERANCE * state->baseline_speed_hz) {
        /* Keep the commissioned reference, but don't compare another operating speed. */
        monitor_clear_relative(state);
    } else {
        float hf_reference = fmaxf(state->baseline_hf_rms_g, VIB_MONITOR_HF_FLOOR_G);
        monitor_alarm(state, VIB_FLAG_HIGH_FREQUENCY_ELEVATED,
                      result->hf_acc_rms_g > VIB_MONITOR_HF_SET_RATIO * hf_reference,
                      result->hf_acc_rms_g < VIB_MONITOR_HF_CLEAR_RATIO * hf_reference,
                      &state->hf_set_frames, &state->hf_clear_frames);

        state->trend_vel_sum += result->vel_rms;
        state->trend_hf_sum += result->hf_acc_rms_g;
        if (++state->trend_frames == VIB_MONITOR_TREND_WINDOW_FRAMES) {
            if (state->trend_windows == 4U) {
                memmove(state->trend_vel, &state->trend_vel[1], 3U * sizeof(float));
                memmove(state->trend_hf, &state->trend_hf[1], 3U * sizeof(float));
                state->trend_windows = 3U;
            }
            state->trend_vel[state->trend_windows] = state->trend_vel_sum / (float)VIB_MONITOR_TREND_WINDOW_FRAMES;
            state->trend_hf[state->trend_windows++] = state->trend_hf_sum / (float)VIB_MONITOR_TREND_WINDOW_FRAMES;
            state->trend_frames = 0U;
            state->trend_vel_sum = state->trend_hf_sum = 0.0f;
            if (state->trend_windows == 4U && !(state->flags & VIB_FLAG_SUSTAINED_DETERIORATION)) {
                bool vel_rising = trend_rising(state->trend_vel, 0.5f) &&
                    state->trend_vel[3] > VIB_MONITOR_TREND_SET_RATIO * fmaxf(state->baseline_vel_rms, 0.1f);
                bool hf_rising = trend_rising(state->trend_hf, VIB_MONITOR_HF_FLOOR_G) &&
                    state->trend_hf[3] > VIB_MONITOR_TREND_SET_RATIO * hf_reference;
                if (vel_rising || hf_rising) {
                    state->flags |= VIB_FLAG_SUSTAINED_DETERIORATION;
                    state->deterioration_vel_reference = vel_rising ?
                        fmaxf(state->trend_vel[0], fmaxf(state->baseline_vel_rms, 0.1f)) : 0.0f;
                    state->deterioration_hf_reference = hf_rising ?
                        fmaxf(state->trend_hf[0], hf_reference) : 0.0f;
                }
            }
        }
        if (state->flags & VIB_FLAG_SUSTAINED_DETERIORATION) {
            bool recovered = (state->deterioration_vel_reference == 0.0f ||
                result->vel_rms < VIB_MONITOR_TREND_CLEAR_RATIO * state->deterioration_vel_reference) &&
                (state->deterioration_hf_reference == 0.0f ||
                result->hf_acc_rms_g < VIB_MONITOR_TREND_CLEAR_RATIO * state->deterioration_hf_reference);
            state->deterioration_clear_frames = recovered ?
                (uint8_t)(state->deterioration_clear_frames + 1U) : 0U;
            if (state->deterioration_clear_frames >= VIB_MONITOR_PERSIST_FRAMES) {
                state->flags &= ~VIB_FLAG_SUSTAINED_DETERIORATION;
                state->deterioration_clear_frames = 0U;
            }
        }
    }
    result->fault_flags |= state->flags;
}

void VibrationTachTracker_Init(VibrationTachState_t *state)
{
    if (state != NULL) {
        memset(state, 0, sizeof(*state));
    }
}

void VibrationTachTracker_UpdateCapture(VibrationTachState_t *state, uint32_t period_us)
{
    float rpm;
    float rel_err;

    if (state == NULL || period_us == 0U) {
        return;
    }

    rpm = 60000000.0f / (float)period_us;
    rel_err = (state->rpm_filtered > 1.0f) ? fabsf(rpm - state->rpm_filtered) / state->rpm_filtered : 0.0f;

    state->period_us = period_us;
    state->rpm_instant = rpm;
    state->rpm_filtered = (state->valid != 0U) ? ((0.8f * state->rpm_filtered) + (0.2f * rpm)) : rpm;
    state->shaft_freq_hz = state->rpm_filtered / 60.0f;
    state->quality = 1.0f - clampf_local(rel_err / 0.2f, 0.0f, 1.0f);
    state->valid = 1U;
}

bool VibrationAnalyzer_Analyze(const float32_t *acc_time,
                               char axis,
                               const VibrationAnalysisContext_t *ctx,
                               VibrationAnalysisResult_t *out_result,
                               USHORT *legacy_result,
                               uint16_t legacy_result_size_bytes)
{
    VibrationAnalysisWorkspace_t *workspace = &g_vibration_workspace;
    float *vel_time = workspace->vel_time;
    float *disp_time = workspace->disp_time;
    float *acc_mag = workspace->acc_mag;
    float *vel_mag = workspace->vel_mag;
    float *env_time = workspace->env_time;
    float *env_mag = workspace->env_mag;
    float acc_min = FLT_MAX;
    float acc_max = -FLT_MAX;
    float disp_min = FLT_MAX;
    float disp_max = -FLT_MAX;
    float acc_rms = 0.0f;
    float acc_peak = 0.0f;
    float acc_mean = 0.0f;
    float dynamic_acc_rms = 0.0f;
    float dynamic_acc_peak = 0.0f;
    float vel_rms = 0.0f;
    float vel_peak = 0.0f;
    float baseline_factor = 1.0f;
    float shaft_freq_hz = FREQ_BASE;
    float tach_quality = 0.0f;
    float gear_teeth = (float)GEAR_TEETH_NUMBER;
    float bearing_hz[4];
    float bearing_peaks[4];
    VibrationProfileRule_t rule;

    if (acc_time == NULL || out_result == NULL || legacy_result == NULL || legacy_result_size_bytes < (RESULT_DATA_PER_AXIS * sizeof(USHORT))) {
        return false;
    }

    memset(out_result, 0, sizeof(*out_result));

    if (ctx != NULL) {
        if (ctx->shaft_freq_hz_override > 0.0f) {
            shaft_freq_hz = ctx->shaft_freq_hz_override;
        } else if (ctx->tach_state != NULL && ctx->tach_state->valid != 0U && ctx->tach_state->shaft_freq_hz > 0.0f) {
            shaft_freq_hz = ctx->tach_state->shaft_freq_hz;
        }

        if (ctx->tach_state != NULL) {
            tach_quality = ctx->tach_state->quality;
        }

        if (ctx->config != NULL && ctx->config->gear_teeth_number > 0U) {
            gear_teeth = (float)ctx->config->gear_teeth_number;
        }

        if (ctx->baseline != NULL && ctx->baseline->vel_rms > 0.05f) {
            baseline_factor = ctx->baseline->vel_rms;
        }
    }

    rule = profile_rule((ctx != NULL && ctx->config != NULL) ? ctx->config->machine_profile : VIB_MACHINE_PROFILE_GENERIC);

    for (uint16_t i = 0; i < FFT_LENGTH; ++i) {
        float a = acc_time[i];
        acc_mean += a;
        acc_rms += a * a;
        if (a > acc_max) acc_max = a;
        if (a < acc_min) acc_min = a;
        if (fabsf(a) > acc_peak) acc_peak = fabsf(a);
    }
    acc_rms = sqrtf(acc_rms / (float)FFT_LENGTH);
    acc_mean /= (float)FFT_LENGTH;

    /* Preserve raw acceleration telemetry/peak alarms, but remove the axis's
       gravity and offset before vibration spectra and impulsiveness checks. */
    for (uint16_t i = 0; i < FFT_LENGTH; ++i) {
        float dynamic = acc_time[i] - acc_mean;
        env_time[i] = dynamic;
        dynamic_acc_rms += dynamic * dynamic;
        if (fabsf(dynamic) > dynamic_acc_peak) dynamic_acc_peak = fabsf(dynamic);
    }
    dynamic_acc_rms = sqrtf(dynamic_acc_rms / (float)FFT_LENGTH);

    fft_magnitude_from_time(env_time, acc_mag, workspace->fft_buffer);
    out_result->hf_acc_rms_g = velocity_from_acceleration_fft(workspace, (ctx != NULL) ? ctx->config : NULL);

    for (uint16_t i = 0; i < FFT_LENGTH; ++i) {
        vel_rms += vel_time[i] * vel_time[i];
        if (fabsf(vel_time[i]) > vel_peak) vel_peak = fabsf(vel_time[i]);
        if (disp_time[i] > disp_max) disp_max = disp_time[i];
        if (disp_time[i] < disp_min) disp_min = disp_time[i];
    }
    vel_rms = sqrtf(vel_rms / (float)FFT_LENGTH);

    envelope_signal(env_time, env_time);
    fft_magnitude_from_time(env_time, env_mag, workspace->fft_buffer);
    /* Bearing peaks now have physical g units rather than an N-dependent FFT sum. */
    env_mag[0] /= (float)FFT_LENGTH;
    for (uint16_t i = 1U; i < FFT_LENGTH / 2U; ++i) {
        env_mag[i] *= 2.0f / (float)FFT_LENGTH;
    }
    env_mag[FFT_LENGTH / 2U] /= (float)FFT_LENGTH;

    out_result->axis = axis;
    out_result->shaft_freq_hz = shaft_freq_hz;
    out_result->tach_quality = tach_quality;
    out_result->acc_rms_g = acc_rms;
    out_result->acc_peak_g = acc_peak;
    out_result->acc_p2p_g = acc_max - acc_min;
    /* VI-M3: expose the already-computed dynamic statistics, without
     * redefining VI-M2 raw telemetry or its diagnostic thresholds. */
    out_result->acc_mean_g = acc_mean;
    out_result->acc_min_g = acc_min;
    out_result->acc_max_g = acc_max;
    out_result->dynamic_acc_rms_g = dynamic_acc_rms;
    out_result->dynamic_acc_peak_g = dynamic_acc_peak;
    out_result->dynamic_crest_factor = dynamic_acc_rms > 0.0f ? dynamic_acc_peak / dynamic_acc_rms : 0.0f;
    out_result->crest_factor = (acc_rms > 0.0f) ? (acc_peak / acc_rms) : 0.0f;
    out_result->vel_rms = vel_rms;
    out_result->vel_peak = vel_peak;
    out_result->disp_p2p = disp_max - disp_min;
    out_result->order_0p5 = order_peak(vel_mag, shaft_freq_hz, 0.5f);
    out_result->order_1 = order_peak(vel_mag, shaft_freq_hz, 1.0f);
    out_result->order_2 = order_peak(vel_mag, shaft_freq_hz, 2.0f);
    out_result->order_3 = order_peak(vel_mag, shaft_freq_hz, 3.0f);
    out_result->order_4 = order_peak(vel_mag, shaft_freq_hz, 4.0f);
    out_result->order_5 = order_peak(vel_mag, shaft_freq_hz, 5.0f);
    out_result->order_6 = order_peak(vel_mag, shaft_freq_hz, 6.0f);
    out_result->sideband_density = sideband_density(vel_mag, shaft_freq_hz);
    out_result->peak_density = peak_density_and_sort(vel_mag, workspace, out_result->sorted_peak_bins, out_result->sorted_peak_magnitudes);
    out_result->broadband_mid = mean_in_band(vel_mag, 500.0f, 2000.0f);
    out_result->broadband_hf = mean_in_band(vel_mag, 2000.0f, 8000.0f);
    bearing_frequencies(ctx, shaft_freq_hz, bearing_hz);
    for (uint16_t i = 0; i < 4U; ++i) {
        bearing_peaks[i] = bearing_frequency_resolved(bearing_hz[i]) ?
                          peak_near_frequency(env_mag, bearing_hz[i], 1) : 0.0f;
    }
    out_result->bearing_bpfo = bearing_peaks[0];
    out_result->bearing_bpfi = bearing_peaks[1];
    out_result->bearing_bsf = bearing_peaks[2];
    out_result->bearing_ftf = bearing_peaks[3];
    out_result->envelope_kurtosis = sample_kurtosis(env_time, FFT_LENGTH);
    out_result->cepstrum_peak = cepstrum_peak(vel_mag, shaft_freq_hz, workspace);
    out_result->spectral_kurtosis = spectral_kurtosis_estimate(vel_mag);
    out_result->cyclostationary_index = out_result->sideband_density * out_result->envelope_kurtosis;
    out_result->harmonic_consistency = harmonic_consistency(out_result);

    bool velocity_active = out_result->vel_rms >= VIB_DIAGNOSTIC_MIN_VELOCITY_MM_S;
    bool acceleration_active = dynamic_acc_rms >= VIB_DIAGNOSTIC_MIN_ACCEL_RMS_G;
    float bearing_threshold_g = rule.bearing_threshold_mg * 0.001f;

    if (velocity_active && out_result->order_1 > rule.unbalance_threshold && out_result->order_2 < (0.5f * out_result->order_1)) {
        out_result->fault_flags |= VIB_FLAG_UNBALANCE;
    }
    if (velocity_active && ((out_result->order_2 > rule.misalignment_threshold) || (out_result->sideband_density > rule.looseness_threshold))) {
        out_result->fault_flags |= VIB_FLAG_MISALIGNMENT;
    }
    if ((velocity_active || acceleration_active) &&
        ((out_result->envelope_kurtosis > 4.5f) || (out_result->peak_density > 0.08f))) {
        out_result->fault_flags |= VIB_FLAG_LOOSENESS;
    }
    for (uint16_t i = 0U; i < 4U; ++i) {
        if (acceleration_active && bearing_peak_above_background(env_mag,
                bearing_hz[i], bearing_peaks[i], bearing_threshold_g)) {
            out_result->fault_flags |= VIB_FLAG_BEARING;
        }
    }
    if (velocity_active && (gear_teeth > 0.0f) &&
        (peak_near_frequency(vel_mag, shaft_freq_hz * gear_teeth, 2) > rule.gearmesh_threshold)) {
        out_result->fault_flags |= VIB_FLAG_GEAR_MESH;
    }
    if ((ctx != NULL) && (ctx->tach_state != NULL) && (ctx->tach_state->valid != 0U) && (ctx->tach_state->quality < 0.35f)) {
        out_result->fault_flags |= VIB_FLAG_SPEED_UNSTABLE;
    }
    if (velocity_active && out_result->spectral_kurtosis > 4.0f) {
        out_result->fault_flags |= VIB_FLAG_RESONANCE;
    }

    /* Match the existing configured peak-g alarm, independently for each axis. */
    if (ctx != NULL && ctx->config != NULL &&
        isfinite(ctx->config->alarm_threshold_g) && ctx->config->alarm_threshold_g >= 0.0f &&
        out_result->acc_peak_g > ctx->config->alarm_threshold_g) {
        out_result->fault_flags |= VIB_FLAG_EXCESSIVE_ACCELERATION;
    }

    /* Require measurable energy as well as impulsiveness to reject tiny noise. */
    float dynamic_crest = dynamic_acc_rms > 0.0f ? dynamic_acc_peak / dynamic_acc_rms : 0.0f;
    if (acceleration_active && dynamic_acc_peak >= VIB_DIAGNOSTIC_MIN_ACCEL_PEAK_G &&
        dynamic_crest > 6.0f && out_result->envelope_kurtosis > 4.5f) {
        out_result->fault_flags |= VIB_FLAG_IMPULSIVE_VIBRATION;

        static const uint32_t bearing_flags[4] = {
            VIB_FLAG_BEARING_OUTER_RACE, VIB_FLAG_BEARING_INNER_RACE,
            VIB_FLAG_BEARING_ROLLING_ELEMENT, VIB_FLAG_BEARING_CAGE
        };
        for (uint16_t i = 0; i < 4U; ++i) {
            if (bearing_peak_above_background(env_mag, bearing_hz[i], bearing_peaks[i],
                                              bearing_threshold_g)) {
                out_result->fault_flags |= VIB_FLAG_BEARING | bearing_flags[i];
            }
        }
    }

    monitor_update(ctx, out_result);

    out_result->degradation_index =
        (0.35f * (out_result->vel_rms / baseline_factor)) +
        (0.20f * (out_result->broadband_hf / fmaxf(0.1f, (ctx != NULL && ctx->baseline != NULL) ? ctx->baseline->broadband_hf : out_result->broadband_hf))) +
        (0.15f * out_result->sideband_density) +
        (0.15f * out_result->peak_density * 10.0f) +
        (0.15f * out_result->envelope_kurtosis / 3.0f);
    out_result->degradation_index *= rule.failure_weight;
    out_result->failure_probability = clampf_local((out_result->degradation_index - 0.8f) / 2.2f, 0.0f, 1.0f);
    out_result->remaining_useful_life_hours =
        (out_result->failure_probability < 0.01f) ? 12000.0f :
        (12000.0f * (1.0f - out_result->failure_probability));

    legacy_result[0] = (USHORT)clampf_local(out_result->acc_rms_g * 1000.0f, 0.0f, 65535.0f);
    legacy_result[1] = (USHORT)clampf_local(out_result->acc_peak_g * 1000.0f, 0.0f, 65535.0f);
    legacy_result[2] = (USHORT)clampf_local(out_result->acc_p2p_g * 1000.0f, 0.0f, 65535.0f);
    legacy_result[3] = (USHORT)clampf_local(out_result->crest_factor * 1000.0f, 0.0f, 65535.0f);
    legacy_result[4] = PyxisVibration_EncodeU16(out_result->vel_rms, PYXIS_VIB_VELOCITY_COUNTS_PER_MM_S);
    legacy_result[5] = PyxisVibration_EncodeU16(out_result->vel_peak, PYXIS_VIB_VELOCITY_COUNTS_PER_MM_S);
    legacy_result[6] = PyxisVibration_EncodeU16(out_result->disp_p2p, PYXIS_VIB_DISPLACEMENT_COUNTS_PER_MM);
    legacy_result[7] = (USHORT)clampf_local(out_result->envelope_kurtosis * 100.0f, 0.0f, 65535.0f);
    legacy_result[8] = (USHORT)iso_analysis(out_result->vel_rms);
    legacy_result[9] = (USHORT)(out_result->fault_flags & 0xFFFFu);
    memcpy(&legacy_result[10], out_result->sorted_peak_bins, sizeof(out_result->sorted_peak_bins));
    memcpy(&legacy_result[10 + ((RESULT_DATA_PER_AXIS - 10) / 2)], out_result->sorted_peak_magnitudes, sizeof(out_result->sorted_peak_magnitudes));

    return true;
}

void analyze_vibration(float32_t* pAccData, USHORT * pResult, uint16_t resultSize, char axis)
{
    VibrationAnalysisContext_t ctx;
    VibrationAnalysisResult_t result;

    memset(&ctx, 0, sizeof(ctx));
    ctx.shaft_freq_hz_override = FREQ_BASE;
    (void)VibrationAnalyzer_Analyze(pAccData, axis, &ctx, &result, pResult, resultSize);
}
