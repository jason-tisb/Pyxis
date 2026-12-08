"""Native qualification for VR-M1 supervisor policy with a deterministic RTOS stub."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'App/Application/Tasks'
RTOS = r'''
#ifndef HEALTH_RTOS_STUB_H
#define HEALTH_RTOS_STUB_H
#include <stdint.h>
#define configTICK_RATE_HZ 1000U
#define osPriorityHigh 40
#define osOK 0

typedef void (*osThreadFunc_t)(void *);
typedef struct { const char *name; int priority; uint32_t stack_size; } osThreadAttr_t;
void *osThreadNew(osThreadFunc_t fn, void *arg, const osThreadAttr_t *attr);
uint32_t osKernelGetTickCount(void);
int osDelay(uint32_t delay);
#endif
'''
MAIN = 'void NVIC_SystemReset(void);\n'
HARNESS = r'''
#include "system_health.h"
#include "app_freertos.h"
#include <assert.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BIT(s) (1U << (unsigned)(s))
#define VIB (BIT(PYXIS_HEALTH_VIB_LOOP) | BIT(PYXIS_HEALTH_RAW) | BIT(PYXIS_HEALTH_FFT) | BIT(PYXIS_HEALTH_VIB_PUBLISH))
#define TEMP (BIT(PYXIS_HEALTH_TEMP_READ) | BIT(PYXIS_HEALTH_TEMP_PUBLISH))
#define MB (BIT(PYXIS_HEALTH_MODBUS_LOOP) | BIT(PYXIS_HEALTH_MODBUS_TRANSPORT))
static uint32_t tick, elapsed, stop_mask, scenario;
static bool reset_seen;
static osThreadFunc_t entry;
static jmp_buf done;

uint32_t osKernelGetTickCount(void) { return tick; }
void *osThreadNew(osThreadFunc_t fn, void *arg, const osThreadAttr_t *attr) {
    (void)arg;
    assert(attr && attr->priority == osPriorityHigh && attr->stack_size >= 1024U);
    entry = fn;
    return (void *)1;
}
void NVIC_SystemReset(void) {
    reset_seen = true;
    longjmp(done, 1);
}
static void marks(uint32_t mask) {
    for (unsigned i = 0; i < PYXIS_HEALTH_MONITORED_COUNT; ++i) {
        if ((mask & BIT(i)) == 0U) PyxisHealth_Mark((PyxisHealthStage_t)i);
    }
}
static uint32_t u32(const uint16_t *reg) {
    return (uint32_t)reg[0] | ((uint32_t)reg[1] << 16);
}
int osDelay(uint32_t delay) {
    uint16_t regs[PYXIS_HEALTH_REG_COUNT];
    PyxisHealth_WriteRegisters(regs);
    assert(regs[0] == 1U && (regs[1] & 8U));
    assert(u32(&regs[4]) == tick);
    assert(((regs[1] & 16U) != 0U) == (PYXIS_HEALTH_RESET_ENABLE != 0));
    if (elapsed == 20000U && scenario != 8U) {
        assert((regs[1] & 7U) == 7U && regs[2] == 0U);
    }
    if (elapsed == 34000U && scenario != 8U) {
        assert((regs[1] & 3U) == 3U && regs[2] == 0U && (regs[1] & 32U));
        assert(regs[6] == 0U && u32(&regs[20]) > 1U);
    }
    if (elapsed == 41000U && stop_mask != 0U) {
        assert(regs[2] == stop_mask && (regs[3] & stop_mask) == stop_mask);
        assert(regs[15] == ((stop_mask & (BIT(PYXIS_HEALTH_RAW) | BIT(PYXIS_HEALTH_TEMP_READ))) != 0U));
        assert(((regs[1] & 1U) != 0U) == ((stop_mask & VIB) == 0U));
        assert(((regs[1] & 2U) != 0U) == ((stop_mask & (TEMP | BIT(PYXIS_HEALTH_VIB_LOOP))) == 0U));
    }
    if (scenario == 1U && elapsed == 45000U) {
        PyxisHealth_Mark(PYXIS_HEALTH_RECOVERY_ATTEMPT);
        PyxisHealth_InvalidateMeasurements();
        PyxisHealth_WriteRegisters(regs);
        assert((regs[1] & 3U) == 0U && regs[7] == 65535U);
        PyxisHealth_Mark(PYXIS_HEALTH_RECOVERY_OK);
    }
    if (scenario == 1U && elapsed == 46000U) {
        assert(regs[2] == 0U && (regs[1] & 3U) == 3U);
        assert(regs[3] == stop_mask && !PyxisHealth_SensorRecoveryRequested());
        assert(u32(&regs[28]) == 1U && u32(&regs[30]) == 1U);
    }
    if (scenario == 8U && elapsed == 31000U) {
        assert(regs[2] == stop_mask && !(regs[1] & 32U) && !(regs[1] & 1U));
    }
    if (elapsed >= 65000U) longjmp(done, 1);
    tick += delay;
    elapsed += delay;
    uint32_t mask = (scenario == 8U || elapsed >= 35000U) ? stop_mask : 0U;
    if (scenario == 1U && elapsed > 45000U) mask = 0U;
    marks(mask);
    return osOK;
}
int main(int argc, char **argv) {
    assert(argc == 2);
    scenario = (uint32_t)atoi(argv[1]);
    switch (scenario) {
        case 0: stop_mask = 0; break; /* continuous progress, no traffic required */
        case 1: stop_mask = BIT(PYXIS_HEALTH_RAW) | BIT(PYXIS_HEALTH_FFT) | BIT(PYXIS_HEALTH_VIB_PUBLISH) | TEMP; break;
        case 2: stop_mask = VIB | TEMP; break;
        case 3: stop_mask = MB; break;
        case 4: stop_mask = BIT(PYXIS_HEALTH_MODBUS_TRANSPORT); break;
        case 5: stop_mask = TEMP; break;
        case 6: stop_mask = BIT(PYXIS_HEALTH_VIB_PUBLISH); break;
        case 7: stop_mask = BIT(PYXIS_HEALTH_LED_LOOP); break;
        case 8: stop_mask = BIT(PYXIS_HEALTH_RAW) | BIT(PYXIS_HEALTH_FFT) | BIT(PYXIS_HEALTH_VIB_PUBLISH); break;
        case 9: stop_mask = 0; tick = UINT32_MAX - 1000U; break;
        default: assert(0);
    }
    PyxisHealth_Start();
    assert(entry);
    marks(scenario == 8U ? stop_mask : 0U);
    if (setjmp(done) == 0) entry(NULL);
    bool should_reset = PYXIS_HEALTH_RESET_ENABLE && scenario >= 2U && scenario <= 7U;
    assert(reset_seen == should_reset);
    if (should_reset) assert(elapsed >= 59000U && elapsed <= 61000U);
    printf("scenario %u reset=%u at %u ms\n", scenario, reset_seen, elapsed);
    return 0;
}
'''


def main():
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        (tmp / 'app_freertos.h').write_text(RTOS)
        (tmp / 'main.h').write_text(MAIN)
        (tmp / 'test.c').write_text(HARNESS)
        for reset in (0, 1):
            exe = tmp / f'test{reset}'
            subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror',
                            '-DPYXIS_HEALTH_ENABLE=1', f'-DPYXIS_HEALTH_RESET_ENABLE={reset}',
                            '-I', str(tmp), '-I', str(SRC), str(SRC / 'system_health.c'),
                            str(tmp / 'test.c'), '-o', str(exe)], check=True)
            for scenario in range(10):
                subprocess.run([str(exe), str(scenario)], check=True)
    print('VR-M1: 20 native policy scenarios passed (reset off/on)')


if __name__ == '__main__':
    main()
