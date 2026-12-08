# Pyxis system-wide self-recovery: VR-M1

## Scope and build

Baseline: feature/pyxis-autobaud-v2-m9, commit e30e1287bebf4e0f02d2d52563a7d059dacfae57.

Development-only options (default OFF):
- PYXIS_HEALTH_ENABLE=1: enable health supervisor, progress checkpoints, sensor-owner recovery requests, bounded vibration publication lock and FC04 diagnostics. Requires custom Modbus and on-demand V2.
- PYXIS_HEALTH_RESET_ENABLE=1: additionally allow supervised NVIC_SystemReset for persistent runtime faults. Requires health enable.

Retain the exact previously qualified M9 build flags. Do not change the UART or autobaud policy for this milestone. Qualify health enabled/reset disabled first. The existing temperature service must remain enabled.

## Policy

A high-priority independent FreeRTOS task runs every 100 ms. A 30 s startup grace suppresses fault escalation, not data freshness indication. A checkpoint aged >=5 s (or never reached) is stale. Sensor acquisition/temperature read faults request the existing IIS3DWB recovery path from its sole owning task; the owner rate-limits recovery attempts. Measurements are invalidated during sensor recovery and become valid only when their respective checkpoints resume.

For an uninterrupted nonzero active fault mask lasting 20 s, the optional software reset is permitted only after at least one healthy interval in the current boot. A never-healthy boot stays diagnosable rather than entering an immediate reset loop. This is a preliminary policy, not a hardware watchdog. No task is forcibly deleted and the supervisor never accesses SPI directly.

A silent RS-485 bus is not a fault. Modbus service checkpoints indicate task progress, and the transport checkpoint indicates successful initial transport setup and absence of the V2 fatal latch, not proof of a healthy physical link or successful responses. The temperature service shares the vibration task; these checkpoints distinguish stages, not separate RTOS threads.

## FC04 diagnostic block (zero-based addresses)

Read start 2958, quantity 32. All previous addresses are unchanged. 32-bit fields use least-significant word first.

| Address | Definition |
|---|---|
| 2958 | Schema version = 1 |
| 2959 | Status flags |
| 2960 | Active stale-checkpoint mask (after startup grace) |
| 2961 | Latched fault mask since boot (RAM) |
| 2962-2963 | Kernel uptime tick, ms, wraps at 2^32 |
| 2964 | Vibration loop age |
| 2965 | Raw acquisition checkpoint age |
| 2966 | FFT completion age |
| 2967 | Vibration publication age |
| 2968 | Successful temperature read age |
| 2969 | Temperature publication age |
| 2970 | Modbus task loop age |
| 2971 | Modbus transport service age |
| 2972 | LED task age |
| 2973 | Sensor recovery requested |
| 2974-2975 | Raw acquisition progress count (batches, not samples) |
| 2976-2977 | FFT completion count |
| 2978-2979 | Vibration publication count |
| 2980-2981 | Successful temperature read count |
| 2982-2983 | Temperature publication count |
| 2984-2985 | Modbus loop count |
| 2986-2987 | Sensor recovery attempt count |
| 2988-2989 | Sensor reinitialization success count (not proof of fresh measurements) |

Ages are milliseconds saturated at 65535; 65535 also denotes never observed or explicitly invalidated. Counters are volatile, wrap and reset with the MCU.

Status flags (2959): bit 0 vibration fresh, bit 1 temperature fresh, bit 2 startup grace, bit 3 supervisor alive, bit 4 software reset enabled, bit 5 all monitored checkpoints healthy at least once this boot.

Fault mask bits (2960/2961): 0 vibration task, 1 raw acquisition, 2 FFT, 3 vibration publication, 4 temperature read, 5 temperature publication, 6 Modbus loop, 7 Modbus transport service, 8 LED task.

Treat measurement validity flags as required by the consuming application; retained legacy register values are not overwritten on fault. A master must also enforce its own communications/diagnostic freshness timeout. Progress checkpoints do not establish sample integrity, sensor configuration or numeric correctness.

## Verification and next milestones

Run from repository root: python tests/test_pyxis_system_health.py

The test builds the actual supervisor source with deterministic RTOS stubs and reset disabled/enabled, exercising 20 cases. Native success is not evidence of target compilation or hardware recovery.

Before release: build ARM debug/release with the tested V2 flags; measure CPU and RTOS heap/stack overhead; confirm map compatibility in Node-RED; validate fault injection, scheduler, startup, temperature, Modbus silence/traffic, and motor endurance.

Remaining work: bounded SPI/DMA waits and abort verification, FIFO continuity/configuration integrity, numerical finite checks, RX/TX worker and storage/system monitoring, owner-safe Modbus recovery, IWDG and boot coverage, reset cause/fault retention and reboot budget, persistent-fault policy, LED fault indication, fault injection and EMC endurance. MCU reset does not guarantee a power cycle of an external IIS3DWB. Do not deploy as fully qualified.
