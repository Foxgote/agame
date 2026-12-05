import csv
import json
import sys
from pathlib import Path


def main():
    root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / "build/calibration/flash"
    results = json.loads((root / "E-results.json").read_text(encoding="utf-8"))
    lines = [
        "Package E: original Flash movement calibration",
        "Status: " + results["status"],
        "Assets: local PB2 SWF and Flash projector were used without modification.",
        "Protocol: " + json.dumps(results["protocol"], sort_keys=True),
        "X mapping caveat: Keyboard.X was dispatched and game.key_fall was set directly because dispatch alone did not set the sampled flag; that alias is assumed, not independently verified.",
        "Provenance: " + results["game"] + " sha256=" + results["game_sha256"],
        "Projector: " + results["player"] + " sha256=" + results["player_sha256"],
        "Probe recorder: " + results["recorder"] + " sha256=" + results["recorder_sha256"],
    ]
    errors = [t for t in results["takes"] if "error" in t]
    ok = [t for t in results["takes"] if "error" not in t]
    lines.append("Completed takes: %d/%d" % (len(ok), len(results["takes"])))
    accepted = [p for p in results.get("matched_pairs", []) if p["accepted"]]
    lines.append("Pre-X matched pairs accepted: %d/%d" %
                 (len(accepted), len(results.get("matched_pairs", []))))
    for pair in results.get("matched_pairs", []):
        lines.append("  repeat %d %s X+%d: %s, max pre-X delta=%s" % (
            pair["repeat"], pair["horizontal"], pair["offset"],
            "accepted" if pair["accepted"] else "rejected",
            "n/a" if pair["pre_x_max_atom_position_error"] is None
            else "%.3f" % pair["pre_x_max_atom_position_error"],
        ))
    if ok:
        lines.append("Equipment checks: " + ", ".join(
            f"{t['movie']} models={t['weapon_models']} no_fire={t['no_fire']} "
            f"blade_boost_inactive={t['blade_boost_inactive']}"
            for t in ok))
    if errors:
        lines.append("Errors:")
        lines.extend("  " + t["movie"] + ": " + t["error"] for t in errors)
    metrics = root / "E-matched-metrics.csv"
    if metrics.exists():
        rows = list(csv.DictReader(metrics.open(encoding="utf-8", newline="")))
        lines.append("Matched gain samples: " + str(len(rows)))
        if rows:
            rows = [r for r in rows if r["frames_after_x"] == "4"]
            lines.append("Mean matched displacement gain at 4 frames after X by direction and offset:")
            for horizontal in ("neutral", "right"):
                for offset in ("2", "4", "8"):
                    group = [r for r in rows
                             if r["horizontal"] == horizontal and r["offset"] == offset]
                    if group:
                        gains = [
                            "%s=%.3f" % (
                                key[:-5],
                                sum(float(r[key]) for r in group) / len(group),
                            )
                            for key in ("root_gain", "toe_gain", "body_gain", "centroid_gain")
                        ]
                        lines.append("  %s X+%s (n=%d): %s" %
                                     (horizontal, offset, len(group), ", ".join(gains)))
            for key in ("root_gain", "toe_gain", "body_gain", "centroid_gain"):
                vals = [float(r[key]) for r in rows if r[key]]
                if vals:
                    lines.append("%s at 4 frames after X (nominal 133 ms at 30Hz): mean=%.3f max_abs=%.3f" %
                                 (key, sum(vals) / len(vals), max(abs(v) for v in vals)))
    lines.append("Exact rerun: py -3 calibration/projector/movement_probe.py")
    lines.append("Analysis rerun: py -3 calibration/projector/analyze_movement.py build/calibration/flash")
    (root / "E-summary.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
