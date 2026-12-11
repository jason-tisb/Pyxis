"""Run production VibrationAnalyzer_Analyze with host-only FFT adapter.
Run: python3 tests/test_pyxis_vibration_integrity_m3.py
Not an STM32 build or physical calibration.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HOST = ROOT / "tests/vi_m3_host"
SERVICE = ROOT / "App/Application/Services/Vibration"
CONFIG = ROOT / "App/Product/Configurations"
MODULE = ROOT / "App/Application/Modules/Vibration"
MAP = ROOT / "App/Product/RegisterMap/Modbus"

def test_native_analyzer():
    with tempfile.TemporaryDirectory() as d:
        exe = Path(d) / "vi_m3"
        subprocess.run([
            "cc", "-std=c11", "-O2", "-Wall", "-Wextra",
            "-I", str(HOST), "-I", str(SERVICE), "-I", str(CONFIG),
            "-I", str(MODULE), "-I", str(MAP),
            str(SERVICE / "vibration_algorithm.c"),
            str(MAP / "modbus_map.c"),
            str(HOST / "fft_reference.c"),
            str(HOST / "test_vibration_integrity.c"),
            "-lm", "-o", str(exe)
        ], check=True)
        subprocess.run([str(exe)], check=True)

if __name__ == "__main__":
    test_native_analyzer()
