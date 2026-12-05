import argparse
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path


WORKTREE = Path(__file__).resolve().parents[2]
AGAME_CAPTURE = Path(os.environ["USERPROFILE"]) / "Documents/GitHub/agame/pb2-capture"
APPDATA = Path(os.environ["APPDATA"])
PROGRAM_FILES = Path(os.environ["ProgramFiles"])
PB2_DEFAULT = APPDATA / "data.pb2modlauncher/data/pb2_re34.swf"
PLAYER_DEFAULT = PROGRAM_FILES / "Adobe/Adobe Animate 2023/Players/Release/FlashPlayer.exe"
FLASH_DIR = WORKTREE / "build/calibration/flash"
PRE_X_TOLERANCE = 3.5


PROBE_ASINC = r'''
private var probeTicks:int;
private var journal:flash.net.SharedObject;
private var menuSince:int = -1;
private var selectedAt:int = -1;
private var settled:int;
private var stillCount:int;
private var previousRootX:Number = NaN;
private var previousRootY:Number = NaN;
private var plannedOffset:int = -1;
private var rightHorizontal:Boolean;
private var jumpStarted:int = -1;
private var takeoffFrame:int = -1;
private var rightStarted:int = -1;
private var xStarted:int = -1;
private var xReleased:int = -1;
private var stopped:Boolean;
private var lastReport:String;

private function takePlan():void
{
   var filename:String = decodeURIComponent(game.loaderInfo.url).toLowerCase();
   rightHorizontal = filename.indexOf("_right_") >= 0;
   var match:Array = /_on([248])/.exec(filename);
   plannedOffset = match ? int(match[1]) : -1;
}

private function visibleButton(name:String):Sprite
{
   var b:Sprite = controls.getChildByName(name) as Sprite;
   if (!b || !controls.visible || b.stage != host) throw new Error(name + " button is missing");
   var point:Point = b.localToGlobal(new Point(20, 10));
   var hits:Array = host.getObjectsUnderPoint(point);
   if (!hits.length || !b.contains(hits[hits.length - 1])) throw new Error(name + " button is covered");
   return b;
}

private function emitStatus(message:String):void
{
   if (!journal) journal = flash.net.SharedObject.getLocal("pb2_capture_probe");
   if (message != lastReport || probeTicks % 90 == 0) {
      journal.data.status = message;
      journal.flush();
      lastReport = message;
   }
}

private function sendX(down:Boolean):void
{
   var type:String = down ? KeyboardEvent.KEY_DOWN : KeyboardEvent.KEY_UP;
   host.dispatchEvent(new KeyboardEvent(type, true, false, 0, Keyboard.X));
   game.key_fall = down;
}

private function movementProbe(e:Event):void
{
   ++probeTicks;
   if (!journal) journal = flash.net.SharedObject.getLocal("pb2_capture_probe");
   var label:String = String(game.currentLabel);
   var message:String = label + " / " + game.currentFrame;
   try {
      if (probeTicks == 1) takePlan();
      if (game.currentFrame == 1 && game.conti && game.conti.visible)
         game.conti.dispatchEvent(new MouseEvent(MouseEvent.MOUSE_DOWN));
      else if (label == "intro" && (game.CACHED_MAPS || probeTicks > 300)) game.gotoAndStop("menu");
      else if (label == "menu") {
         if (menuSince < 0) menuSince = getTimer();
         if (getTimer() - menuSince < 1600) return;
         if (selectedAt < 0) {
            game.CACHED_MAPS["Switchyard"] = new XML(ROOM_XML).children().toXMLString();
            game.LITE_PHYS = true;
            game.FORCE_CUSTOM_MAP = true;
            game.CUR_CUSTOM_MAP = "Switchyard";
            selectedAt = getTimer();
            visibleButton("Switchyard").dispatchEvent(new MouseEvent(MouseEvent.CLICK, true));
         } else if (getTimer() - selectedAt > 3000) {
            throw new Error("Selector stayed on menu: " + statusField.text);
         }
      } else if (label == "difch" && probeTicks % 5 == 0) {
         game.CMPG_THIS_LEVEL = 0;
         game.dif_normal.dispatchEvent(new MouseEvent(MouseEvent.CLICK));
      } else if (label == "gaming" && !recording && playerIndex() >= 0 && game.fps_delta > 0 && !game.firstframe) {
         host.frameRate = 30;
         game.key_left = false;
         game.key_right = false;
         game.key_up = false;
         game.key_fall = false;
         var idleActor:Object = game.mens[playerIndex()];
         if (idleActor && idleActor.stand != 0 && Math.abs(Number(idleActor.tox)) < 0.02 &&
             Math.abs(Number(idleActor.toy)) < 0.02 &&
             Math.abs(Number(idleActor.x) - previousRootX) < 0.02 &&
             Math.abs(Number(idleActor.y) - previousRootY) < 0.02) {
            ++stillCount;
         } else stillCount = 0;
         if (idleActor) {
            previousRootX = Number(idleActor.x);
            previousRootY = Number(idleActor.y);
         }
         if (++settled > 300) throw new Error("Player did not reach a settled standing start");
         if (stillCount >= 15) startCapture();
      } else if (label == "gaming" && recording) {
         if (frame == 30) {
            game.key_up = true;
            jumpStarted = frame;
         }
         if (jumpStarted >= 0) {
            if (frame - jumpStarted < 18) game.key_up = true;
            else game.key_up = false;
         }
         var a:Object = game.mens[playerIndex()];
         if (jumpStarted >= 0 && takeoffFrame < 0 && a && a.stand == 0) takeoffFrame = frame;
         if (takeoffFrame >= 0 && plannedOffset >= 0 &&
             frame - takeoffFrame == plannedOffset) {
            if (xStarted < 0) {
               xStarted = frame;
               sendX(true);
            }
         }
         if (xStarted >= 0 && xReleased < 0 && frame > xStarted) {
            xReleased = frame + 1;
            sendX(false);
         }
         if (takeoffFrame >= 0 && rightHorizontal && rightStarted < 0) {
            game.key_right = true;
            rightStarted = frame;
         }
         game.key_left = false;
         if (!rightHorizontal || takeoffFrame < 0) game.key_right = false;
         if (takeoffFrame >= 0 && frame - takeoffFrame >= 100) {
            stopCapture();
            stopped = true;
         }
      }
      if (stopped && buffer.length) {
         host.removeEventListener(Event.EXIT_FRAME, movementProbe);
         var lines:Array = buffer.toString().split("\n");
         var frames:Array = [];
         var inputEvents:Array = [];
         var noTakeoff:Boolean = true;
         var noFire:Boolean = true;
         var weaponFound:int = -999;
         var bladeEquipped:Boolean = false;
         for (var i:int = 2; i < lines.length - 1; ++i) {
            var f:Object = JSON.parse(lines[i]);
            if (f.type == "input") {
               inputEvents.push(f);
               continue;
            }
            if (f.type != "frame") continue;
            frames.push(f);
            var pa:Object = f.actors[f.player_id];
            if (pa && pa.grounded == 0) noTakeoff = false;
            if (pa) {
               weaponFound = pa.weapon;
               if (pa.fire) noFire = false;
               var model:String = String(pa.weapon_model).toLowerCase();
               if (model.indexOf("blade") >= 0 || model.indexOf("sword") >= 0 ||
                   model.indexOf("knife") >= 0) bladeEquipped = true;
            }
         }
         var result:Object = {session:JSON.parse(lines[0]), terrain:JSON.parse(lines[1]),
            filename:decodeURIComponent(game.loaderInfo.url), planned_offset:plannedOffset,
            horizontal:rightHorizontal ? "right" : "neutral", jump_started:jumpStarted,
            takeoff_frame:takeoffFrame, right_started:rightStarted, x_started:xStarted,
            x_released:xReleased, no_takeoff:noTakeoff, no_fire:noFire,
            blade_equipped:bladeEquipped, weapon:weaponFound, input_events:inputEvents, frames:frames};
         journal.data.result = "PB2_PROBE_BEGIN" + JSON.stringify(result) + "PB2_PROBE_END";
         journal.flush();
         message = "done";
      }
   } catch (error:Error) { message = "error " + message + " " + error.toString(); }
   emitStatus(message);
   if (message == "done" || message.indexOf("error ") == 0)
      host.removeEventListener(Event.EXIT_FRAME, movementProbe);
}
'''.strip() + "\n"


def sha256(path):
    import hashlib
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def compile_recorder(temp_dir):
    source = AGAME_CAPTURE / "PB2Capture.as"
    if not source.exists():
        raise RuntimeError("Local pb2-capture source is missing")
    flex_config = AGAME_CAPTURE / "flex-config.xml"
    if flex_config.exists():
        shutil.copyfile(flex_config, temp_dir / "flex-config.xml")
    temp_source = temp_dir / "PB2Capture.as"
    text = source.read_text(encoding="utf-8")
    text = text.replace('include "smoke_probe.asinc"', 'include "movement_probe.asinc"')
    text = text.replace("host.addEventListener(Event.EXIT_FRAME, probe);",
                        "host.addEventListener(Event.EXIT_FRAME, movementProbe);")
    temp_source.write_text(text, encoding="utf-8")
    (temp_dir / "movement_probe.asinc").write_text(PROBE_ASINC, encoding="utf-8")

    room_xml = WORKTREE / "project/assets/pb2/switchyard.xml"
    room_literal = json.dumps(room_xml.read_text(encoding="utf-8"), ensure_ascii=False)
    (temp_dir / "bin").mkdir(parents=True, exist_ok=True)
    (temp_dir / "bin/switchyard_room.asinc").write_text(
        "private static const ROOM_XML:String = " + room_literal + ";", encoding="utf-8")

    animate = PROGRAM_FILES / "Adobe/Adobe Animate 2023/Common/Configuration/ActionScript 3.0"
    compiler = animate / "bin/mxmlc.jar"
    player_api = animate / "FP11.4/playerglobal.swc"
    if not compiler.exists() or not player_api.exists():
        raise RuntimeError("Adobe Animate ActionScript compiler/player API is missing")

    recorder = temp_dir / "pb2-movement-probe.swf"
    args = [
        "java", "-jar", str(compiler),
        "-target-player=11.4", "-theme=", "-compiler.fonts.local-fonts-snapshot=",
        "-define=CONFIG::smoke,true",
        "-library-path+=" + str(player_api),
        "-output=" + str(recorder),
        "--", str(temp_source),
    ]
    result = subprocess.run(args, cwd=temp_dir, capture_output=True, text=True)
    if result.returncode or not recorder.exists():
        raise RuntimeError("ActionScript compiler failed:\n" + result.stdout + "\n" + result.stderr)
    return recorder


def attach_movie(game, recorder, output):
    module_path = AGAME_CAPTURE / "attach_recorder.py"
    spec = importlib.util.spec_from_file_location("pb2_attach_recorder", module_path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    module.build(game, recorder, output)


def poll_result(movie_name, timeout=75):
    sol_root = APPDATA / "Macromedia/Flash Player/#SharedObjects"
    deadline = time.monotonic() + timeout
    status = b"no probe output"
    while time.monotonic() < deadline:
        for path in sol_root.glob("*/#localWithNet/**/" + movie_name + "/pb2_capture_probe.sol"):
            try:
                data = path.read_bytes()
            except (FileNotFoundError, PermissionError):
                continue
            status = data[-200:]
            if b"error " in status:
                raise RuntimeError(status.decode("utf-8", "replace"))
            if b"PB2_PROBE_END" in data:
                payload = data.split(b"PB2_PROBE_BEGIN", 1)[1].split(b"PB2_PROBE_END", 1)[0]
                return json.loads(payload)
        time.sleep(.25)
    raise TimeoutError("Probe did not finish: " + status.decode("utf-8", "replace"))


def run_take(game, player, recorder, movie_name, repeat):
    output = FLASH_DIR / movie_name
    attach_movie(game, recorder, output)
    sol_root = APPDATA / "Macromedia/Flash Player/#SharedObjects"
    for sol_dir in sol_root.glob("*/#localWithNet/**/" + movie_name):
        shutil.rmtree(sol_dir, ignore_errors=True)
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    process = subprocess.Popen([str(player), str(output)], startupinfo=startup)
    try:
        result = poll_result(movie_name)
    finally:
        if process.poll() is None:
            process.terminate()
        process.wait(timeout=10)
    return result


def player_frame(result):
    out = []
    for frame in result["frames"]:
        actor = next((a for a in frame["actors"] if a["id"] == frame["player_id"]), None)
        if not actor:
            continue
        atoms = actor["atoms"]
        ordered = []
        for name in ("toe", "leg1", "leg2", "arm1", "arm2", "body", "head_start", "head_end"):
            ordered.append(atoms[name])
        xs = [a["x"] for a in ordered]
        ys = [a["y"] for a in ordered]
        out.append({
            "frame": frame["n"],
            "sim_time": frame["timing"]["sim_time"],
            "gspeed": frame["timing"]["gspeed"],
            "gspeed2": frame["timing"]["gspeed2"],
            "input_left": frame["input"]["left"],
            "input_right": frame["input"]["right"],
            "input_up": frame["input"]["up"],
            "input_fall": frame["input"]["fall"],
            "input_fire": actor["fire"],
            "weapon": actor["weapon"],
            "weapon_model": actor["weapon_model"],
            "boost": actor["boost"],
            "root_x": actor["x"],
            "root_y": actor["y"],
            "root_vx": actor["vx"],
            "root_vy": actor["vy"],
            "body_x": atoms["body"]["x"],
            "body_y": atoms["body"]["y"],
            "toe_x": atoms["toe"]["x"],
            "toe_y": atoms["toe"]["y"],
            "centroid_x": sum(xs) / 8,
            "centroid_y": sum(ys) / 8,
            "grounded": actor["grounded"],
            **{f"atom{i}_{name}_{axis}": val
               for i, name in enumerate(("toe", "leg1", "leg2", "arm1", "arm2", "body", "head_start", "head_end"))
               for axis, val in (("x", ordered[i]["x"]), ("y", ordered[i]["y"]))},
        })
    return out


def write_take_csv(path, rows):
    if not rows:
        return
    columns = list(rows[0].keys())
    with open(path, "w", encoding="utf-8", newline="") as f:
        import csv
        writer = csv.DictWriter(f, fieldnames=columns)
        writer.writeheader()
        writer.writerows(rows)


def input_edges(rows, field):
    events = []
    previous = None
    for row in rows:
        current = bool(row[field])
        if previous is not None and current != previous:
            events.append({"frame": row["frame"], "action": "down" if current else "up"})
        previous = current
    return events


def pre_x_history_error(off_rows, on_rows, takeoff_off, takeoff_on, offset):
    if takeoff_off is None or takeoff_on is None or takeoff_off != takeoff_on:
        return None
    off_at = {r["frame"]: r for r in off_rows}
    on_at = {r["frame"]: r for r in on_rows}
    position_fields = [
        "root_x", "root_y", "body_x", "body_y", "toe_x", "toe_y", "centroid_x", "centroid_y",
    ] + [
        f"atom{i}_{name}_{axis}"
        for i, name in enumerate(("toe", "leg1", "leg2", "arm1", "arm2", "body", "head_start", "head_end"))
        for axis in ("x", "y")
    ]
    max_error = 0.0
    for frame in range(0, takeoff_off + offset):
        first, second = off_at.get(frame), on_at.get(frame)
        if first is None or second is None:
            return None
        if any(
            first.get(name, False) != second.get(name, False)
            for name in ("input_left", "input_right", "input_up", "input_fall")
        ):
            return None
        for name in position_fields:
            max_error = max(max_error, abs(first[name] - second[name]))
    return max_error


def matched_metrics(off_rows, on_rows, takeoff_off, takeoff_on, offset, history_error):
    off_take = next((r for r in off_rows if r["frame"] == takeoff_off), None)
    on_take = next((r for r in on_rows if r["frame"] == takeoff_on), None)
    if not off_take or not on_take:
        return None
    if takeoff_off is None or takeoff_on is None or takeoff_off != takeoff_on:
        return None
    if history_error is None or history_error > PRE_X_TOLERANCE:
        return None
    off_at = {r["frame"]: r for r in off_rows}
    on_at = {r["frame"]: r for r in on_rows}
    points = []
    for delta in (0, 2, 4, 8, 12):
        stage_delta = offset + delta
        fo = off_at.get(takeoff_off + stage_delta)
        fn = on_at.get(takeoff_on + stage_delta)
        if fo and fn:
            points.append({
                "frames_after_x": delta,
                "stage_frames_after_takeoff": stage_delta,
                "x_pulse_offset": offset,
                "pre_x_max_atom_position_error": history_error,
                "root_gain": (fn["root_x"] - on_take["root_x"]) -
                    (fo["root_x"] - off_take["root_x"]),
                "toe_gain": (fn["toe_x"] - on_take["toe_x"]) -
                    (fo["toe_x"] - off_take["toe_x"]),
                "body_gain": (fn["body_x"] - on_take["body_x"]) -
                    (fo["body_x"] - off_take["body_x"]),
                "centroid_gain": (fn["centroid_x"] - on_take["centroid_x"]) -
                    (fo["centroid_x"] - off_take["centroid_x"]),
                "off_sim_time": fo["sim_time"],
                "on_sim_time": fn["sim_time"],
                "off_elapsed_sim_time": fo["sim_time"] - off_rows[0]["sim_time"],
                "on_elapsed_sim_time": fn["sim_time"] - on_rows[0]["sim_time"],
                "off_gspeed": fo["gspeed"],
                "on_gspeed": fn["gspeed"],
            })
    return points


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--game", type=Path, default=PB2_DEFAULT)
    parser.add_argument("--player", type=Path, default=PLAYER_DEFAULT)
    parser.add_argument("--repeat", type=int, default=2)
    parser.add_argument("--only", help="Comma-separated movie names to rerun")
    args = parser.parse_args()
    for path in (args.game, args.player):
        if not path.exists():
            raise RuntimeError("Required local executable/movie missing: " + str(path))

    FLASH_DIR.mkdir(parents=True, exist_ok=True)
    temp = FLASH_DIR / "_build"
    temp.mkdir(parents=True, exist_ok=True)
    recorder = compile_recorder(temp)
    take_specs = []
    for repeat in range(1, args.repeat + 1):
        for horizontal in ("neutral", "right"):
            take_specs.append((repeat, horizontal, "off", 0))
            for offset in (2, 4, 8):
                take_specs.append((repeat, horizontal, "on", offset))
    if args.only:
        only = set(s.strip() for s in args.only.split(","))
        take_specs = [
            spec for spec in take_specs
            if f"E_r{spec[0]}_{spec[1]}_{('off0' if spec[2]=='off' else 'on'+str(spec[3]))}.swf" in only
        ]

    summary = []
    takes = {}
    pair_checks = []
    if args.only:
        prior_path = FLASH_DIR / "E-results.json"
        if prior_path.exists():
            prior = json.loads(prior_path.read_text(encoding="utf-8"))
            rerun_names = set(s.strip() for s in args.only.split(","))
            summary = [t for t in prior["takes"] if t.get("movie") not in rerun_names]
    for repeat, horizontal, mode, offset in take_specs:
        mode_label = "off0" if mode == "off" else f"on{offset}"
        movie_name = f"E_r{repeat}_{horizontal}_{mode_label}.swf"
        try:
            result = run_take(args.game, args.player, recorder, movie_name, repeat)
            rows = player_frame(result)
            take_path = FLASH_DIR / (movie_name[:-4] + ".jsonl")
            take_path.write_text(
                json.dumps({"type": "session", **result["session"]}, separators=(",", ":")) + "\n" +
                json.dumps({"type": "terrain", **result["terrain"]}, separators=(",", ":")) + "\n" +
                "".join(json.dumps(event, separators=(",", ":")) + "\n" for event in result["input_events"]) +
                "".join(json.dumps({"type": "frame", **row}, separators=(",", ":")) + "\n" for row in rows),
                encoding="utf-8")
            takeoff = next((r["frame"] for r in rows if not r["grounded"]), None)
            fall_edges = input_edges(rows, "input_fall")
            jump_edges = input_edges(rows, "input_up")
            right_edges = input_edges(rows, "input_right")
            weapon_models = sorted({str(r["weapon_model"]) for r in rows})
            blade_equipped = any(
                any(name in model.lower() for name in ("blade", "sword", "knife"))
                for model in weapon_models if model not in ("None", "null", "")
            )
            has_expected_x_edge = (
                mode == "off" and not result["input_events"] or
                mode == "on" and any(event["key_code"] == 88 for event in result["input_events"])
                and len(fall_edges) == 2 and
                fall_edges[0]["action"] == "down" and fall_edges[1]["action"] == "up" and
                fall_edges[0]["frame"] - takeoff == offset
            )
            expected_right_edges = (
                [{"frame": takeoff, "action": "down"}] if horizontal == "right" else []
            )
            right_state_correct = (
                right_edges == expected_right_edges and
                all(bool(r["input_right"]) == (horizontal == "right" and r["frame"] >= takeoff)
                    for r in rows)
            )
            jump_hold_correct = (
                len(jump_edges) == 2 and jump_edges[0]["action"] == "down" and
                jump_edges[1]["action"] == "up" and
                jump_edges[1]["frame"] - jump_edges[0]["frame"] == 18
            )
            valid = (
                result.get("session", {}).get("map") == "Switchyard" and
                takeoff is not None and not result.get("no_takeoff", True) and
                result.get("no_fire") is True and not result.get("blade_equipped", True) and
                not blade_equipped and has_expected_x_edge and right_state_correct and
                jump_hold_correct
            )
            if not valid:
                raise RuntimeError(
                    "Take validation failed: map=%r takeoff=%r no_fire=%r blade=%r "
                    "fall_edges=%r x_events=%r jump_edges=%r right_ok=%r" % (
                        result.get("session", {}).get("map"), takeoff, result.get("no_fire"),
                        blade_equipped, fall_edges, result["input_events"], jump_edges,
                        right_state_correct)
                )
            start = rows[0]
            summary.append({
                "repeat": repeat, "horizontal": horizontal, "mode": mode, "offset": offset,
                "movie": movie_name, "frames": len(rows), "takeoff": takeoff,
                "start": {
                    "root_x": start["root_x"], "root_y": start["root_y"],
                    "body_x": start["body_x"], "body_y": start["body_y"],
                    "toe_x": start["toe_x"], "toe_y": start["toe_y"],
                    "centroid_x": start["centroid_x"], "centroid_y": start["centroid_y"],
                },
                "jump_started": result.get("jump_started"), "takeoff_frame": result.get("takeoff_frame"),
                "right_edges": right_edges, "jump_edges": jump_edges, "x_edges": fall_edges,
                "x_key_events": result["input_events"], "weapon_models": weapon_models,
                "blade_equipped": blade_equipped, "weapon": result.get("weapon"),
                "blade_boost_inactive": not blade_equipped,
                "no_fire": result.get("no_fire"), "no_takeoff": result.get("no_takeoff"),
                "x_pulse_state_edge": fall_edges[0] if fall_edges else None,
                "jsonl": str(take_path),
            })
            write_take_csv(FLASH_DIR / (movie_name[:-4] + ".csv"), rows)
            takes[(repeat, horizontal, mode, offset)] = rows
        except Exception as exc:
            summary.append({"repeat": repeat, "horizontal": horizontal, "mode": mode, "offset": offset,
                            "movie": movie_name, "error": str(exc)})

    metrics_path = FLASH_DIR / "E-matched-metrics.csv"
    for take in summary:
        if "error" in take or "jsonl" not in take:
            continue
        key = (take["repeat"], take["horizontal"], take["mode"], take["offset"])
        jsonl = Path(take["jsonl"])
        if jsonl.exists():
            takes[key] = [
                data for data in
                (json.loads(line) for line in jsonl.read_text(encoding="utf-8").splitlines() if line)
                if data.get("type") == "frame"
            ]
    if summary:
        import csv
        metric_rows = []
        for repeat, horizontal in ((r, h) for r in range(1, args.repeat + 1) for h in ("neutral", "right")):
            off = takes.get((repeat, horizontal, "off", 0))
            if not off:
                continue
            off_take = next((r["frame"] for r in off if not r["grounded"]), None)
            for offset in (2, 4, 8):
                on = takes.get((repeat, horizontal, "on", offset))
                if not on:
                    continue
                on_take = next((r["frame"] for r in on if not r["grounded"]), None)
                history_error = pre_x_history_error(off, on, off_take, on_take, offset)
                points = matched_metrics(off, on, off_take, on_take, offset, history_error)
                pair_checks.append({
                    "repeat": repeat, "horizontal": horizontal, "offset": offset,
                    "off_takeoff": off_take, "on_takeoff": on_take,
                    "pre_x_max_atom_position_error": history_error,
                    "accepted": bool(points),
                    "reason": "matched" if points else
                        "takeoff/history mismatch or >%.1f-unit pre-X delta" % PRE_X_TOLERANCE,
                })
                if points:
                    for point in points:
                        metric_rows.append({"repeat": repeat, "horizontal": horizontal, "offset": offset, **point})
        metric_columns = [
            "repeat", "horizontal", "offset", "frames_after_x", "stage_frames_after_takeoff", "x_pulse_offset",
            "pre_x_max_atom_position_error", "root_gain", "toe_gain", "body_gain", "centroid_gain",
            "off_sim_time", "on_sim_time", "off_elapsed_sim_time", "on_elapsed_sim_time",
            "off_gspeed", "on_gspeed",
        ]
        with open(metrics_path, "w", encoding="utf-8", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=metric_columns)
            writer.writeheader()
            writer.writerows(metric_rows)

    report = {
        "package": "E",
        "protocol": {
            "map": "Low Switchyard / Normal",
            "stage_frame_rate": 30,
            "jump_press_frame": 30,
            "jump_hold_frames": 18,
            "x_control": "1-frame pulse of game.key_fall plus Keyboard.X key event",
            "x_offsets_after_observed_takeoff_frames": [2, 4, 8],
            "horizontal_conditions": ["neutral", "right"],
            "repeats_per_condition": args.repeat,
            "fire": False,
            "blades": False,
            "settled_start": "grounded with |root velocity|<0.02 and stable position for 15 consecutive frames",
            "right_input": "held beginning on the observed takeoff frame",
            "pre_x_position_tolerance_world_units": PRE_X_TOLERANCE,
        },
        "status": "completed" if all("error" not in r for r in summary) else "partial",
        "game": str(args.game), "game_sha256": sha256(args.game),
        "player": str(args.player), "player_sha256": sha256(args.player),
        "recorder": str(recorder), "recorder_sha256": sha256(recorder),
        "takes": summary,
        "matched_pairs": pair_checks,
        "metrics": str(metrics_path),
    }
    (FLASH_DIR / "E-results.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    failures = [take for take in summary if "error" in take]
    accepted_pairs = sum(1 for pair in pair_checks if pair["accepted"])
    print("Package E: %s; %d/%d takes; %d/%d matched pairs; metrics=%s" % (
        report["status"], len(summary) - len(failures), len(summary),
        accepted_pairs, len(pair_checks), metrics_path,
    ))
    for take in failures:
        print("FAILED %s: %s" % (take["movie"], take["error"]))


if __name__ == "__main__":
    main()
