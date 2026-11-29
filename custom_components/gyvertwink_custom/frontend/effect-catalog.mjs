import { help, helpStyles, language, localize, localizedError, problem, translator } from "./i18n.mjs?v=0.7.1";
import { linkRange, rangeStyles, syncRange } from "./range.mjs";
import { commonFields, renderAdvanced } from "./advanced-options.mjs?v=0.7.1";

const logo = new URL("./brand/lumafir-128.png?v=0.7.1", import.meta.url).href;
const format = "gyvertwink-effects-library-v1";

class EffectCatalog extends HTMLElement {
  constructor() {
    super();
    const shadow = this.attachShadow({mode: "open"});
    shadow.innerHTML = `
      <style>
        ${helpStyles}
        ${rangeStyles}
        ha-card{display:block;padding:16px;container-type:inline-size}
        section[data-section="palettes"] + section{border-top:1px solid var(--divider-color);padding-top:12px;margin-top:12px}
        .identity{display:flex;align-items:center;gap:.5rem;margin:0 0 .75rem}
        .identity[hidden]{display:none}
        .identity img{width:40px;height:40px}
        .row{display:flex;flex-wrap:wrap;align-items:center;gap:8px;margin:9px 0}
        .effect-layout{display:grid;grid-template-columns:minmax(0,1fr);gap:16px}
        .effect-list,.effect-settings{min-width:0}
        .effect-list h2,.effect-settings h3{margin:0 0 .5rem}
        #catalog{display:grid;gap:4px;max-block-size:18rem;overflow:auto;padding:2px}
        #catalog article{display:flex;flex-wrap:wrap;align-items:center;gap:5px;padding:3px;border-radius:7px}
        #catalog article[data-active]{outline:2px solid var(--primary-color);outline-offset:-2px}
        #catalog .effect-choice{flex:1 1 8rem;text-align:start;border-color:transparent;padding:7px 5px;overflow-wrap:anywhere}
        #catalog .gt-help[open]{padding:.25rem .45rem}
        .effect-settings{border-block-start:1px solid var(--divider-color);padding-block-start:14px}
        #selectedDescription{margin:.3rem 0;line-height:1.4}
        #search,input,select{max-width:100%}
        @container (min-width:650px){
          .effect-layout{grid-template-columns:minmax(225px,15rem) minmax(0,1fr);gap:20px}
          #catalog{max-block-size:64vh}
          .effect-settings{border-block-start:0;padding-block-start:0;border-inline-start:1px solid var(--divider-color);padding-inline-start:18px}
        }
        button,input,select{font:inherit}
        button{padding:5px 8px;cursor:pointer;color:inherit;border:1px solid var(--divider-color);border-radius:6px;background:var(--card-background-color)}
        label{display:inline-flex;align-items:center;gap:5px}
        .advanced-field{display:flex;align-items:center;gap:8px;max-width:100%}
        .advanced-field label{flex-wrap:wrap;max-width:100%}
        .advanced-field input,.advanced-field select{max-width:100%}
        label[hidden],input[hidden]{display:none}
        input[type=number]{width:4em}
        #stops > span{display:flex;flex-wrap:wrap;align-items:center;gap:6px;margin:6px 0}
        small{color:var(--secondary-text-color)}
        button:disabled{cursor:default;opacity:.6}
        #previewStatus,#status{margin:.5rem 0;min-height:1.3em;color:var(--primary-text-color)}
      </style>
      <ha-card>
        <div class="identity" id="brand"><img src="${logo}" alt="" width="40" height="40"><strong>LumaFir</strong></div>
        <div class="effect-layout" data-section="effects">
        <section class="effect-list">
          <h2 data-text="effects.title"></h2>
          <div class="row">
            <input id="search" data-help="effects.search" type="search" data-label="effects.search.name" data-placeholder="effects.search.name">
            <select id="category" data-help="effects.category" data-label="effects.category.name"><option value="" data-text="effects.all"></option><option value="basic" data-text="effects.basic"></option><option value="linear" data-text="effects.linear"></option><option value="spatial" data-text="effects.spatial"></option></select>
            <label><input id="favorites" data-help="effects.favorites" type="checkbox"> <span data-text="effects.favorites.name"></span></label>
            <button id="refresh" data-text="effects.refresh.name" data-help="effects.refresh"></button>
          </div>
          <div id="catalog"></div>
        </section>
        <section class="effect-settings">
          <h3 id="selected" data-text="effects.previewTitle"></h3>
          <p id="selectedDescription"></p>
          <small id="selectedDetails"></small>
          <div class="row">
            <label><span data-text="effects.speed.name"></span> <input id="speed" data-help="effects.speed" type="number" min="0" max="100" value="50"></label>
            <label><span data-text="effects.scale.name"></span> <input id="scale" data-help="effects.scale" type="number" min="1" max="100" value="100"></label>
            <label><input id="reverse" data-help="effects.reverse" type="checkbox"> <span data-text="effects.reverse.name"></span></label>
            <label><span data-text="effects.palette.name"></span> <select id="color" data-help="effects.palette"></select></label>
          </div>
          <div id="advanced" class="row"></div>
          <div class="row"><button id="preview" data-text="effects.preview.name" data-help="effects.preview"></button><button id="cancel" data-text="effects.cancel.name" data-help="effects.cancel"></button><button id="keep" data-text="effects.keep.name" data-help="effects.keep"></button></div>
          <p role="status" id="previewStatus"></p>
          <div class="row">
            <label><span data-text="effects.preset.name"></span> <select id="preset" data-help="effects.preset"></select></label>
            <input id="presetName" data-help="effects.presetName" maxlength="24" data-placeholder="effects.presetName.name" data-label="effects.presetName.name">
            <button id="loadPreset" data-text="presets.load.name" data-help="presets.load"></button>
            <button id="renamePreset" data-text="presets.rename.name" data-help="presets.rename"></button>
            <button id="deletePreset" data-text="presets.delete.name" data-help="presets.delete"></button>
            <button id="savePreset" data-text="effects.savePreset.name" data-help="effects.savePreset"></button>
          </div>
        </section>
        </div>
        <section data-section="palettes">
          <h3 data-text="tabs.palettes.name"></h3>
          <div class="row">
            <button id="newPalette" data-text="effects.newPalette.name" data-help="effects.newPalette"></button>
            <button id="paletteRefresh" data-text="effects.refresh.name" data-help="effects.refresh"></button>
            <label><span data-text="effects.slot.name"></span> <select id="slot" data-help="effects.slot"></select></label>
            <input id="paletteName" data-help="effects.paletteName" maxlength="24" data-placeholder="effects.paletteName.name" data-label="effects.paletteName.name">
            <label><span data-text="effects.editor.name"></span> <select id="editor" data-help="effects.editor"><option value="simple" data-text="effects.simple"></option><option value="advanced" data-text="effects.advanced"></option></select></label>
            <label id="stepLabel" hidden><input id="stepped" data-help="effects.stepped" type="checkbox"> <span data-text="effects.stepped.name"></span></label>
          </div>
          <div id="stops"></div>
          <div class="row"><button id="addColor" data-text="effects.addColor.name" data-help="effects.addColor"></button><button id="savePalette" data-text="effects.savePalette.name" data-help="effects.savePalette"></button></div>
          <p role="status" id="paletteStatus"></p>
        </section>
        <section data-section="palettes">
          <h3 data-text="effects.sets"></h3>
          <div class="row">
            <input id="file" data-help="effects.file" type="file" accept=".json,application/json" data-label="effects.file.name">
            <button id="install" disabled data-text="effects.install.name" data-help="effects.install"></button><button id="export" data-text="effects.export.name" data-help="effects.export"></button>
          </div>
          <small id="package" data-text="effects.pickFile"></small>
        </section>
        <p role="status" id="status"></p>
      </ha-card>`;
    for (const id of ["search","category","favorites"]) this.node(id).oninput = () => this.render();
    this.bind("refresh", () => this.load());
    this.bind("paletteRefresh", () => this.load());
    this.bind("preview", () => this.startPreview(), "previewStatus");
    this.node("reverse").onchange = () => {
      if (this.previewActive && this.previewEffect === this.effect) {
        this.run(() => this.startPreview(), "previewStatus");
      }
    };
    this.bind("cancel", () => this.finishPreview("cancel", "confirmations.cancelPreview"), "previewStatus");
    this.bind("keep", () => this.finishPreview("keep", "confirmations.keepEffect"), "previewStatus");
    this.bind("savePreset", () => this.savePreset());
    this.bind("loadPreset", () => this.loadPreset());
    this.bind("renamePreset", () => this.changePreset("rename", {name: this.name("presetName")}));
    this.bind("deletePreset", async () => {
      if (window.confirm(this.t("presets.confirmDelete"))) await this.changePreset("delete");
    });
    this.bind("newPalette", () => this.newPalette(), "paletteStatus");
    this.bind("savePalette", () => this.savePalette(), "paletteStatus");
    this.bind("addColor", () => this.addColor(), "paletteStatus");
    this.bind("install", () => this.install());
    this.bind("export", () => this.download());
    this.node("file").onchange = () => this.run(() => this.readPack());
    this.node("slot").onchange = () => {
      this.node("paletteStatus").textContent = "";
      this.loadPalette();
    };
    this.node("preset").onchange = () => {
      if (!this.independentPresets) return this.loadPreset();
      this.node("presetName").value = this.selectedPreset()?.name || "";
      this.syncPreviewControls();
    };
    this.node("editor").onchange = () => this.syncPaletteControls();
  }

  node(id) { return this.shadowRoot.getElementById(id); }
  status(text) { this.node("status").textContent = text; }
  bind(id, action, feedback) { this.node(id).onclick = () => this.run(action, feedback); }
  showPreviewStatus(key) {
    this.previewMessage = key;
    if (this.t) this.node("previewStatus").textContent = key ? this.t(key) : "";
  }

  async startPreview() {
    const effect = this.catalog?.find(entry => entry.id === this.effect);
    if (!effect?.ready) throw localizedError("errors.effectReady");
    const settings = this.settings();
    this.showPreviewStatus("effects.starting");
    const result = await this.ws("preview", {effect: effect.id, seconds: 30, settings});
    if (!result.preview || result.effect !== effect.id) throw localizedError("errors.previewUnconfirmed");
    this.previewActive = true;
    this.previewEffect = effect.id;
    this.previewConfiguration = {effect: effect.id, settings};
    this.showPreviewStatus("confirmations.preview");
  }

  async finishPreview(operation, message) {
    const result = await this.ws(operation);
    if (result.preview) throw localizedError("errors.previewUnconfirmed");
    if (operation === "keep" && this.previewConfiguration?.effect === result.effect) {
      const entry = this.catalog.find(item => item.id === result.effect);
      if (entry?.settings) {
        entry.settings = {...this.previewConfiguration.settings, options: result.options};
      }
    }
    this.previewActive = false;
    this.previewEffect = null;
    this.showPreviewStatus(message);
  }

  setConfig(config) {
    if (!config?.entity) throw Error("Configure a LumaFir light entity");
    this.config = config;
    this.node("brand").hidden = Boolean(config.section);
    for (const section of this.shadowRoot.querySelectorAll("[data-section]")) {
      section.hidden = Boolean(config.section && config.section !== section.dataset.section);
    }
    this.start();
  }
  set hass(hass) {
    this._hass = hass;
    const light = hass.states?.[this.config?.entity];
    if (light && light !== this.lightState && typeof light.attributes?.preview === "boolean") {
      if (this.previewActive && !light.attributes.preview && this.previewMessage === "confirmations.preview") {
        this.showPreviewStatus("confirmations.previewEnded");
      }
      this.previewActive = light.attributes.preview;
      if (!this.previewActive) this.previewEffect = null;
    }
    this.lightState = light;
    this.syncLibraryControls();
    this.syncPreviewControls();
    if (!this.t && !this.translationPending) {
      this.translationPending = true;
      translator(language(hass.locale?.language || hass.language)).then(t => {
        if (!this.t) this.setTranslator(t);
      }).catch(error => this.status(error.message)).finally(() => { this.translationPending = false; });
    }
    this.start();
  }

  setTranslator(t) {
    if (this.t === t) return;
    this.t = t;
    localize(this.shadowRoot, t);
    for (const key of ["speed", "scale"]) linkRange(this.node(key), t("effects." + key + ".name"));
    this.status("");
    this.showPreviewStatus(this.previewMessage);
    this.syncLibraryControls();
    this.syncPaletteControls();
    this.showAdvanced(this.advancedEditor?.values ?? this.catalog?.find(entry => entry.id === this.effect)?.settings?.options);
    if (this.library) {
      this.selectors();
      this.render();
      this.drawStops(this.stops());
    }
    this.start();
  }
  connectedCallback() { this.start(); }

  start() {
    if (!this.isConnected || !this._hass || !this.config || !this.t || this.started) return;
    this.started = true;
    this.run(() => this.load());
  }
  ws(operation, data) {
    return this._hass.callWS({
      type: "gyvertwink_custom/effects", entity_id: this.config.entity, operation,
      ...(data ? {data} : {}),
    });
  }
  async run(action, feedback = "status") {
    if (!this.t || this.busy) return;
    this.busy = true;
    this.syncPreviewControls();
    try {
      await action();
    } catch (error) {
      if (feedback === "previewStatus") this.previewMessage = null;
      this.node(feedback).textContent = problem(error, this.t);
    } finally {
      this.busy = false;
      this.syncPreviewControls();
    }
  }
  async load() {
    const {catalog, library, effect_presets} = await this.ws("get");
    this.independentPresets = effect_presets === true;
    this.catalog = catalog;
    this.library = library;
    const firstLoad = !this.effect;
    const state = this.config.state;
    this.effect ??= catalog.find(entry => entry.id === state?.effect)?.id || catalog[0]?.id;
    this.selectors();
    const saved = this.catalog.find(entry => entry.id === this.effect)?.settings;
    if (firstLoad && state?.effect === this.effect) this.loadSettings({...saved, ...state});
    else if (saved) this.loadSettings(saved);
    else this.showAdvanced();
    this.render();
    this.loadPalette();
    if (this.independentPresets && this.effect && this.config.section !== "palettes") await this.refreshPresets();
  }
  syncPreviewControls() {
    const connected = this.lightState?.state !== "unavailable" && !this.lightState?.attributes?.calibrating;
    const effect = this.catalog?.find(entry => entry.id === this.effect);
    this.node("preview").disabled = this.busy || !connected || !effect?.ready;
    this.node("reverse").disabled = this.busy;
    const presetReady = this.presetEffect === this.effect && Boolean(this.presetSlots);
    this.node("preset").disabled = this.busy || (this.independentPresets && !presetReady);
    this.node("savePreset").disabled = this.busy || (this.independentPresets && !presetReady);
    for (const id of ["loadPreset", "renamePreset", "deletePreset"]) {
      const button = this.node(id);
      button.hidden = !this.independentPresets;
      if (button.nextElementSibling?.classList.contains("gt-help")) {
        button.nextElementSibling.hidden = button.hidden;
      }
      this.node(id).disabled = this.busy || !presetReady || !this.selectedPreset();
    }
    for (const id of ["cancel", "keep"]) this.node(id).disabled = this.busy || !connected || !this.previewActive;
  }

  showAdvanced(options) {
    const speedInput = this.node("speed");
    let timing = this.node("speedTiming");
    if (!timing) {
      timing = document.createElement("output");
      timing.id = "speedTiming";
      speedInput.closest(".gt-range").append(timing);
      speedInput.addEventListener("input", () => this.updateSpeedTiming());
      speedInput.addEventListener("change", () => this.updateSpeedTiming());
    }
    this.updateSpeedTiming();
    const visible = commonFields[this.effect];
    for (const id of ["speed", "scale", "reverse", "color"]) {
      const input = this.node(id);
      const container = input.closest(".gt-range") || input.closest("label");
      container.hidden = Boolean(visible && !visible.includes(id));
      const hint = container.nextElementSibling;
      if (hint?.classList.contains("gt-help")) hint.hidden = container.hidden;
    }
    this.advancedEditor = renderAdvanced(this.node("advanced"), this.effect,
      options ? structuredClone(options) : null, this.t, values => {
        if (this.effect !== "spiral") return;
        for (const id of ["speed", "reverse"]) {
          const input = this.node(id);
          const container = input.closest(".gt-range") || input.closest("label");
          container.hidden = values.mode === 1;
          if (container.nextElementSibling?.classList.contains("gt-help"))
            container.nextElementSibling.hidden = container.hidden;
        }
        const label = this.node("color").closest("label");
        label.hidden = !values.rainbow || values.mode === 3;
        if (label.nextElementSibling?.classList.contains("gt-help"))
          label.nextElementSibling.hidden = label.hidden;
      });
  }
  updateSpeedTiming() {
    const output = this.node("speedTiming");
    if (!output) return;
    output.hidden = this.effect !== "spiral";
    const speed = this.node("speed").valueAsNumber;
    const seconds = Math.floor(450000000 / (10000 + 19 * speed * speed)) / 1000;
    output.textContent = speed ? this.t("advanced.cycleSeconds", {seconds: seconds.toFixed(1)}) : this.t("advanced.motionStopped");
  }

  loadSettings(settings) {
    for (const key of ["speed", "scale"]) {
      const input = this.node(key);
      input.value = settings[key];
      syncRange(input);
    }
    this.node("reverse").checked = settings.reverse;
    if ([...this.node("color").options].some(option => Number(option.value) === settings.palette)) {
      this.node("color").value = settings.palette;
    }
    this.showAdvanced(settings.options);
  }
  options(id, items) {
    const select = this.node(id);
    const old = select.value;
    select.replaceChildren(...items.map(([value, text]) => new Option(text, value)));
    if (items.some(([value]) => String(value) === old)) select.value = old;
  }
  syncPaletteControls() {
    const simple = this.node("editor").value !== "advanced";
    for (const field of [this.node("stepLabel"), ...this.node("stops").querySelectorAll("[data-position]")]) {
      field.hidden = simple;
      if (field.nextElementSibling?.classList.contains("gt-help")) field.nextElementSibling.hidden = simple;
    }
  }

  syncLibraryControls() {
    const hidden = this._hass?.user?.is_admin !== true;
    for (const id of ["file", "install", "package"]) {
      const field = this.node(id);
      field.hidden = hidden;
      if (field.nextElementSibling?.classList.contains("gt-help")) field.nextElementSibling.hidden = hidden;
    }
  }

  selectors() {
    this.options("color", [
      ...[0, 1, 2, 3].map(i => [i, this.t("palette." + i)]),
      ...this.library.palettes.flatMap((item,i) => item ? [[4+i,item.name]] : []),
    ]);
    this.options("slot", this.library.palettes.map((item,i) => [i,item?.name || this.t("palette.custom", {number: i + 1})]));
    if (this.independentPresets) this.showPresetSlots();
    else this.options("preset", this.library.presets.map((item,i) => [i,item?.name || this.t("effects.presetSlot", {number: i + 1})]));
  }
  render() {
    if (!this.catalog) return;
    const list = this.node("catalog");
    list.replaceChildren();
    const query = this.node("search").value.trim().toLowerCase();
    const category = this.node("category").value;
    const favorites = this.library.favorites;
    this.paintSelection();
    for (const entry of this.catalog) {
      const name = this.t("effect." + entry.id);
      const description = this.t("effectDescription." + entry.id);
      const favorite = favorites.includes(entry.id);
      if (category && category !== entry.category ||
          this.node("favorites").checked && !favorite ||
          ![name, description, entry.author].join(" ").toLowerCase().includes(query)) continue;
      const item = document.createElement("article");
      item.dataset.effect = entry.id;
      if (entry.id === this.effect) item.dataset.active = "true";
      const title = document.createElement("button");
      title.className = "effect-choice";
      title.textContent = name;
      title.setAttribute("aria-pressed", String(entry.id === this.effect));
      title.onclick = () => this.run(async () => {
        const changed = this.effect !== entry.id;
        this.effect = entry.id;
        if (entry.settings) this.loadSettings(entry.settings);
        else this.showAdvanced();
        this.paintSelection();
        if (this.independentPresets && (changed || this.presetEffect !== this.effect)) {
          this.presetEffect = null;
          this.showPresetSlots();
          await this.refreshPresets();
        }
      });
      const star = document.createElement("button");
      star.textContent = favorite ? "★" : "☆";
      star.setAttribute("aria-label", this.t("effects.star.name"));
      star.onclick = () => this.run(async () => {
        const next = structuredClone(this.library);
        next.favorites = favorite ? favorites.filter(key => key !== entry.id) : [...favorites,entry.id];
        await this.save(next);
      });
      item.append(title, star);
      help(title, "effects.select", this.t);
      help(star, "effects.star", this.t);
      list.append(item);
    }
  }
  paintSelection() {
    const entry = this.catalog.find(row => row.id === this.effect);
    this.node("selected").textContent = this.t(entry ? "effect." + entry.id : "effects.previewTitle");
    this.node("selectedDescription").textContent = entry ? this.t("effectDescription." + entry.id) : "";
    this.node("selectedDetails").textContent = entry
      ? [entry.author, entry.version, !entry.ready && this.t("effects.needMap", {dimensions: entry.dimensions})]
          .filter(Boolean).join(" · ")
      : "";
    for (const row of this.node("catalog").children) {
      const selected = row.dataset.effect === this.effect;
      row.toggleAttribute("data-active", selected);
      row.querySelector(".effect-choice").setAttribute("aria-pressed", String(selected));
    }
  }
  settings() {
    if (!["speed", "scale"].every(id => this.node(id).closest("[hidden]") ||
      (this.node(id).checkValidity() && this.node(id).value !== ""))) {
      throw localizedError("errors.effectSettings");
    }
    const options = this.advancedEditor?.read();
    return {
      speed: this.node("speed").valueAsNumber,
      scale: options?.sparks === undefined ? this.node("scale").valueAsNumber : options.sparks + 1,
      reverse: this.node("reverse").checked, palette: Number(this.node("color").value),
      ...(options ? {options} : {}),
    };
  }
  name(id) {
    const value = this.node(id).value.trim();
    if (!value || new TextEncoder().encode(value).length > 24) throw localizedError("errors.shortName");
    return value;
  }
  async save(next, operation = "save") {
    this.library = await this.ws(operation, next);
    this.selectors();
    this.render();
  }
  selectedPreset() {
    return this.presetSlots?.[Number(this.node("preset").value)] || null;
  }

  showPresetSlots() {
    const slots = this.presetEffect === this.effect ? this.presetSlots : [];
    this.options("preset", slots.map((item, index) => [
      index, item ? `${index + 1}. ${item.name}` : this.t("effects.presetSlot", {number: index + 1}),
    ]));
  }

  async refreshPresets() {
    const effect = this.effect;
    const slots = await this.ws("preset_list", {effect});
    this.presetSlots = slots;
    this.presetEffect = effect;
    this.showPresetSlots();
    this.node("presetName").value = this.selectedPreset()?.name || "";
  }

  async changePreset(operation, data = {}) {
    try {
      this.presetSlots = await this.ws("preset_" + operation, {
        effect: this.effect, slot: Number(this.node("preset").value),
        expected: this.selectedPreset(), ...data,
      });
    } catch (error) {
      try { await this.refreshPresets(); } catch { /* Retain the original request error. */ }
      throw error;
    }
    this.showPresetSlots();
    this.node("presetName").value = this.selectedPreset()?.name || "";
    this.status(this.t("presets.changed"));
  }

  async savePreset() {
    if (!this.effect || !this.library) throw localizedError("errors.effectSelect");
    if (this.independentPresets) {
      const preset = {name: this.name("presetName"), settings: this.settings()};
      if (this.selectedPreset() && !window.confirm(this.t("presets.confirmOverwrite"))) return;
      await this.changePreset("save", {preset});
      return;
    }
    const next = structuredClone(this.library);
    next.presets[Number(this.node("preset").value)] = {
      name: this.name("presetName"), effect: this.effect, settings: this.settings(),
    };
    await this.save(next);
    this.status(this.t("confirmations.preset"));
  }
  loadPreset() {
    if (this.independentPresets) {
      const preset = this.selectedPreset();
      if (preset) {
        this.loadSettings(preset.settings);
        this.status(this.t("presets.loaded"));
      }
      return;
    }
    const preset = this.library?.presets[Number(this.node("preset").value)];
    if (!preset) return;
    this.effect = preset.effect;
    this.node("presetName").value = preset.name;
    this.loadSettings(preset.settings);
    this.render();
    this.syncPreviewControls();
  }

  loadPalette() {
    if (!this.library) return;
    const selected = this.library.palettes[Number(this.node("slot").value)];
    this.node("paletteName").value = selected?.name || "";
    this.node("editor").value = selected ? "advanced" : "simple";
    this.node("stepLabel").hidden = !selected;
    this.node("stepped").checked = selected?.stepped || false;
    this.drawStops(selected?.stops || [{position:0,rgb:0x143e99},{position:255,rgb:0x20d1af}]);
  }
  newPalette() {
    if (!this.library) throw localizedError("errors.request");
    const slot = this.library.palettes.findIndex(item => item === null);
    if (slot === -1) throw localizedError("errors.paletteFull");
    this.node("slot").value = slot;
    this.loadPalette();
    this.node("paletteStatus").textContent = this.t("effects.newPalette.ready");
    this.node("paletteName").focus();
  }
  drawStops(stops) {
    const container = this.node("stops");
    container.replaceChildren();
    stops.forEach((stop, i) => {
      const row = document.createElement("span");
      const color = document.createElement("input");
      color.type = "color";
      color.value = "#" + stop.rgb.toString(16).padStart(6, "0");
      color.setAttribute("aria-label", this.t("effects.color.name") + " " + (i + 1));
      const position = document.createElement("input");
      position.type = "number";
      position.min = "0";
      position.max = "255";
      position.value = stop.position;
      position.required = true;
      const label = document.createElement("label");
      label.dataset.position = "";
      label.textContent = this.t("effects.position.name");
      label.append(position);
      position.setAttribute("aria-label", this.t("effects.position.name") + " " + (i + 1));
      const remove = document.createElement("button");
      remove.textContent = this.t("effects.remove.name");
      remove.disabled = stops.length <= 2;
      remove.onclick = () => this.drawStops(this.stops().filter((_, j) => j !== i));
      row.append(color, label, remove);
      help(color, "effects.color", this.t);
      help(position, "effects.position", this.t);
      help(remove, "effects.remove", this.t);
      container.append(row);
    });
    this.syncPaletteControls();
  }
  stops() {
    const rows = [...this.node("stops").children];
    const advanced = this.node("editor").value === "advanced";
    return rows.map((row,i) => ({
      position: advanced ? row.querySelector('input[type="number"]').valueAsNumber : Math.round(i * 255 / (rows.length - 1)),
      rgb: parseInt(row.querySelector('input[type="color"]').value.slice(1), 16),
    }));
  }
  addColor() {
    const stops = this.stops();
    if (stops.length < 2 || stops.length >= 8) throw localizedError("errors.stops");
    const last = stops.pop();
    stops.push({position: Math.round((last.position + stops.at(-1).position) / 2), rgb:last.rgb}, last);
    this.drawStops(stops);
  }
  async savePalette() {
    if (!this.library) throw localizedError("errors.stops");
    const stops = this.stops();
    if (stops.length < 2 || stops[0].position !== 0 || stops.at(-1).position !== 255 ||
        stops.some((stop,i) => !Number.isInteger(stop.position) || (i > 0 && stop.position <= stops[i-1].position))) {
      throw localizedError("errors.positions");
    }
    const next = structuredClone(this.library);
    next.palettes[Number(this.node("slot").value)] = {
      name: this.name("paletteName"), stops,
      stepped: this.node("editor").value === "advanced" && this.node("stepped").checked,
    };
    await this.save(next);
    this.node("paletteStatus").textContent = this.t("confirmations.palette");
  }
  async readPack() {
    this.pack = null;
    this.node("install").disabled = true;
    const [file] = this.node("file").files;
    if (!file) return;
    if (file.size > 100000) throw localizedError("errors.largePack");
    const bundle = JSON.parse(await file.text());
    const library = bundle.library;
    if (bundle.format !== format || !Array.isArray(library?.palettes) ||
        !Array.isArray(library?.presets) || !Array.isArray(library?.favorites)) {
      throw localizedError("errors.packFormat");
    }
    this.pack = library;
    const banks = library.effect_presets;
    if (banks !== undefined && (!banks || typeof banks !== "object" ||
        Array.isArray(banks) || Object.values(banks).some(slots => !Array.isArray(slots) || slots.length !== 10))) {
      throw localizedError("errors.packFormat");
    }
    const names = [...library.palettes, ...library.presets, ...Object.values(banks || {}).flat()]
      .filter(Boolean).map(item => item.name);
    this.node("package").textContent = names.join(", ") || this.t("effects.empty");
    this.node("install").disabled = false;
  }
  async install() {
    if (!this.pack || !window.confirm(this.t("confirmations.install"))) return;
    await this.save(this.pack, "restore");
    if (this.independentPresets && this.effect) await this.refreshPresets();
    this.pack = null;
    this.node("install").disabled = true;
    this.node("package").textContent = this.t("confirmations.installed");
  }
  async download() {
    const {library} = await this.ws("backup");
    const data = JSON.stringify({format, library}, null, 2);
    const url = URL.createObjectURL(new Blob([data], {type:"application/json"}));
    const link = document.createElement("a");
    link.href = url;
    link.download = "gyvertwink-effects-library.json";
    link.click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  }
}
if (!customElements.get("gyvertwink-effect-catalog")) {
  customElements.define("gyvertwink-effect-catalog", EffectCatalog);
}
