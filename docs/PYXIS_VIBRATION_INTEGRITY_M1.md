# VI-M1: restore the PiLoT-V FFT vibration algorithm on Pyxis M9

Status: integration candidate; target compilation, numerical validation and hardware qualification required. Not a production release.

## Provenance and scope
- Base: jason-tisb/Pyxis feature/pyxis-autobaud-v2-m9 at e30e1287bebf4e0f02d2d52563a7d059dacfae57.
- Donor: tachyonicintelligence/PiLoT-V modbus-migration-stable-merge at 6f39cef56779b4603aea9adebe50016f5bc66a93.
- Restore donor vibration_algorithm.c and .h verbatim (blob 321cd26f33f834e46f28c7ca9adb43b3f2b13bc0 and 472aecf88818a814cf22177b8beab4ae22c57af2).
- Retain M9 acquisition, temperature servicing, recovery, task priorities, Modbus addresses, runtime configuration/persistence APIs, communications/autobaud, bootloader and linker setup.
- Merge donor monitoring constants, per-axis monitor state and monitor reset generation only. Check analysis success before publishing a three-axis frame.
- Change the vibration baseline signature from 0x56494242 to 0x56494243: pre-VI stored learned baselines are not comparable and are ignored when loaded. No full EEPROM/flash erase. Saving/resetting/relearning a baseline can affect rollback compatibility; preserve old data if needed.
- Donor exposes flags 0..15 in the existing low 16-bit word; M9's register map remains unchanged. No extra fault-high registers added. Existing dashboard may only decode bits 0..6.
- Restore donor's DC removal, band-limited frequency-domain integration (g to mm/s^2), inverse FFT, spectral normalization and diagnostics. Raw acceleration telemetry intentionally still includes static acceleration.
- No fixed-point scaling change in VI-M1. VI-M2 will version and reconcile the engineering-unit contract, including velocity, displacement, spectrum and dashboard metadata.

## STM32CubeIDE
Use Debug, not Release or Dynamic Design. Debug .cproject now contains the two workspace-relative Autobaud V2/BSP Communication paths and the M9 V2 flags. The existing transport/storage/hardware settings are retained (including MODBUS_PYXIS_DMA_ABSOLUTE=1). Confirm actual compiler command; do not duplicate symbols. Legacy autobaud = 0; V2 port/capture/framing/coordinator = 1; V2 reacquire = 0. Other build configurations were not qualified. CMake defaults remain unchanged; if building with CMake pass the same explicit feature/transport settings supported by that build.

Before clean build, back up the prior .elf/.hex/.bin/.map, local .cproject, flash application and any required device configuration. Do not overwrite the bootloader or mass erase. Verify linker/flash start and debug download settings. Use a separate clone or workspace with a unique project name.

## Test method
Keep the same sensor mounting, motor speed, filter configuration (record HP/LP), Modbus settings and dashboard version for all comparisons. Verify known normal electrical/earthing conditions. Read FC04 zero-based addresses 2640, 2736, 2832, quantity 50 each; temperature 2624 qty 2. Capture at least 3 complete X/Y/Z sets at motor OFF, stable motor ON and after motor OFF again, using raw registers and record timestamps. Wait for run-down. Compare with M9 and VTall at equivalent axes/bandwidth. A 1 g static input should not create velocity after DC removal; raw acceleration RMS may still be near 1 g.

VI-M1 deliberately retains the donor encoder: axis offsets +4 and +5 are truncated integer mm/s, +6 integer mm, and +30..49 integer spectral peak magnitudes in mm/s. The current dashboard divides velocity by 100 and is therefore not a valid physical reference for VI-M1. Inspect raw values directly; sub-1 mm/s and sub-1 mm displacement can quantize to zero. Do not treat zero as proof of no vibration. Do not use this candidate's diagnostic alarms/RUL as qualified maintenance indicators.

Numerical tests for VI-M3: a constant acceleration input, a bin-centered 0.1 g sinusoid with a DC offset, mixed tones, pass/stop bands, and saturated encoding. Check expected velocity peak = 9806.65*A_g/(2*pi*f), RMS = peak/sqrt(2), displacement P-P = 2*peak/(2*pi*f). Verify fault flags, task timing, FIFO continuity, memory/stack and Modbus response latency before qualification. Relearn baselines only on known normal operating machinery. VR-M1 self-recovery is not included in this branch; integration is deferred until measurement qualification.
