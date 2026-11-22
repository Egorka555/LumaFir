"""Pack an HA calibration result for the controller without changing the archive."""

import math

from .calibration_maps import CalibrationError


def pack_spatial_map(bundle: dict, kind: str, expected: int) -> dict:
    record = bundle.get({"original": "original", "2d": "map_2d", "3d": "map_3d"}[kind])
    if not record or record["led_count"] != expected or len(record["points"]) != expected:
        raise CalibrationError(f"Missing {kind} map with {expected} LED slots")
    dims = 3 if kind == "3d" else 2
    if kind == "original":
        points = record["points"]
    elif kind == "2d":
        camera = record["camera"]
        points = [[p["x"] * camera["width"], p["y"] * camera["height"]] for p in record["points"]]
    else:
        points = [[p[axis] for axis in ("x", "y", "z")] for p in record["points"]]
    axes = tuple(zip(*points, strict=True))
    if len(axes) != dims or not all(math.isfinite(value) for coordinate in points for value in coordinate):
        raise CalibrationError("Invalid map coordinates")
    bounds = [(min(axis), max(axis)) for axis in axes]
    span = max(high - low for low, high in bounds)
    if span <= 0:
        raise CalibrationError("Cannot normalize a map without spatial extent")
    centers = [(low + high) / 2 for low, high in bounds]
    packed = bytes(
        max(0, min(255, round(127.5 + (value - centers[i]) * 255 / span)))
        for coordinate in points for i, value in enumerate(coordinate)
    )
    return {"dimensions": dims, "points": packed.hex()}
