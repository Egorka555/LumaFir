"""Sparse three-view reconstruction, run off the HA event loop."""

from datetime import UTC, datetime
from itertools import combinations
import math

import numpy as np

from . import calibration_solver
from .calibration_maps import CalibrationError, VIEWS, fill_missing

try:
    import cv2
except ImportError:
    cv2 = None

_SOLVER_ERRORS = (np.linalg.LinAlgError,) if cv2 is None else (np.linalg.LinAlgError, cv2.error)
_MIN_OVERLAP = 12
_MIN_ANGLE = math.radians(1.5)
_MAX_ERROR = 0.010  # normalized camera plane


def _observations(capture):
    camera = capture["camera"]
    width, height = camera["width"], camera["height"]
    focal = max(width, height) / (2 * math.tan(math.radians(camera.get("long_side_fov", 70)) / 2))
    observations = {}
    for i, p in enumerate(capture["points"]):
        if p and p["confidence"] >= 0.15:
            observations[i] = (
                np.array([(p["x"] - 0.5) * width / focal, (p["y"] - 0.5) * height / focal]),
                p["confidence"],
            )
    return observations


def _projection(rotation, translation):
    return np.column_stack((rotation, np.asarray(translation).reshape(3)))


def _triangulate(a, b, x, y):
    q = (
        cv2.triangulatePoints(a, b, x.reshape(2, 1), y.reshape(2, 1))[:, 0]
        if cv2 is not None else calibration_solver.triangulate(a, b, x, y)
    )
    if abs(q[3]) < 1e-8:
        return None
    point = q[:3] / q[3]
    return point if np.isfinite(point).all() else None


def _angle(a, b, x, y):
    ray1 = a[:, :3].T @ np.array([*x, 1.0])
    ray2 = b[:, :3].T @ np.array([*y, 1.0])
    cosine = float(ray1 @ ray2 / (np.linalg.norm(ray1) * np.linalg.norm(ray2)))
    return math.acos(max(-1.0, min(1.0, cosine)))


def _error(projection, coordinate, point):
    camera = projection[:, :3] @ point + projection[:, 3]
    return float(np.linalg.norm(camera[:2] / camera[2] - coordinate)) if camera[2] > 0 else math.inf


def _relative_pose(x, y):
    if cv2 is None:
        planar = calibration_solver.planar_mask(x, y)
        if np.count_nonzero(planar) >= 0.92 * len(x):
            return None
        return calibration_solver.relative_pose(x, y)

    _, planar = cv2.findHomography(x, y, cv2.RANSAC, 0.003)
    if planar is not None and np.count_nonzero(planar) >= 0.92 * len(x):
        return None

    identity = np.eye(3)
    essential, mask = cv2.findEssentialMat(
        x, y, identity, method=cv2.RANSAC, prob=0.999, threshold=0.003
    )
    if essential is None or mask is None:
        return None
    _, rotation, translation, positive = cv2.recoverPose(
        essential[:3, :], x, y, identity, mask=mask
    )
    return _projection(rotation, translation), positive.ravel()


def _base_pair(front, side):
    same = sorted(front.keys() & side.keys())
    if len(same) < _MIN_OVERLAP:
        return None
    x = np.array([front[i][0] for i in same])
    y = np.array([side[i][0] for i in same])
    pose = _relative_pose(x, y)
    if pose is None:
        return None
    second, positive = pose
    origin = _projection(np.eye(3), np.zeros(3))
    cloud = {}
    for i, coord_a, coord_b, ok in zip(same, x, y, positive.ravel(), strict=True):
        if not ok or _angle(origin, second, coord_a, coord_b) < _MIN_ANGLE:
            continue
        point = _triangulate(origin, second, coord_a, coord_b)
        if point is not None:
            if max(_error(origin, coord_a, point), _error(second, coord_b, point)) <= _MAX_ERROR:
                cloud[i] = point
    return (second, cloud) if len(cloud) >= _MIN_OVERLAP else None


def _third_pose(cloud, third):
    same = sorted(cloud.keys() & third.keys())
    if len(same) < _MIN_OVERLAP:
        return None
    world = np.array([cloud[i] for i in same])
    image = np.array([third[i][0] for i in same])
    if cv2 is None:
        return calibration_solver.metric_pose(world, image)
    ok, vector, translation, inliers = cv2.solvePnPRansac(
        world, image, np.eye(3), None,
        iterationsCount=200, reprojectionError=0.008, confidence=0.999,
    )
    if not ok or inliers is None or len(inliers) < _MIN_OVERLAP:
        return None
    rotation, _ = cv2.Rodrigues(vector)
    return _projection(rotation, translation)


def _solve_poses(observations):
    fits = []
    for side, remaining in (("left", "right"), ("right", "left")):
        pair = _base_pair(observations["front"], observations[side])
        if pair is None:
            continue
        projection, cloud = pair
        third = _third_pose(cloud, observations[remaining])
        if third is not None:
            fits.append((len(cloud), {
                "front": _projection(np.eye(3), np.zeros(3)), side: projection, remaining: third,
            }))
    if not fits:
        raise CalibrationError("Views lack enough shared LEDs, parallax or non-planar geometry")
    return max(fits, key=lambda fit: fit[0])[1]


def _point(index, observations, poses):
    visible = [name for name in VIEWS if index in observations[name]]
    fits = []
    for a, b in combinations(visible, 2):
        x, confidence_a = observations[a][index]
        y, confidence_b = observations[b][index]
        angle = _angle(poses[a], poses[b], x, y)
        if angle < _MIN_ANGLE:
            continue
        point = _triangulate(poses[a], poses[b], x, y)
        if point is None:
            continue
        errors = [_error(poses[name], observations[name][index][0], point) for name in visible]
        error = max(errors)
        if error <= _MAX_ERROR:
            confidence = min(confidence_a, confidence_b) * (1 - 0.5 * error / _MAX_ERROR)
            fits.append((error, {"x": float(point[0]), "y": float(point[1]),
                                 "z": float(point[2]), "confidence": confidence}))
    return min(fits, key=lambda fit: fit[0]) if fits else (None, None)


def reconstruct(captures: dict, pitch_cm: float) -> dict:
    if set(captures) != set(VIEWS):
        raise CalibrationError("Left, front and right views are required")
    counts = {capture["led_count"] for capture in captures.values()}
    if len(counts) != 1:
        raise CalibrationError("All views must use the same LED count")
    count = counts.pop()
    observations = {name: _observations(captures[name]) for name in VIEWS}
    try:
        poses = _solve_poses(observations)
        reconstructed = [_point(i, observations, poses) for i in range(count)]
    except _SOLVER_ERRORS as exc:
        raise CalibrationError("Camera geometry could not be estimated") from exc
    points = [point for _, point in reconstructed]
    errors = [error for error, point in reconstructed if point]
    if len(errors) < _MIN_OVERLAP:
        raise CalibrationError("Too few LEDs survived triangulation")
    axes = ("x", "y", "z")
    steps = [
        math.dist([a[k] for k in axes], [b[k] for k in axes])
        for a, b in zip(points, points[1:]) if a is not None and b is not None
    ]
    median_step = float(np.median(steps)) if len(steps) >= 6 else 0
    has_scale = median_step > 1e-7
    result = fill_missing(points, axes)
    scale = pitch_cm / median_step if has_scale else 1
    for point in result:
        for key in axes:
            point[key] = round(point[key] * scale, 5)

    return {
        "format": "gyvertwink-map-3d-v1", "led_count": count, "points": result,
        "measured": len(errors), "estimated": count - len(errors),
        "pitch_cm": pitch_cm, "units": "approximate_cm" if has_scale else "relative",
        "median_normalized_reprojection_error": float(np.median(errors)),
        "assumed_camera_fov": [
            name for name in VIEWS if "long_side_fov" not in captures[name]["camera"]
        ],
        "created": datetime.now(UTC).isoformat(),
    }
