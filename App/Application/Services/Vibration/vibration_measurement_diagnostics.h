#ifndef PYXIS_VIBRATION_MEASUREMENT_DIAGNOSTICS_H
#define PYXIS_VIBRATION_MEASUREMENT_DIAGNOSTICS_H

#include <stdint.h>
#include <math.h>
#include "vibration_algorithm.h"
#include "vibration_register_encoding.h"

/* FC04 2990..3012, 23 words. Version 0 = no published frame.
 * This optional extension does not change the VI-M2 identity or axis blocks.
 * All signed acceleration words are two's-complement mg. */
#define PYXIS_MEASUREMENT_DIAG_VERSION 1U
#define PYXIS_MEASUREMENT_DIAG_AXIS_WORDS 6U

static inline uint16_t PyxisVibration_EncodeSignedMg(float g)
{
    if (isnan(g)) return 0U;
    float mg = g * 1000.0f;
    if (mg >= 32767.0f) return (uint16_t)INT16_MAX;
    if (mg <= -32768.0f) return (uint16_t)INT16_MIN;
    return (uint16_t)(int16_t)lroundf(mg);
}

static inline void PyxisVibration_WriteMeasurementAxis(uint16_t *words,
                                                       const VibrationAnalysisResult_t *a)
{
    words[0] = PyxisVibration_EncodeSignedMg(a->acc_mean_g);
    words[1] = PyxisVibration_EncodeU16(a->dynamic_acc_rms_g, 1000.0f);
    words[2] = PyxisVibration_EncodeU16(a->dynamic_acc_peak_g, 1000.0f);
    words[3] = PyxisVibration_EncodeU16(a->dynamic_crest_factor, 1000.0f);
    words[4] = PyxisVibration_EncodeSignedMg(a->acc_min_g);
    words[5] = PyxisVibration_EncodeSignedMg(a->acc_max_g);
}

static inline void PyxisVibration_WriteMeasurementDiagnostics(
    uint16_t *words, uint32_t sequence, uint16_t software_fs_g,
    uint16_t readback_fs_g, const VibrationAnalysisResult_t *x,
    const VibrationAnalysisResult_t *y, const VibrationAnalysisResult_t *z)
{
    words[0] = PYXIS_MEASUREMENT_DIAG_VERSION;
    words[1] = (uint16_t)sequence;
    words[2] = (uint16_t)(sequence >> 16);
    words[3] = software_fs_g;
    words[4] = readback_fs_g;
    PyxisVibration_WriteMeasurementAxis(&words[5], x);
    PyxisVibration_WriteMeasurementAxis(&words[11], y);
    PyxisVibration_WriteMeasurementAxis(&words[17], z);
}

#endif
