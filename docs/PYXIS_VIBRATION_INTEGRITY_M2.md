# VI-M2 — versioned vibration register encoding

Integration candidate, not a qualified release. Parent VI-M1 ba850f90b4514f7493bb61a2b268ec3d6c69cbd8.
The FFT, physical float results, acquisition, Modbus/autobaud and diagnosis algorithms remain unchanged. Only the conversion of float measurements to the existing UINT16 wire fields is changed.

Read FC04 zero-based address 2 (reference 30003), quantity 1, or read the existing six-word identity block at address 0. The firmware identity identifier 0x5602 (decimal 22018) explicitly selects vibration wire contract revision 2. This is a contract identifier in the existing firmware version word; it is not a semantic major/minor version. Reserve 0x5602 for compatible firmware. Do not infer encoding from a zero/unknown ID, since M9 and VI-M1 had different physical interpretation despite the same unversioned identity. Do not use the new decoder with unidentified legacy sensors unless their exact contract has been established.

| Field | Axis offset | Unit/count | Max encoded physical value |
|---|---:|---:|---:|
| Acceleration RMS, peak, P-P | 0, 1, 2 | 0.001 g | 65.535 g |
| Crest factor | 3 | 0.001 | 65.535 |
| Velocity RMS, peak | 4, 5 | 0.01 mm/s | 655.35 mm/s |
| Displacement P-P | 6 | 0.001 mm (1 um) | 65.535 mm |
| Envelope kurtosis | 7 | 0.01 | 655.35 |
| ISO category, fault mask | 8, 9 | 1 | unchanged |
| 20 spectral frequencies | 10..29 | 1 Hz | unchanged |
| 20 spectral peak magnitudes | 30..49 | 0.01 mm/s | 655.35 mm/s |

The four newly scaled fields are rounded to nearest count with saturation. A raw 65535 is at the limit and may be saturated; not a separate error code. Remaining fields retain VI-M1 encoding. Advanced analytics encoding is unchanged. New spectral magnitudes are encoded directly from the sorted floating-point magnitudes before integer truncation. They are peak amplitudes, not RMS. The 200-bin search range and frequency precision are unchanged. Raw acceleration retains DC. Baselines are physical floats and retain VI-M1 baseline signature.

## Build/test
Use same Debug configuration and toolchain as VI-M1. No new preprocessor switches or include paths. Back up tested firmware and dashboard before switching. Check flash application address and do not mass erase. Stop/isolate the motor and secure mounting before normal operation. Read identity and three 50-word blocks (2640, 2736, 2832) plus temperature (2624). Compare motor OFF / properly mounted motor ON / OFF. Confirm dashboard RMS, peak, trend, spectral peaks and raw table use consistent encoding. A new example 34.56 mm/s = 3456; displacement 0.588 mm = 588. Exact VI-M2 values need fresh measurements; VI-M1 integers cannot recover lost fractions. Check sub-1 mm/s readings, saturation, physical units, timing and Modbus/autobaud regression. Do not consider diagnostic thresholds or measurement accuracy qualified yet.
Host encoder test: python -m pytest tests/test_pyxis_vibration_encoding.py. Target build/hardware and numerical waveform tests remain required.
