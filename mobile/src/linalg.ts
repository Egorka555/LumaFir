// Small dense linear algebra for the calibration solver: row-major number[][]
// matrices, a one-sided Jacobi SVD, Gaussian elimination and a seeded RNG.
// Sizes are tiny (at most a few hundred rows by 12 columns).

export type Matrix = number[][];
export type Vector = number[];

export class SolverError extends Error {}

export const zeros = (rows: number, cols: number): Matrix => Array.from({ length: rows }, () => Array(cols).fill(0));
export const eye = (n: number): Matrix => Array.from({ length: n }, (_, i) => Array.from({ length: n }, (_, j) => i === j ? 1 : 0));
export const transpose = (a: Matrix): Matrix => a[0].map((_, j) => a.map(row => row[j]));
export const dot = (a: Vector, b: Vector) => a.reduce((sum, value, i) => sum + value * b[i], 0);
export const norm = (a: Vector) => Math.sqrt(dot(a, a));
export const scale = (a: Vector, k: number) => a.map(value => value * k);
export const sub = (a: Vector, b: Vector) => a.map((value, i) => value - b[i]);

export function matmul(a: Matrix, b: Matrix): Matrix {
  const out = zeros(a.length, b[0].length);
  for (let i = 0; i < a.length; i++) {
    for (let k = 0; k < b.length; k++) {
      const v = a[i][k];
      if (v === 0) continue;
      for (let j = 0; j < b[0].length; j++) out[i][j] += v * b[k][j];
    }
  }
  return out;
}

export const matvec = (a: Matrix, x: Vector): Vector => a.map(row => dot(row, x));

export function det3(m: Matrix): number {
  return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
    - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
    + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

// Solve A X = B (A square) by Gaussian elimination with partial pivoting.
export function solve(a: Matrix, b: Matrix): Matrix {
  const n = a.length;
  const m = a.map((row, i) => [...row, ...b[i]]);
  const width = m[0].length;
  for (let col = 0; col < n; col++) {
    let pivot = col;
    for (let r = col + 1; r < n; r++) if (Math.abs(m[r][col]) > Math.abs(m[pivot][col])) pivot = r;
    if (Math.abs(m[pivot][col]) < 1e-300) throw new SolverError("singular matrix");
    [m[col], m[pivot]] = [m[pivot], m[col]];
    for (let r = 0; r < n; r++) {
      if (r === col) continue;
      const f = m[r][col] / m[col][col];
      if (f === 0) continue;
      for (let c = col; c < width; c++) m[r][c] -= f * m[col][c];
    }
  }
  return m.map((row, i) => row.slice(n).map(value => value / m[i][i]));
}

export const solveVector = (a: Matrix, b: Vector): Vector => solve(a, b.map(v => [v])).map(row => row[0]);

export interface Svd {
  u: Matrix; // m x k, k = min(m, n) columns (left singular vectors)
  s: Vector; // k singular values, descending
  vt: Matrix; // n x n rows are right singular vectors (full)
}

// One-sided Jacobi (Hestenes) SVD. Rows are padded with zeros up to n so the
// right singular basis V is always complete (numpy full_matrices for vh).
export function svd(input: Matrix): Svd {
  const m0 = input.length;
  const n = input[0].length;
  const m = Math.max(m0, n);
  const a = Array.from({ length: m }, (_, i) => i < m0 ? [...input[i]] : Array(n).fill(0));
  const v = eye(n);
  for (let sweep = 0; sweep < 80; sweep++) {
    let rotated = false;
    for (let p = 0; p < n - 1; p++) {
      for (let q = p + 1; q < n; q++) {
        let alpha = 0, beta = 0, gamma = 0;
        for (let i = 0; i < m; i++) {
          alpha += a[i][p] * a[i][p];
          beta += a[i][q] * a[i][q];
          gamma += a[i][p] * a[i][q];
        }
        if (gamma === 0 || Math.abs(gamma) <= 1e-15 * Math.sqrt(alpha * beta)) continue;
        rotated = true;
        const zeta = (beta - alpha) / (2 * gamma);
        const t = Math.sign(zeta || 1) / (Math.abs(zeta) + Math.sqrt(1 + zeta * zeta));
        const c = 1 / Math.sqrt(1 + t * t), s = c * t;
        for (let i = 0; i < m; i++) {
          const x = a[i][p], y = a[i][q];
          a[i][p] = c * x - s * y;
          a[i][q] = s * x + c * y;
        }
        for (let i = 0; i < n; i++) {
          const x = v[i][p], y = v[i][q];
          v[i][p] = c * x - s * y;
          v[i][q] = s * x + c * y;
        }
      }
    }
    if (!rotated) break;
  }
  const values = Array.from({ length: n }, (_, j) => Math.sqrt(a.reduce((sum, row) => sum + row[j] * row[j], 0)));
  const order = values.map((_, j) => j).sort((x, y) => values[y] - values[x]);
  const k = Math.min(m0, n);
  const s = order.map(j => values[j]);
  const vt = order.map(j => v.map(row => row[j]));
  const u = Array.from({ length: m0 }, (_, i) => order.slice(0, k).map(j => values[j] > 0 ? a[i][j] / values[j] : 0));
  return { u, s: s.slice(0, k), vt };
}

// Seeded generator (mulberry32) and sampling without replacement.
export function random(seed: number) {
  let state = seed >>> 0;
  const next = () => {
    state = (state + 0x6d2b79f5) >>> 0;
    let t = state;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
  const choice = (count: number, size: number): number[] => {
    const pool = Array.from({ length: count }, (_, i) => i);
    for (let i = 0; i < size; i++) {
      const j = i + Math.floor(next() * (count - i));
      [pool[i], pool[j]] = [pool[j], pool[i]];
    }
    return pool.slice(0, size);
  };
  return { next, choice };
}

export function median(values: number[]): number {
  const sorted = [...values].sort((a, b) => a - b);
  const mid = sorted.length >> 1;
  return sorted.length % 2 ? sorted[mid] : (sorted[mid - 1] + sorted[mid]) / 2;
}

// Python's round(): halves go to the even neighbour.
export function roundHalfEven(value: number): number {
  const floor = Math.floor(value);
  const diff = value - floor;
  if (diff > 0.5) return floor + 1;
  if (diff < 0.5) return floor;
  return floor % 2 === 0 ? floor : floor + 1;
}
