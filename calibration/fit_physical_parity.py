"""Offline fit of interpretable XPBD response coefficients. Never drives the live rig.
Usage: python calibration/fit_physical_parity.py path/to/clockwork_physical_check
"""
import argparse
import json
import re
import subprocess
from pathlib import Path

DEFAULT = [1.0, 1.0, 1.0, 0.5, 1.25, 180.0]
KEYS = ["pose", "damping", "rotation", "bounce", "carry", "takeoff"]
BOUNDS = [(0.1, 5), (0, 5), (0, 5), (0, 1), (1, 1.6), (0, 240)]
STEPS = [0.35, 0.35, 0.35, 0.12, 0.08, 45]

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("exe", type=Path)
    parser.add_argument("--rounds", type=int, default=5)
    parser.add_argument("--output", type=Path, default=Path("physical-parity-result.json"))
    args = parser.parse_args()
    executable = str(args.exe.resolve())
    cache = {}
    def evaluate(values, holdout=False):
        key = (tuple(values), holdout)
        if key not in cache:
            cmd = [executable]
            for name, value in zip(KEYS, values):
                cmd += ["--" + name, str(value)]
            if holdout:
                cmd += ["--holdout"]
            p = subprocess.run(cmd, text=True, capture_output=True, timeout=90)
            m = re.search(r"LOSS ([0-9.eE+-]+) MAX_PX ([0-9.eE+-]+) MAX_DEG ([0-9.eE+-]+)", p.stdout)
            if p.returncode or not m:
                raise RuntimeError(p.stdout + p.stderr)
            cache[key] = {"loss": float(m[1]), "max_px": float(m[2]), "max_deg": float(m[3]), "report": p.stdout}
        return cache[key]
    baseline = evaluate(DEFAULT)
    best = DEFAULT[:]
    steps = STEPS[:]
    for round_index in range(args.rounds):
        for i, (lo, hi) in enumerate(BOUNDS):
            proposals = [best]
            for sign in (-1, 1):
                p = best[:]
                p[i] = min(hi, max(lo, p[i] + sign * steps[i]))
                proposals.append(p)
            best = min(proposals, key=lambda x: evaluate(x)["loss"])[:]
        print(f"round {round_index + 1}: loss {evaluate(best)['loss']:.5f}", flush=True)
        steps = [s * 0.6 for s in steps]
    result = {"baseline": baseline, "baseline_holdout": evaluate(DEFAULT, True),
              "candidate": dict(zip(KEYS, best)), "training": evaluate(best),
              "holdout": evaluate(best, True), "evaluations": len(cache)}
    args.output.write_text(json.dumps(result, indent=2), encoding="utf-8")
    print(args.output)
    print("No production defaults changed. Verify holdout and playtest.")

if __name__ == "__main__":
    main()
