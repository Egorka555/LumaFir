"""NumPy geometry for Home Assistant systems without an OpenCV wheel."""

import numpy as np


def _homogeneous(points):
    return np.column_stack((points, np.ones(len(points))))


def _normalize(points):
    center = np.mean(points, axis=0)
    distance = np.mean(np.linalg.norm(points - center, axis=1))
    if distance < 1e-10:
        raise np.linalg.LinAlgError("Coincident observations")
    scale = np.sqrt(points.shape[1]) / distance
    transform = np.eye(points.shape[1] + 1) * scale
    transform[:-1, -1] = -scale * center
    transform[-1, -1] = 1.0
    return _homogeneous((points - center) * scale), transform


def _null_vector(rows):
    _, singular, vectors = np.linalg.svd(rows, full_matrices=rows.shape[0] < rows.shape[1])
    rank_floor = singular[-1] if rows.shape[0] < rows.shape[1] else singular[-2]
    if rank_floor < 1e-10 * singular[0]:
        raise np.linalg.LinAlgError("Degenerate observations")
    return vectors[-1]


def _project(matrix, points):
    coordinates = points @ matrix.T
    with np.errstate(divide="ignore", invalid="ignore"):
        image = coordinates[:, :2] / coordinates[:, 2, None]
    return image, coordinates[:, 2]


def _ransac(count, sample_size, threshold, fit, errors, iterations):
    rng = np.random.default_rng(67)
    best_mask = np.zeros(count, dtype=bool)
    best_score = (0, -np.inf)
    best_model = None
    for _ in range(iterations):
        sample = rng.choice(count, sample_size, replace=False)
        try:
            model = fit(sample)
        except np.linalg.LinAlgError:
            continue
        error = errors(model)
        mask = error < threshold
        score = (np.count_nonzero(mask), -float(np.sum(error[mask])))
        if score > best_score:
            best_model, best_mask, best_score = model, mask, score
        if score[0] == count:
            break
    if best_model is None or best_score[0] < sample_size:
        return None, best_mask
    try:
        refined = fit(best_mask)
        error = errors(refined)
        mask = error < threshold
        if (np.count_nonzero(mask), -float(np.sum(error[mask]))) >= best_score:
            return refined, mask
    except np.linalg.LinAlgError:
        pass
    return best_model, best_mask


def _homography_rows(x, y):
    zeros = np.zeros_like(x)
    return np.stack((
        np.hstack((x, zeros, -y[:, :1] * x)),
        np.hstack((zeros, x, -y[:, 1:2] * x)),
    ), axis=1).reshape(len(x) * 2, -1)


def planar_mask(x, y):
    a = _homogeneous(x)

    def fit(sample):
        start, tx = _normalize(x[sample])
        end, ty = _normalize(y[sample])
        matrix = _null_vector(_homography_rows(start, end)).reshape(3, 3)
        return np.linalg.solve(ty, matrix @ tx)

    _, mask = _ransac(len(x), 4, 0.003, fit, lambda h: np.linalg.norm(_project(h, a)[0] - y, axis=1), 256)
    return mask


def triangulate(a, b, x, y):
    rows = np.array([x[0] * a[2] - a[0], x[1] * a[2] - a[1],
                     y[0] * b[2] - b[0], y[1] * b[2] - b[1]])
    return np.linalg.svd(rows)[2][-1]


def _cross_matrix(vector):
    x, y, z = vector
    return np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])


def _refine(pose, residual, cutoff, unit_translation=False):
    """Damped pose refinement with robust loss on observation residuals."""
    def move(current, step):
        delta = step[:3]
        axis = _cross_matrix(delta)
        angle = np.linalg.norm(delta)
        delta_rotation = (
            np.eye(3) + np.sinc(angle / np.pi) * axis
            + 0.5 * np.sinc(angle / (2 * np.pi)) ** 2 * (axis @ axis)
        )
        translation = current[:, 3] + step[3:]
        if unit_translation:
            translation /= np.linalg.norm(translation)
        return np.column_stack((delta_rotation @ current[:, :3], translation))

    steps = np.eye(6) * 1e-6
    damping = 1e-4
    for _ in range(35):
        base = residual(pose)
        weights = 1 / np.sqrt(1 + (base / cutoff) ** 2)
        jacobian = np.column_stack([(residual(move(pose, step)) - base) / 1e-6 for step in steps])
        weighted = jacobian * weights[:, None]
        step = np.linalg.solve(weighted.T @ weighted + damping * np.eye(6), -weighted.T @ (base * weights))
        if np.linalg.norm(step) < 1e-7:
            break
        proposal = move(pose, step)
        if np.log1p((residual(proposal) / cutoff) ** 2).sum() < np.log1p((base / cutoff) ** 2).sum():
            pose = proposal
            damping = max(1e-6, damping / 2)
        else:
            damping *= 4
    return pose


def relative_pose(x, y):
    a, b = _homogeneous(x), _homogeneous(y)

    def fit(sample):
        start, tx = _normalize(x[sample])
        end, ty = _normalize(y[sample])
        rows = (end[:, :, None] * start[:, None, :]).reshape(-1, 9)
        matrix = ty.T @ _null_vector(rows).reshape(3, 3) @ tx
        u, s, vh = np.linalg.svd(matrix)
        return u @ np.diag([s[0], s[1], 0.0]) @ vh

    def residual(matrix):
        ab, ba = a @ matrix.T, b @ matrix
        numerator = np.sum(b * ab, axis=1)
        denominator = np.sqrt(np.sum(ab[:, :2] ** 2 + ba[:, :2] ** 2, axis=1))
        return numerator / np.maximum(denominator, 1e-12)

    essential, mask = _ransac(len(a), 8, 0.003, fit, lambda matrix: np.abs(residual(matrix)), 1152)
    if essential is None:
        return None
    u, _, vh = np.linalg.svd(essential)
    if np.linalg.det(u) < 0:
        u[:, -1] *= -1
    if np.linalg.det(vh) < 0:
        vh[-1] *= -1
    quarter_turn = np.array([[0, -1, 0], [1, 0, 0], [0, 0, 1]])
    first = np.column_stack((np.eye(3), np.zeros(3)))
    poses = []
    for turn in (quarter_turn, quarter_turn.T):
        rotation = u @ turn @ vh
        for translation in (u[:, -1], -u[:, -1]):
            second = np.column_stack((rotation, translation))
            positive = np.zeros(len(a), dtype=bool)
            for i in np.flatnonzero(mask):
                point = triangulate(first, second, x[i], y[i])
                positive[i] = point[2] * point[3] > 0 and (second[2] @ point) * point[3] > 0
            poses.append((np.count_nonzero(positive), second, positive))
    _, pose, _ = max(poses, key=lambda candidate: candidate[0])
    def pose_residual(candidate):
        return residual(_cross_matrix(candidate[:, 3]) @ candidate[:, :3])

    pose = _refine(pose, pose_residual, 0.003, unit_translation=True)
    positive = np.zeros(len(a), dtype=bool)
    for i in np.flatnonzero(np.abs(pose_residual(pose)) < 0.004):
        point = triangulate(first, pose, x[i], y[i])
        positive[i] = point[2] * point[3] > 0 and (pose[2] @ point) * point[3] > 0
    return pose, positive


def metric_pose(world, image):
    coordinates = _homogeneous(world)

    def pose(sample):
        start, tx = _normalize(world[sample])
        end, ty = _normalize(image[sample])
        rows = _homography_rows(start, end)
        matrix = np.linalg.solve(ty, _null_vector(rows).reshape(3, 4) @ tx)
        if np.linalg.det(matrix[:, :3]) < 0:
            matrix *= -1
        u, scales, vh = np.linalg.svd(matrix[:, :3])
        return np.column_stack((u @ vh, matrix[:, 3] / np.mean(scales)))

    def errors(matrix):
        points, depths = _project(matrix, coordinates)
        return np.where(depths > 0, np.linalg.norm(points - image, axis=1), np.inf)

    result, mask = _ransac(len(world), 6, 0.025, pose, errors, 512)
    if result is None or np.count_nonzero(mask) < 12:
        return None

    def residual(candidate):
        points, depths = _project(candidate, coordinates[mask])
        return np.where(depths[:, None] > 0, (points - image[mask]).clip(-1, 1), 1).ravel()

    result = _refine(result, residual, 0.008)
    return result if np.count_nonzero(errors(result) < 0.008) >= 12 else None
