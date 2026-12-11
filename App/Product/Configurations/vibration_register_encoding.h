#ifndef PYXIS_VIBRATION_REGISTER_ENCODING_H
#define PYXIS_VIBRATION_REGISTER_ENCODING_H

#include <stdint.h>
#include <math.h>

/* Wire contract 2: identity FC04 offset 2 (30003) = 0x5602.
 * 0x56 denotes the versioned vibration contract; low byte is its revision.
 * Reserve this identifier for firmware using exactly these wire units.
 * Earlier unversioned firmware must not be inferred to use this encoding.
 * Identity is published by task_modbus before its normal service loop.
 * No changes to existing Modbus addresses or block sizes. */
#define PYXIS_VIB_ENCODING_VERSION             2U
#define PYXIS_VIB_ENCODING_FIRMWARE_ID         (0x5600U | PYXIS_VIB_ENCODING_VERSION)
#define PYXIS_VIB_VELOCITY_COUNTS_PER_MM_S     100.0f
#define PYXIS_VIB_DISPLACEMENT_COUNTS_PER_MM  1000.0f

/* Nearest-count encoding; finite nonnegative physical input only.
 * Saturate before conversion, never wrap the uint16_t register.
 * NaN or negative input maps to zero, positive overflow to 65535.
 * UINT16_MAX is also the saturation boundary, not a distinct error code.
 * Calculation and diagnostic thresholds continue using physical floats. */
static inline uint16_t PyxisVibration_EncodeU16(float value, float scale)
{
    if (isnan(value) || value <= 0.0f) {
        return 0U;
    }
    float scaled = value * scale;
    if (scaled >= 65535.0f) {
        return UINT16_MAX;
    }
    return (uint16_t)(scaled + 0.5f);
}

#endif
