#!/usr/bin/env python3
"""Run matched X/no-X movement cases through the shared native replay CLI."""

from __future__ import annotations

import argparse
import csv
import hashlib
import json
import math
import subprocess
import sys
from pathlib import Path
from typing import Dict, Iterable, List, Sequence, Tuple


HZ = 120
JUMP_TICK = 2 * HZ
JUMP_HOLD = 12
X_DELAYS = (2, 8, 16, 32)
X_HOLDS = (18, 70)
MOVES = (-1.0, 0.0, 1.0)
AIMS = (-1.0, 1.0)
ROOT = Path(__file__).resolve().parents[1]
MAIN = ROOT / "main"
POSES_JSON = MAIN / "project" / "armed" / "poses.json"
INPUT_FIELDS = ["move", "jump", "relax", "fire", "aim_x", "aim_y", "sample"]
CHANNELS = {
    "clock_root": ("clock_root_x", "clock_root_y"),
    "clock_centroid8": ("clock_mean_x", "clock_mean_y"),
    "clock_toe": ("clock_toe_x", "clock_toe_y"),
    "clock_body": ("clock_body_x", "clock_body_y"),
    "armed_com": ("armed_x", "armed_y"),
    "armed_hip": ("armed_hip_x", "armed_hip_y"),
    "armed_chest": ("armed_chest_x", "armed_chest_y"),
}
VELOCITIES = {
    "clock": ("clock_vx", "clock_vy"),
    "armed": ("armed_vx", "armed_vy"),
}
PRE_X_FIELDS = tuple(
    field for xy_fields in (*CHANNELS.values(), *VELOCITIES.values()) for field in xy_fields
)
REPLAY_FIELDS = {
    "tick", "armed_x", "armed_y", "armed_vx", "armed_vy", "armed_spin",
    "armed_angle", "armed_support", "armed_phase", "armed_stretch",
    "armed_hip_x", "armed_hip_y", "armed_chest_x", "armed_chest_y",
    "armed_head_x", "armed_head_y", "armed_foot_x", "armed_foot_y",
    "armed_hand_x", "armed_hand_y", "clock_root_x", "clock_root_y",
    "clock_vx", "clock_vy", "clock_mean_x", "clock_mean_y", "clock_toe_x",
    "clock_toe_y", "clock_body_x", "clock_body_y", "clock_head_x",
    "clock_head_y", "clock_leg_x", "clock_leg_y", "clock_arm_x",
    "clock_arm_y", "clock_angle", "clock_stand", "clock_stability",
}


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def write_poses(destination: Path) -> None:
    data = json.loads(POSES_JSON.read_text(encoding="utf-8"))
    slot_names = ("idle", "back_jump", "wall_brace", "push_off", "prepare", "landing")
    point_names = (
        "hip", "chest", "neck", "head", "free_knee", "free_foot",
        "lead_knee", "lead_foot", "free_elbow", "free_hand",
        "weapon_elbow", "weapon_hand",
    )
    poses = data["poses"]
    lines = []
    for slot in slot_names:
        pose = poses[data["slots"][slot]]
        values = []
        for point in point_names:
            coordinates = pose[point]
            if len(coordinates) != 2 or not all(math.isfinite(float(v)) for v in coordinates):
                raise ValueError(f"invalid pose coordinates: {slot}.{point}")
            values.extend(float(v) for v in coordinates)
        lines.append(" ".join(f"{value:.9g}" for value in values))
    destination.write_text("\n".join(lines) + "\n", encoding="utf-8")


def make_fixture(delay: int, hold: int, move: float, aim: float, x_enabled: bool) -> List[dict]:
    x_tick = JUMP_TICK + delay
    total = 840
    aim_x = aim * 100.0
    aim_y = 588.0
    return [
        {
            "move": move,
            "jump": int(JUMP_TICK <= tick < JUMP_TICK + JUMP_HOLD),
            "relax": int(x_enabled and x_tick <= tick < x_tick + hold),
            "fire": 0,
            "aim_x": aim_x,
            "aim_y": aim_y,
            "sample": int(tick == 0),
        }
        for tick in range(total)
    ]


def write_fixture(path: Path, rows: Sequence[dict]) -> None:
    with path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=INPUT_FIELDS, lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def run_replay(exe: Path, fixture: Path, poses: Path, output_path: Path) -> List[dict]:
    try:
        result = subprocess.run(
            [str(exe), str(fixture), str(poses), f"hz={HZ}"],
            cwd=str(ROOT),
            capture_output=True,
            text=True,
            timeout=120,
            check=False,
        )
    except (OSError, subprocess.TimeoutExpired) as exc:
        raise RuntimeError(f"native replay failed for {fixture.name}: {exc}") from exc
    if result.returncode:
        raise RuntimeError(
            f"native replay failed for {fixture.name} ({result.returncode}): "
            f"{result.stderr.strip()}"
        )
    try:
        reader = csv.DictReader(result.stdout.splitlines())
        fields = set(reader.fieldnames or ())
        if not REPLAY_FIELDS <= fields:
            raise ValueError(f"replay output lacks fields: {sorted(REPLAY_FIELDS - fields)}")
        rows = list(reader)
        if len(rows) != 840:
            raise ValueError(f"expected 840 replay rows, got {len(rows)}")
        for index, row in enumerate(rows):
            for field in REPLAY_FIELDS:
                value = float(row[field])
                if not math.isfinite(value):
                    raise ValueError(f"non-finite {field} at replay row {index}")
            if int(float(row["tick"])) != index:
                raise ValueError(f"unexpected tick at replay row {index}")
    except (ValueError, KeyError) as exc:
        raise RuntimeError(f"invalid replay output for {fixture.name}: {exc}") from exc

    with output_path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=reader.fieldnames, lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    return rows


def vector_delta(on: dict, off: dict, fields: Tuple[str, str]) -> dict:
    dx = float(on[fields[0]]) - float(off[fields[0]])
    dy = float(on[fields[1]]) - float(off[fields[1]])
    return {"x": dx, "y": dy, "magnitude": math.hypot(dx, dy)}


def matched_history_error(on: Sequence[dict], off: Sequence[dict], x_tick: int) -> float:
    return max(
        abs(float(on[tick][field]) - float(off[tick][field]))
        for tick in range(x_tick)
        for field in PRE_X_FIELDS
    )


def motion_metrics(rows: Sequence[dict], start_tick: int, body: str) -> dict:
    if body == "clock":
        support_field, x_field, y_field = "clock_stand", "clock_root_x", "clock_root_y"
    else:
        support_field, x_field, y_field = "armed_support", "armed_x", "armed_y"

    takeoff = next(
        (i for i in range(start_tick, len(rows)) if float(rows[i][support_field]) < 0.5),
        None,
    )
    if takeoff is None:
        return {
            "takeoff_tick": None,
            "landing_tick": None,
            "airtime_ticks": None,
            "apex_y": None,
            "apex_height": None,
            "reach_min_x": None,
            "reach_max_x": None,
            "censored": ["no_takeoff"],
        }

    landing = next(
        (i for i in range(takeoff + 1, len(rows)) if float(rows[i][support_field]) >= 0.5),
        None,
    )
    end = landing if landing is not None else len(rows)
    airborne = rows[takeoff:end]
    ys = [float(row[y_field]) for row in airborne]
    xs = [float(row[x_field]) for row in airborne]
    reference_x = float(rows[start_tick][x_field])
    return {
        "takeoff_tick": takeoff,
        "landing_tick": landing,
        "airtime_ticks": (landing - takeoff) if landing is not None else None,
        "apex_y": min(ys),
        "apex_height": float(rows[start_tick][y_field]) - min(ys),
        "reach_min_x": min(xs) - reference_x,
        "reach_max_x": max(xs) - reference_x,
        "censored": [] if landing is not None else ["landing_not_observed"],
    }


def summarize_pair(on: Sequence[dict], off: Sequence[dict], delay: int, hold: int) -> dict:
    x_tick = JUMP_TICK + delay
    pre_x_error = matched_history_error(on, off, x_tick)
    samples = {}
    for name, fields in CHANNELS.items():
        samples[name] = {
            "at_X": vector_delta(on[x_tick], off[x_tick], fields),
            "after_100ms": vector_delta(on[x_tick + 12], off[x_tick + 12], fields),
            "max_magnitude": max(
                vector_delta(on[tick], off[tick], fields)["magnitude"]
                for tick in range(x_tick, len(on))
            ),
        }

    velocity = {}
    finite_difference = {}
    for name, fields in VELOCITIES.items():
        velocity[name] = {
            "at_X_delta": vector_delta(on[x_tick], off[x_tick], fields),
            "after_100ms_delta": vector_delta(on[x_tick + 12], off[x_tick + 12], fields),
        }
        for label, rows in (("X", on), ("no_X", off)):
            before, after = rows[x_tick], rows[x_tick + 12]
            finite_difference[f"{name}_{label}"] = {
                "vx": (float(after[CHANNELS["armed_com" if name == "armed" else "clock_root"][0]])
                       - float(before[CHANNELS["armed_com" if name == "armed" else "clock_root"][0]]))
                      * HZ / 12,
                "vy": (float(after[CHANNELS["armed_com" if name == "armed" else "clock_root"][1]])
                       - float(before[CHANNELS["armed_com" if name == "armed" else "clock_root"][1]]))
                      * HZ / 12,
            }

    armed_on = motion_metrics(on, JUMP_TICK, "armed")
    armed_off = motion_metrics(off, JUMP_TICK, "armed")
    clock_on = motion_metrics(on, JUMP_TICK, "clock")
    clock_off = motion_metrics(off, JUMP_TICK, "clock")
    censored = sorted(set(
        armed_on["censored"] + armed_off["censored"] +
        clock_on["censored"] + clock_off["censored"]
    ))
    return {
        "x_entry_tick": x_tick,
        "x_hold_ticks": hold,
        "pre_X_max_position_velocity_error": pre_x_error,
        "relative_trajectories": samples,
        "velocity_deltas": velocity,
        "100ms_finite_difference_velocity": finite_difference,
        "airtime_apex_reach": {
            "armed_X": armed_on,
            "armed_no_X": armed_off,
            "clock_X": clock_on,
            "clock_no_X": clock_off,
        },
        "censored": censored,
        "invalid": pre_x_error > 1e-6 or "no_takeoff" in censored,
    }


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True, type=Path,
                        help="Built calibration_replay executable (shared Package B runner).")
    parser.add_argument("--out", required=True, type=Path,
                        help="Output directory, normally main/build/calibration/C.")
    parser.add_argument("--status", type=Path,
                        help="Status summary path (default: sibling C.txt).")
    return parser


def main(argv: Sequence[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    exe = args.exe.resolve()
    out = args.out.resolve()
    status_path = (args.status.resolve() if args.status else out.parent / "C.txt")
    if not exe.is_file():
        print(f"CALIBRATION_ERROR: replay executable missing: {exe}", file=sys.stderr)
        return 2
    if not POSES_JSON.is_file():
        print(f"CALIBRATION_ERROR: pose source missing: {POSES_JSON}", file=sys.stderr)
        return 2

    fixtures = out / "fixtures"
    runs = out / "runs"
    fixtures.mkdir(parents=True, exist_ok=True)
    runs.mkdir(parents=True, exist_ok=True)
    poses = out / "poses.txt"
    write_poses(poses)

    pairs = []
    errors = []
    case_specs = [
        (delay, hold, move, aim)
        for delay in X_DELAYS
        for hold in X_HOLDS
        for move in MOVES
        for aim in AIMS
    ]
    for delay, hold, move, aim in case_specs:
        family = f"d{delay}_h{hold}_m{('A' if move < 0 else 'D' if move > 0 else 'N')}_a{('B' if aim < 0 else 'F')}"
        on_fixture = fixtures / f"{family}_X.csv"
        off_fixture = fixtures / f"{family}_noX.csv"
        write_fixture(on_fixture, make_fixture(delay, hold, move, aim, True))
        write_fixture(off_fixture, make_fixture(delay, hold, move, aim, False))
        try:
            on = run_replay(exe, on_fixture, poses, runs / f"{family}_X.csv")
            off = run_replay(exe, off_fixture, poses, runs / f"{family}_noX.csv")
            metrics = summarize_pair(on, off, delay, hold)
            pair = {
                "family": family,
                "delay_ticks": delay,
                "hold_ticks": hold,
                "move": move,
                "aim_direction": "backward" if aim < 0 else "forward",
                **metrics,
            }
            pairs.append(pair)
            if pair["invalid"]:
                errors.append(f"{family}: matched-history or takeoff validation failed")
        except (RuntimeError, ValueError, KeyError) as exc:
            errors.append(f"{family}: {exc}")

    valid_pairs = [pair for pair in pairs if not pair["invalid"]]
    summary = [
        "Calibration package C",
        "Status: " + ("completed" if len(valid_pairs) == len(case_specs) and not errors else "partial"),
        f"Replay executable: {exe}",
        f"Replay SHA256: {sha256(exe)}",
        f"Pose source: {POSES_JSON}",
        f"Pose SHA256: {sha256(POSES_JSON)}",
        "Protocol: shared calibration_replay; 120 Hz; Armed gravity=720 px/s^2, PB2=450 px/s^2; 3 s idle warmup; no fire; no blades.",
        "X input: 1=relax/fall held for 18 or 70 ticks; delays 2,8,16,32 ticks after jump press.",
        "Input trajectories: matched A/D/neutral, held jump=12 ticks, absolute forward/back aim sampled once at start.",
        f"Pairs valid: {len(valid_pairs)}/{len(case_specs)}; errors: {len(errors)}",
        "Rows logged include root, eight-atom centroid, TOE, BODY, all native replay fields, and simulation tick.",
        "Pre-X gate compares all reported position and velocity channels before the X input tick (tolerance 1e-6).",
        "Landing not seen before capture end is recorded as censored; no-takeoff and pre-X mismatch invalidate a pair.",
    ]
    summary.extend("ERROR: " + error for error in errors)
    out.mkdir(parents=True, exist_ok=True)
    report = {
        "package": "C",
        "status": "completed" if len(valid_pairs) == len(case_specs) and not errors else "partial",
        "hz": HZ,
        "ground_y": 650,
        "spawn": {"x": 0, "armed_y": 615, "clock_y": 650},
        "input_contract": {
            "header": INPUT_FIELDS,
            "sample": "boolean cursor-update flag; aim_x/aim_y are absolute world coordinates",
            "fire": False,
            "blades": False,
            "x_mapping": "relax drives Armed relax and PB2 Controls.fall",
        },
        "replay_executable": str(exe),
        "replay_sha256": sha256(exe),
        "poses": str(poses),
        "poses_sha256": sha256(poses),
        "pairs": pairs,
        "errors": errors,
    }
    (out / "paired_metrics.json").write_text(json.dumps(report, indent=2, sort_keys=True) + "\n",
                                              encoding="utf-8")
    (out / "summary.txt").write_text("\n".join(summary) + "\n", encoding="utf-8")
    status_path.parent.mkdir(parents=True, exist_ok=True)
    status_path.write_text("\n".join(summary) + "\n", encoding="utf-8")
    print("\n".join(summary))
    return 0 if report["status"] == "completed" else 1


if __name__ == "__main__":
    raise SystemExit(main())
