# VI-M3.1–VI-M3.4: measurement qualification candidate

Parent VI-M2: 2c1e28ecc2f6b2c1507d6769ca011c8658ca6253. VI-M2's vibration calculations, existing wire encoding, communication, alarms, baseline and bootloader are unchanged. Only expose statistics already computed internally, add readback evidence and read-only telemetry, and introduce host qualification tests. Not a calibrated release.

## VI-M3.1 — Sensitivity and offset
IIS3DWB configured +/-8g; firmware conversion 8/32767 g/count = 0.244148 mg/LSB vs ST nominal 0.244 mg/LSB (difference 0.061%). ODR 26667 Hz nominal. This does not explain large amplitude discrepancy. ST DS12569 rev8 table 3 gives +/-2% sensitivity characterization and zero-g offset typical +/-60 mg, characterized +/-180 mg at 25 C, not guaranteed production limits. Read actual full-scale selection once after configuration during initialization/recovery. Readback 0 means unavailable; 8 means expected. Readback is an init observation, not continuous verification. No gain or offset correction applied.

Read FC04 address 2990 qty 23 (32991..33013, ModScan start 2991). Address range 2958..2989 reserved for VR-M1 health. Existing VI-M2 identity 22018 unchanged; new diagnostic block version 1 identifies the extension. Version 0 before first complete publication. Sequence low word first; use a changing sequence to verify fresh published frames (does not certify uninterrupted sample acquisition). 
| Offset | Meaning |
|---:|---|
|0|diagnostic version (1)|
|1,2|complete three-axis publication sequence (uint32, low/high)|
|3|software full scale in g|
|4|full-scale readback in g (0 unavailable)|
|5..10|X: signed mean mg, dynamic RMS mg, dynamic peak mg, dynamic crest x1000, signed minimum mg, signed maximum mg|
|11..16|Y: same|
|17..22|Z: same|

Signed words decode as raw>=32768 ? raw-65536 : raw. To perform six-face test: isolate machinery, detach sensor, keep power stable, rest it on a level fixture, avoid cable force, allow thermal equilibrium. Orient each measurement axis to +1g and -1g; hold still, collect at least 10 distinct publication sequences per pose and average the signed mean in mg. Repeat each pose; capture all axes, temperature, software/readback FS. A reversed polarity is an orientation labeling error to resolve. Offset=(plus+minus)/2, relative sensitivity=(plus-minus)/2000 for mg; corrected g=(measured_g-offset_mg/1000)/relative sensitivity. Use tests/vi_m3_six_face.py; retain raw and repeat data. No automatic calibration writes, no unvalidated correction. Sensor axes, fixture alignment, PCB/potting stress and local gravity must be considered.

## VI-M3.2 — Dynamic acceleration
Existing telemetry retains gravity/DC and old crest/peak-alarm definition. The new RMS/peak/crest use raw acceleration minus frame mean, over all acquired samples; not the configured velocity band. New fields expose uncorrected signed mean/min/max and dynamic metrics without changing alarm meanings. Compare dynamic values against a reference with matched bandwidth. Host DC and sine/mixed-tone checks exercise the production analyzer's actual calculations.

## VI-M3.3 — Frequency response
4096 samples at 26667 Hz = 0.153598 s and bin spacing 6.510498 Hz. Rectangular frame/no taper. Current FFT integration zeroes bins outside configured band, with effective lower bound >=10 Hz and DC/Nyquist removed. With default HP=10 Hz, bin 1 (6.5105 Hz) is rejected and bin 2 (13.021 Hz) is first included. Off-bin energy leaks; response depends on phase and frame length. The reported top-20 spectrum is drawn from 200 bins (0..199, ~1295.59 Hz), not the full integration band. The sensor's specified flat response is only through approximately 6 kHz (see datasheet). Default software LP 13333 Hz is not evidence of calibrated bandwidth.

## VI-M3.4 — Displacement
For an ideal sinusoid with peak acceleration A_g at f: velocity peak = 9806.65*A_g/(2*pi*f) mm/s; velocity RMS = peak/sqrt(2); displacement P-P = 2*velocity_peak/(2*pi*f) mm. Coherent and mixed-tone tests compare actual production integration against analytical values. Double integration weights leakage by 1/f^2, so off-bin errors may be severe. Characterize rather than label these cases passing calibration. No changes to integration, window, filter or sampling policy in this branch. Next evaluate longer continuous records, leakage-controlled integration and band definition; verify FIFO continuity/timing and validate on shaker/reference before selecting a new algorithm.

## Tests and deployment
Use Debug same as VI-M2. Run python3 tests/test_pyxis_vibration_integrity_m3.py to compile actual analyzer and register map with independent host FFT adapter (not actual target CMSIS). Off-bin characterization prints ratios, not physical acceptance. Run existing VI-M2 encoding and system-command tests. The workflow executes host tests on push if GitHub Actions is available. Full STM32 build and target measurements still required. Use existing VI-M2 dashboard, which remains compatible with existing axis addresses; read diagnostics manually for now. CSV exporter still needs a separate version-aware displacement correction. Do not treat diagnostic alarm indicators or VTall as calibration standards. Compare secured machinery only; physical response requires controlled excitation/reference and matched mounting/bandwidth/timing.
