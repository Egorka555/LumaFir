import assert from "node:assert/strict";
import test from "node:test";
import { matmul, random, roundHalfEven, svd, transpose } from "../src/linalg.ts";
import { SolverError, VIEWS, fillMissing, map2d, packMap, reconstruct, type Capture, type View } from "../src/solver.ts";

test("SVD reconstructs a matrix and finds its null vector", () => {
  const a = [[2, 0, 1, 3], [1, 4, 0, 1], [0, 1, 5, 2]];
  const { u, s, vt } = svd(a);
  const sigma = s.map((v, i) => s.map((_, j) => i === j ? v : 0).concat(0));
  const back = matmul(matmul(u, sigma), vt);
  back.forEach((row, i) => row.forEach((v, j) => assert.ok(Math.abs(v - a[i][j]) < 1e-9)));
  const nullRow = vt[3];
  a.forEach(row => assert.ok(Math.abs(row.reduce((t, v, j) => t + v * nullRow[j], 0)) < 1e-9));
  const ortho = matmul(vt, transpose(vt));
  ortho.forEach((row, i) => row.forEach((v, j) => assert.ok(Math.abs(v - (i === j ? 1 : 0)) < 1e-9)));
  assert.deepEqual(s.length, 3);
});

test("Python rounding of halves", () => {
  assert.equal(roundHalfEven(127.5), 128);
  assert.equal(roundHalfEven(126.5), 126);
  assert.equal(roundHalfEven(3.2), 3);
});

// Same scene as tests/calibration.py synthetic_views.
function synthetic(planar = false) {
  const rng = random(4);
  const gauss = () => Math.sqrt(-2 * Math.log(1 - rng.next())) * Math.cos(2 * Math.PI * rng.next());
  const uniform = (a: number, b: number) => a + (b - a) * rng.next();
  const total = 85;
  const world = Array.from({ length: total }, () => [uniform(-1, 1), uniform(-1.5, 1.5), planar ? 6 : uniform(5.2, 7.5)]);
  const views = {} as Record<View, Capture>;
  VIEWS.forEach((view, k) => {
    const offset = [-1.2, 0, 1.1][k];
    views[view] = {
      format: "gyvertwink-capture-v1", view, led_count: total, created: new Date().toISOString(),
      camera: { width: 1200, height: 900, long_side_fov: 70 },
      points: world.map(([x, y, z], i) => [10, 11, 40].includes(i) ? null : {
        x: ((x - offset) / z + gauss() * 0.00015) * 0.714 + 0.5,
        y: (y / z + gauss() * 0.00015) * 0.952 + 0.5,
        confidence: 0.9,
      }),
    };
  });
  return { world, views };
}

const correlation = (a: number[], b: number[]) => {
  const ma = a.reduce((s, v) => s + v, 0) / a.length, mb = b.reduce((s, v) => s + v, 0) / b.length;
  const cov = a.reduce((s, v, i) => s + (v - ma) * (b[i] - mb), 0);
  return cov / Math.sqrt(a.reduce((s, v) => s + (v - ma) ** 2, 0) * b.reduce((s, v) => s + (v - mb) ** 2, 0));
};

test("three views rebuild depth", () => {
  const { world, views } = synthetic();
  const model = reconstruct(views, 5);
  assert.ok(model.measured >= 70, `measured ${model.measured}`);
  assert.equal(model.led_count, world.length);
  assert.equal(model.units, "approximate_cm");
  assert.equal(model.points[10].source, "estimated");
  const measured = model.points.flatMap((p, i) => p.source === "measured" ? [i] : []);
  const r = correlation(measured.map(i => model.points[i].z!), measured.map(i => world[i][2]));
  assert.ok(r > 0.85, `depth correlation ${r}`);
  assert.ok(model.median_normalized_reprojection_error < 0.008);
  assert.deepEqual(model.assumed_camera_fov, []);
  const packed = packMap(model);
  assert.equal(packed.dimensions, 3);
  assert.equal(packed.points.length, world.length * 3 * 2);
});

test("flat or missing views are refused", () => {
  assert.throws(() => reconstruct(synthetic(true).views, 5), SolverError);
  assert.throws(() => reconstruct({ front: synthetic().views.front }, 5), SolverError);
});

test("2D map fills gaps and packs to the controller format", () => {
  const capture: Capture = {
    format: "gyvertwink-capture-v1", view: "2d", led_count: 3, created: "2026-12-13T00:00:00Z",
    camera: { width: 100, height: 100 },
    points: [{ x: 0.1, y: 0.2, confidence: 1 }, null, { x: 0.5, y: 0.6, confidence: 0.8 }],
  };
  const map = map2d(capture);
  assert.equal(map.points[1].source, "estimated");
  assert.ok(Math.abs(map.points[1].x - 0.3) < 1e-12);
  assert.equal(map.points[1].confidence, 0.36);
  assert.deepEqual(packMap(map), { dimensions: 2, points: "00008080ffff" });
  assert.throws(() => fillMissing([null], ["x"]), SolverError);
});
