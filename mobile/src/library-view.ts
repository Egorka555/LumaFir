import { ApiError, type LumaFirApi } from "./api.ts";
import { errorText, type Translate } from "./i18n.ts";
import {
  builtinPalettes, evenStops, fromHex, gradient, hex, maxStops, nameProblem, paletteProblem, paletteSlots,
  type EffectPreset, type Library, type Palette, type PresetSettings,
} from "./library.ts";
import { $, escape, toast } from "./ui.ts";

export interface LibraryContext {
  t: Translate;
  api: LumaFirApi;
  library: Library;
  setLibrary(library: Library): void;
}

// ---------- Palettes sheet ----------

export function openPalettes(sheet: HTMLElement, ctx: LibraryContext, onClose: () => void) {
  const { t } = ctx;
  let editing: { slot: number; palette: Palette } | null = null;

  const close = () => { sheet.hidden = true; sheet.innerHTML = ""; onClose(); };
  const save = async (next: Library, message: string) => {
    try {
      ctx.library = await ctx.api.saveLibrary(next);
      ctx.setLibrary(ctx.library);
      toast(t(message));
      editing = null;
    } catch (error) {
      toast(errorText(error, t), "error");
    }
    render();
  };

  function render() {
    const library = ctx.library;
    sheet.hidden = false;
    if (!editing) {
      sheet.innerHTML = `
        <div class="sheet-body" role="dialog" aria-modal="true" aria-labelledby="paletteTitle">
          <header><h2 id="paletteTitle">${escape(t("lib.palettes"))}</h2>
            <button class="ghost" id="closeSheet" aria-label="${escape(t("sheet.close"))}">✕</button></header>
          <h3 class="group">${escape(t("lib.builtin"))}</h3>
          <p class="muted small">${[0, 1, 2, 3].map(id => escape(t("palette." + id))).join(" · ")}</p>
          <h3 class="group">${escape(t("lib.custom"))}</h3>
          <ul class="list">${library.palettes.slice(0, paletteSlots).map((palette, slot) => `<li>
            <button class="row-button palette-row" data-slot="${slot}">
              <strong>${escape(palette?.name || t("lib.emptySlot", { number: slot + 1 }))}</strong>
              ${palette ? `<span class="swatch" style="background:${gradient(palette)}"></span>` : `<span>${escape(t("effects.newPalette.name"))}</span>`}
            </button></li>`).join("")}</ul>
        </div>`;
      $(sheet, "#closeSheet").onclick = close;
      for (const button of sheet.querySelectorAll<HTMLElement>("[data-slot]")) {
        button.onclick = () => {
          const slot = Number(button.dataset.slot);
          const current = library.palettes[slot];
          editing = { slot, palette: current ? structuredClone(current)
            : { name: "", stepped: false, stops: evenStops([0x143e99, 0x20d1af]) } };
          render();
        };
      }
      return;
    }
    const { slot, palette } = editing;
    const exists = Boolean(library.palettes[slot]);
    sheet.innerHTML = `
      <div class="sheet-body" role="dialog" aria-modal="true" aria-labelledby="paletteTitle">
        <header><button class="ghost" id="backToList" aria-label="${escape(t("connect.back"))}">‹</button>
          <h2 id="paletteTitle">${escape(t("lib.customSlot", { number: slot + 1 }))}</h2>
          <button class="ghost" id="closeSheet" aria-label="${escape(t("sheet.close"))}">✕</button></header>
        <div class="swatch big" style="background:${gradient(palette)}"></div>
        <label class="field">${escape(t("effects.paletteName.name"))}
          <input id="paletteName" maxlength="24" value="${escape(palette.name)}"></label>
        <ol class="stops">${palette.stops.map((stop, i) => `<li>
          <input type="color" data-color="${i}" value="${hex(stop.rgb)}" aria-label="${escape(t("effects.color.name"))} ${i + 1}">
          <span class="muted small">${stop.position}</span>
          <button data-remove="${i}" ${palette.stops.length <= 2 ? "disabled" : ""} aria-label="${escape(t("effects.remove.name"))}">✕</button>
        </li>`).join("")}</ol>
        <button id="addColor" class="wide" ${palette.stops.length >= maxStops ? "disabled" : ""}>+ ${escape(t("effects.addColor.name"))}</button>
        <label class="check"><input type="checkbox" id="stepped" ${palette.stepped ? "checked" : ""}> ${escape(t("effects.stepped.name"))}</label>
        <p class="muted small">${escape(t("lib.paletteNote"))}</p>
        <div class="button-row">
          ${exists ? `<button id="deletePalette" class="danger">${escape(t("lib.deletePalette"))}</button>` : ""}
          <button id="savePalette" class="accent">${escape(t("effects.savePalette.name"))}</button>
        </div>
      </div>`;
    const colors = () => palette.stops.map(stop => stop.rgb);
    $(sheet, "#closeSheet").onclick = close;
    $(sheet, "#backToList").onclick = () => { editing = null; render(); };
    ($(sheet, "#paletteName") as HTMLInputElement).oninput = event => { palette.name = (event.target as HTMLInputElement).value; };
    for (const input of sheet.querySelectorAll<HTMLInputElement>("[data-color]")) {
      input.oninput = () => {
        palette.stops[Number(input.dataset.color)].rgb = fromHex(input.value);
        $(sheet, ".swatch.big").style.background = gradient(palette);
      };
    }
    for (const button of sheet.querySelectorAll<HTMLElement>("[data-remove]")) {
      button.onclick = () => {
        palette.stops = evenStops(colors().filter((_, i) => i !== Number(button.dataset.remove)));
        render();
      };
    }
    $(sheet, "#addColor").onclick = () => { palette.stops = evenStops([...colors(), colors().at(-1)!]); render(); };
    ($(sheet, "#stepped") as HTMLInputElement).onchange = event => {
      palette.stepped = (event.target as HTMLInputElement).checked;
      render();
    };
    $(sheet, "#savePalette").onclick = () => {
      palette.name = palette.name.trim();
      const problem = paletteProblem(palette);
      if (problem) return toast(t(problem), "error");
      const next = structuredClone(library);
      next.palettes[slot] = palette;
      void save(next, "confirmations.palette");
    };
    const remove = sheet.querySelector<HTMLElement>("#deletePalette");
    if (remove) remove.onclick = () => {
      if (!window.confirm(t("lib.confirmDeletePalette"))) return;
      const next = structuredClone(library);
      next.palettes[slot] = null;
      void save(next, "lib.paletteDeleted");
    };
  }

  sheet.onclick = event => { if (event.target === sheet) close(); };
  render();
}

export function paletteName(id: number, library: Library | null, t: Translate): string {
  if (id < builtinPalettes) return t("palette." + id);
  return library?.palettes[id - builtinPalettes]?.name || t("palette.custom", { number: id - builtinPalettes + 1 });
}

// ---------- Presets inside the effect settings sheet ----------

export interface PresetContext {
  t: Translate;
  api: LumaFirApi;
  effect: string;
  read(): PresetSettings; // current settings in the sheet
  load(settings: PresetSettings): void; // put preset settings into the sheet
}

export async function renderPresets(host: HTMLElement, ctx: PresetContext) {
  const { t } = ctx;
  host.innerHTML = `<div class="loading small-spinner" aria-busy="true"></div>`;
  let slots: (EffectPreset | null)[];
  try {
    slots = await ctx.api.effectPresets(ctx.effect);
  } catch (error) {
    host.innerHTML = `<p class="muted small">${escape(errorText(error, t))}</p>`;
    return;
  }
  const draw = () => {
    const free = slots.findIndex(slot => !slot);
    host.innerHTML = `
      <h3 class="group">${escape(t("lib.presets"))}</h3>
      ${slots.some(Boolean) ? "" : `<p class="muted small">${escape(t("lib.noPresets"))}</p>`}
      <ul class="list presets">${slots.map((slot, i) => slot ? `<li class="preset">
        <button class="row-button" data-load="${i}"><strong>${escape(slot.name)}</strong>
          <span>${escape(t("effects.presetSlot", { number: i + 1 }))} · ${escape(t("presets.load.name"))}</span></button>
        <button data-rename="${i}" aria-label="${escape(t("presets.rename.name"))}">✎</button>
        <button data-delete="${i}" class="danger" aria-label="${escape(t("presets.delete.name"))}">✕</button>
      </li>` : "").join("")}</ul>
      <form id="presetForm" class="preset-form">
        <input id="presetName" maxlength="24" placeholder="${escape(t("effects.presetName.name"))}" aria-label="${escape(t("effects.presetName.name"))}">
        <select id="presetSlot" aria-label="${escape(t("effects.slot.name"))}">${slots.map((slot, i) =>
          `<option value="${i}" ${i === (free === -1 ? 0 : free) ? "selected" : ""}>${escape(t("effects.presetSlot", { number: i + 1 }))}${slot ? " · " + escape(slot.name) : ""}</option>`).join("")}</select>
        <button class="primary">${escape(t("effects.savePreset.name"))}</button>
      </form>`;
    const change = async (slot: number, body: Parameters<LumaFirApi["changePreset"]>[3], message: string) => {
      try {
        slots = await ctx.api.changePreset(ctx.effect, slot, slots[slot], body);
        toast(t(message));
      } catch (error) {
        toast(errorText(error, t), "error");
        if (error instanceof ApiError && error.code === "preset_changed") {
          slots = await ctx.api.effectPresets(ctx.effect).catch(() => slots);
        }
      }
      draw();
    };
    for (const button of host.querySelectorAll<HTMLElement>("[data-load]")) {
      button.onclick = () => {
        const preset = slots[Number(button.dataset.load)];
        if (!preset) return;
        ctx.load(preset.settings);
        toast(t("presets.loaded"));
      };
    }
    for (const button of host.querySelectorAll<HTMLElement>("[data-rename]")) {
      button.onclick = () => {
        const slot = Number(button.dataset.rename);
        const name = window.prompt(t("presets.rename.name"), slots[slot]?.name || "")?.trim();
        if (name === undefined || name === slots[slot]?.name) return;
        if (nameProblem(name)) return toast(t("errors.shortName"), "error");
        void change(slot, { operation: "rename", name }, "presets.changed");
      };
    }
    for (const button of host.querySelectorAll<HTMLElement>("[data-delete]")) {
      button.onclick = () => {
        if (!window.confirm(t("presets.confirmDelete"))) return;
        void change(Number(button.dataset.delete), { operation: "delete" }, "presets.changed");
      };
    }
    ($(host, "#presetForm") as HTMLFormElement).onsubmit = event => {
      event.preventDefault();
      const name = ($(host, "#presetName") as HTMLInputElement).value.trim();
      const slot = Number(($(host, "#presetSlot") as HTMLSelectElement).value);
      if (nameProblem(name)) return toast(t("errors.shortName"), "error");
      if (slots[slot] && !window.confirm(t("presets.confirmOverwrite"))) return;
      let settings: PresetSettings;
      try {
        settings = ctx.read();
      } catch (error) {
        return toast(errorText(error, t), "error");
      }
      void change(slot, { operation: "save", preset: { name, settings } }, "confirmations.preset");
    };
  };
  draw();
}
