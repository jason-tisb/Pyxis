#pragma once

#include <float.h>
#include <inttypes.h>
#include <math.h>
#include <string.h>
#include "arm_const_structs.h"
#include "arm_math.h"
#include "bearing_freq_calculation.h"
#include "user_mb_app.h"
#include "vibration_product_config.h"
#include "vibration_common.h"

#if ISO_CLASS == 1
    #define ISO_LEVEL_LOW    0.71f
    #define ISO_LEVEL_MEDIUM 1.8f
    #define ISO_LEVEL_HIGH   4.5f
#elif ISO_CLASS == 2
    #define ISO_LEVEL_LOW    1.12f
    #define ISO_LEVEL_MEDIUM 2.8f
    #define ISO_LEVEL_HIGH   7.1f
#elif ISO_CLASS == 3
    #define ISO_LEVEL_LOW    1.8f
    #define ISO_LEVEL_MEDIUM 4.5f
    #define ISO_LEVEL_HIGH   11.2f
#elif ISO_CLASS == 4
    #define ISO_LEVEL_LOW    1.8f
    #define ISO_LEVEL_MEDIUM 4.5f
    #define ISO_LEVEL_HIGH   11.2f
#else
    #error "Unknown ISO_CLASS value"
#endif

#define PI 3.14159265358979f

/* Vibration indications only. Bits 16..31 are reserved.
   Unsigned 32-bit constants also support future use of bit 31. */
#define VIB_FLAG_UNBALANCE               (UINT32_C(1) << 0)
#define VIB_FLAG_MISALIGNMENT             (UINT32_C(1) << 1)
#define VIB_FLAG_LOOSENESS                (UINT32_C(1) << 2)
#define VIB_FLAG_BEARING                  (UINT32_C(1) << 3)
#define VIB_FLAG_GEAR_MESH                (UINT32_C(1) << 4)
#define VIB_FLAG_RESONANCE                (UINT32_C(1) << 5)
#define VIB_FLAG_SPEED_UNSTABLE           (UINT32_C(1) << 6)
#define VIB_FLAG_EXCESSIVE_ACCELERATION   (UINT32_C(1) << 7)
#define VIB_FLAG_IMPULSIVE_VIBRATION      (UINT32_C(1) << 8)
#define VIB_FLAG_BEARING_OUTER_RACE       (UINT32_C(1) << 9)
#define VIB_FLAG_BEARING_INNER_RACE       (UINT32_C(1) << 10)
#define VIB_FLAG_BEARING_ROLLING_ELEMENT (UINT32_C(1) << 11)
#define VIB_FLAG_BEARING_CAGE             (UINT32_C(1) << 12)
#define VIB_FLAG_EXCESSIVE_VELOCITY       (UINT32_C(1) << 13)
#define VIB_FLAG_HIGH_FREQUENCY_ELEVATED  (UINT32_C(1) << 14)
#define VIB_FLAG_SUSTAINED_DETERIORATION  (UINT32_C(1) << 15)

/* Caller-owned state: one instance per axis, accessed by the vibration task.
   Baselines and trend history are learned in RAM after startup/reset. */
typedef struct {
    uint32_t flags;
    float previous_speed_hz;
    float stable_speed_hz;
    float baseline_speed_hz;
    float baseline_vel_rms;
    float baseline_hf_rms_g;
    float learning_vel_sum;
    float learning_hf_sum;
    float trend_vel_sum;
    float trend_hf_sum;
    float trend_vel[4];
    float trend_hf[4];
    float deterioration_vel_reference;
    float deterioration_hf_reference;
    uint16_t baseline_frames;
    uint8_t stable_frames;
    uint8_t velocity_set_frames;
    uint8_t velocity_clear_frames;
    uint8_t hf_set_frames;
    uint8_t hf_clear_frames;
    uint8_t deterioration_clear_frames;
    uint8_t trend_frames;
    uint8_t trend_windows;
    char axis;
} VibrationMonitorState_t;

typedef struct {
    const VibConfig_t *config;
    const VibrationBaseline_t *baseline;
    const VibrationTachState_t *tach_state;
    float shaft_freq_hz_override;
    VibrationMonitorState_t *monitor;
} VibrationAnalysisContext_t;

typedef struct {
    char axis;
    float shaft_freq_hz;
    float tach_quality;
    float acc_rms_g;
    float acc_peak_g;
    float acc_p2p_g;
    float crest_factor;
    /* Uncalibrated signed DC mean and extrema; AC stats are frame mean-removed
       but not restricted to the configured velocity passband. */
    float acc_mean_g;
    float acc_min_g;
    float acc_max_g;
    float dynamic_acc_rms_g;
    float dynamic_acc_peak_g;
    float dynamic_crest_factor;
    float vel_rms;
    float vel_peak;
    float disp_p2p;
    float order_0p5;
    float order_1;
    float order_2;
    float order_3;
    float order_4;
    float order_5;
    float order_6;
    float sideband_density;
    float harmonic_consistency;
    float peak_density;
    float envelope_kurtosis;
    float cepstrum_peak;
    float spectral_kurtosis;
    float cyclostationary_index;
    float broadband_mid;
    float broadband_hf;
    float hf_acc_rms_g; /* 2..8 kHz acceleration band RMS for relative monitoring. */
    float bearing_bpfo; /* Single-sided mean-removed envelope peak amplitudes, g. */
    float bearing_bpfi;
    float bearing_bsf;
    float bearing_ftf;
    float degradation_index;
    float failure_probability;
    float remaining_useful_life_hours;
    uint32_t fault_flags; /* Modbus publishes low and high 16-bit words. */
    USHORT sorted_peak_bins[(RESULT_DATA_PER_AXIS - 10) / 2];
    USHORT sorted_peak_magnitudes[(RESULT_DATA_PER_AXIS - 10) / 2];
} VibrationAnalysisResult_t;

extern float32_t g_gear_teeth;

void VibrationTachTracker_Init(VibrationTachState_t *state);
void VibrationTachTracker_UpdateCapture(VibrationTachState_t *state, uint32_t period_us);
bool VibrationAnalyzer_Analyze(const float32_t *acc_time,
                               char axis,
                               const VibrationAnalysisContext_t *ctx,
                               VibrationAnalysisResult_t *out_result,
                               USHORT *legacy_result,
                               uint16_t legacy_result_size_bytes);
void analyze_vibration(float32_t* pAccData, USHORT * pResult, uint16_t resultSize, char axis);
