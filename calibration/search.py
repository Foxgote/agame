#!/usr/bin/env python3
"""Reproducible, stdlib-only calibration search for calibration_replay."""

from __future__ import annotations

import csv
import hashlib
import json
import math
import random
import shutil
import subprocess
import sys
from pathlib import Path
from typing import Callable, Dict, Iterable, Iterator, List, Mapping, Sequence, Tuple


PARAMETERS = {
    "mouse_sweep_gain": (0.1, 1.4),
    "turn_acceleration": (16.0, 45.0),
    "air_roll_speed": (1.0, 6.0),
}
BASELINE = {
    "mouse_sweep_gain": 0.2,
    "turn_acceleration": 27.0,
    "air_roll_speed": 5.5,
}
UNITS = {
    "mouse_sweep_gain": "dimensionless",
    "turn_acceleration": "radians/second^2",
    "air_roll_speed": "radians/second",
}
TARGET_COLUMNS = (
    "armed_x", "armed_y", "armed_vx", "armed_vy",
    "armed_angle",
)
FIT_COLUMNS = TARGET_COLUMNS + tuple(
    f"armed_{point}_{axis}"
    for point in (
        "hip", "chest", "neck", "head", "free_knee", "free_foot",
        "lead_knee", "lead_foot", "free_elbow", "free_hand",
        "weapon_elbow", "weapon_hand",
    )
    for axis in ("x", "y")
)


class CalibrationError(RuntimeError):
    pass


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def canonical(value: object) -> str:
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=False)


def parse_float(value: object, label: str) -> float:
    try:
        result = float(value)
    except (TypeError, ValueError) as exc:
        raise CalibrationError(f"{label} is not numeric: {value!r}") from exc
    if not math.isfinite(result):
        raise CalibrationError(f"{label} is non-finite: {value!r}")
    return result


def read_csv(path: Path) -> Tuple[List[str], List[Dict[str, str]]]:
    if not path.is_file():
        raise CalibrationError(f"missing CSV: {path}")
    with path.open("r", newline="", encoding="utf-8-sig") as f:
        reader = csv.DictReader(f)
        if not reader.fieldnames:
            raise CalibrationError(f"CSV has no header: {path}")
        rows = list(reader)
    return list(reader.fieldnames), rows


def load_manifest(path: Path) -> Dict[str, object]:
    if not path.is_file():
        raise CalibrationError(f"missing manifest: {path}")
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        raise CalibrationError(f"invalid JSON manifest: {exc}") from exc
    if not isinstance(data, dict):
        raise CalibrationError("manifest root must be a JSON object")
    return data


def validate_manifest(manifest: Dict[str, object], manifest_path: Path,
                      allow_empty: bool = False) -> List[Dict[str, object]]:
    takes = manifest.get("takes")
    if not isinstance(takes, list) or (not takes and not allow_empty):
        raise CalibrationError("manifest.takes must be a non-empty list")
    required = ("group", "split", "id", "fixture", "target", "hz", "start_tick", "end_tick")
    groups: Dict[str, str] = {}
    ids = set()
    normalized: List[Dict[str, object]] = []
    base = manifest_path.parent
    for index, take in enumerate(takes):
        if not isinstance(take, dict):
            raise CalibrationError(f"takes[{index}] must be an object")
        missing = [key for key in required if key not in take]
        if missing:
            raise CalibrationError(f"takes[{index}] missing fields: {', '.join(missing)}")
        if take["split"] not in ("train", "heldout"):
            raise CalibrationError(f"takes[{index}].split must be train or heldout")
        take_id = str(take["id"])
        if take_id in ids:
            raise CalibrationError(f"duplicate take id: {take_id}")
        ids.add(take_id)
        group = str(take["group"])
        split = str(take["split"])
        if group in groups and groups[group] != split:
            raise CalibrationError(f"group {group!r} appears in train and heldout")
        groups[group] = split
        hz = parse_float(take["hz"], f"{take_id}.hz")
        start = int(take["start_tick"])
        end = int(take["end_tick"])
        if hz not in (60.0, 120.0) or end < start:
            raise CalibrationError(f"invalid hz or tick range for take {take_id}")
        fixture = (base / str(take["fixture"])).resolve()
        target = (base / str(take["target"])).resolve()
        if not fixture.is_file():
            raise CalibrationError(f"missing fixture for {take_id}: {fixture}")
        if not target.is_file():
            raise CalibrationError(f"missing target for {take_id}: {target}")
        fields, target_rows = read_csv(target)
        if "tick" not in fields or len(fields) < 2:
            raise CalibrationError(f"target {take_id} must include tick and at least one target column")
        unknown = [c for c in fields if c not in ("tick",) + FIT_COLUMNS]
        if unknown:
            raise CalibrationError(f"target {take_id} has unsupported columns: {', '.join(unknown)}")
        if not target_rows:
            raise CalibrationError(f"target {take_id} is empty")
        target_ticks = set()
        for row_index, row in enumerate(target_rows):
            for field in fields:
                if field != "tick":
                    parse_float(row[field], f"{take_id} target {field} row {row_index}")
                else:
                    tick = parse_float(row[field], f"{take_id} target tick row {row_index}")
                    if tick in target_ticks:
                        raise CalibrationError(f"{take_id} target has duplicate tick {tick:g}")
                    target_ticks.add(tick)
        if not set(range(start, end + 1)).issubset(target_ticks):
            raise CalibrationError(f"{take_id} target does not cover start_tick..end_tick")
        normalized.append(dict(take, _fixture=fixture, _target=target))
    train = {t["group"] for t in normalized if t["split"] == "train"}
    heldout = {t["group"] for t in normalized if t["split"] == "heldout"}
    overlap = train & heldout
    if overlap:
        raise CalibrationError("train/heldout group overlap: " + ", ".join(sorted(overlap)))
    return normalized


def resolve_binary(manifest: Mapping[str, object]) -> Path:
    value = manifest.get("binary")
    if not isinstance(value, str):
        raise CalibrationError("manifest.binary is required")
    p = Path(value)
    if not p.is_absolute():
        p = (Path.cwd() / p).resolve()
    if not p.is_file():
        raise CalibrationError(f"missing native executable: {p}")
    return p


def resolve_poses(manifest: Mapping[str, object], manifest_path: Path) -> Path:
    value = manifest.get("poses")
    if not isinstance(value, str):
        raise CalibrationError("manifest.poses is required")
    p = Path(value)
    if not p.is_absolute():
        p = (manifest_path.parent / p).resolve()
    if not p.is_file():
        raise CalibrationError(f"missing POSES.txt: {p}")
    return p


def replay(binary: Path, poses: Path, fixture: Path, config: Mapping[str, float],
           hz: float) -> List[Dict[str, str]]:
    args = [str(binary), str(fixture), str(poses), f"hz={int(hz)}"]
    for name in sorted(config):
        if name not in PARAMETERS:
            raise CalibrationError(f"unsupported tunable: {name}")
        args.append(f"{name}={config[name]:.17g}")
    try:
        proc = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              text=True, timeout=120, check=False)
    except (OSError, subprocess.TimeoutExpired) as exc:
        raise CalibrationError(f"failed subprocess: {exc}") from exc
    if proc.returncode != 0:
        raise CalibrationError(
            f"failed subprocess (exit {proc.returncode}): {proc.stderr.strip()[:500]}"
        )
    if not proc.stdout.strip():
        raise CalibrationError("failed subprocess: no stdout")
    reader = csv.DictReader(proc.stdout.splitlines())
    if not reader.fieldnames:
        raise CalibrationError("replay stdout has no CSV header")
    rows = list(reader)
    if not rows:
        raise CalibrationError("replay stdout contains no rows")
    for index, row in enumerate(rows):
        for field, value in row.items():
            parse_float(value, f"replay row {index} field {field}")
    return rows


def validate_fixture(path: Path) -> None:
    fields, rows = read_csv(path)
    exact = ["move", "jump", "relax", "fire", "aim_x", "aim_y", "sample"]
    if fields != exact:
        raise CalibrationError(f"fixture {path} header must be {','.join(exact)}")
    if not rows:
        raise CalibrationError(f"fixture {path} is empty")
    for i, row in enumerate(rows):
        values = {field: parse_float(row[field], f"{path.name} row {i} field {field}")
                  for field in fields}
        if not -1.0 <= values["move"] <= 1.0:
            raise CalibrationError(f"{path.name} row {i} move must be in [-1, 1]")
        for field in ("jump", "relax", "fire", "sample"):
            if values[field] not in (0.0, 1.0):
                raise CalibrationError(f"{path.name} row {i} {field} must be 0 or 1")


def fixed_scales(manifest: Mapping[str, object]) -> Dict[str, float]:
    default = {
        "armed_x": 100.0, "armed_y": 100.0, "armed_vx": 10.0, "armed_vy": 10.0,
        "armed_angle": math.pi,
    }
    for name in FIT_COLUMNS:
        if name not in default:
            default[name] = 50.0
    configured = manifest.get("scales")
    if configured is not None:
        if not isinstance(configured, dict):
            raise CalibrationError("manifest.scales must be an object")
        default.update(configured)
    scales = {}
    for name, value in default.items():
        scale = parse_float(value, f"scale {name}")
        if scale <= 0:
            raise CalibrationError(f"scale {name} must be positive")
        scales[name] = scale
    return scales


def target_rows_by_tick(path: Path) -> Dict[float, Dict[str, str]]:
    fields, rows = read_csv(path)
    result: Dict[float, Dict[str, str]] = {}
    for row in rows:
        tick = parse_float(row.get("tick"), f"{path.name} target tick")
        result[tick] = row
    return result


def replay_physics_guard(fixture: Path, replay_rows: Sequence[Dict[str, str]],
                         take_id: str) -> None:
    _, inputs = read_csv(fixture)
    if len(inputs) != len(replay_rows):
        raise CalibrationError(
            f"{take_id}: replay row count {len(replay_rows)} != input row count {len(inputs)}"
        )
    previous_x = None
    previous_vx = None
    for i, (inp, row) in enumerate(zip(inputs, replay_rows)):
        move = parse_float(inp["move"], f"{take_id} input move")
        fire = parse_float(inp["fire"], f"{take_id} input fire")
        grounded = parse_float(row.get("armed_support", "0"), f"{take_id} armed_support")
        x = parse_float(row["armed_x"], f"{take_id} armed_x")
        vx = parse_float(row["armed_vx"], f"{take_id} armed_vx")
        if previous_x is None:
            previous_x, previous_vx = x, vx
        jump = parse_float(inp["jump"], f"{take_id} input jump")
        relax = parse_float(inp["relax"], f"{take_id} input relax")
        if abs(move) < 1e-9 and jump <= 0 and relax <= 0 and grounded <= 0 and fire <= 0:
            if (abs(vx - previous_vx) > 80.0 or
                    (abs(previous_vx) < 2.0 and abs(x - previous_x) > 2.0)):
                raise CalibrationError(
                    f"{take_id}: unexplained COM motion at row {i} with zero move/no contact/no fire"
                )
        previous_x, previous_vx = x, vx


def evaluate_take(binary: Path, poses: Path, take: Mapping[str, object],
                  config: Mapping[str, float], scales: Mapping[str, float],
                  cache: Dict[str, object],
                  check_physics: bool = False) -> Dict[str, object]:
    take_id = str(take["id"])
    fixture = take["_fixture"]
    target = take["_target"]
    validate_fixture(fixture)
    rows = replay(binary, poses, fixture, config, float(take["hz"]))
    if check_physics:
        replay_physics_guard(fixture, rows, take_id)
    target_rows = target_rows_by_tick(target)
    fields, _ = read_csv(target)
    start = int(take["start_tick"])
    end = int(take["end_tick"])
    terms: Dict[str, float] = {}
    compared = 0
    for field in fields:
        if field == "tick":
            continue
        if field not in scales:
            raise CalibrationError(f"no fixed scale for target column {field}")
        squared = []
        for tick in range(start, end + 1):
            if tick not in target_rows:
                raise CalibrationError(f"{take_id}: target missing tick {tick}")
            actual_key = field
            if actual_key not in rows[0]:
                raise CalibrationError(f"{take_id}: replay missing output column {actual_key}")
            if tick >= len(rows):
                raise CalibrationError(
                    f"{take_id}: replay does not contain target tick {tick}"
                )
            actual = parse_float(rows[tick][actual_key],
                                 f"{take_id} replay {actual_key}")
            wanted = parse_float(target_rows[tick][field],
                                 f"{take_id} target {field}")
            normalized = (actual - wanted) / scales[field]
            squared.append(normalized * normalized)
        if not squared:
            raise CalibrationError(f"{take_id}: no samples for {field}")
        terms[field] = math.sqrt(sum(squared) / len(squared))
        compared += len(squared)
    if compared == 0:
        raise CalibrationError(f"{take_id}: target has no comparable columns")
    take_error = math.sqrt(sum(v * v for v in terms.values()) / len(terms))
    cache_key = cache_key_for(take, binary, poses, fixture, target, config)
    return {"id": take_id, "group": take["group"], "split": take["split"],
            "terms": terms, "normalized_error": take_error, "cache_key": cache_key,
            "units": "normalized RMSE: target column units divided by fixed scale"}


def cache_key_for(take: Mapping[str, object], binary: Path, poses: Path,
                  fixture: Path, target: Path,
                  config: Mapping[str, float]) -> str:
    payload = {
        "model": "native_calibration_replay",
        "binary": sha256(binary),
        "poses": sha256(poses),
        "fixture": sha256(fixture),
        "target": sha256(target),
        "manifest": sha256(take["_manifest"]),
        "take": {k: v for k, v in take.items() if not k.startswith("_")},
        "config": config,
    }
    return hashlib.sha256(canonical(payload).encode("utf-8")).hexdigest()


def evaluate_manifest(binary: Path, poses: Path, manifest: Mapping[str, object],
                      takes: Sequence[Dict[str, object]],
                      config: Mapping[str, float], scales: Mapping[str, float],
                      manifest_path: Path,
                      splits: Sequence[str] = ("train", "heldout"),
                      check_physics: bool = False) -> Dict[str, object]:
    for take in takes:
        take["_manifest"] = manifest_path
    results = [evaluate_take(binary, poses, take, config, scales, {},
                             check_physics=check_physics)
               for take in takes if take["split"] in splits]
    train = [r for r in results if r["split"] == "train"]
    heldout = [r for r in results if r["split"] == "heldout"]
    overall = math.sqrt(sum(r["normalized_error"] ** 2 for r in train) / len(train)) if train else None
    heldout_error = math.sqrt(sum(r["normalized_error"] ** 2 for r in heldout) / len(heldout)) if heldout else None
    return {"takes": results, "train_error": overall, "heldout_error": heldout_error}


def oat_points() -> Iterator[Dict[str, float]]:
    yield dict(BASELINE)
    for name, (low, high) in PARAMETERS.items():
        mid = (low + high) / 2.0
        yield dict(BASELINE, **{name: low})
        yield dict(BASELINE, **{name: mid})
        yield dict(BASELINE, **{name: high})


def latin_hypercube(seed: int, count: int) -> Iterator[Dict[str, float]]:
    if count < 1:
        raise CalibrationError("Latin hypercube count must be positive")
    rng = random.Random(seed)
    names = list(PARAMETERS)
    strata = [list(range(count)) for _ in names]
    for values in strata:
        rng.shuffle(values)
    for i in range(count):
        point = {}
        for j, name in enumerate(names):
            low, high = PARAMETERS[name]
            u = (strata[j][i] + rng.random()) / count
            point[name] = low + u * (high - low)
        yield point


def pareto_points(points: Sequence[Dict[str, object]]) -> List[Dict[str, object]]:
    nondominated = []
    objectives = ("train_error",)
    for candidate in points:
        dominated = False
        for other in points:
            if other is candidate:
                continue
            not_worse = all(other[o] <= candidate[o] + 1e-12 for o in objectives)
            better = any(other[o] < candidate[o] - 1e-12 for o in objectives)
            if not_worse and better:
                dominated = True
                break
        if not dominated:
            nondominated.append(candidate)
    return nondominated


def local_refinement(initial: Mapping[str, float],
                     score: Callable[[Mapping[str, float]], float],
                     step: float = 0.1, iterations: int = 12) -> Iterator[Dict[str, float]]:
    point = dict(initial)
    best_score = score(point)
    radius = step
    yield dict(point)
    for _ in range(iterations):
        candidates = []
        for name, (low, high) in PARAMETERS.items():
            span = high - low
            for direction in (-1.0, 1.0):
                candidate = dict(point)
                candidate[name] = min(high, max(
                    low, candidate[name] + direction * span * radius
                ))
                if candidate != point:
                    candidates.append(candidate)
        improved = False
        for candidate in candidates:
            candidate_score = score(candidate)
            yield candidate
            if candidate_score < best_score - 1e-12:
                point, best_score = candidate, candidate_score
                improved = True
        if not improved:
            radius *= 0.5
            if radius < 1e-4:
                break


def write_json(path: Path, value: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def write_cache(path: Path, cache_key: str, config: Mapping[str, float],
                report: Dict[str, object]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    write_json(path, {
        "cache_key": cache_key,
        "config": dict(config),
        "model": "native_calibration_replay",
        "report": report,
    })


def gate(manifest_path: Path, manifest: Mapping[str, object],
         takes: Sequence[Dict[str, object]]) -> Dict[str, object]:
    binary = resolve_binary(manifest)
    poses = resolve_poses(manifest, manifest_path)
    for take in takes:
        validate_fixture(take["_fixture"])
    train = sorted({str(t["group"]) for t in takes if t["split"] == "train"})
    heldout = sorted({str(t["group"]) for t in takes if t["split"] == "heldout"})
    if not train or not heldout:
        raise CalibrationError("gate requires at least one train and one heldout group")
    baseline_result = evaluate_manifest(
        binary, poses, manifest, takes, BASELINE,
        fixed_scales(manifest), manifest_path, check_physics=True
    )
    status = {
        "valid": True,
        "binary": str(binary),
        "binary_sha256": sha256(binary),
        "poses": str(poses),
        "poses_sha256": sha256(poses),
        "train_groups": train,
        "heldout_groups": heldout,
        "take_count": len(takes),
        "baseline": baseline_result,
    }
    return status


def report_header(manifest_path: Path, manifest: Mapping[str, object],
                  seed: int) -> Dict[str, object]:
    return {
        "seed": seed,
        "baseline": dict(BASELINE),
        "units": dict(UNITS),
        "parameter_bounds": {k: list(v) for k, v in PARAMETERS.items()},
        "fixed_scales": fixed_scales(manifest),
        "manifest": str(manifest_path),
        "manifest_sha256": sha256(manifest_path),
        "model": "native_calibration_replay",
        "profile_publication": False,
    }


def run_search(args) -> int:
    manifest_path = Path(args.manifest).resolve()
    manifest = load_manifest(manifest_path)
    takes = validate_manifest(manifest, manifest_path)
    gate_status = gate(manifest_path, manifest, takes)
    binary = resolve_binary(manifest)
    poses = resolve_poses(manifest, manifest_path)
    scales = fixed_scales(manifest)
    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)

    baseline_report = gate_status["baseline"]
    baseline_record = {
        "config": dict(BASELINE),
        **baseline_report,
    }
    write_json(out / "baseline.json", baseline_record)

    stage_records: List[Dict[str, object]] = []
    stage_names: List[str] = []
    if "oat" in args.stages:
        stage_names.append("oat")
        for i, point in enumerate(oat_points()):
            result = evaluate_manifest(binary, poses, manifest, takes, point,
                                       scales, manifest_path, splits=("train",))
            record = {"config": point, "train_error": result["train_error"],
                      "heldout_error": None, "takes": result["takes"]}
            stage_records.append(record)
            key = hashlib.sha256(canonical(point).encode()).hexdigest()
            write_cache(out / "oat" / f"{i:03d}-{key[:12]}.json", key, point, record)

    if "lhs" in args.stages:
        stage_names.append("lhs")
        for i, point in enumerate(latin_hypercube(args.seed, args.samples)):
            result = evaluate_manifest(binary, poses, manifest, takes, point,
                                       scales, manifest_path, splits=("train",))
            record = {"config": point, "train_error": result["train_error"],
                      "heldout_error": None, "takes": result["takes"]}
            stage_records.append(record)
            key = hashlib.sha256(canonical(point).encode()).hexdigest()
            write_cache(out / "lhs" / f"{i:03d}-{key[:12]}.json", key, point, record)

    candidates = stage_records or [{"config": dict(BASELINE),
                                    "train_error": baseline_record["train_error"],
                                    "heldout_error": None,
                                    "takes": [take for take in baseline_record["takes"]
                                              if take["split"] == "train"]}]
    pareto = pareto_points(candidates)
    refine_dir = out / "refinement"
    if "refine" in args.stages and pareto:
        stage_names.append("refine")
        refine_dir.mkdir(parents=True, exist_ok=True)
        refined = []
        for k, start in enumerate(pareto):
            start_point = start["config"]
            score_cache: Dict[str, Dict[str, object]] = {}

            def score(point: Mapping[str, float]) -> float:
                key = canonical(point)
                if key not in score_cache:
                    result = evaluate_manifest(
                        binary, poses, manifest, takes, point, scales,
                        manifest_path, splits=("train",)
                    )
                    score_cache[key] = {
                        "config": dict(point),
                        "train_error": result["train_error"],
                        "heldout_error": None,
                        "takes": result["takes"],
                    }
                return float(score_cache[key]["train_error"])

            local = list(local_refinement(start_point, score,
                                          args.refine_step, args.refine_iterations))
            for i, point in enumerate(local):
                record = score_cache[canonical(point)]
                refined.append(record)
                key = hashlib.sha256(canonical(point).encode()).hexdigest()
                write_cache(refine_dir / f"{k:02d}-{i:03d}-{key[:12]}.json",
                            key, point, record)
        pareto = pareto_points(candidates + refined)

    for record in pareto:
        config = record["config"]
        heldout = evaluate_manifest(binary, poses, manifest, takes, config,
                                    scales, manifest_path, splits=("heldout",))
        record["heldout_error"] = heldout["heldout_error"]
        record["heldout_takes"] = heldout["takes"]
    report = {
        **report_header(manifest_path, manifest, args.seed),
        "stages": stage_names,
        "baseline": baseline_record,
        "candidates": candidates,
        "train_pareto": pareto,
    }
    write_json(out / "report.json", report)
    gate_status["out"] = str(out)
    gate_status["profile_publication"] = False
    write_json(out / "status.json", gate_status)
    print(json.dumps({"out": str(out), "report": str(out / "report.json"),
                      "baseline_train_error": baseline_record["train_error"]},
                     sort_keys=True))
    return 0


def build_parser():
    import argparse
    p = argparse.ArgumentParser(
        description="Search the three provisional Armed calibration parameters"
    )
    sub = p.add_subparsers(dest="command", required=True)
    gate_p = sub.add_parser("gate", help="Validate evidence and replay baseline")
    gate_p.add_argument("--manifest", required=True)
    gate_p.add_argument("--out", default=r"C:\Users\Forest\Documents\GitHub\agame-overhaul\main\build\calibration")

    run_p = sub.add_parser("run", help="Run an explicitly gated calibration search")
    run_p.add_argument("--manifest", required=True)
    run_p.add_argument("--out", required=True)
    run_p.add_argument("--seed", type=int, default=20261205)
    run_p.add_argument("--stages", nargs="+", choices=("oat", "lhs", "refine"),
                       default=["oat"])
    run_p.add_argument("--samples", type=int, default=24)
    run_p.add_argument("--refine-step", type=float, default=0.10)
    run_p.add_argument("--refine-iterations", type=int, default=12)
    return p


def main(argv: Sequence[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        if args.command == "gate":
            manifest_path = Path(args.manifest).resolve()
            manifest = load_manifest(manifest_path)
            takes = validate_manifest(manifest, manifest_path)
            status = gate(manifest_path, manifest, takes)
            out = Path(args.out)
            out.mkdir(parents=True, exist_ok=True)
            write_json(out / "status.json", status)
            print(json.dumps(status, sort_keys=True))
            return 0
        if args.command == "run":
            return run_search(args)
        parser.error("unknown command")
    except CalibrationError as exc:
        print(f"CALIBRATION_ERROR: {exc}", file=sys.stderr)
        return 2
    except KeyboardInterrupt:
        print("CALIBRATION_ERROR: interrupted", file=sys.stderr)
        return 130
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
