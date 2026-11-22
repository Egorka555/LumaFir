"""Check the archived map, camera validation and three-view geometry."""

from pathlib import Path
import json
import sys
import unittest
from unittest.mock import patch

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from custom_components.gyvertwink_custom.calibration_geometry import reconstruct
from custom_components.gyvertwink_custom.calibration_maps import (
    CalibrationError, VIEWS, map_2d, validate_capture, validate_original, validate_saved_3d,
)
from custom_components.gyvertwink_custom.spatial_map import pack_spatial_map


class CalibrationTests(unittest.TestCase):
    def test_original(self):
        files = list((ROOT / "backups").glob("*/calibration-original-v1.2.json"))
        if not files:
            self.skipTest("No local original backup")
        original = validate_original(json.loads(files[0].read_text(encoding="utf-8")))
        self.assertEqual(original["led_count"], 395)
        self.assertEqual(len(original["points"]), 395)

    def test_2d(self):
        raw = {
            "led_count": 3,
            "camera": {"width": 1280, "height": 720},
            "points": [
                {"x": 0.1, "y": 0.8, "confidence": 0.9}, None,
                {"x": 0.5, "y": 0.4, "confidence": 0.8},
            ],
        }
        model = map_2d(validate_capture(raw, "2d"))
        self.assertEqual((model["measured"], model["estimated"]), (2, 1))
        self.assertAlmostEqual(model["points"][1]["x"], 0.3)
        self.assertEqual(model["points"][1]["source"], "estimated")
        with self.assertRaises(CalibrationError):
            validate_capture({**raw, "led_count": 2}, "2d")

    def synthetic_views(self, planar=False):
        rng = np.random.default_rng(4)
        count = 85
        world = np.column_stack((
            rng.uniform(-1, 1, count),
            rng.uniform(-1.5, 1.5, count),
            np.full(count, 6.0) if planar else rng.uniform(5.2, 7.5, count),
        ))
        views = {}
        for name, offset in zip(VIEWS, (-1.2, 0, 1.1), strict=True):
            pixels = (world[:, :2] - np.array([offset, 0])) / world[:, 2, None]
            pixels += rng.normal(0, 0.00015, pixels.shape)
            points = [
                None if i in (10, 11, 40) else {
                    "x": float(x * 0.714 + 0.5), "y": float(y * 0.952 + 0.5),
                    "confidence": 0.9,
                }
                for i, (x, y) in enumerate(pixels)
            ]
            views[name] = validate_capture({
                "led_count": count,
                "camera": {"width": 1200, "height": 900, "long_side_fov": 70},
                "points": points,
            }, name)
        return world, views

    def test_3d(self):
        world, views = self.synthetic_views()
        model = reconstruct(views, 5)
        self.assertGreaterEqual(model["measured"], 70)
        self.assertEqual(model["led_count"], len(world))
        self.assertEqual(model["units"], "approximate_cm")
        self.assertEqual(model["points"][10]["source"], "estimated")
        measured = [i for i, p in enumerate(model["points"]) if p["source"] == "measured"]
        depth = [model["points"][i]["z"] for i in measured]
        self.assertGreater(np.corrcoef(depth, world[measured, 2])[0, 1], 0.85)
        self.assertLess(model["median_normalized_reprojection_error"], 0.008)
        self.assertEqual(validate_saved_3d(model), model)

    def test_degenerate_views(self):
        _, views = self.synthetic_views(planar=True)
        with self.assertRaises(CalibrationError):
            reconstruct(views, 5)
        with self.assertRaises(CalibrationError):
            reconstruct({"front": views["front"]}, 5)

    def test_packed_maps(self):
        files = list((ROOT / "backups").glob("*/pixel10-3d-calibration.json"))
        if not files:
            self.skipTest("No saved Pixel 10 maps")
        raw = json.loads(files[0].read_text(encoding="utf-8"))
        for kind, dimensions in (("original", 2), ("2d", 2), ("3d", 3)):
            data = pack_spatial_map(raw, kind, 395)
            self.assertEqual(data["dimensions"], dimensions)
            self.assertEqual(len(bytes.fromhex(data["points"])), 395 * dimensions)

    def test_portable_geometry(self):
        module = reconstruct.__module__
        with patch(f"{module}.cv2", None):
            self.test_3d()
            self.test_degenerate_views()
            files = list((ROOT / "backups").glob("*/pixel10-3d-calibration.json"))
            if files:
                archive = json.loads(files[0].read_text(encoding="utf-8"))
                model = reconstruct(archive["captures"], 5)
                self.assertEqual(validate_saved_3d(model)["led_count"], 395)
                self.assertGreaterEqual(model["measured"], 200)
                self.assertLess(model["median_normalized_reprojection_error"], 0.010)


if __name__ == "__main__":
    unittest.main()
