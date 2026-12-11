"""VI-M2 wire encoding test. Run python -m pytest tests/test_pyxis_vibration_encoding.py."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

class TestVibrationWireEncoding(unittest.TestCase):
    def test_native_encoder(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d)
            (p / "test.c").write_text(r'''
#include <assert.h>
#include <math.h>
#include "vibration_register_encoding.h"
int main(void) {
    assert(PYXIS_VIB_ENCODING_FIRMWARE_ID == 0x5602U);
    assert(PyxisVibration_EncodeU16(34.56f, 100.0f) == 3456U);
    assert(PyxisVibration_EncodeU16(0.004f, 100.0f) == 0U);
    assert(PyxisVibration_EncodeU16(0.006f, 100.0f) == 1U);
    assert(PyxisVibration_EncodeU16(0.588f, 1000.0f) == 588U);
    assert(PyxisVibration_EncodeU16(0.0f, 100.0f) == 0U);
    assert(PyxisVibration_EncodeU16(-1.0f, 100.0f) == 0U);
    assert(PyxisVibration_EncodeU16(NAN, 100.0f) == 0U);
    assert(PyxisVibration_EncodeU16(INFINITY, 100.0f) == 65535U);
    assert(PyxisVibration_EncodeU16(655.35f, 100.0f) == 65535U);
    assert(PyxisVibration_EncodeU16(10000.0f, 1000.0f) == 65535U);
    return 0;
}
''')
            subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ROOT / "App/Product/Configurations"),
                            str(p / "test.c"), "-o", str(p / "test"), "-lm"], check=True)
            subprocess.run([str(p / "test")], check=True)

    def test_source_contract(self):
        c = (ROOT / "App/Application/Services/Vibration/vibration_algorithm.c").read_text()
        m = (ROOT / "App/Product/RegisterMap/Modbus/modbus_register_map.h").read_text()
        assert "PyxisVibration_EncodeU16(out_result->vel_rms, PYXIS_VIB_VELOCITY_COUNTS_PER_MM_S)" in c
        assert "PyxisVibration_EncodeU16(out_result->vel_peak, PYXIS_VIB_VELOCITY_COUNTS_PER_MM_S)" in c
        assert "PyxisVibration_EncodeU16(out_result->disp_p2p, PYXIS_VIB_DISPLACEMENT_COUNTS_PER_MM)" in c
        assert "PyxisVibration_EncodeU16(work_mag[i], PYXIS_VIB_VELOCITY_COUNTS_PER_MM_S)" in c
        assert "iso_analysis(out_result->vel_rms)" in c
        assert "MB_FIRMWARE_VERSION_DEFAULT       PYXIS_VIB_ENCODING_FIRMWARE_ID" in m

if __name__ == "__main__":
    unittest.main()
