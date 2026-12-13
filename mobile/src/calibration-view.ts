// Camera calibration, as in the Studio calibration card: the controller lights
// one LED at a time and the phone finds it in the camera frame. Views and maps
// are kept on the phone per device; 3D is solved on the phone (solver.ts).
// Before the first map is sent, the controller's current map is saved here
// so it can be put back.

import { ApiError, type LumaFirApi } from "./api.ts";
import { errorText, type Translate } from "./i18n.ts";
import { SolverError, VIEWS, map2d, packMap, reconstruct, type Capture, type Map2d, type Map3d, type View } from "./solver.ts";
import { $, escape } from "./ui.ts";

interface Grid { map: Float32Array; gx: number; gy: number }
interface Vision {
  FrameSampler: new () => unknown;
  averageFrames(video: HTMLVideoElement, sampler: unknown, n: number): Promise<Grid | null>;
  detect(current: Grid, base: Grid, threshold: number): { x: number; y: number; peak: number } | null;
  findDoubtful(points: ({ x: number; y: number } | null)[]): number[];
  sleep(ms: number): Promise<void>;
}

export interface CalibrationBundle {
  format: "gyvertwink-calibration-bundle-v1";
  captures: Partial<Record<View, Capture>>;
  capture_2d?: Capture;
  map_2d?: Map2d;
  map_3d?: Map3d;
  map_3d_views?: Record<View, string>;
  // Phone only: the controller's map as it was before the app first changed it.
  previous_map?: { dimensions: number; points: string; saved: string };
}

const key = (deviceId: string) => `lumafir.calibration.${deviceId}`;

export function loadBundle(deviceId: string): CalibrationBundle {
  try {
    const data = JSON.parse(localStorage.getItem(key(deviceId)) || "null");
    if (data?.format === "gyvertwink-calibration-bundle-v1") return { captures: {}, ...data };
  } catch { /* start fresh */ }
  return { format: "gyvertwink-calibration-bundle-v1", captures: {} };
}

const saveBundle = (deviceId: string, bundle: CalibrationBundle) => localStorage.setItem(key(deviceId), JSON.stringify(bundle));

type Choice = "2d" | View;

export interface CalibrationContext {
  t: Translate;
  api: LumaFirApi;
  deviceId: string;
  studio(file: string): string;
  onClose(): void;
}

export function openCalibration(sheet: HTMLElement, ctx: CalibrationContext) {
  const { t, api } = ctx;
  let bundle = loadBundle(ctx.deviceId);
  let view: Choice = "2d";
  let stream: MediaStream | null = null;
  let busy = false;
  let aborted = false;
  let vision: Vision | null = null;
  let sampler: unknown = null;
  let pitch = 5;
  let closeAfterScan = false;

  const label = (choice: Choice) => (choice === "2d" ? "2D · " : "3D · ") + t("calibration." + (choice === "2d" ? "front" : choice));
  const captured = (choice: Choice) => choice === "2d" ? Boolean(bundle.capture_2d) : Boolean(bundle.captures[choice]);
  const stale = () => Boolean(bundle.map_3d && bundle.map_3d_views &&
    VIEWS.some(v => bundle.captures[v]?.created !== bundle.map_3d_views![v]));
  const counts = (map: { measured: number; estimated: number; led_count: number }) =>
    t("calibration.measured", { measured: map.measured, total: map.led_count, estimated: map.estimated });

  const status = (text: string) => { const node = sheet.querySelector("#calStatus"); if (node) node.textContent = text; };
  const problem = (error: unknown) => error instanceof SolverError ? t(error.message)
    : error instanceof DOMException && error.name === "NotAllowedError" ? t("calib.cameraDenied")
    : errorText(error, t);

  function close() {
    if (busy) { aborted = true; closeAfterScan = true; return; }
    stream?.getTracks().forEach(track => track.stop());
    sheet.hidden = true;
    sheet.innerHTML = "";
    ctx.onClose();
  }

  function render() {
    const lines: string[] = [];
    if (bundle.map_2d) lines.push(`2D: ${counts(bundle.map_2d)}`);
    const views = VIEWS.filter(v => bundle.captures[v]);
    if (views.length) lines.push(`${t("calibration.views")}: ${views.map(v => t("calibration." + v)).join(", ")}`);
    if (bundle.map_3d) {
      const m = bundle.map_3d;
      let line = `3D: ${counts(m)}`;
      if (m.assumed_camera_fov.length) line += ", " + t("calibration.assumed");
      if (m.units === "relative") line += ", " + t("calibration.relative");
      if (stale()) line += ", " + t("calibration.stale");
      lines.push(line);
    }
    sheet.hidden = false;
    sheet.innerHTML = `
      <div class="sheet-body calibration" role="dialog" aria-modal="true" aria-labelledby="calTitle">
        <header><h2 id="calTitle">${escape(t("calibration.title"))}</h2>
          <button class="ghost" id="closeSheet" aria-label="${escape(t("sheet.close"))}">✕</button></header>
        <p class="muted small">${escape(t("calibration.instructions"))}</p>
        <div class="segmented four" role="group" aria-label="${escape(t("calibration.view.name"))}">
          ${(["2d", ...VIEWS] as Choice[]).map(choice => `<button data-view="${choice}" aria-pressed="${choice === view}"
            ${busy ? "disabled" : ""}>${escape(choice === "2d" ? "2D" : t("calibration." + choice))}${captured(choice) ? " ✓" : ""}</button>`).join("")}
        </div>
        <p class="small">${escape(label(view))}</p>
        <video id="calVideo" playsinline muted ${stream ? "" : "hidden"}></video>
        <progress id="calProgress" hidden></progress>
        <p id="calStatus" class="status" role="status"></p>
        <div class="button-row">
          <button id="camera" ${busy ? "disabled" : ""}>${escape(t("calibration.camera.name"))}</button>
          <button id="scan" class="primary" ${!stream || busy ? "disabled" : ""}>${escape(t("calibration.scan.name"))}</button>
          <button id="stop" ${busy ? "" : "disabled"}>${escape(t("calibration.stop.name"))}</button>
        </div>
        <h3 class="group">${escape(t("calib.maps"))}</h3>
        <p class="small">${lines.length ? lines.map(escape).join("<br>") : escape(t("calib.noMaps"))}</p>
        <label class="field">${escape(t("calibration.pitch.name"))}
          <input id="pitch" type="number" min="0.5" max="100" step="0.5" value="${pitch}" ${busy ? "disabled" : ""}></label>
        <div class="button-row stack-buttons">
          <button id="build" ${busy || views.length < 3 ? "disabled" : ""}>${escape(t("calibration.build.name"))}</button>
          <button id="apply2d" ${busy || !bundle.map_2d ? "disabled" : ""}>${escape(t("calibration.apply-2d.name"))}</button>
          <button id="apply3d" class="accent" ${busy || !bundle.map_3d ? "disabled" : ""}>${escape(t("calibration.apply-3d.name"))}</button>
          ${bundle.previous_map ? `<button id="restoreMap" ${busy ? "disabled" : ""}>${escape(t("calib.restore"))}</button>` : ""}
        </div>
        ${bundle.previous_map ? `<p class="muted small">${escape(t("calib.backupNote", { date: new Date(bundle.previous_map.saved).toLocaleString() }))}</p>` : ""}
      </div>`;
    const video = $(sheet, "#calVideo") as HTMLVideoElement;
    if (stream) { video.srcObject = stream; void video.play().catch(() => {}); }
    $(sheet, "#closeSheet").onclick = close;
    for (const button of sheet.querySelectorAll<HTMLElement>("[data-view]")) {
      button.onclick = () => { view = button.dataset.view as Choice; render(); };
    }
    ($(sheet, "#pitch") as HTMLInputElement).onchange = event => {
      const value = (event.target as HTMLInputElement).valueAsNumber;
      if (value >= 0.5 && value <= 100) pitch = value;
    };
    $(sheet, "#camera").onclick = () => void startCamera();
    $(sheet, "#scan").onclick = () => void scan();
    $(sheet, "#stop").onclick = () => { aborted = true; };
    $(sheet, "#build").onclick = () => build();
    $(sheet, "#apply2d").onclick = () => void apply("2d");
    $(sheet, "#apply3d").onclick = () => void apply("3d");
    const restore = sheet.querySelector<HTMLElement>("#restoreMap");
    if (restore) restore.onclick = () => void restorePrevious();
  }

  async function startCamera() {
    try {
      if (!isSecureContext || !navigator.mediaDevices?.getUserMedia) throw Object.assign(new Error(), { localKey: "errors.cameraHttps" });
      const next = await navigator.mediaDevices.getUserMedia({
        audio: false, video: { facingMode: { ideal: "environment" }, width: { ideal: 1280 }, height: { ideal: 720 } },
      });
      stream?.getTracks().forEach(track => track.stop());
      stream = next;
      render();
      status(t("confirmations.cameraReady"));
    } catch (error) {
      status(problem(error));
    }
  }

  async function frames(n: number) {
    let timer: ReturnType<typeof setTimeout> | undefined;
    try {
      return await Promise.race([
        vision!.averageFrames($(sheet, "#calVideo") as HTMLVideoElement, sampler, n),
        new Promise<never>((_, reject) => { timer = setTimeout(() => reject(Object.assign(new Error(), { localKey: "errors.cameraFrames" })), 3500); }),
      ]);
    } finally {
      clearTimeout(timer);
    }
  }

  async function scan() {
    if (busy || !stream) return;
    busy = true;
    aborted = false;
    render();
    const progress = $(sheet, "#calProgress") as HTMLProgressElement;
    let session = 0;
    let lock: { release(): Promise<void> } | null = null;
    try {
      vision ??= (await import(/* @vite-ignore */ ctx.studio("vision.mjs"))) as Vision;
      sampler ??= new vision.FrameSampler();
      lock = await (navigator as Navigator & { wakeLock?: { request(type: "screen"): Promise<{ release(): Promise<void> }> } })
        .wakeLock?.request("screen").catch(() => null) ?? null;
      const start = await api.calibrationStart();
      session = start.session;
      const points: ({ x: number; y: number; peak: number } | null)[] = Array(start.led_count).fill(null);
      progress.max = points.length;
      progress.value = 0;
      progress.hidden = false;
      status(t("calibration.dark"));
      await vision.sleep(300);
      const base = await frames(6);
      if (!base) throw Object.assign(new Error(), { localKey: "errors.cameraReady" });
      const videoNode = $(sheet, "#calVideo") as HTMLVideoElement;
      const width = videoNode.videoWidth, height = videoNode.videoHeight;
      for (let i = 0; i < points.length && !aborted; i++) {
        await api.calibrationLed(session, i);
        await vision.sleep(55);
        const current = await frames(3);
        if (!current || current.gx !== base.gx || current.gy !== base.gy) throw Object.assign(new Error(), { localKey: "errors.frameSize" });
        points[i] = vision.detect(current, base, 12);
        progress.value = i + 1;
        status(t("calibration.scanning", { index: i + 1, total: points.length }));
      }
      await api.calibrationFinish(session);
      session = 0;
      if (aborted) { status(t("confirmations.scanStopped")); return; }
      for (const index of vision.findDoubtful(points)) points[index] = null;
      const detected = points.map(p => p ? {
        x: (p.x + 0.5) / base.gx, y: (p.y + 0.5) / base.gy, confidence: Math.min(1, p.peak / 42),
      } : null);
      const found = detected.filter(Boolean).length;
      if (!found) throw Object.assign(new Error(), { localKey: "errors.noLeds" });
      const capture: Capture = {
        format: "gyvertwink-capture-v1", view, led_count: points.length,
        camera: { width, height }, points: detected, created: new Date().toISOString(),
      };
      bundle = view === "2d"
        ? { ...bundle, capture_2d: capture, map_2d: map2d(capture) }
        : { ...bundle, captures: { ...bundle.captures, [view]: capture } };
      saveBundle(ctx.deviceId, bundle);
      const message = t("confirmations.captured", { found, total: points.length });
      if (view === "left") view = "front";
      else if (view === "front") view = "right";
      busy = false;
      render();
      status(message);
    } catch (error) {
      status(problem(error));
    } finally {
      if (session) await api.calibrationFinish(session).catch(() => { /* the controller ends idle sessions itself */ });
      await lock?.release().catch(() => {});
      if (busy) {
        busy = false;
        const text = sheet.querySelector("#calStatus")?.textContent || "";
        render();
        status(text);
      }
      if (closeAfterScan) close();
    }
  }

  function build() {
    try {
      const model = reconstruct(bundle.captures, pitch);
      bundle = { ...bundle, map_3d: model,
        map_3d_views: Object.fromEntries(VIEWS.map(v => [v, bundle.captures[v]!.created])) as Record<View, string> };
      saveBundle(ctx.deviceId, bundle);
      render();
      status(t("calib.built", { measured: model.measured, total: model.led_count }));
    } catch (error) {
      status(problem(error));
    }
  }

  async function keepPrevious() {
    if (bundle.previous_map) return;
    const current = await api.spatialMap();
    bundle = { ...bundle, previous_map: { ...current, saved: new Date().toISOString() } };
    saveBundle(ctx.deviceId, bundle);
  }

  async function apply(kind: "2d" | "3d") {
    const map = kind === "2d" ? bundle.map_2d : bundle.map_3d;
    if (!map || !window.confirm(t("calib.applyConfirm", { kind: kind.toUpperCase() }))) return;
    busy = true;
    render();
    try {
      await keepPrevious();
      const result = await api.saveSpatialMap(packMap(map));
      if (result.dimensions !== (kind === "2d" ? 2 : 3)) throw new ApiError("unconfirmed");
      busy = false;
      render();
      status(t("calib.applied", { kind: kind.toUpperCase() }));
    } catch (error) {
      busy = false;
      render();
      status(problem(error));
    }
  }

  async function restorePrevious() {
    const previous = bundle.previous_map;
    if (!previous || !window.confirm(t("calib.restoreConfirm"))) return;
    if (!previous.points) return status(t("calib.noPrevious"));
    busy = true;
    render();
    try {
      await api.saveSpatialMap({ dimensions: previous.dimensions, points: previous.points });
      busy = false;
      render();
      status(t("calib.restored"));
    } catch (error) {
      busy = false;
      render();
      status(problem(error));
    }
  }

  render();
  if (!api.hasTechnicalToken) status(t("calib.needTechnical"));
}
