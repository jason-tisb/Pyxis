"""Calculate per-axis two-point offset and gain; do not write to the device.
CSV header: orientation,x_mg,y_mg,z_mg
Supply averaged stationary signed means for +X,-X,+Y,-Y,+Z,-Z.
Run: python3 tests/vi_m3_six_face.py six_face.csv
Assumes orientation labels refer to measured acceleration sign (not gravity-vector sign).
"""
import csv
import math
import sys

def estimate(rows):
    poses = {}
    for r in rows:
        k = r["orientation"].strip().upper()
        if k not in {"+X","-X","+Y","-Y","+Z","-Z"} or k in poses:
            raise ValueError("Each of the six orientations must occur exactly once")
        vals = [float(r[a+"_mg"]) for a in "xyz"]
        if not all(math.isfinite(v) for v in vals):
            raise ValueError("Invalid acceleration")
        poses[k] = vals
    if len(poses) != 6:
        raise ValueError("Six complete orientations are required")
    for i, axis in enumerate("XYZ"):
        plus, minus = poses["+"+axis][i], poses["-"+axis][i]
        offset = (plus+minus)/2
        scale = (plus-minus)/2000
        if scale <= 0:
            raise ValueError(f"{axis}: reversed sign or invalid orientation")
        print(f"{axis}: offset {offset:+.3f} mg; sensitivity {scale:.6f} g/g; deviation {(scale-1)*100:+.3f}%; correction multiplier {1/scale:.6f}")
        cross = [(poses["+"+axis][j]-poses["-"+axis][j])/2 for j in range(3) if i!=j]
        print("  transverse half-differences (mg):", ", ".join(f"{v:+.3f}" for v in cross))
        print("  Characterization screen at 25 C:", "within nominal +/-2% sensitivity and +/-180 mg offset" if abs(scale-1)<=.02 and abs(offset)<=180 else "investigate fixture, temperature, stress or sensor")
    print("No calibration applied. Confirm fixture alignment, repeatability and independent reference before deployment.")

if __name__ == "__main__":
    with open(sys.argv[1], newline="", encoding="utf-8-sig") as f:
        estimate(csv.DictReader(f))
