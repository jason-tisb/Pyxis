#include "system_health.h"

#if PYXIS_HEALTH_ENABLE

#include <stdatomic.h>
#include <stddef.h>
#include <limits.h>
#include "app_freertos.h"
#include "main.h"

_Static_assert(configTICK_RATE_HZ == 1000U, "Health ages use a 1 ms kernel tick");
_Static_assert(PYXIS_HEALTH_MONITORED_COUNT <= 16U, "Fault mask must fit a register");

typedef struct {
    _Atomic uint32_t tick;
    _Atomic uint32_t count;
    _Atomic bool seen;
} HealthStage_t;

static HealthStage_t s_stage[PYXIS_HEALTH_STAGE_COUNT];
static _Atomic uint32_t s_fault;
static _Atomic uint32_t s_latched_fault;
static _Atomic uint32_t s_supervisor_tick;
static _Atomic uint32_t s_boot_tick;
static _Atomic bool s_started;
static _Atomic bool s_ever_healthy;

#define HEALTH_BIT(stage) (1U << (unsigned)(stage))
#define VIB_MASK (HEALTH_BIT(PYXIS_HEALTH_VIB_LOOP) | HEALTH_BIT(PYXIS_HEALTH_RAW) | HEALTH_BIT(PYXIS_HEALTH_FFT) | HEALTH_BIT(PYXIS_HEALTH_VIB_PUBLISH))
#define TEMP_MASK (HEALTH_BIT(PYXIS_HEALTH_VIB_LOOP) | HEALTH_BIT(PYXIS_HEALTH_TEMP_READ) | HEALTH_BIT(PYXIS_HEALTH_TEMP_PUBLISH))
#define SENSOR_RECOVER_MASK (HEALTH_BIT(PYXIS_HEALTH_RAW) | HEALTH_BIT(PYXIS_HEALTH_TEMP_READ))

void PyxisHealth_Mark(PyxisHealthStage_t stage)
{
    if ((unsigned)stage >= PYXIS_HEALTH_STAGE_COUNT) {
        return;
    }
    atomic_store_explicit(&s_stage[stage].tick, osKernelGetTickCount(), memory_order_relaxed);
    atomic_fetch_add_explicit(&s_stage[stage].count, 1U, memory_order_relaxed);
    atomic_store_explicit(&s_stage[stage].seen, true, memory_order_release);
}

void PyxisHealth_InvalidateMeasurements(void)
{
    /* Called by the sensor owner, never by the supervisor or an ISR. */
    for (unsigned stage = PYXIS_HEALTH_RAW; stage <= PYXIS_HEALTH_TEMP_PUBLISH; ++stage) {
        atomic_store_explicit(&s_stage[stage].seen, false, memory_order_release);
    }
}

static uint32_t stage_age(unsigned stage)
{
    uint32_t last;
    if (!atomic_load_explicit(&s_stage[stage].seen, memory_order_acquire)) {
        return UINT32_MAX;
    }
    last = atomic_load_explicit(&s_stage[stage].tick, memory_order_relaxed);
    /* Read now AFTER last so a concurrent mark cannot look like a wrap. */
    return osKernelGetTickCount() - last;
}

static uint32_t missing_mask(void)
{
    uint32_t missing = 0U;
    for (unsigned stage = 0U; stage < PYXIS_HEALTH_MONITORED_COUNT; ++stage) {
        if (stage_age(stage) >= PYXIS_HEALTH_STALE_MS) {
            missing |= HEALTH_BIT(stage);
        }
    }
    return missing;
}

bool PyxisHealth_SensorRecoveryRequested(void)
{
    return (atomic_load_explicit(&s_fault, memory_order_relaxed) & SENSOR_RECOVER_MASK) != 0U;
}

static void health_task(void *argument)
{
    uint32_t fault_since = 0U;
    bool fault_pending = false;
    (void)argument;
    atomic_store_explicit(&s_boot_tick, osKernelGetTickCount(), memory_order_relaxed);
    atomic_store_explicit(&s_started, true, memory_order_release);

    for (;;) {
        const uint32_t now = osKernelGetTickCount();
        const uint32_t boot = atomic_load_explicit(&s_boot_tick, memory_order_relaxed);
        const uint32_t missing = missing_mask();
        const uint32_t fault = ((now - boot) < PYXIS_HEALTH_STARTUP_MS) ? 0U : missing;

        atomic_store_explicit(&s_supervisor_tick, now, memory_order_relaxed);
        atomic_store_explicit(&s_fault, fault, memory_order_relaxed);
        atomic_fetch_or_explicit(&s_latched_fault, fault, memory_order_relaxed);
        if (missing == 0U) {
            atomic_store_explicit(&s_ever_healthy, true, memory_order_relaxed);
        }

        if (fault == 0U) {
            fault_pending = false;
        } else if (!fault_pending) {
            fault_since = now;
            fault_pending = true;
        } else if ((now - fault_since) >= PYXIS_HEALTH_ESCALATION_MS) {
#if PYXIS_HEALTH_RESET_ENABLE
            /* A never-healthy boot remains observable, rather than entering
             * an immediate software reset loop. A hardware IWDG and retained
             * reset budget are deliberately separate qualification work. */
            if (atomic_load_explicit(&s_ever_healthy, memory_order_relaxed)) {
                NVIC_SystemReset();
            }
#endif
        }
        osDelay(100U);
    }
}

void PyxisHealth_Start(void)
{
    static const osThreadAttr_t attr = {
        .name = "healthSupervisor",
        .priority = osPriorityHigh,
        .stack_size = 2048U
    };
    /* Creation failure is visible as supervisor-not-running in diagnostics.
     * Do not reset-loop if memory allocation fails at startup. */
    (void)osThreadNew(health_task, NULL, &attr);
}

static uint16_t age_word(unsigned stage)
{
    const uint32_t age = stage_age(stage);
    return (age >= 65535U) ? 65535U : (uint16_t)age;
}

static void put_u32(uint16_t *out, uint32_t value)
{
    out[0] = (uint16_t)value;
    out[1] = (uint16_t)(value >> 16);
}

static uint32_t count_of(PyxisHealthStage_t stage)
{
    return atomic_load_explicit(&s_stage[stage].count, memory_order_relaxed);
}

void PyxisHealth_WriteRegisters(uint16_t out[PYXIS_HEALTH_REG_COUNT])
{
    uint16_t flags = 0U;
    const uint32_t missing = missing_mask();
    const bool started = atomic_load_explicit(&s_started, memory_order_acquire);
    const uint32_t heartbeat = atomic_load_explicit(&s_supervisor_tick, memory_order_relaxed);
    const uint32_t boot = atomic_load_explicit(&s_boot_tick, memory_order_relaxed);
    const uint32_t now = osKernelGetTickCount();
    const bool live = started && ((now - heartbeat) < 1000U);

    if (live && (missing & VIB_MASK) == 0U) flags |= 1U;
    if (live && (missing & TEMP_MASK) == 0U) flags |= 2U;
    if (started && (now - boot) < PYXIS_HEALTH_STARTUP_MS) flags |= 4U;
    if (live) flags |= 8U;
#if PYXIS_HEALTH_RESET_ENABLE
    flags |= 16U;
#endif
    if (atomic_load_explicit(&s_ever_healthy, memory_order_relaxed)) flags |= 32U;

    out[0] = 1U; /* Diagnostic schema version */
    out[1] = flags;
    out[2] = (uint16_t)atomic_load_explicit(&s_fault, memory_order_relaxed);
    out[3] = (uint16_t)atomic_load_explicit(&s_latched_fault, memory_order_relaxed);
    put_u32(&out[4], now);
    for (unsigned stage = 0U; stage < PYXIS_HEALTH_MONITORED_COUNT; ++stage) {
        out[6U + stage] = age_word(stage);
    }
    out[15] = PyxisHealth_SensorRecoveryRequested() ? 1U : 0U;
    put_u32(&out[16], count_of(PYXIS_HEALTH_RAW));
    put_u32(&out[18], count_of(PYXIS_HEALTH_FFT));
    put_u32(&out[20], count_of(PYXIS_HEALTH_VIB_PUBLISH));
    put_u32(&out[22], count_of(PYXIS_HEALTH_TEMP_READ));
    put_u32(&out[24], count_of(PYXIS_HEALTH_TEMP_PUBLISH));
    put_u32(&out[26], count_of(PYXIS_HEALTH_MODBUS_LOOP));
    put_u32(&out[28], count_of(PYXIS_HEALTH_RECOVERY_ATTEMPT));
    put_u32(&out[30], count_of(PYXIS_HEALTH_RECOVERY_OK));
}

#endif
