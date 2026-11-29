import "./card.mjs?v=0.8.0";
import "./effect-catalog.mjs?v=0.8.0";
import { helpStyles, language, localize, problem, translator } from "./i18n.mjs?v=0.8.0";
import { Playlists } from "./playlists.mjs?v=0.8.0";
import { linkRange, rangeFocused, rangeStyles, syncRange } from "./range.mjs";

const domain = "gyvertwink_custom";
const logo = new URL("./brand/lumafir-128.png?v=0.8.0", import.meta.url).href;
const favicon = new URL("./brand/favicon-32.png?v=0.8.0", import.meta.url).href;
const tabs = ["control", "effects", "playlists", "palettes", "calibration", "device"];
const playback = ["previous", "pause", "resume", "next"];
const button = (id, key) => `<button id="${id}" type="button" data-text="${key}.name" data-help="${key}"></button>`;
const control = (key, html) => `<label><span data-text="${key}.name"></span>${html}</label>`;

class GyverTwinkStudio extends HTMLElement {
  constructor() {
    super();
    this.tab = "control";
    this.playlists = new Playlists(this);
    this.attachShadow({mode: "open"});
    this.shadowRoot.innerHTML = `
      <style>
        ${helpStyles}
        ${rangeStyles}
        :host, ha-card{display:block}
        ha-card{padding:clamp(12px, 3vw, 22px)}
        h2{font-size:1.35rem;margin:0}
        header .identity,.about{display:flex;align-items:center;gap:.65rem}
        header img{width:clamp(42px,9vw,54px);height:auto;flex:none}
        .about{border-top:1px solid var(--divider-color);padding-top:.75rem;flex-wrap:wrap}
        .about img{width:44px;height:44px}
        .about p{margin:.2rem 0;color:var(--secondary-text-color)}
        .row, header, nav{display:flex;align-items:center;flex-wrap:wrap;gap:8px;margin:.6rem 0}
        header{justify-content:space-between}
        header .row{margin:0}
        nav{border-bottom:1px solid var(--divider-color);padding-bottom:.75rem}
        button, select, input{font:inherit;max-width:100%;min-height:2.25rem}
        button, select, input:not([type=range]){border:1px solid var(--divider-color);
          border-radius:7px;padding:4px 8px;color:inherit;background:var(--card-background-color)}
        button{cursor:pointer}
        button[aria-current]{box-shadow:inset 0 -2px var(--primary-color);font-weight:650}
        button:disabled{opacity:.55;cursor:default}
        label{display:inline-flex;align-items:center;gap:6px;flex-wrap:wrap;max-width:100%}
        fieldset{border:1px solid var(--divider-color);border-radius:7px;margin:0 0 .85rem;min-width:0}
        input[type=number]{width:6em}
        input[type=checkbox]{min-height:auto}
        dl{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(140px,100%),1fr));gap:.65rem;margin:1rem 0}
        dl div{border-left:2px solid var(--divider-color);padding-left:.65rem;overflow-wrap:anywhere}
        dt{font-size:.85rem;color:var(--secondary-text-color)}
        dd{margin:0;padding-top:.15rem}
        #connection{margin:.75rem 0;color:var(--secondary-text-color)}
        #connection[data-online="true"]{color:var(--success-color,var(--primary-text-color))}
        #notice:empty{display:none}
      </style>
      <ha-card>
        <header>
          <div class="identity">
            <img src="${logo}" alt="" width="54" height="54">
            <h2>LumaFir</h2>
          </div>
          <div class="row">${control("language", '<select id="language" data-help="language"><option value="" data-text="language.auto"></option><option value="ru">Русский</option><option value="lt">Lietuvių</option><option value="en">English</option></select>')}</div>
        </header>
        <nav id="tabs" data-label="tabs.label">
          ${tabs.map(tab => button("tab-" + tab, "tabs." + tab)).join("")}
        </nav>
        <p id="connection" role="status"></p>
        <p id="notice" role="status"></p>
        <div id="panel">
          <section id="control">
            <dl id="snapshot"></dl>
            <div class="row">
              ${button("power", "control.power")}
              ${control("control.brightness", '<input id="brightness" type="number" min="1" max="255" value="255" required data-help="control.brightness">')}
              ${control("control.effect", '<select id="effect" data-help="control.effect"></select>')}
            </div>
            <div id="playback" class="row" hidden>
              ${control("control.active", '<select id="activePlaylist" data-help="control.active"></select>')}
              ${playback.map(name => button(name, "control." + name)).join("")}
            </div>
          </section>
          <section id="playlistEditor" hidden></section>
          <section id="device" hidden>
            ${button("deviceRefresh", "device.refresh")}
            <p id="deviceStatus" role="status"></p><dl id="details"></dl>
            <div class="about">
              <img src="${logo}" alt="" width="44" height="44">
              <div><strong data-text="brand.about"></strong><p data-text="brand.description"></p></div>
            </div>
          </section>
          <div id="child"></div>
        </div>
      </ha-card>`;

    this.node("language").onchange = async event => {
      this.chosenLanguage = event.target.value;
      try { localStorage.setItem(this.languageKey(), this.chosenLanguage); } catch { /* Optional preference. */ }
      await this.updateLanguage();
    };
    for (const tab of tabs) this.node("tab-" + tab).onclick = () => this.show(tab);
    this.node("power").onclick = () => this.run(() => this.patch({on: !this.snapshot.state.on}));
    this.node("brightness").onchange = event => {
      if (!event.target.reportValidity()) return;
      const brightness = event.target.valueAsNumber;
      this.run(() => this.patch({brightness}));
    };
    this.node("effect").onchange = event => {
      const effect = event.target.value;
      this.run(() => this.patch({effect}));
    };
    for (const id of ["effect", "brightness", "activePlaylist"]) {
      this.node(id).onblur = () => this.paint();
    }
    this.node("activePlaylist").onchange = event => {
      const playlist = Number(event.target.value);
      this.run(() => this.service("playback", {action: "activate", playlist}));
    };
    for (const name of playback) this.node(name).onclick = () => this.run(() => this.service("playback", {action: name}));
    this.node("deviceRefresh").onclick = () => this.refreshDevice();
  }

  node(id) { return this.shadowRoot.getElementById(id); }
  status(text) { this.node("notice").textContent = text; }
  languageKey() { return "gyvertwink-custom-language:" + this.entity; }
  get admin() { return this._hass?.user?.is_admin === true; }
  get online() { return this.snapshot?.connected === true && !this.transportLost; }
  getCardSize() { return 8; }

  setConfig(config) {
    if (!/^light\.[a-z0-9_]+$/.test(config?.entity || "")) throw Error("Configure a LumaFir light entity");
    if (this.entity !== config.entity) {
      this.entity = config.entity;
      this.snapshot = null;
      this.device = null;
      this.effectCard = null;
      this.playlistChoices = null;
      this.playlists = new Playlists(this);
      this.tab = "control";
      this.node("child").replaceChildren();
      for (const id of ["snapshot", "details", "playlistEditor"]) this.node(id).replaceChildren();
      this.chosenLanguage = "";
      try { this.chosenLanguage = localStorage.getItem(this.languageKey()) || ""; } catch { /* Optional preference. */ }
      this.node("language").value = this.chosenLanguage;
    }
    this.updateLanguage();
    this.refresh();
  }

  set hass(hass) {
    const state = hass.states[this.entity];
    const changed = state !== this.lightState;
    const wasAdmin = this.admin;
    this._hass = hass;
    this.lightState = state;
    if (wasAdmin !== this.admin) {
      if (!this.admin && ["calibration", "device"].includes(this.tab)) this.show("control");
      this.paint();
    }
    this.updateLanguage();
    const child = this.node("child").firstElementChild;
    if (child) child.hass = hass;
    if (changed) this.refresh();
  }

  connectedCallback() {
    this.faviconLink = document.createElement("link");
    this.faviconLink.rel = "icon";
    this.faviconLink.type = "image/png";
    this.faviconLink.setAttribute("sizes", "32x32");
    this.faviconLink.href = favicon;
    document.head.append(this.faviconLink);
    this.updateLanguage();
    this.refresh();
    this.timer = setInterval(() => this.refresh(), 5000);
  }

  disconnectedCallback() {
    this.faviconLink?.remove();
    clearInterval(this.timer);
  }

  async updateLanguage() {
    if (!this._hass || !this.entity || !this.isConnected) return;
    const code = language(this.chosenLanguage || this._hass.locale?.language || this._hass.language);
    if (code === this.currentLanguage) return;
    this.currentLanguage = code;
    try {
      const t = await translator(code);
      if (code !== this.currentLanguage) return;
      this.t = t;
      localize(this.shadowRoot, t);
      linkRange(this.node("brightness"), t("control.brightness.name"));
      const child = this.node("child").firstElementChild;
      child?.setTranslator(t);
      this.playlists.render();
      this.paintDevice();
      this.paint();
    } catch {
      this.currentLanguage = null;
      this.status("Localization could not be loaded");
    }
  }

  ws(operation, patch) {
    return this._hass.callWS({
      type: domain + "/studio", entity_id: this.entity, operation, ...(patch ? {patch} : {}),
    });
  }

  service(name, data) { return this._hass.callService(domain, name, data, {entity_id: this.entity}); }

  async run(action, confirmation) {
    if (!this.t || this.actionPending) return;
    if (confirmation && !window.confirm(this.t(confirmation))) return;
    if (!this.online) {
      this.status(this.t("errors.offline"));
      return;
    }
    this.actionPending = true;
    this.status("");
    try {
      await action();
    } catch (error) {
      this.status(problem(error, this.t));
    } finally {
      this.actionPending = false;
      this.refresh();
    }
  }

  async refresh() {
    if (!this._hass || !this.entity || !this.isConnected || this.refreshing || this.actionPending) return;
    this.refreshing = true;
    const entity = this.entity;
    let timeout;
    try {
      const snapshot = await Promise.race([
        this.ws("status"),
        new Promise((_, reject) => { timeout = setTimeout(reject, 4500); }),
      ]);
      if (this.entity !== entity) return;
      const reconnect = !this.online;
      this.snapshot = snapshot;
      this.transportLost = false;
      if (reconnect && this.online) this.loadTab();
      else if (this.online && this.admin && this.tab === "device") this.refreshDevice();
    } catch {
      if (this.entity === entity) this.transportLost = true;
    } finally {
      clearTimeout(timeout);
      this.refreshing = false;
      this.paint();
    }
  }

  async patch(patch) {
    this.snapshot = await this.ws("light", patch);
    this.paint();
  }

  show(tab) {
    if (tab === this.tab || !this.t || (!this.admin && ["calibration", "device"].includes(tab))) return;
    this.tab = tab;
    this.status("");
    const mount = this.node("child");
    mount.replaceChildren();
    if (["effects", "palettes", "calibration"].includes(tab)) {
      const child = tab === "calibration" ? document.createElement("gyvertwink-calibration-card")
        : (this.effectCard ??= document.createElement("gyvertwink-effect-catalog"));
      child.setTranslator(this.t);
      child.setConfig({entity: this.entity, section: tab, state: this.snapshot?.state});
      child.hass = this._hass;
      mount.append(child);
    }
    if (tab === "device") {
      this.device = null;
      this.node("details").replaceChildren();
      this.node("deviceStatus").textContent = this.t("device.loading");
    }
    this.paint();
    this.playlists.render();
    this.loadTab();
  }

  loadTab() {
    if (!this.online) return;
    if (this.tab === "playlists" && !this.playlists.lists && this.snapshot.automation)
      this.run(() => this.playlists.load());
    if (this.tab === "control" && this.snapshot.automation) this.refreshPlaylistChoices();
    if (this.tab === "device" && this.admin) this.refreshDevice();
  }

  async refreshPlaylistChoices() {
    try {
      const {playlists} = await this.ws("playlists");
      this.playlistChoices = playlists.flatMap((list, index) =>
        list.cues.some(cue => !cue.excluded && (!list.favorites_only || cue.favorite)) ? [index + 1] : []
      );
      this.paint();
    } catch {
      this.status(this.t("errors.playlistsRead"));
    }
  }

  async refreshDevice() {
    if (!this.t || !this.online || !this.admin || this.devicePending) return;
    const entity = this.entity;
    this.devicePending = true;
    try {
      const details = await this.ws("device");
      if (this.entity !== entity || !this.admin) return;
      this.device = details;
      this.node("deviceStatus").textContent = "";
      this.paintDevice();
    } catch (error) {
      this.device = null;
      this.node("details").replaceChildren();
      this.node("deviceStatus").textContent = problem(error, this.t);
    } finally {
      this.devicePending = false;
    }
  }

  paintDevice() {
    if (!this.t || !this.device) return;
    this.describe("details", Object.entries(this.device).map(([key, value]) => [
      this.t("device." + key), typeof value === "boolean" ? this.t("state." + (value ? "yes" : "no")) : value,
    ]));
  }

  describe(id, pairs) {
    this.node(id).replaceChildren(...pairs.map(([caption, value]) => {
      const row = document.createElement("div");
      const dt = document.createElement("dt");
      const dd = document.createElement("dd");
      dt.textContent = caption;
      dd.textContent = value;
      row.append(dt, dd);
      return row;
    }));
  }

  paint() {
    if (!this.t) return;
    const t = this.t;
    for (const tab of tabs) {
      const tabButton = this.node("tab-" + tab);
      const technical = ["calibration", "device"].includes(tab);
      tabButton.hidden = technical && !this.admin;
      tabButton.nextElementSibling.hidden = tabButton.hidden;
      if (tab === this.tab) tabButton.setAttribute("aria-current", "true");
      else tabButton.removeAttribute("aria-current");
    }
    this.node("control").hidden = this.tab !== "control";
    this.node("playlistEditor").hidden = this.tab !== "playlists";
    this.node("device").hidden = this.tab !== "device";
    if (this.tab === "playlists" && this.snapshot && !this.snapshot.automation) {
      this.node("playlistEditor").textContent = t("errors.automation");
    }

    const snapshot = this.snapshot;
    const connection = this.node("connection");
    connection.dataset.online = String(this.online);
    const code = this.online ? "online" : this.transportLost ? "haOffline" : snapshot ? "offline" : "waiting";
    const timestamp = snapshot?.confirmed_at && new Date(snapshot.confirmed_at).toLocaleString(this.currentLanguage || "en");
    connection.textContent = [t("connection." + code), timestamp && t("connection.confirmed", {time: timestamp})].filter(Boolean).join(" · ");
    for (const id of ["power", "brightness", "effect", "activePlaylist", "deviceRefresh", ...playback]) this.node(id).disabled = !this.online;
    const brightness = this.node("brightness");
    syncRange(brightness);
    const state = snapshot?.state;
    if (!state) return;
    if (this.tab !== "control") return;

    const isOn = t("state." + (state.on ? "on" : "off"));
    const playlist = state.playlist ? t("playlist.number", {number: state.playlist}) : t("state.manual");
    this.describe("snapshot", [
      [t("control.power.name"), isOn],
      [t("control.brightness.name"), Math.round(state.brightness / 255 * 100) + "%"],
      [t("control.effect.name"), t("effect." + state.effect)],
      ...(snapshot.automation ? [
        ...(state.effect === "snake" ? [[t("advanced.snakeSpeed.name"), String(state.options?.speed ?? "—")]]
          : state.effect === "spiral" ? [[t("advanced.travelSpeed.name"), String(state.options?.travelSpeed ?? "—")]]
          : [[t("control.speed"), state.speed + "%"]]),
        ...(state.effect === "fire"
          ? (state.options?.sparks === undefined ? [] : [[t("advanced.sparks.name"), String(state.options.sparks)]])
          : ["snake", "spiral"].includes(state.effect) ? [] : [[t("control.scale"), state.scale + "%"]]),
        [t("control.palette"), state.palette <= 3 ? t("palette." + state.palette) : t("palette.custom", {number: state.palette - 3})],
        [t("control.active.name"), playlist],
        [t("control.playback"), state.preview ? t("state.preview") : !state.playlist ? t("state.manual")
          : state.paused ? t("state.paused") : t("state.position", {number: state.position})],
      ] : []),
    ]);
    this.node("power").textContent = t(state.on ? "control.powerOff" : "control.powerOn");
    const effect = this.node("effect");
    const signature = [this.currentLanguage, ...snapshot.effects].join(":");
    if (effect.dataset.signature !== signature) {
      effect.replaceChildren(...snapshot.effects.map(id => new Option(t("effect." + id), id)));
      effect.dataset.signature = signature;
    }
    if (this.shadowRoot.activeElement !== effect) effect.value = state.effect;
    if (!rangeFocused(brightness) && !this.actionPending) brightness.value = state.brightness;
    syncRange(brightness);
    this.node("playback").hidden = !snapshot.automation;
    const active = this.node("activePlaylist");
    if (this.shadowRoot.activeElement !== active || !active.options.length) {
      active.replaceChildren(new Option(t("state.manual"), 0),
        ...(this.playlistChoices || []).map(number => new Option(t("playlist.number", {number}), number)));
      active.value = state.playlist;
    }
    active.disabled = !this.online || (!this.playlistChoices?.length && !state.playlist);
    for (const name of playback) this.node(name).disabled = !this.online || !state.playlist ||
      (name === "pause" && state.paused) || (name === "resume" && !state.paused);
  }
}

customElements.define("gyvertwink-studio", GyverTwinkStudio);
