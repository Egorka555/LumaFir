import "./styles.css";
import { ApiError, identify, LumaFirApi, pairOverNetwork, type Capabilities, type CatalogItem, type EffectSettings, type Library, type LightState } from "./api.ts";
import { renderAutomation, resetAutomation } from "./automation-view.ts";
import { openSetup } from "./setup-view.ts";
import { openCalibration } from "./calibration-view.ts";
import { localNetworks, scan } from "./discovery.ts";
import { openPalettes, paletteName, renderPresets } from "./library-view.ts";
import { paletteChoices, toggleFavorite } from "./library.ts";
import { createTranslator, errorText, languageOf, languages, type Language, type Translate } from "./i18n.ts";
import { normalizeHost, subnetHosts } from "./net.ts";
import {
  activeDeviceId, forgetDevice, preferredLanguage, readToken, saveDevice, savedDevices,
  setActiveDevice, setPreferredLanguage, writeToken, type SavedDevice,
} from "./storage.ts";
import { $, brightnessPercent, debounce, escape, percentToBrightness, toast } from "./ui.ts";

interface AdvancedModule {
  commonFields: Record<string, string[]>;
  renderAdvanced(host: HTMLElement, effect: string, values: unknown, t: Translate,
    onChange?: (values: unknown) => void): { read(): Record<string, unknown> } | null;
}

type Tab = "control" | "effects" | "playlists" | "device";

const app = {
  t: (key => key) as Translate,
  language: "ru" as Language,
  device: null as SavedDevice | null,
  api: null as LumaFirApi | null,
  capabilities: null as Capabilities | null,
  light: null as LightState | null,
  catalog: [] as CatalogItem[],
  library: null as Library | null,
  tab: "control" as Tab,
  online: false,
  pollTimer: 0,
  busy: false, // a command is in flight: do not let a poll overwrite the controls
  editing: false, // the user is dragging the brightness slider
  scan: { cancelled: false, running: false, found: [] as string[] },
  query: "",
};

const root = document.getElementById("app")!;

async function start() {
  const studio = await Promise.all([
    import(/* @vite-ignore */ studioUrl("i18n.mjs")),
    import(/* @vite-ignore */ studioUrl("range.mjs")),
  ]);
  const style = document.createElement("style");
  style.textContent = studio[0].helpStyles + studio[1].rangeStyles;
  document.head.append(style);
  await setLanguage(languageOf(preferredLanguage()));
  const active = savedDevices().find(item => item.id === activeDeviceId());
  if (active) await openDevice(active);
  else showDevices();
  document.addEventListener("visibilitychange", () => {
    if (document.visibilityState === "visible" && app.api) void refresh();
  });
}

function studioUrl(file: string) {
  return "/studio/" + file;
}

async function setLanguage(code: Language) {
  app.language = code;
  app.t = await createTranslator(code);
  document.documentElement.lang = code;
}

// ---------- Device list and discovery ----------

function showDevices() {
  stopPolling();
  app.api = null;
  const { t } = app;
  const saved = savedDevices();
  root.innerHTML = `
    <header class="top"><div class="brand"><span class="logo" aria-hidden="true"></span>
      <div><h1>LumaFir</h1><p>${escape(t("app.tagline"))}</p></div></div>${languagePicker()}</header>
    <main class="page">
      <h2>${escape(t("devices.title"))}</h2>
      ${saved.length ? `<section class="card"><h3>${escape(t("devices.savedTitle"))}</h3>
        <ul class="list">${saved.map(item => `<li><button class="row-button" data-open="${escape(item.id)}">
          <strong>${escape(item.name || item.id)}</strong><span>${escape(item.host)} · ${escape(item.firmware)}</span></button></li>`).join("")}</ul>
      </section>` : `<p class="muted">${escape(t("devices.empty"))}</p>`}
      <section class="card">
        <button class="primary wide" id="scan">${escape(t(app.scan.found.length ? "devices.scanAgain" : "devices.scan"))}</button>
        <div id="scanStatus" class="muted" role="status"></div>
        <ul class="list" id="found"></ul>
      </section>
      <section class="card">
        <form id="manual" class="inline-form">
          <label>${escape(t("devices.manual"))}
            <input id="host" inputmode="decimal" autocomplete="off" placeholder="${escape(t("devices.manualHint"))}"></label>
          <button class="primary">${escape(t("devices.add"))}</button>
        </form>
      </section>
      <section class="card stack">
        <button id="newGarland" class="wide">${escape(t("setup.open"))}</button>
        <p class="muted small">${escape(t("devices.newGarland"))}</p>
      </section>
    </main>`;
  bindLanguagePicker(showDevices);
  for (const button of root.querySelectorAll<HTMLElement>("[data-open]")) {
    button.onclick = () => {
      const device = savedDevices().find(item => item.id === button.dataset.open);
      if (device) void openDevice(device);
    };
  }
  $(root, "#scan").onclick = () => app.scan.running ? (app.scan.cancelled = true) : void runScan();
  ($(root, "#manual") as HTMLFormElement).onsubmit = event => {
    event.preventDefault();
    const host = normalizeHost(($(root, "#host") as HTMLInputElement).value);
    if (!host) return toast(t("err.address"), "error");
    showConnect(host);
  };
  $(root, "#newGarland").onclick = () => {
    app.scan.cancelled = true;
    openSetup({
      t, root, back: showDevices, found: host => showConnect(host),
      paired: async (host, tokens) => {
        try {
          const { capabilities, state } = await identify(host, tokens.api_token);
          const device: SavedDevice = { id: state.device_id, host, name: "LumaFir", firmware: capabilities.firmware_version, ledCount: capabilities.led_count };
          await writeToken(device.id, "app", tokens.api_token);
          await writeToken(device.id, "technical", tokens.technical_token ?? "");
          saveDevice(device);
          toast(t("connect.saved", { id: device.id }));
          await openDevice(device);
        } catch (error) {
          toast(errorText(error, t), "error");
          showConnect(host);
        }
      },
      knownHosts: () => savedDevices().map(item => item.host),
    });
  };
  renderFound();
}

function renderFound() {
  const list = root.querySelector("#found");
  if (!list) return;
  const known = new Map(savedDevices().map(item => [item.host, item]));
  list.innerHTML = app.scan.found.map(host => `<li><button class="row-button" data-host="${escape(host)}">
    <strong>${escape(known.get(host)?.name || "LumaFir")}</strong><span>${escape(host)}</span></button></li>`).join("");
  for (const button of list.querySelectorAll<HTMLElement>("[data-host]")) {
    button.onclick = () => {
      const saved = known.get(button.dataset.host!);
      if (saved) void openDevice(saved);
      else showConnect(button.dataset.host!);
    };
  }
}

async function runScan() {
  const { t } = app;
  const status = () => root.querySelector("#scanStatus");
  const button = () => root.querySelector<HTMLElement>("#scan");
  const networks = await localNetworks();
  if (!networks.length) {
    status()!.textContent = t("devices.noNetwork");
    return;
  }
  const hosts = [...new Set(networks.flatMap(subnetHosts))];
  app.scan = { cancelled: false, running: true, found: [] };
  renderFound();
  if (button()) button()!.textContent = t("devices.stop");
  await scan(hosts, host => { app.scan.found.push(host); renderFound(); }, (done, total) => {
    const node = status();
    if (node) node.textContent = t("devices.scanning", { done, total });
  }, app.scan);
  app.scan.running = false;
  if (status()) status()!.textContent = t("devices.scanDone", { count: app.scan.found.length });
  if (button()) button()!.textContent = t("devices.scanAgain");
}

// ---------- Tokens ----------

function showConnect(host: string, existing?: SavedDevice) {
  stopPolling();
  const { t } = app;
  root.innerHTML = `
    <header class="top"><button class="ghost" id="back">‹ ${escape(t("connect.back"))}</button></header>
    <main class="page">
      <h2>${escape(t("connect.title", { host }))}</h2>
      <section class="card stack">
        <h3>${escape(t("pair.title"))}</h3>
        <p class="muted small">${escape(t("pair.help"))}</p>
        <button class="primary wide" id="pair">${escape(t("pair.button"))}</button>
      </section>
      <p class="muted small">${escape(t("pair.manual"))}</p>
      <form id="tokens" class="card stack" autocomplete="off">
        <label>${escape(t("connect.appToken"))}
          <input id="appToken" type="password" required minlength="32" spellcheck="false" autocapitalize="off"></label>
        <p class="muted small">${escape(t("connect.appTokenHelp"))}</p>
        <label>${escape(t("connect.technicalToken"))}
          <input id="technicalToken" type="password" spellcheck="false" autocapitalize="off"></label>
        <p class="muted small">${escape(t("connect.technicalHelp"))}</p>
        <label class="check"><input type="checkbox" id="showTokens"> ${escape(t("connect.show"))}</label>
        <button class="primary wide" id="submit">${escape(t("connect.submit"))}</button>
        <p class="muted small">${escape(t("connect.storedSecurely"))}</p>
      </form>
    </main>`;
  $(root, "#back").onclick = () => existing ? void openDevice(existing) : showDevices();
  const appToken = $(root, "#appToken") as HTMLInputElement;
  const technical = $(root, "#technicalToken") as HTMLInputElement;
  if (existing) {
    void readToken(existing.id, "app").then(value => { appToken.value = value; });
    void readToken(existing.id, "technical").then(value => { technical.value = value; });
  }
  const pair = $(root, "#pair") as HTMLButtonElement;
  pair.onclick = async () => {
    pair.disabled = true;
    pair.textContent = t("connect.checking");
    try {
      const tokens = await pairOverNetwork(host);
      appToken.value = tokens.api_token;
      technical.value = tokens.technical_token ?? "";
      ($(root, "#tokens") as HTMLFormElement).requestSubmit();
    } catch (error) {
      toast(error instanceof ApiError && error.code === "pairing_closed" ? t("pair.closed") : errorText(error, t), "error");
    } finally {
      pair.disabled = false;
      pair.textContent = t("pair.button");
    }
  };
  ($(root, "#showTokens") as HTMLInputElement).onchange = event => {
    const type = (event.target as HTMLInputElement).checked ? "text" : "password";
    appToken.type = technical.type = type;
  };
  ($(root, "#tokens") as HTMLFormElement).onsubmit = async event => {
    event.preventDefault();
    const token = appToken.value.trim();
    const technicalToken = technical.value.trim();
    if (token.length < 32 || (technicalToken && technicalToken.length < 32)) return toast(t("err.tokenShort"), "error");
    const submit = $(root, "#submit") as HTMLButtonElement;
    submit.disabled = true;
    submit.textContent = t("connect.checking");
    try {
      const { api, capabilities, state } = await identify(host, token);
      if (technicalToken && !(await api.checkTechnicalToken(technicalToken))) {
        throw Object.assign(new Error(), { localKey: "connect.technicalRejected" });
      }
      const device: SavedDevice = {
        id: state.device_id, host,
        name: existing?.id === state.device_id ? existing.name : savedDevices().find(item => item.id === state.device_id)?.name || "LumaFir",
        firmware: capabilities.firmware_version, ledCount: capabilities.led_count,
      };
      await writeToken(device.id, "app", token);
      await writeToken(device.id, "technical", technicalToken);
      saveDevice(device);
      toast(t("connect.saved", { id: device.id }));
      await openDevice(device);
    } catch (error) {
      toast(errorText(error, t), "error");
      submit.disabled = false;
      submit.textContent = t("connect.submit");
    }
  };
}

// ---------- Remote ----------

async function openDevice(device: SavedDevice) {
  const token = await readToken(device.id, "app");
  if (!token) return showConnect(device.host, device);
  setActiveDevice(device.id);
  app.device = device;
  app.api = new LumaFirApi(device.host, token, device.id, await readToken(device.id, "technical"));
  app.light = null;
  app.catalog = [];
  app.library = null;
  resetAutomation();
  renderRemote();
  await refresh(true);
  startPolling();
}

function startPolling() {
  stopPolling();
  app.pollTimer = window.setInterval(() => {
    if (document.visibilityState === "visible") void refresh();
  }, 3000);
}

function stopPolling() {
  clearInterval(app.pollTimer);
  app.pollTimer = 0;
}

async function refresh(full = false) {
  const api = app.api;
  if (!api || app.busy) return;
  try {
    const light = await api.state();
    if (api !== app.api || app.busy) return;
    if (full || !app.capabilities || !app.catalog.length) {
      app.capabilities = await api.capabilities();
      app.catalog = await api.effects();
      app.library = await api.library().catch(() => null);
      if (app.device && app.capabilities.firmware_version !== app.device.firmware) {
        app.device = { ...app.device, firmware: app.capabilities.firmware_version, ledCount: app.capabilities.led_count };
        saveDevice(app.device);
      }
    }
    const changed = signature(app.light) !== signature(light);
    app.light = light;
    setOnline(true);
    const sheetOpen = !root.querySelector("#sheet")?.hasAttribute("hidden");
    const typing = document.activeElement?.id === "search" || document.activeElement?.id === "name";
    if (full || (changed && !sheetOpen && !app.editing && !typing && app.tab !== "playlists")) renderRemote();
  } catch (error) {
    if (api !== app.api) return;
    if (error instanceof ApiError && error.code === "offline") setOnline(false);
    else if (error instanceof ApiError && error.code === "unauthorized" && app.device) {
      toast(errorText(error, app.t), "error");
      showConnect(app.device.host, app.device);
    } else toast(errorText(error, app.t), "error");
  }
}

function setOnline(online: boolean) {
  app.online = online;
  const banner = root.querySelector<HTMLElement>("#offline");
  if (banner) banner.hidden = online;
  root.classList.toggle("offline", !online);
  const dot = root.querySelector<HTMLElement>(".dot");
  if (dot) {
    dot.classList.toggle("on", online);
    dot.title = online ? "online" : app.t("control.offline");
  }
}

async function command(action: (api: LumaFirApi) => Promise<LightState>, rerender = true) {
  if (!app.api) return;
  app.busy = true;
  try {
    const light = await action(app.api);
    app.light = { ...app.light!, ...light };
    setOnline(true);
  } catch (error) {
    if (error instanceof ApiError && error.code === "offline") setOnline(false);
    toast(errorText(error, app.t), "error");
  } finally {
    app.busy = false;
    if (rerender) renderRemote();
  }
}

function renderRemote() {
  if (!app.device) return;
  const { t } = app;
  const scroll = root.querySelector(".page")?.scrollTop ?? 0;
  root.innerHTML = `
    <header class="top">
      <div class="brand"><span class="logo" aria-hidden="true"></span>
        <div><h1>${escape(app.device.name)}</h1><p>${escape(app.device.host)}</p></div></div>
      <span class="dot ${app.online ? "on" : ""}" title="${escape(app.online ? "online" : t("control.offline"))}"></span>
    </header>
    <div id="offline" class="banner" ${app.online || !app.light ? "hidden" : ""}>${escape(t("control.offline"))} · ${escape(t("control.reconnecting"))}</div>
    <main class="page" id="page">${app.tab === "control" ? controlTab() : app.tab === "effects" ? effectsTab()
      : app.tab === "playlists" ? `<div id="automation"></div>` : deviceTab()}</main>
    <nav class="tabs">
      ${(["control", "effects", "playlists", "device"] as Tab[]).map(tab => `<button data-tab="${tab}" ${tab === app.tab ? 'aria-current="page"' : ""}>
        <span class="icon icon-${tab}" aria-hidden="true"></span>${escape(t("nav." + tab))}</button>`).join("")}
    </nav>
    <div id="sheet" class="sheet" hidden></div>`;
  const page = root.querySelector(".page");
  if (page) page.scrollTop = scroll;
  for (const button of root.querySelectorAll<HTMLElement>("[data-tab]")) {
    button.onclick = () => { app.tab = button.dataset.tab as Tab; renderRemote(); };
  }
  if (app.tab === "control") bindControl();
  else if (app.tab === "effects") bindEffects();
  else if (app.tab === "playlists") bindAutomation();
  else bindDevice();
}

function bindAutomation() {
  if (!app.api) return;
  renderAutomation($(root, "#automation"), {
    t: app.t, api: app.api, catalog: app.catalog, light: app.light,
    activate: async playlist => {
      await command(api => api.activatePlaylist(playlist));
    },
  });
}

function effectName(id: string) {
  return app.t("effect." + id);
}

function controlTab() {
  const { t, light } = app;
  if (!light) return `<div class="loading" aria-busy="true"></div>`;
  const status = light.calibrating ? t("control.calibrating")
    : light.preview ? t("state.preview")
    : light.playlist ? `${t("control.playlist", { number: light.playlist })} · ${t("state.position", { number: light.position })}${light.paused ? " · " + t("state.paused") : ""}`
    : t("state.manual");
  return `
    <section class="power-card ${light.on ? "is-on" : ""}">
      <button id="power" class="power" aria-pressed="${light.on}" aria-label="${escape(t("control.power"))}">
        <span class="power-glyph" aria-hidden="true"></span></button>
      <div><strong>${escape(t(light.on ? "state.on" : "state.off"))}</strong>
        <span class="muted">${escape(effectName(light.effect))}</span></div>
    </section>
    <section class="card">
      <label class="slider-label" for="brightness">${escape(t("control.brightness"))}
        <output id="brightnessValue">${brightnessPercent(light.brightness)}%</output></label>
      <input id="brightness" type="range" min="1" max="100" value="${brightnessPercent(light.brightness)}">
    </section>
    <section class="card">
      <p class="status">${escape(status)}</p>
      ${light.playlist ? `<div class="button-row transport">
        <button id="previous">‹ ${escape(t("control.previous"))}</button>
        <button id="pause">${escape(t(light.paused ? "control.resume" : "control.pause"))}</button>
        <button id="next">${escape(t("control.next"))} ›</button></div>` : ""}
    </section>
    <section class="card">
      <h3>${escape(t("control.effect"))}</h3>
      <div class="chips">${quickEffects().map(item => `<button class="chip" data-effect="${escape(item.id)}"
        ${item.id === light.effect ? 'aria-current="true"' : ""} ${item.ready ? "" : "disabled"}>${escape(effectName(item.id))}</button>`).join("")}</div>
    </section>`;
}

function quickEffects() {
  const favorites = new Set(app.library?.favorites || []);
  const list = app.catalog.filter(item => favorites.has(item.id));
  return list.length ? list : app.catalog.filter(item => item.ready).slice(0, 8);
}

function bindControl() {
  if (!app.light) return;
  $(root, "#power").onclick = () => command(api => api.patchState({ on: !app.light!.on }));
  const slider = $(root, "#brightness") as HTMLInputElement;
  const send = debounce((value: number) => {
    void command(api => api.patchState({ brightness: percentToBrightness(value) }), false).then(() => { app.editing = false; });
  }, 250);
  slider.oninput = () => {
    app.editing = true;
    $(root, "#brightnessValue").textContent = slider.value + "%";
    send(slider.valueAsNumber);
  };
  for (const id of ["previous", "next", "pause"] as const) {
    const button = root.querySelector<HTMLElement>("#" + id);
    if (button) button.onclick = () => command(api => api.playback(
      id === "pause" ? (app.light!.paused ? "resume" : "pause") : id));
  }
  bindEffectChips();
}

function bindEffectChips() {
  for (const chip of root.querySelectorAll<HTMLElement>("[data-effect]")) {
    chip.onclick = () => command(api => api.patchState({ effect: chip.dataset.effect!, ...(app.light?.on ? {} : { on: true }) }));
  }
}

// Fields shown on screen; a poll re-renders only when one of them changed.
function signature(light: LightState | null) {
  if (!light) return "";
  const { on, brightness, effect, playlist, position, paused, preview, calibrating } = light;
  return JSON.stringify([on, brightness, effect, playlist, position, paused, preview, calibrating]);
}

function effectsTab() {
  const { t, light } = app;
  if (!app.catalog.length) return `<div class="loading" aria-busy="true"></div>`;
  const query = app.query.toLowerCase();
  const groups = ["basic", "linear", "spatial"];
  const favorites = new Set(app.library?.favorites || []);
  return `
    <div class="search-row">
      <input id="search" type="search" class="search" placeholder="${escape(t("control.search"))}" value="${escape(app.query)}">
      <button id="palettes" ${app.library ? "" : "disabled"}>${escape(t("lib.palettes"))}</button>
    </div>
    ${groups.map(group => {
      const items = app.catalog.filter(item => (item.category || "basic") === group &&
        (!query || effectName(item.id).toLowerCase().includes(query)));
      if (!items.length) return "";
      return `<h3 class="group">${escape(t("effects." + group))}</h3><div class="effect-grid">${items.map(item => `
        <article class="effect ${item.id === light?.effect ? "current" : ""} ${item.ready ? "" : "locked"}">
          <button class="effect-main" data-effect="${escape(item.id)}" ${item.ready ? "" : "disabled"}>
            <strong>${escape(effectName(item.id))}</strong>
            <span>${escape(item.ready ? t("effectDescription." + item.id) : t("control.needsMap", { dimensions: item.dimensions }))}</span>
          </button>
          <div class="effect-side">
            <button class="effect-star" data-star="${escape(item.id)}" aria-pressed="${favorites.has(item.id)}"
              aria-label="${escape(t("effects.star.name"))}" ${app.library ? "" : "disabled"}>${favorites.has(item.id) ? "★" : "☆"}</button>
            ${item.ready ? `<button class="effect-tune" data-tune="${escape(item.id)}" aria-label="${escape(t("control.configure"))}">⚙</button>` : ""}
          </div>
        </article>`).join("")}</div>`;
    }).join("")}`;
}

function bindEffects() {
  const search = root.querySelector<HTMLInputElement>("#search");
  if (search) search.oninput = () => {
    app.query = search.value;
    const caret = search.selectionStart;
    renderRemote();
    const next = root.querySelector<HTMLInputElement>("#search")!;
    next.focus();
    next.setSelectionRange(caret, caret);
  };
  bindEffectChips();
  for (const button of root.querySelectorAll<HTMLElement>("[data-tune]")) {
    button.onclick = () => void openSettings(button.dataset.tune!);
  }
  for (const button of root.querySelectorAll<HTMLButtonElement>("[data-star]")) {
    button.onclick = async () => {
      if (!app.api || !app.library) return;
      button.disabled = true;
      try {
        app.library = await app.api.saveLibrary(toggleFavorite(app.library, button.dataset.star!));
      } catch (error) {
        toast(errorText(error, app.t), "error");
      }
      renderRemote();
    };
  }
  const palettes = root.querySelector<HTMLElement>("#palettes");
  if (palettes) palettes.onclick = () => {
    if (!app.api || !app.library) return;
    openPalettes($(root, "#sheet"), {
      t: app.t, api: app.api, library: app.library,
      setLibrary: library => { app.library = library; },
    }, renderRemote);
  };
}

// Effect settings: changes are tried on the tree with a 30 s preview, then
// kept (PUT /preview) or cancelled (DELETE /preview), as in Studio.
async function openSettings(effect: string, loaded?: EffectSettings) {
  const { t } = app;
  const item = app.catalog.find(entry => entry.id === effect);
  if (!item || !app.light) return;
  const advanced = (await import(/* @vite-ignore */ studioUrl("advanced-options.mjs"))) as AdvancedModule;
  const base: EffectSettings = loaded ? structuredClone(loaded) : app.light.effect === effect
    ? { speed: app.light.speed, scale: app.light.scale, reverse: app.light.reverse, palette: app.light.palette, options: app.light.options }
    : item.settings ?? { speed: 50, scale: 100, reverse: false, palette: 0 };
  const visible = advanced.commonFields[effect];
  const show = (field: string) => !visible || visible.includes(field);
  const palettes: [number, string][] = paletteChoices(app.library).map(id => [id, paletteName(id, app.library, t)]);
  const sheet = $(root, "#sheet");
  sheet.innerHTML = `
    <div class="sheet-body" role="dialog" aria-modal="true" aria-labelledby="sheetTitle">
      <header><h2 id="sheetTitle">${escape(effectName(effect))}</h2>
        <button class="ghost" id="closeSheet" aria-label="${escape(t("sheet.close"))}">✕</button></header>
      <p class="muted small">${escape(t("effectDescription." + effect))}</p>
      <div class="settings">
        ${show("speed") ? `<label class="slider-label">${escape(t("effects.speed.name"))} <output id="speedValue">${base.speed}</output></label>
          <input id="speed" type="range" min="0" max="100" value="${base.speed}">` : ""}
        ${show("scale") ? `<label class="slider-label">${escape(t("effects.scale.name"))} <output id="scaleValue">${base.scale}</output></label>
          <input id="scale" type="range" min="1" max="100" value="${base.scale}">` : ""}
        ${show("reverse") ? `<label class="check"><input id="reverse" type="checkbox" ${base.reverse ? "checked" : ""}> ${escape(t("effects.reverse.name"))}</label>` : ""}
        ${show("color") ? `<label class="field">${escape(t("effects.palette.name"))}
          <select id="palette">${palettes.map(([value, name]) => `<option value="${value}" ${value === base.palette ? "selected" : ""}>${escape(name)}</option>`).join("")}</select></label>` : ""}
      </div>
      <div id="advanced" class="row advanced"></div>
      <div id="presets" class="presets-box"></div>
      <p class="muted small" id="previewNote" hidden>${escape(t("sheet.previewing"))}</p>
      <div class="button-row sticky">
        <button id="tryIt" class="primary">${escape(t("effects.preview.name"))}</button>
        <button id="cancelPreview">${escape(t("effects.cancel.name"))}</button>
        <button id="keepPreview" class="accent">${escape(t("effects.keep.name"))}</button>
      </div>
    </div>`;
  sheet.hidden = false;
  let previewing = false;
  const editor = advanced.renderAdvanced($(sheet, "#advanced"), effect,
    base.options ? structuredClone(base.options) : null, t, () => { if (previewing) livePreview(); });
  const read = (): EffectSettings => {
    const options = editor?.read();
    const value = (id: string, fallback: number) => (sheet.querySelector<HTMLInputElement>("#" + id)?.valueAsNumber ?? fallback);
    return {
      speed: value("speed", base.speed),
      scale: options && options.sparks !== undefined ? Number(options.sparks) + 1 : value("scale", base.scale),
      reverse: sheet.querySelector<HTMLInputElement>("#reverse")?.checked ?? base.reverse,
      palette: Number(sheet.querySelector<HTMLSelectElement>("#palette")?.value ?? base.palette),
      ...(options ? { options } : {}),
    };
  };
  const setPreviewing = (value: boolean) => {
    previewing = value;
    $(sheet, "#previewNote").hidden = !value;
    ($(sheet, "#cancelPreview") as HTMLButtonElement).disabled = !value;
    ($(sheet, "#keepPreview") as HTMLButtonElement).disabled = !value;
  };
  setPreviewing(Boolean(app.light.preview && app.light.effect === effect));
  const startPreview = async () => {
    if (!app.api) return;
    try {
      const light = await app.api.preview(effect, read());
      app.light = { ...app.light!, ...light };
      if (!light.preview) throw new ApiError("unconfirmed");
      setPreviewing(true);
    } catch (error) {
      toast(errorText(error, t), "error");
    }
  };
  const livePreview = debounce(() => void startPreview(), 350);
  for (const id of ["speed", "scale"]) {
    const input = sheet.querySelector<HTMLInputElement>("#" + id);
    if (input) input.oninput = () => { $(sheet, `#${id}Value`).textContent = input.value; if (previewing) livePreview(); };
  }
  for (const id of ["reverse", "palette"]) {
    const input = sheet.querySelector<HTMLInputElement>("#" + id);
    if (input) input.onchange = () => { if (previewing) livePreview(); };
  }
  const close = () => { sheet.hidden = true; sheet.innerHTML = ""; renderRemote(); };
  $(sheet, "#closeSheet").onclick = close;
  if (app.api) void renderPresets($(sheet, "#presets"), {
    t, api: app.api, effect, read,
    load: settings => {
      const wasPreviewing = previewing;
      void openSettings(effect, settings).then(() => { if (wasPreviewing) $(root, "#tryIt").click(); });
    },
  });
  sheet.onclick = event => { if (event.target === sheet) close(); };
  $(sheet, "#tryIt").onclick = () => void startPreview();
  $(sheet, "#cancelPreview").onclick = async () => {
    await command(api => api.cancelPreview());
    toast(t("confirmations.cancelPreview"));
  };
  $(sheet, "#keepPreview").onclick = async () => {
    await command(api => api.keepPreview());
    await refresh(true);
    toast(t("confirmations.keepEffect"));
  };
}

function deviceTab() {
  const { t, device, capabilities: caps } = app;
  if (!device) return "";
  const rows: [string, string][] = [
    ["device.address", device.host],
    ["device.id", device.id],
    ["device.firmware", caps?.firmware_version ?? device.firmware],
    ["device.leds", String(caps?.led_count ?? device.ledCount)],
    ["device.map", caps?.map_dimensions ? caps.map_dimensions + "D" : t("device.mapNone")],
    ["device.calibration", t(caps?.calibration ? "device.available" : "device.unavailable")],
  ];
  return `
    <section class="card">
      <form id="rename" class="inline-form"><label>${escape(t("device.name"))}
        <input id="name" maxlength="40" value="${escape(device.name)}"></label>
        <button>${escape(t("device.rename"))}</button></form>
      <dl class="facts">${rows.map(([key, value]) => `<dt>${escape(t(key))}</dt><dd>${escape(value)}</dd>`).join("")}</dl>
    </section>
    <section class="card stack">
      <button id="openPairing" ${caps?.pairing ? "" : "disabled"}>${escape(t("pair.open"))}</button>
      <p class="muted small">${escape(t(caps?.pairing ? "pair.openHelp" : "pair.unsupported"))}</p>
      <button id="calibrate" class="primary" ${caps?.calibration ? "" : "disabled"}>${escape(t("calib.open"))}</button>
      <p class="muted small">${escape(t(!caps?.calibration ? "calib.unavailable" : app.api?.hasTechnicalToken ? "calib.openHelp" : "calib.needTechnical"))}</p>
    </section>
    <section class="card stack">
      <label class="field">${escape(t("device.language"))} ${languagePicker()}</label>
      <button id="tokens">${escape(t("device.tokens"))}</button>
      <button id="switch">${escape(t("device.switch"))}</button>
      <button id="forget" class="danger">${escape(t("device.forget"))}</button>
    </section>
    <p class="muted small">${escape(t("device.comingSoon"))}</p>`;
}

function bindDevice() {
  const device = app.device!;
  ($(root, "#rename") as HTMLFormElement).onsubmit = event => {
    event.preventDefault();
    const name = ($(root, "#name") as HTMLInputElement).value.trim();
    if (!name) return;
    app.device = { ...device, name };
    saveDevice(app.device);
    renderRemote();
  };
  bindLanguagePicker(renderRemote);
  $(root, "#tokens").onclick = () => showConnect(device.host, device);
  $(root, "#openPairing").onclick = async () => {
    if (!app.api) return;
    try {
      const result = await app.api.openPairing();
      toast(app.t("pair.opened", { minutes: Math.max(1, Math.round(result.seconds / 60)) }));
    } catch (error) {
      toast(errorText(error, app.t), "error");
    }
  };
  $(root, "#calibrate").onclick = () => {
    if (!app.api) return;
    if (!app.api.hasTechnicalToken) return toast(app.t("calib.needTechnical"), "error");
    openCalibration($(root, "#sheet"), {
      t: app.t, api: app.api, deviceId: device.id, studio: studioUrl,
      onClose: () => void refresh(true),
    });
  };
  $(root, "#switch").onclick = () => { localStorage.removeItem("lumafir.active"); showDevices(); };
  $(root, "#forget").onclick = async () => {
    if (!window.confirm(app.t("device.forgetConfirm"))) return;
    await forgetDevice(device.id);
    app.device = null;
    showDevices();
  };
}

function languagePicker() {
  const names: Record<Language, string> = { ru: "Русский", lt: "Lietuvių", en: "English" };
  return `<select id="language" class="language" aria-label="${escape(app.t("device.language"))}">${languages.map(code =>
    `<option value="${code}" ${code === app.language ? "selected" : ""}>${names[code]}</option>`).join("")}</select>`;
}

function bindLanguagePicker(rerender: () => void) {
  const select = root.querySelector<HTMLSelectElement>("#language");
  if (!select) return;
  select.onchange = async () => {
    setPreferredLanguage(select.value);
    await setLanguage(select.value as Language);
    rerender();
  };
}

void start().catch(error => {
  root.textContent = "LumaFir failed to start: " + (error?.message || error);
});
