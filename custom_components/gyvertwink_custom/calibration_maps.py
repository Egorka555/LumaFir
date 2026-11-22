"""Validate and preserve indexed measurements before producing a map."""

from bisect import bisect_left
from datetime import UTC, datetime
import math
import re
from typing import Any

MAX_LEDS = 500
VIEWS = ("left", "front", "right")


class CalibrationError(ValueError):
    """Insufficient or invalid calibration evidence."""


def _number(value: Any, minimum: float, maximum: float) -> float:
    if type(value) not in (int, float) or not minimum <= value <= maximum:
        raise CalibrationError("Invalid measurement value")
    return float(value)


def _count(value: Any) -> int:
    if type(value) is not int or not 1 <= value <= MAX_LEDS:
        raise CalibrationError("Invalid LED count")
    return value


def capture_timestamp(value: Any) -> str:
    if not isinstance(value, str) or len(value) > 40:
        raise CalibrationError("Invalid capture timestamp")
    try:
        timestamp = datetime.fromisoformat(value)
    except ValueError as exc:
        raise CalibrationError("Invalid capture timestamp") from exc
    if timestamp.tzinfo is None:
        raise CalibrationError("Capture timestamp needs a timezone")
    return timestamp.astimezone(UTC).isoformat()


def validate_capture(raw: dict, view: str, preserve_timestamp: bool = False) -> dict:
    if view not in (*VIEWS, "2d") or not isinstance(raw, dict):
        raise CalibrationError("Invalid view")
    count = _count(raw.get("led_count"))
    points = raw.get("points")
    camera = raw.get("camera")
    if not isinstance(points, list) or len(points) != count or not isinstance(camera, dict):
        raise CalibrationError("One measurement slot is required per LED")
    width = camera.get("width")
    height = camera.get("height")
    if any(type(dim) is not int or not 120 <= dim <= 8192 for dim in (width, height)):
        raise CalibrationError("Invalid video dimensions")

    observed = []
    for point in points:
        if point is None:
            observed.append(None)
            continue
        if not isinstance(point, dict):
            raise CalibrationError("Invalid LED measurement")
        observed.append({
            "x": _number(point.get("x"), 0, 1),
            "y": _number(point.get("y"), 0, 1),
            "confidence": _number(point.get("confidence"), 0, 1),
        })

    metadata = {"width": width, "height": height}
    if camera.get("long_side_fov") is not None:
        metadata["long_side_fov"] = _number(camera["long_side_fov"], 25, 120)
    created = capture_timestamp(raw["created"]) if preserve_timestamp and "created" in raw else datetime.now(UTC).isoformat()
    return {
        "format": "gyvertwink-capture-v1",
        "view": view,
        "led_count": count,
        "camera": metadata,
        "points": observed,
        "created": created,
    }


def validate_original(raw: dict) -> dict:
    if not isinstance(raw, dict) or raw.get("format") != "gyvertwink-stock-v1.2-eeprom":
        raise CalibrationError("Unsupported original map format")
    count = _count(raw.get("led_count"))
    digest = raw.get("flash_sha256")
    points = raw.get("points")
    if not isinstance(digest, str) or not re.fullmatch("[a-fA-F0-9]{64}", digest):
        raise CalibrationError("Missing original dump checksum")
    if not isinstance(points, list) or len(points) != count:
        raise CalibrationError("Original map does not match the LED count")
    for point in points:
        if not isinstance(point, list) or len(point) != 2 or any(
            type(v) is not int or not 0 <= v <= 255 for v in point
        ):
            raise CalibrationError("Invalid original coordinate")
    x, y = zip(*points, strict=True)
    bounds = {"min_x": min(x), "max_x": max(x), "min_y": min(y), "max_y": max(y)}
    if raw.get("bounds") != bounds:
        raise CalibrationError("Original map bounds do not match")
    return {
        "format": raw["format"], "led_count": count, "flash_sha256": digest.lower(),
        "points": points, "bounds": bounds,
    }


def fill_missing(points: list[dict | None], axes: tuple[str, ...]) -> list[dict]:
    measured = [i for i, point in enumerate(points) if point is not None]
    if not measured:
        raise CalibrationError("No LEDs could be measured")

    output = []
    for index, point in enumerate(points):
        if point is not None:
            output.append({**point, "source": "measured"})
            continue

        right = bisect_left(measured, index)
        if right == 0 or right == len(measured):
            nearest = measured[0] if right == 0 else measured[-1]
            first = last = points[nearest]
            fraction = 0
            distance = abs(nearest - index)
        else:
            a, b = measured[right - 1:right + 1]
            first, last = points[a], points[b]
            fraction = (index - a) / (b - a)
            distance = min(index - a, b - index)
        confidence = min(first["confidence"], last["confidence"]) * 0.45 / math.sqrt(distance)
        output.append({
            **{axis: first[axis] + (last[axis] - first[axis]) * fraction for axis in axes},
            "source": "estimated",
            "confidence": round(confidence, 4),
        })
    return output


def map_2d(capture: dict) -> dict:
    points = fill_missing(capture["points"], ("x", "y"))
    measured = sum(point["source"] == "measured" for point in points)
    return {
        "format": "gyvertwink-map-2d-v1", "led_count": capture["led_count"],
        "points": points, "measured": measured, "estimated": len(points) - measured,
        "camera": capture["camera"], "created": capture["created"],
    }


def validate_saved_3d(raw: dict) -> dict:
    if not isinstance(raw, dict) or raw.get("format") != "gyvertwink-map-3d-v1":
        raise CalibrationError("Invalid imported 3D model")
    count = _count(raw.get("led_count"))
    points = raw.get("points")
    if not isinstance(points, list) or len(points) != count:
        raise CalibrationError("Invalid imported 3D point count")
    clean = []
    for point in points:
        if not isinstance(point, dict) or point.get("source") not in ("measured", "estimated"):
            raise CalibrationError("Invalid imported 3D point source")
        clean.append({
            **{axis: _number(point.get(axis), -1e6, 1e6) for axis in ("x", "y", "z")},
            "source": point["source"],
            "confidence": _number(point.get("confidence"), 0, 1),
        })
    measured = sum(point["source"] == "measured" for point in clean)
    assumed = raw.get("assumed_camera_fov")
    units = raw.get("units")
    if (
        units not in ("relative", "approximate_cm") or not isinstance(assumed, list)
        or not all(view in VIEWS for view in assumed) or len(assumed) > len(VIEWS)
        or raw.get("measured") != measured or raw.get("estimated") != count - measured
    ):
        raise CalibrationError("Invalid imported 3D quality data")
    return {
        "format": raw["format"], "led_count": count, "points": clean,
        "measured": measured, "estimated": count - measured, "units": units,
        "pitch_cm": _number(raw.get("pitch_cm"), 0.5, 100),
        "median_normalized_reprojection_error": _number(raw.get("median_normalized_reprojection_error"), 0, 1),
        "assumed_camera_fov": assumed, "created": capture_timestamp(raw.get("created")),
    }
