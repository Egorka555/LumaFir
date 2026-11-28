import { help, localizedError } from "./i18n.mjs?v=0.6.1";
import { linkRange } from "./range.mjs";

const layouts = {
  fire: [["height", 1, 100], ["intensity", 0, 100], ["flicker", 0, 100], ["sparks", 0, 10]],
  ring: [["background", "color"], ["ring", "color"], ["count", 1, 3],
    ["softEdge", "checkbox"], ["breathe", "checkbox"], ["minBrightness", 1, 100],
    ["maxBrightness", 1, 100], ["breatheSpeed", 1, 100], ["topIsLowY", "checkbox"]],
  paint: [["colorMode", ["sequential", "randomPalette", "randomRgb"]],
    ["direction", ["down", "up", "alternate"]], ["border", ["flat", "wavy", "irregular"]],
    ["irregularity", 0, 100], ["softEdge", "checkbox"], ["blendWidth", 1, 100],
    ["contrast", 0, 100], ["holdSeconds", 0, 3600], ["topIsLowY", "checkbox"]],
  spiral: [["mode", ["spiralSnake", "spiralWhole", "spiralOpposing", "spiralPaint"]],
    ["finish", ["spiralStop", "spiralRotate", "spiralUnwind", "spiralForever", "spiralRecolor"]],
    ["first", "color"], ["second", "color"], ["background", "color"],
    ["turns", 1, 15], ["width", 1, 100], ["length", 1, 100], ["count", 1, 5],
    ["speedSecond", 0, 100], ["rotationSpeed", 0, 100],
    ["holdSeconds", 0, 30], ["phaseOffset", 0, 100],
    ["collision", ["spiralPass", "spiralBounce", "spiralFireworks", "spiralRandom"]],
    ["sparkCount", 0, 40], ["sparkDuration", 1, 100],
    ["smooth", "checkbox"], ["trail", "checkbox"], ["secondEnabled", "checkbox"],
    ["synchronous", "checkbox"], ["symmetric", "checkbox"],
    ["topIsLowY", "checkbox"], ["reverseRotation", "checkbox"], ["autoColors", "checkbox"]],
  snowfall: [["run", ["fillTree", "noAccumulation", "bottomThird"]],
    ["clear", ["instant", "globalFade", "melt", "avalanche", "randomClear"]],
    ["flake", ["single", "meteor"]], ["falling", "color"], ["accumulated", "color"],
    ["intensity", 1, 100], ["fallSpeed", 1, 100], ["fillSpeed", 1, 100], ["clearSpeed", 1, 100],
    ["sway", "checkbox"], ["topIsLowY", "checkbox"]],
};

export const commonFields = {
  fire: ["speed", "color"],
  ring: ["speed", "scale", "reverse"],
  paint: ["speed"],
  snowfall: [],
  spiral: ["speed", "reverse"],
};

function visible(key, options) {
  if (["minBrightness", "maxBrightness", "breatheSpeed"].includes(key)) return options.breathe;
  if (key === "contrast") return options.colorMode === 2;
  if (key === "blendWidth") return options.softEdge;
  if (key === "clearSpeed") return options.run !== 1 && options.clear !== 0;
  if (["clear", "accumulated", "fillSpeed"].includes(key)) return options.run !== 1;
  return true;
}

export function renderAdvanced(host, effect, values, t) {
  host.replaceChildren();
  const layout = layouts[effect];
  if (!layout || !values) return null;
  const fields = new Map();
  const refreshVisibility = () => {
    for (const [key, field] of fields) field.hidden = !visible(key, values);
    if (colors) colors.hidden = effect === "spiral" ? values.autoColors : values.colorMode === 2;
  };
  let colors;

  function field(parent, key, type, maximum, label, value, update) {
    const area = document.createElement("div");
    area.className = "advanced-field";
    const title = document.createElement("label");
    title.textContent = label;
    const input = document.createElement(Array.isArray(type) ? "select" : "input");
    if (Array.isArray(type)) {
      input.replaceChildren(...type.map((mode, i) => new Option(t("advanced.mode." + mode), i)));
      input.value = value;
    } else if (typeof type === "number") {
      input.type = "number";
      input.min = type;
      input.max = maximum;
      input.value = value;
      input.required = true;
    } else {
      input.type = type;
      if (type === "color") input.value = "#" + value.toString(16).padStart(6, "0");
      else input.checked = value;
    }
    input.oninput = () => {
      if (!input.validity.valid) return;
      update(type === "color" ? parseInt(input.value.slice(1), 16)
        : type === "checkbox" ? input.checked : Number(input.value));
      refreshVisibility();
    };
    title.append(input);
    area.append(title);
    parent.append(area);
    help(input, "advanced." + key, t);
    if (typeof type === "number") {
      linkRange(input, label);
      input.addEventListener("change", input.oninput);
    }
    return area;
  }

  for (const [key, type, maximum] of layout) {
    if (values[key] === undefined) continue;
    const label = effect === "fire" && key === "intensity" ? "fireIntensity"
      : effect === "spiral" && key === "mode" ? "spiralMode"
      : effect === "spiral" && key === "finish" ? "spiralFinish"
      : effect === "spiral" && key === "count" ? "spiralCount"
      : effect === "spiral" && key === "length" ? "spiralLength"
      : effect === "spiral" && key === "holdSeconds" ? "spiralHoldSeconds"
      : effect === "spiral" && key === "collision" ? "spiralCollision"
      : effect === "spiral" && key === "background" ? "spiralBackground"
      : key;
    fields.set(key, field(host, label, type, maximum, t("advanced." + label + ".name"),
      values[key], value => { values[key] = value; }));
  }

  if ((effect === "paint" || effect === "spiral") && Array.isArray(values.colors)) {
    colors = document.createElement("div");
    colors.className = "row";
    host.append(colors);
    const drawColors = () => {
      colors.replaceChildren();
      values.colors.forEach((color, index) => field(colors, "colors", "color", undefined,
        t("advanced.colors.name") + " " + (index + 1), color,
        next => { values.colors[index] = next; }));
      for (const [key, enabled, mutate] of [
        ["addColor", values.colors.length < 8, () => values.colors.push(values.colors.at(-1))],
        ["removeColor", values.colors.length > 2, () => values.colors.pop()],
      ]) {
        const button = document.createElement("button");
        button.textContent = t("advanced." + key + ".name");
        button.disabled = !enabled;
        button.onclick = () => { mutate(); drawColors(); };
        colors.append(button);
        help(button, "advanced." + key, t);
      }
    };
    drawColors();
  }
  refreshVisibility();
  return {
    values,
    read() {
      if ([...host.querySelectorAll("input")].some(input => !input.closest("[hidden]") && !input.checkValidity()))
        throw localizedError("advanced.invalid");
      if (effect === "ring" && values.minBrightness > values.maxBrightness)
        throw localizedError("advanced.brightnessError");
      return structuredClone(values);
    },
  };
}
