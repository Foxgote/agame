"""Load two embedded campaign maps in the real Windows projector and check telemetry."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import time
from uuid import uuid4

from attach_recorder import build

ROOT = Path(__file__).resolve().parent
LOCAL = Path(os.environ["APPDATA"])
SOL_ROOT = LOCAL / "Macromedia/Flash Player/#SharedObjects"


def check_level(source, player, level, samples, shortcut=False):
    route = "-shortcut" if shortcut else ""
    name = f"probe-{level}{route}-{uuid4().hex[:10]}.swf"
    movie = ROOT / "bin" / name
    build(source, ROOT / "bin/pb2-capture-probe.swf", movie)
    # Flash's local SharedObjects are private to each generated movie path.
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    process = subprocess.Popen([player, movie], startupinfo=startup)
    try:
        deadline = time.monotonic() + 75
        status = b"no probe output"
        while time.monotonic() < deadline:
            files = list(SOL_ROOT.glob(f"*/#localWithNet/**/{name}/pb2_capture_probe.sol"))
            if files:
                try:
                    data = files[0].read_bytes()
                except (FileNotFoundError, PermissionError):
                    continue  # The projector atomically replaces its shared object.
                status = data[-140:]
                if b"PB2_PROBE_END" in data:
                    sample = json.loads(data.split(b"PB2_PROBE_BEGIN", 1)[1].split(b"PB2_PROBE_END", 1)[0])
                    break
                if b"error " in data:
                    raise RuntimeError(status)
            if process.poll() is not None:
                raise RuntimeError(f"Projector exited with code {process.returncode}")
            time.sleep(.3)
        else:
            raise TimeoutError(f"{level} did not finish: {status!r}")
    finally:
        if process.poll() is None:
            process.terminate()
        process.wait(timeout=10)
        movie.unlink(missing_ok=True)

    first, last = sample["first"], sample["last"]
    assert sample["session"]["map"] == level and sample["boxes"] > 0, (sample["session"]["map"], sample["requested"], sample["movie"])
    assert first["n"] == 0 and last["n"] == (85 if level == "Switchyard" else 31)
    assert last["timing"]["sim_time"] > first["timing"]["sim_time"], "Simulation did not advance"
    assert any(a["id"] == last["player_id"] for a in last["actors"])
    bones = {"body", "toe", "arm1", "arm2", "leg1", "leg2", "head_start", "head_end"}
    for actor in last["actors"]:
        assert actor["atoms"].keys() == bones and len({a["id"] for a in actor["atoms"].values()}) == 8
        assert all(isinstance(a[k], (int, float)) for a in actor["atoms"].values() for k in ("x","y","vx","vy","radius","blood"))
    if level != "c0a":
        player_team = next(a["team"] for a in last["actors"] if a["id"] == last["player_id"])
        assert any(a["team"] != player_team for a in last["actors"]), "Expected an enemy rig"
    if level == "Switchyard":
        assert sample["session"]["lite_physics"] and last["timing"]["lite_physics"]
        assert all(set(a["broken"]) == {"body", "head", "arms", "legs"} for a in last["actors"])
        spec = sample["ray_specs"]
        assert (spec["frames"], spec["animation_speed"], spec["projectile_class"], spec["speed"], spec["life"]) == (55, 1, 0, 60, 30)
        assert abs(spec["spread"] - .15) < .0001
        measured = sample["torso_hit"]
        print(f"Switchyard armor {[a['armor'] for a in first['actors']]}, one blood unit {sample['flow_types']}")
        assert sample["flow_types"] == [1, 1, 1, 5], sample["flow_types"]
        print(f"Original upgraded torso pellet: HP loss {measured[0]:.2f}, regional loss {measured[1]:.2f}, blood added {measured[2]:.2f}")
        assert all(abs(value - expected) < .001 for value, expected in zip(measured, [56.7, 52.5, 4.2])), measured
        jump = sample["trajectory"]
        tap = jump[:30]
        launch = next(row for row in tap if row[3] == -10)
        assert sum(row[5] == -1 for row in tap) == 1
        height = tap[0][2] - min(row[2] for row in tap)
        held = jump[0][2] - min(row[2] for row in jump[34:])
        # The second tick still touches the floor's velocity-expanded collision bounds.
        # Flash stores the MovieClip root position in twentieths of a stage unit.
        step = launch[1]
        assert abs(height - 2 * step * (10 - .5 * step)) < .15, (height, launch)
        assert held > height + 30, (held, height)
        print(f"Native unarmed jump: tap {height:.2f}, held {held:.2f} stage units")
    print(f"{level}: {last['n'] + 1} frames, {len(last['actors'])} actors, {sample['boxes']} boxes, PB2 {sample['session']['game_version']}")
    if samples:
        samples.mkdir(parents=True, exist_ok=True)
        (samples / f"{level}-projector-sample.jsonl").write_text(
            "".join(json.dumps(record, separators=(",", ":")) + "\n" for record in (sample["session"], first, last)),
            encoding="utf-8")
        if "trajectory" in sample:
            (samples / "projector-jump.json").write_text(json.dumps(sample["trajectory"]), encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=LOCAL / "data.pb2modlauncher/data/pb2_re34.swf")
    parser.add_argument("--player", type=Path, default=Path(os.environ["ProgramFiles"]) /
                        "Adobe/Adobe Animate 2023/Players/Release/FlashPlayer.exe")
    parser.add_argument("--samples", type=Path)
    args = parser.parse_args()
    subprocess.run(["powershell", "-NoProfile", "-File", str(ROOT / "build.ps1"), "-SmokeTest"], check=True)
    for level in ("c0a", "c1a", "Switchyard"):
        check_level(args.game, args.player, level, args.samples)
    check_level(args.game, args.player, "Switchyard", None, shortcut=True)
