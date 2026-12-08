#ifndef PYXIS_SYSTEM_HEALTH_H
#define PYXIS_SYSTEM_HEALTH_H

#include <stdbool.h>
#include <stdint.h>

#ifndef PYXIS_HEALTH_ENABLE
#define PYXIS_HEALTH_ENABLE 0
#endif
#ifndef PYXIS_HEALTH_RESET_ENABLE
#define PYXIS_HEALTH_RESET_ENABLE 0
#endif

/* Progress marks are task-context only. Each stage has a single owner. */
typedef enum {
    PYXIS_HEALTH_VIB_LOOP = 0,
    PYXIS_HEALTH_RAW,
    PYXIS_HEALTH_FFT,
    PYXIS_HEALTH_VIB_PUBLISH,
    PYXIS_HEALTH_TEMP_READ,
    PYXIS_HEALTH_TEMP_PUBLISH,
    PYXIS_HEALTH_MODBUS_LOOP,
    PYXIS_HEALTH_MODBUS_TRANSPORT,
    PYXIS_HEALTH_LED_LOOP,
    PYXIS_HEALTH_MONITORED_COUNT,
    PYXIS_HEALTH_RECOVERY_ATTEMPT = PYXIS_HEALTH_MONITORED_COUNT,
    PYXIS_HEALTH_RECOVERY_OK,
    PYXIS_HEALTH_STAGE_COUNT
} PyxisHealthStage_t;

#define PYXIS_HEALTH_REG_COUNT 32U
#define PYXIS_HEALTH_STARTUP_MS 30000U
#define PYXIS_HEALTH_STALE_MS 5000U
#define PYXIS_HEALTH_ESCALATION_MS 20000U

#if PYXIS_HEALTH_ENABLE
void PyxisHealth_Start(void);
void PyxisHealth_Mark(PyxisHealthStage_t stage);
void PyxisHealth_InvalidateMeasurements(void);
bool PyxisHealth_SensorRecoveryRequested(void);
void PyxisHealth_WriteRegisters(uint16_t out[PYXIS_HEALTH_REG_COUNT]);
#else
static inline void PyxisHealth_Start(void) {}
static inline void PyxisHealth_Mark(PyxisHealthStage_t stage) { (void)stage; }
static inline void PyxisHealth_InvalidateMeasurements(void) {}
static inline bool PyxisHealth_SensorRecoveryRequested(void) { return false; }
#endif

#endif
