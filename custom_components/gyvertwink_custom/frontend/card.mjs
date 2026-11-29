import { helpStyles, language, localize, localizedError, problem, translator } from "./i18n.mjs?v=0.7.1";
import { linkRange, rangeStyles, syncRange } from "./range.mjs";
import { FrameSampler, averageFrames, detect, findDoubtful, sleep } from "./vision.mjs";

const logo = new URL("./brand/lumafir-128.png?v=0.7.1", import.meta.url).href;
const COMMAND = "gyvertwink_custom/calibration";
const views = ["2d", "left", "front", "right"];

function viewLabel(view, t) {
  return (view === "2d" ? "2D · " : "3D · ") + t("calibration." + (view === "2d" ? "front" : view));
}

function drawGuide(canvas, view, t) {
  const ctx = canvas.getContext("2d");
  if (!ctx) return;
  ctx.clearRect(0, 0, 360, 172);
  ctx.strokeStyle = "#25677a";
  ctx.lineWidth = 2;
  ctx.beginPath();
  ctx.arc(180, 42, 30, -Math.PI / 6, 7 * Math.PI / 6);
  ctx.stroke();
  ctx.fillStyle = "#25677a";
  ctx.textAlign = "center";
  ctx.font = "13px system-ui";
  ctx.fillText(t("calibration.tree"), 180, 45);
  for (const [name, x, y] of [
    ["left", 79, 70], ["front", 180, 105], ["right", 281, 70],
  ]) {
    ctx.strokeStyle = view === name || (view === "2d" && name === "front") ? "#d75a22" : "#25677a";
    ctx.strokeRect(x - 6, y - 17, 12, 18);
    ctx.fillStyle = ctx.strokeStyle;
    ctx.fillText(t("calibration." + name), x, y + 16);
  }
  ctx.strokeStyle = "#25677a";
  ctx.beginPath();
  ctx.moveTo(72, 159);
  for (const [x, y] of [[72, 131], [85, 131], [85, 159], [98, 159], [98, 131], [111, 131], [111, 159]]) {
    ctx.lineTo(x, y);
  }
  ctx.stroke();
  ctx.fillStyle = "#25677a";
  ctx.fillText(t("calibration.layout"), 230, 149);
}

class GyverTwinkCalibrationCard extends HTMLElement {
  constructor() {
    super();
    this.attachShadow({mode: "open"});
    this.shadowRoot.innerHTML = `
      <style>
        ${helpStyles}
        ${rangeStyles}
        :host{display:block}
        ha-card{padding:18px;color:var(--primary-text-color)}
        .identity{display:flex;align-items:center;gap:.5rem;margin:0 0 .75rem}
        .identity[hidden]{display:none}
        .identity img{width:40px;height:40px}
        .line{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin:10px 0}
        video{display:block;width:100%;max-height:42vh;object-fit:contain;background:#101719;border-radius:8px}
        video[hidden]{display:none}
        canvas{width:min(100%,360px);display:block}
        progress{width:100%}
        button,select,input{font:inherit;padding:7px;border:1px solid var(--divider-color);border-radius:6px}
        button{cursor:pointer;background:var(--card-background-color);color:inherit}
        button:disabled{cursor:default;opacity:.55}
        p{line-height:1.4}
      </style>
      <ha-card>
        <div class="identity" id="brand"><img src="${logo}" alt="" width="40" height="40"><strong>LumaFir</strong></div>
        <h2 style="margin-top:0" data-text="calibration.title"></h2>
        <div class="line">
          <label><span data-text="calibration.view.name"></span> <select id="view" data-help="calibration.view"></select></label>
          <button id="camera" data-text="calibration.camera.name" data-help="calibration.camera"></button>
          <button id="scan" disabled data-text="calibration.scan.name" data-help="calibration.scan"></button>
          <button id="stop" disabled data-text="calibration.stop.name" data-help="calibration.stop"></button>
        </div>
        <canvas id="guide" width="360" height="172" data-label="calibration.guide"></canvas>
        <p data-text="calibration.instructions"></p>
        <video id="video" playsinline muted hidden></video>
        <progress id="progress" hidden></progress>
        <p id="status" role="status"></p>
        <div class="line">
          <label><span data-text="calibration.pitch.name"></span> <input id="pitch" data-help="calibration.pitch" type="number" min=".5" max="100" step=".5" value="5" required></label>
          <button id="build" data-text="calibration.build.name" data-help="calibration.build"></button>
          <button id="import" data-text="calibration.import.name" data-help="calibration.import"></button>
          <button id="export" data-text="calibration.export.name" data-help="calibration.export"></button>
          <button id="apply-2d" data-text="calibration.apply-2d.name" data-help="calibration.apply-2d"></button>
          <button id="apply-3d" data-text="calibration.apply-3d.name" data-help="calibration.apply-3d"></button>
          <input id="file" type="file" accept=".json,application/json" hidden>
        </div>
        <p id="maps"></p>
      </ha-card>`;
    const select = this.node("view");
    select.onchange = () => drawGuide(this.node("guide"), select.value, this.t);
    this.node("camera").onclick = () => this.startCamera();
    this.node("scan").onclick = () => this.scan();
    this.node("stop").onclick = () => this.stop();
    this.node("build").onclick = () => this.perform(async () => {
      const input = this.node("pitch");
      if (!input.reportValidity()) return;
      const pitch = input.valueAsNumber;
      this.showMaps(await this.ws("reconstruct", {pitch_cm: pitch}));
      this.status(this.t("confirmations.reconstructed"));
    });
    this.node("import").onclick = () => this.node("file").click();
    this.node("file").onchange = () => this.importFile();
    this.node("export").onclick = () => this.perform(() => this.exportMaps());
    for (const kind of ["2d", "3d"]) {
      this.node("apply-" + kind).onclick = () => this.perform(async () => {
        if (!window.confirm(this.t("confirmations.applyMap"))) return;
        const stored = await this.ws("apply_map", {map_kind: kind});
        this.status(this.t("confirmations.appliedMap", {dimensions: stored.dimensions, count: stored.led_count}));
      });
    }
  }

  setConfig(config) {
    if (!config?.entity) throw new Error("Configure a LumaFir light entity");
    this.config = config;
    this.node("brand").hidden = config.section === "calibration";
  }

  set hass(hass) {
    this._hass = hass;
    if (!this.t && !this.translationPending) {
      this.translationPending = true;
      translator(language(hass.locale?.language || hass.language)).then(t => {
        if (!this.t) this.setTranslator(t);
      }).catch(error => this.status(error.message)).finally(() => { this.translationPending = false; });
    }
    this.connectedCallback();
  }

  setTranslator(t) {
    this.t = t;
    localize(this.shadowRoot, t);
    linkRange(this.node("pitch"), t("calibration.pitch.name"));
    const select = this.node("view");
    const old = select.value;
    select.replaceChildren(...views.map(key => new Option(viewLabel(key, t), key)));
    select.value = old || views[0];
    select.onchange();
    if (this.bundle) this.showMaps(this.bundle);
    this.connectedCallback();
  }

  connectedCallback() {
    if (this.config && this._hass && this.isConnected && this.t && !this.loaded) this.loadMaps();
  }

  disconnectedCallback() {
    this.stop();
    this.stream?.getTracks().forEach(track => track.stop());
    this.stream = null;
    this.node("video").srcObject = null;
    this.node("video").hidden = true;
    this.node("scan").disabled = true;
  }

  getCardSize() { return 7; }
  node(id) { return this.shadowRoot.getElementById(id); }
  status(message) { this.node("status").textContent = message; }

  ws(operation, payload = {}) {
    return this._hass.callWS({type: COMMAND, entity_id: this.config.entity, operation, ...payload});
  }

  async perform(action) {
    if (!this.t || this.busy) return;
    try {
      await action();
    } catch (error) {
      this.status(problem(error, this.t));
    }
  }

  async loadMaps() {
    this.loaded = true;
    await this.perform(async () => this.showMaps(await this.ws("get")));
  }

  showMaps(bundle) {
    this.bundle = bundle;
    const count = map => this.t("calibration.measured", {
      measured: map.measured, total: map.led_count, estimated: map.estimated,
    });
    const lines = [];
    if (bundle.original) lines.push(this.t("calibration.original", {count: bundle.original.led_count}));
    if (bundle.map_2d) lines.push("2D — " + count(bundle.map_2d));
    const scanned = Object.keys(bundle.captures || {});
    if (scanned.length) lines.push(this.t("calibration.views") + " — " + scanned.map(view => viewLabel(view, this.t)).join(", "));
    if (bundle.map_3d) {
      const model = bundle.map_3d;
      let line = "3D — " + count(model);
      if (model.assumed_camera_fov.length) line += ", " + this.t("calibration.assumed");
      if (model.units === "relative") line += ", " + this.t("calibration.relative");
      const stale = scanned.some(view => bundle.map_3d_views?.[view] !== bundle.captures[view].created);
      if (stale) line += ", " + this.t("calibration.stale");
      lines.push(line);
    }
    this.node("maps").textContent = lines.join(" · ");
  }

  async startCamera() {
    await this.perform(async () => {
      if (!isSecureContext || !navigator.mediaDevices?.getUserMedia) {
        throw localizedError("errors.cameraHttps");
      }
      const stream = await navigator.mediaDevices.getUserMedia({
        audio: false,
        video: {facingMode: {ideal: "environment"}, width: {ideal: 1280}, height: {ideal: 720}},
      });
      this.stream?.getTracks().forEach(track => track.stop());
      const video = this.node("video");
      this.stream = stream;
      video.srcObject = stream;
      video.hidden = false;
      await video.play();
      this.node("scan").disabled = false;
      this.status(this.t("confirmations.cameraReady"));
    });
  }

  stop() {
    this.aborted = true;
  }

  async frames(count) {
    let timer;
    try {
      return await Promise.race([
        averageFrames(this.node("video"), this.sampler, count),
        new Promise((_, reject) => { timer = setTimeout(() => reject(localizedError("errors.cameraFrames")), 3500); }),
      ]);
    } finally {
      clearTimeout(timer);
    }
  }

  async scan() {
    if (this.busy || !this.stream) return;
    this.busy = true;
    this.aborted = false;
    this.sampler ??= new FrameSampler();
    const view = this.node("view").value;
    const progress = this.node("progress");
    for (const id of ["view", "scan", "camera", "pitch", "build", "import", "export", "apply-2d", "apply-3d"]) this.node(id).disabled = true;
    syncRange(this.node("pitch"));
    this.node("stop").disabled = false;
    let session;
    let lock;
    try {
      lock = await navigator.wakeLock?.request("screen").catch(() => null);
      const start = await this.ws("begin");
      session = start.session;
      const points = Array(start.led_count).fill(null);
      progress.max = points.length;
      progress.value = 0;
      progress.hidden = false;
      this.status(this.t("calibration.dark"));
      await sleep(300);
      const base = await this.frames(6);
      if (!base) throw localizedError("errors.cameraReady");

      const width = this.node("video").videoWidth;
      const height = this.node("video").videoHeight;
      for (let i = 0; i < points.length && !this.aborted; i++) {
        await this.ws("led", {session, index: i});
        await sleep(55);
        const current = await this.frames(3);
        if (!current || current.gx !== base.gx || current.gy !== base.gy) {
          throw localizedError("errors.frameSize");
        }
        points[i] = detect(current, base, 12);
        progress.value = i + 1;
        this.status(this.t("calibration.scanning", {index: i + 1, total: points.length}));
      }

      await this.ws("finish", {session});
      session = undefined;
      if (this.aborted) {
        this.status(this.t("confirmations.scanStopped"));
        return;
      }
      for (const index of findDoubtful(points)) points[index] = null;
      const detected = points.map(p => p ? {
        x: (p.x + 0.5) / base.gx, y: (p.y + 0.5) / base.gy,
        confidence: Math.min(1, p.peak / 42),
      } : null);
      const found = detected.filter(Boolean).length;
      if (!found) throw localizedError("errors.noLeds");
      this.showMaps(await this.ws("capture", {view, data: {
        led_count: points.length, camera: {width, height}, points: detected,
      }}));
      this.status(this.t("confirmations.captured", {found, total: points.length}));
      if (view === "left" || view === "front") {
        const next = view === "left" ? "front" : "right";
        this.node("view").value = next;
        drawGuide(this.node("guide"), next, this.t);
      }
    } catch (error) {
      this.status(problem(error, this.t));
    } finally {
      if (session) {
        try { await this.ws("finish", {session}); } catch { /* ESP ends idle sessions automatically. */ }
      }
      await lock?.release().catch(() => {});
      this.busy = false;
      progress.hidden = true;
      for (const id of ["view", "camera", "pitch", "build", "import", "export", "apply-2d", "apply-3d"]) this.node(id).disabled = false;
      syncRange(this.node("pitch"));
      this.node("scan").disabled = !this.stream;
      this.node("stop").disabled = true;
    }
  }

  async importFile() {
    const picker = this.node("file");
    const [file] = picker.files;
    picker.value = "";
    if (!file || !window.confirm(this.t("confirmations.importMaps"))) return;
    await this.perform(async () => {
      if (file.size > 1024 * 1024) throw localizedError("errors.largeMap");
      this.showMaps(await this.ws("import", {data: JSON.parse(await file.text())}));
      this.status(this.t("confirmations.importedMaps"));
    });
  }

  async exportMaps() {
    const bundle = await this.ws("get");
    const objectUrl = URL.createObjectURL(new Blob([JSON.stringify(bundle)], {type: "application/json"}));
    const download = document.createElement("a");
    download.href = objectUrl;
    download.download = "gyvertwink-calibration.json";
    download.click();
    setTimeout(() => URL.revokeObjectURL(objectUrl), 1000);
  }
}

if (!customElements.get("gyvertwink-calibration-card")) {
  customElements.define("gyvertwink-calibration-card", GyverTwinkCalibrationCard);
}
