// Port of the Home Assistant calibration math (custom_components/
// gyvertwink_custom: calibration_solver.py NumPy path, calibration_geometry.py,
// calibration_maps.py and spatial_map.py) so the phone builds maps itself.
// Thresholds, iteration counts and data formats are the same; only the RANSAC
// random sequence differs from NumPy's.

import {
  SolverError, det3, dot, eye, matmul, matvec, median, norm, random, roundHalfEven, solve, solveVector, sub, svd,
  transpose, type Matrix, type Vector,
} from "./linalg.ts";

export { SolverError };

export const VIEWS = ["left", "front", "right"] as const;
export type View = typeof VIEWS[number];

export interface CapturePoint { x: number; y: number; confidence: number }

export interface Capture {
  format: "gyvertwink-capture-v1";
  view: View | "2d";
  led_count: number;
  camera: { width: number; height: number; long_side_fov?: number };
  points: (CapturePoint | null)[];
  created: string;
}

export interface MapPoint { x: number; y: number; z?: number; source: "measured" | "estimated"; confidence: number }

export interface Map2d {
  format: "gyvertwink-map-2d-v1";
  led_count: number;
  points: MapPoint[];
  measured: number;
  estimated: number;
  camera: Capture["camera"];
  created: string;
}

export interface Map3d {
  format: "gyvertwink-map-3d-v1";
  led_count: number;
  points: MapPoint[];
  measured: number;
  estimated: number;
  pitch_cm: number;
  units: "relative" | "approximate_cm";
  median_normalized_reprojection_error: number;
  assumed_camera_fov: View[];
  created: string;
}

// ---------- calibration_solver.py ----------

type Pose = Matrix; // 3 x 4 [R | t]

const homogeneous = (points: Vector[]): Vector[] => points.map(p => [...p, 1]);

function normalize(points: Vector[]): [Vector[], Matrix] {
  const d = points[0].length;
  const center = Array.from({ length: d }, (_, k) => points.reduce((s, p) => s + p[k], 0) / points.length);
  const distance = points.reduce((s, p) => s + norm(sub(p, center)), 0) / points.length;
  if (distance < 1e-10) throw new SolverError("Coincident observations");
  const k = Math.sqrt(d) / distance;
  const transform = eye(d + 1).map(row => row.map(v => v * k));
  for (let i = 0; i < d; i++) transform[i][d] = -k * center[i];
  transform[d][d] = 1;
  return [homogeneous(points.map(p => p.map((v, i) => (v - center[i]) * k))), transform];
}

function nullVector(rows: Matrix): Vector {
  const { s, vt } = svd(rows);
  const m = rows.length, n = rows[0].length;
  const floor = m < n ? s[m - 1] : s[n - 2];
  if (floor < 1e-10 * s[0]) throw new SolverError("Degenerate observations");
  return vt[n - 1];
}

function project(matrix: Matrix, points: Vector[]): [Vector[], Vector] {
  const image: Vector[] = [], depths: Vector = [];
  for (const p of points) {
    const c = matvec(matrix, p);
    image.push([c[0] / c[2], c[1] / c[2]]);
    depths.push(c[2]);
  }
  return [image, depths];
}

const reshape = (v: Vector, rows: number, cols: number): Matrix => Array.from({ length: rows }, (_, i) => v.slice(i * cols, i * cols + cols));
const pick = <T>(items: T[], index: number[]) => index.map(i => items[i]);
const maskIndex = (mask: boolean[]) => mask.flatMap((ok, i) => ok ? [i] : []);
const count = (mask: boolean[]) => mask.reduce((n, ok) => n + (ok ? 1 : 0), 0);
const better = (a: [number, number], b: [number, number]) => a[0] > b[0] || (a[0] === b[0] && a[1] > b[1]);

function ransac<M>(total: number, sampleSize: number, threshold: number, fit: (index: number[]) => M,
  errors: (model: M) => Vector, iterations: number): [M | null, boolean[]] {
  const rng = random(67);
  let bestMask: boolean[] = Array(total).fill(false);
  let bestScore: [number, number] = [0, -Infinity];
  let bestModel: M | null = null;
  const score = (error: Vector, mask: boolean[]): [number, number] =>
    [count(mask), -error.reduce((s, e, i) => s + (mask[i] ? e : 0), 0)];
  for (let it = 0; it < iterations; it++) {
    let model: M;
    try {
      model = fit(rng.choice(total, sampleSize));
    } catch (error) {
      if (error instanceof SolverError) continue;
      throw error;
    }
    const error = errors(model);
    const mask = error.map(e => e < threshold);
    const current = score(error, mask);
    if (better(current, bestScore)) [bestModel, bestMask, bestScore] = [model, mask, current];
    if (current[0] === total) break;
  }
  if (bestModel === null || bestScore[0] < sampleSize) return [null, bestMask];
  try {
    const refined = fit(maskIndex(bestMask));
    const error = errors(refined);
    const mask = error.map(e => e < threshold);
    const current = score(error, mask);
    if (better(current, bestScore) || (current[0] === bestScore[0] && current[1] === bestScore[1])) return [refined, mask];
  } catch (error) {
    if (!(error instanceof SolverError)) throw error;
  }
  return [bestModel, bestMask];
}

function homographyRows(x: Vector[], y: Vector[]): Matrix {
  const rows: Matrix = [];
  x.forEach((p, i) => {
    const zero = p.map(() => 0);
    rows.push([...p, ...zero, ...p.map(v => -y[i][0] * v)]);
    rows.push([...zero, ...p, ...p.map(v => -y[i][1] * v)]);
  });
  return rows;
}

export function planarMask(x: Vector[], y: Vector[]): boolean[] {
  const a = homogeneous(x);
  const fit = (sample: number[]) => {
    const [start, tx] = normalize(pick(x, sample));
    const [end, ty] = normalize(pick(y, sample));
    const matrix = reshape(nullVector(homographyRows(start, end)), 3, 3);
    return solve(ty, matmul(matrix, tx));
  };
  const errors = (h: Matrix) => project(h, a)[0].map((p, i) => norm(sub(p, y[i])));
  return ransac(x.length, 4, 0.003, fit, errors, 256)[1];
}

export function triangulate(a: Pose, b: Pose, x: Vector, y: Vector): Vector {
  const row = (k: number, p: Pose, j: number) => p[2].map((v, c) => k * v - p[j][c]);
  return svd([row(x[0], a, 0), row(x[1], a, 1), row(y[0], b, 0), row(y[1], b, 1)]).vt[3];
}

const cross = ([x, y, z]: Vector): Matrix => [[0, -z, y], [z, 0, -x], [-y, x, 0]];
const sinc = (v: number) => v === 0 ? 1 : Math.sin(Math.PI * v) / (Math.PI * v);
const rotationOf = (p: Pose): Matrix => p.map(row => row.slice(0, 3));
const translationOf = (p: Pose): Vector => p.map(row => row[3]);
const withTranslation = (r: Matrix, t: Vector): Pose => r.map((row, i) => [...row, t[i]]);

// Damped pose refinement with robust loss on observation residuals.
function refine(pose: Pose, residual: (p: Pose) => Vector, cutoff: number, unitTranslation = false): Pose {
  const move = (current: Pose, step: Vector): Pose => {
    const delta = step.slice(0, 3);
    const axis = cross(delta);
    const angle = norm(delta);
    const axis2 = matmul(axis, axis);
    const a = sinc(angle / Math.PI), b = 0.5 * sinc(angle / (2 * Math.PI)) ** 2;
    const dr = eye(3).map((row, i) => row.map((v, j) => v + a * axis[i][j] + b * axis2[i][j]));
    let t = translationOf(current).map((v, i) => v + step[3 + i]);
    if (unitTranslation) { const l = norm(t); t = t.map(v => v / l); }
    return withTranslation(matmul(dr, rotationOf(current)), t);
  };
  const cost = (r: Vector) => r.reduce((s, v) => s + Math.log1p((v / cutoff) ** 2), 0);
  let damping = 1e-4;
  for (let it = 0; it < 35; it++) {
    const base = residual(pose);
    const weights = base.map(v => 1 / Math.sqrt(1 + (v / cutoff) ** 2));
    const columns = Array.from({ length: 6 }, (_, k) => {
      const step = Array(6).fill(0); step[k] = 1e-6;
      return residual(move(pose, step)).map((v, i) => (v - base[i]) / 1e-6 * weights[i]);
    });
    const normal = columns.map(ci => columns.map(cj => dot(ci, cj)));
    for (let k = 0; k < 6; k++) normal[k][k] += damping;
    const rhs = columns.map(ci => -ci.reduce((s, v, i) => s + v * base[i] * weights[i], 0));
    const step = solveVector(normal, rhs);
    if (norm(step) < 1e-7) break;
    const proposal = move(pose, step);
    if (cost(residual(proposal)) < cost(base)) {
      pose = proposal;
      damping = Math.max(1e-6, damping / 2);
    } else {
      damping *= 4;
    }
  }
  return pose;
}

// 3x3 SVD with a complete left basis: when the last singular value is zero
// (an essential matrix), Jacobi leaves that column of U undefined, so it is
// completed as u0 x u1, the orthonormal choice LAPACK would also give up to sign.
function svd3(m: Matrix) {
  const { u, s, vt } = svd(m);
  if (s[2] <= 1e-9 * s[0]) {
    const c0 = u.map(row => row[0]), c1 = u.map(row => row[1]);
    const c2 = [c0[1] * c1[2] - c0[2] * c1[1], c0[2] * c1[0] - c0[0] * c1[2], c0[0] * c1[1] - c0[1] * c1[0]];
    u.forEach((row, i) => { row[2] = c2[i]; });
  }
  return { u, s, vt };
}

export function relativePose(x: Vector[], y: Vector[]): [Pose, boolean[]] | null {
  const a = homogeneous(x), b = homogeneous(y);
  const fit = (sample: number[]) => {
    const [start, tx] = normalize(pick(x, sample));
    const [end, ty] = normalize(pick(y, sample));
    const rows = start.map((s, i) => end[i].flatMap(e => s.map(v => e * v)));
    const matrix = matmul(matmul(transpose(ty), reshape(nullVector(rows), 3, 3)), tx);
    const { u, s, vt } = svd3(matrix);
    return matmul(matmul(u, [[s[0], 0, 0], [0, s[1], 0], [0, 0, 0]]), vt);
  };
  const residual = (matrix: Matrix): Vector => a.map((p, i) => {
    const ab = matvec(matrix, p);
    const ba = matvec(transpose(matrix), b[i]);
    const denominator = Math.sqrt(ab[0] ** 2 + ab[1] ** 2 + ba[0] ** 2 + ba[1] ** 2);
    return dot(b[i], ab) / Math.max(denominator, 1e-12);
  });
  const [essential, mask] = ransac(a.length, 8, 0.003, fit, m => residual(m).map(Math.abs), 1152);
  if (!essential) return null;
  const { u, vt } = svd3(essential);
  if (det3(u) < 0) for (const row of u) row[2] *= -1;
  if (det3(vt) < 0) vt[2] = vt[2].map(v => -v);
  const quarter = [[0, -1, 0], [1, 0, 0], [0, 0, 1]];
  const first = withTranslation(eye(3), [0, 0, 0]);
  const third = u.map(row => row[2]);
  const inFront = (second: Pose, i: number) => {
    const point = triangulate(first, second, x[i], y[i]);
    return point[2] * point[3] > 0 && dot(second[2], point) * point[3] > 0;
  };
  let best: [number, Pose] | null = null;
  for (const turn of [quarter, transpose(quarter)]) {
    const rotation = matmul(matmul(u, turn), vt);
    for (const translation of [third, third.map(v => -v)]) {
      const second = withTranslation(rotation, translation);
      const positive = mask.map((ok, i) => ok && inFront(second, i));
      if (!best || count(positive) > best[0]) best = [count(positive), second];
    }
  }
  const poseResidual = (candidate: Pose) => residual(matmul(cross(translationOf(candidate)), rotationOf(candidate)));
  const pose = refine(best![1], poseResidual, 0.003, true);
  const final = poseResidual(pose);
  return [pose, final.map((r, i) => Math.abs(r) < 0.004 && inFront(pose, i))];
}

export function metricPose(world: Vector[], image: Vector[]): Pose | null {
  const coordinates = homogeneous(world);
  const fit = (sample: number[]): Pose => {
    const [start, tx] = normalize(pick(world, sample));
    const [end, ty] = normalize(pick(image, sample));
    let matrix = solve(ty, matmul(reshape(nullVector(homographyRows(start, end)), 3, 4), tx));
    if (det3(rotationOf(matrix)) < 0) matrix = matrix.map(row => row.map(v => -v));
    const { u, s, vt } = svd3(rotationOf(matrix));
    const mean = (s[0] + s[1] + s[2]) / 3;
    return withTranslation(matmul(u, vt), translationOf(matrix).map(v => v / mean));
  };
  const errors = (matrix: Pose): Vector => {
    const [points, depths] = project(matrix, coordinates);
    return points.map((p, i) => depths[i] > 0 ? norm(sub(p, image[i])) : Infinity);
  };
  const [result, mask] = ransac(world.length, 6, 0.025, fit, errors, 512);
  if (!result || count(mask) < 12) return null;
  const chosen = maskIndex(mask);
  const residual = (candidate: Pose): Vector => {
    const [points, depths] = project(candidate, pick(coordinates, chosen));
    return points.flatMap((p, k) => depths[k] > 0
      ? sub(p, image[chosen[k]]).map(v => Math.max(-1, Math.min(1, v))) : [1, 1]);
  };
  const refined = refine(result, residual, 0.008);
  return count(errors(refined).map(e => e < 0.008)) >= 12 ? refined : null;
}

// ---------- calibration_geometry.py ----------

const MIN_OVERLAP = 12;
const MIN_ANGLE = 1.5 * Math.PI / 180;
const MAX_ERROR = 0.010;

type Observations = Map<number, [Vector, number]>;

function observations(capture: Capture): Observations {
  const { width, height } = capture.camera;
  const focal = Math.max(width, height) / (2 * Math.tan((capture.camera.long_side_fov ?? 70) * Math.PI / 360));
  const out: Observations = new Map();
  capture.points.forEach((p, i) => {
    if (p && p.confidence >= 0.15) out.set(i, [[(p.x - 0.5) * width / focal, (p.y - 0.5) * height / focal], p.confidence]);
  });
  return out;
}

function triangulatePoint(a: Pose, b: Pose, x: Vector, y: Vector): Vector | null {
  const q = triangulate(a, b, x, y);
  if (Math.abs(q[3]) < 1e-8) return null;
  const point = q.slice(0, 3).map(v => v / q[3]);
  return point.every(Number.isFinite) ? point : null;
}

function angle(a: Pose, b: Pose, x: Vector, y: Vector): number {
  const ray1 = matvec(transpose(rotationOf(a)), [...x, 1]);
  const ray2 = matvec(transpose(rotationOf(b)), [...y, 1]);
  const cosine = dot(ray1, ray2) / (norm(ray1) * norm(ray2));
  return Math.acos(Math.max(-1, Math.min(1, cosine)));
}

function reprojection(p: Pose, coordinate: Vector, point: Vector): number {
  const camera = matvec(rotationOf(p), point).map((v, i) => v + p[i][3]);
  return camera[2] > 0 ? norm([camera[0] / camera[2] - coordinate[0], camera[1] / camera[2] - coordinate[1]]) : Infinity;
}

function relative(x: Vector[], y: Vector[]) {
  if (count(planarMask(x, y)) >= 0.92 * x.length) return null;
  return relativePose(x, y);
}

const common = (a: Map<number, unknown>, b: Map<number, unknown>) => [...a.keys()].filter(k => b.has(k)).sort((p, q) => p - q);
const origin = (): Pose => withTranslation(eye(3), [0, 0, 0]);

function basePair(front: Observations, side: Observations): [Pose, Map<number, Vector>] | null {
  const same = common(front, side);
  if (same.length < MIN_OVERLAP) return null;
  const x = same.map(i => front.get(i)![0]), y = same.map(i => side.get(i)![0]);
  const pose = relative(x, y);
  if (!pose) return null;
  const [second, positive] = pose;
  const first = origin();
  const cloud = new Map<number, Vector>();
  same.forEach((i, k) => {
    if (!positive[k] || angle(first, second, x[k], y[k]) < MIN_ANGLE) return;
    const point = triangulatePoint(first, second, x[k], y[k]);
    if (point && Math.max(reprojection(first, x[k], point), reprojection(second, y[k], point)) <= MAX_ERROR) cloud.set(i, point);
  });
  return cloud.size >= MIN_OVERLAP ? [second, cloud] : null;
}

function thirdPose(cloud: Map<number, Vector>, third: Observations): Pose | null {
  const same = common(cloud, third);
  if (same.length < MIN_OVERLAP) return null;
  return metricPose(same.map(i => cloud.get(i)!), same.map(i => third.get(i)![0]));
}

function solvePoses(obs: Record<View, Observations>): Record<View, Pose> {
  let best: [number, Record<View, Pose>] | null = null;
  for (const [side, remaining] of [["left", "right"], ["right", "left"]] as const) {
    const pair = basePair(obs.front, obs[side]);
    if (!pair) continue;
    const [projection, cloud] = pair;
    const third = thirdPose(cloud, obs[remaining]);
    if (third && (!best || cloud.size > best[0])) {
      best = [cloud.size, { front: origin(), [side]: projection, [remaining]: third } as Record<View, Pose>];
    }
  }
  if (!best) throw new SolverError("calib.errGeometry");
  return best[1];
}

function point3d(index: number, obs: Record<View, Observations>, poses: Record<View, Pose>): [number, MapPoint] | null {
  const visible = VIEWS.filter(view => obs[view].has(index));
  let best: [number, MapPoint] | null = null;
  for (let i = 0; i < visible.length; i++) {
    for (let j = i + 1; j < visible.length; j++) {
      const [x, ca] = obs[visible[i]].get(index)!;
      const [y, cb] = obs[visible[j]].get(index)!;
      if (angle(poses[visible[i]], poses[visible[j]], x, y) < MIN_ANGLE) continue;
      const point = triangulatePoint(poses[visible[i]], poses[visible[j]], x, y);
      if (!point) continue;
      const error = Math.max(...visible.map(view => reprojection(poses[view], obs[view].get(index)![0], point)));
      if (error <= MAX_ERROR && (!best || error < best[0])) {
        best = [error, { x: point[0], y: point[1], z: point[2], source: "measured",
          confidence: Math.min(ca, cb) * (1 - 0.5 * error / MAX_ERROR) }];
      }
    }
  }
  return best;
}

export function reconstruct(captures: Partial<Record<View, Capture>>, pitchCm: number): Map3d {
  if (!VIEWS.every(view => captures[view])) throw new SolverError("calib.errViews");
  const counts = new Set(VIEWS.map(view => captures[view]!.led_count));
  if (counts.size !== 1) throw new SolverError("calib.errCount");
  const total = [...counts][0];
  const obs = Object.fromEntries(VIEWS.map(view => [view, observations(captures[view]!)])) as Record<View, Observations>;
  const poses = solvePoses(obs);
  const fits = Array.from({ length: total }, (_, i) => point3d(i, obs, poses));
  const points = fits.map(fit => fit ? fit[1] : null);
  const errors = fits.flatMap(fit => fit ? [fit[0]] : []);
  if (errors.length < MIN_OVERLAP) throw new SolverError("calib.errTriangulation");
  const steps: number[] = [];
  for (let i = 1; i < points.length; i++) {
    const a = points[i - 1], b = points[i];
    if (a && b) steps.push(Math.hypot(a.x - b.x, a.y - b.y, a.z! - b.z!));
  }
  const step = steps.length >= 6 ? median(steps) : 0;
  const hasScale = step > 1e-7;
  const factor = hasScale ? pitchCm / step : 1;
  const result = fillMissing(points, ["x", "y", "z"]).map(p => ({
    ...p, x: round5(p.x * factor), y: round5(p.y * factor), z: round5(p.z! * factor),
  }));
  return {
    format: "gyvertwink-map-3d-v1", led_count: total, points: result,
    measured: errors.length, estimated: total - errors.length, pitch_cm: pitchCm,
    units: hasScale ? "approximate_cm" : "relative",
    median_normalized_reprojection_error: median(errors),
    assumed_camera_fov: VIEWS.filter(view => captures[view]!.camera.long_side_fov === undefined),
    created: new Date().toISOString(),
  };
}

const round5 = (v: number) => Math.round(v * 1e5) / 1e5;

// ---------- calibration_maps.py ----------

export function fillMissing(points: (MapPoint | CapturePoint | null)[], axes: ("x" | "y" | "z")[]): MapPoint[] {
  const measured = points.flatMap((p, i) => p ? [i] : []);
  if (!measured.length) throw new SolverError("errors.noLeds");
  return points.map((point, index) => {
    if (point) return { ...point, source: "measured" } as MapPoint;
    let right = measured.findIndex(i => i >= index);
    if (right === -1) right = measured.length;
    let first: MapPoint | CapturePoint, last: MapPoint | CapturePoint, fraction: number, distance: number;
    if (right === 0 || right === measured.length) {
      const nearest = right === 0 ? measured[0] : measured[measured.length - 1];
      first = last = points[nearest]!;
      fraction = 0;
      distance = Math.abs(nearest - index);
    } else {
      const a = measured[right - 1], b = measured[right];
      first = points[a]!; last = points[b]!;
      fraction = (index - a) / (b - a);
      distance = Math.min(index - a, b - index);
    }
    const out: Record<string, number | string> = {};
    for (const axis of axes) {
      const from = (first as unknown as Record<string, number>)[axis], to = (last as unknown as Record<string, number>)[axis];
      out[axis] = from + (to - from) * fraction;
    }
    out.source = "estimated";
    out.confidence = Math.round(Math.min(first.confidence, last.confidence) * 0.45 / Math.sqrt(distance) * 1e4) / 1e4;
    return out as unknown as MapPoint;
  });
}

export function map2d(capture: Capture): Map2d {
  const points = fillMissing(capture.points, ["x", "y"]);
  const measured = points.filter(p => p.source === "measured").length;
  return {
    format: "gyvertwink-map-2d-v1", led_count: capture.led_count, points, measured,
    estimated: points.length - measured, camera: capture.camera, created: capture.created,
  };
}

// ---------- spatial_map.py ----------

export function packMap(map: Map2d | Map3d): { dimensions: number; points: string } {
  const dims = map.format === "gyvertwink-map-3d-v1" ? 3 : 2;
  const coordinates = dims === 3
    ? map.points.map(p => [p.x, p.y, p.z!])
    : map.points.map(p => [p.x * (map as Map2d).camera.width, p.y * (map as Map2d).camera.height]);
  if (!coordinates.every(c => c.every(Number.isFinite))) throw new SolverError("calib.errMap");
  const bounds = Array.from({ length: dims }, (_, k) => {
    const values = coordinates.map(c => c[k]);
    return [Math.min(...values), Math.max(...values)];
  });
  const span = Math.max(...bounds.map(([low, high]) => high - low));
  if (span <= 0) throw new SolverError("calib.errMap");
  const centers = bounds.map(([low, high]) => (low + high) / 2);
  const bytes = coordinates.flatMap(c => c.map((v, k) => Math.max(0, Math.min(255, roundHalfEven(127.5 + (v - centers[k]) * 255 / span)))));
  return { dimensions: dims, points: bytes.map(b => b.toString(16).padStart(2, "0")).join("") };
}
