import csv
import importlib.util
import json
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[2]


def load_script(name):
    path = ROOT / "calibration" / f"{name}.py"
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


identify = load_script("identify")
search = load_script("search")


class PackageReadinessTests(unittest.TestCase):
    def test_identification_fixtures_follow_shared_boolean_sample_contract(self):
        on = identify.make_fixture(8, 18, 1.0, -1.0, True)
        off = identify.make_fixture(8, 18, 1.0, -1.0, False)
        self.assertEqual(on[0]["sample"], 1)
        self.assertTrue(all(row["sample"] in (0, 1) for row in on + off))
        self.assertEqual(on[0]["aim_x"], off[0]["aim_x"])
        self.assertLess(on[0]["aim_x"], 0)
        self.assertEqual([i for i, row in enumerate(on) if row["relax"]][:1], [identify.JUMP_TICK + 8])
        self.assertEqual(on[: identify.JUMP_TICK + 8],
                         [dict(row, relax=0) for row in off[: identify.JUMP_TICK + 8]])
        self.assertEqual(sum(row["relax"] for row in on), 18)

    def test_search_does_not_create_outputs_before_evidence_gate_passes(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "runner.exe").write_bytes(b"placeholder")
            (root / "poses.txt").write_text("pose\n", encoding="utf-8")
            fixture = root / "input.csv"
            with fixture.open("w", newline="", encoding="utf-8") as handle:
                writer = csv.writer(handle)
                writer.writerow(search.INPUT_FIELDS if hasattr(search, "INPUT_FIELDS") else
                                ["move", "jump", "relax", "fire", "aim_x", "aim_y", "sample"])
                writer.writerow([0, 0, 0, 0, 0, 0, 0])
            target = root / "target.csv"
            target.write_text("tick,armed_x\n0,0\n", encoding="utf-8")
            manifest = root / "manifest.json"
            manifest.write_text(json.dumps({
                "binary": str(root / "runner.exe"),
                "poses": str(root / "poses.txt"),
                "takes": [{
                    "group": "train", "split": "train", "id": "t1",
                    "fixture": "input.csv", "target": "target.csv",
                    "hz": 120, "start_tick": 0, "end_tick": 0,
                }],
            }), encoding="utf-8")
            output = root / "out"
            args = SimpleNamespace(manifest=str(manifest), out=str(output), stages=["oat"],
                                   seed=1, samples=2, refine_step=.1, refine_iterations=1)
            with patch.object(search, "gate", side_effect=search.CalibrationError("blocked")):
                with self.assertRaises(search.CalibrationError):
                    search.run_search(args)
            self.assertFalse(output.exists())

    def test_fixture_schema_rejects_non_boolean_sample(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "bad.csv"
            path.write_text(
                "move,jump,relax,fire,aim_x,aim_y,sample\n0,0,0,0,0,0,240\n",
                encoding="utf-8",
            )
            with self.assertRaises(search.CalibrationError):
                search.validate_fixture(path)

    def test_local_refinement_moves_toward_a_lower_training_score(self):
        def score(point):
            return (point["air_roll_speed"] - 4.0) ** 2

        start = dict(search.BASELINE)
        candidates = list(search.local_refinement(start, score, step=0.1, iterations=4))
        self.assertLess(min(score(point) for point in candidates), score(start))
        self.assertGreater(len({search.canonical(point) for point in candidates}), 1)

    def test_candidate_scoring_does_not_apply_baseline_physics_guard(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            fixture = root / "input.csv"
            fixture.write_text(
                "move,jump,relax,fire,aim_x,aim_y,sample\n0,0,0,0,0,0,0\n",
                encoding="utf-8",
            )
            target = root / "target.csv"
            target.write_text("tick,armed_x\n0,0\n", encoding="utf-8")
            take = {
                "id": "t1", "group": "g1", "split": "train", "hz": 120,
                "start_tick": 0, "end_tick": 0, "_fixture": fixture,
                "_target": target, "_manifest": root / "manifest.json",
            }
            with patch.object(search, "validate_fixture"), \
                    patch.object(search, "replay", return_value=[{"armed_x": "0"}]), \
                    patch.object(search, "replay_physics_guard",
                                 side_effect=search.CalibrationError("baseline guard")), \
                    patch.object(search, "cache_key_for", return_value="key"):
                search.evaluate_take(
                    root / "runner.exe", root / "poses.txt", take,
                    search.BASELINE, {"armed_x": 1.0}, {},
                )
                with self.assertRaises(search.CalibrationError):
                    search.evaluate_take(
                        root / "runner.exe", root / "poses.txt", take,
                        search.BASELINE, {"armed_x": 1.0}, {}, check_physics=True,
                    )


if __name__ == "__main__":
    unittest.main()
