import { help, localizedError } from "./i18n.mjs?v=0.7.1";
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
    ["turns", 1, 15], ["width", 1, 100], ["widthSecond", 1, 100], ["spacing", 0, 100],
    ["length", 1, 100], ["lengthSecond", 1, 100], ["count", 1, 5],
    ["speedSecond", 0, 100], ["rotationSpeed", 0, 100],
    ["holdSeconds", 0, 30], ["phaseOffset", 0, 100],
    ["collision", ["spiralPass", "spiralBounce", "spiralFireworks", "spiralRandom"]],
    ["sparkCount", 0, 40], ["sparkDuration", 1, 100],
    ["crossing", ["crossNearest", "crossFirst", "crossSecond", "crossBlend"]],
    ["contrast", 0, 100], ["trailBrightness", 0, 100], ["pauseOnCollision", "checkbox"],
    ["smooth", "checkbox"], ["stepMotion", "checkbox"], ["trail", "checkbox"],
    ["rainbow", "checkbox"], ["secondEnabled", "checkbox"],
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
  spiral: ["speed", "reverse", "color"],
};

function visible(key, options, effect) {
  if (effect === "spiral") {
    const paired = options.mode === 2 || options.mode === 3;
    if (key === "secondEnabled") return options.mode !== 0;
    if (["widthSecond", "symmetric", "phaseOffset", "crossing"].includes(key)) {
      if (options.mode === 0 || !options.secondEnabled) return false;
      if (key === "phaseOffset") return !options.symmetric;
    }
    if (["speedSecond", "lengthSecond", "synchronous"].includes(key)) {
      if (!paired || !options.secondEnabled) return false;
      if (key === "speedSecond") return !options.synchronous;
      if (key === "lengthSecond") return options.mode === 2;
    }
    if (key === "collision") return options.mode === 2 && options.secondEnabled;
    if (["sparkCount", "sparkDuration", "pauseOnCollision"].includes(key))
      return options.mode === 2 && options.secondEnabled && [2, 3].includes(options.collision);
    if (key === "finish") return options.mode === 3;
    if (key === "holdSeconds") return options.mode !== 1 && !(options.mode === 3 && options.finish === 3);
    if (key === "rotationSpeed" || key === "reverseRotation")
      return options.mode === 1 || (options.mode === 3 && options.finish !== 0);
    if (key === "autoColors") return options.mode === 3 && options.finish === 4;
    if (key === "contrast") return options.mode === 3 && options.finish === 4 && !options.autoColors;
    if (key === "length" || key === "trail") return options.mode === 0 || options.mode === 2;
    if (key === "trailBrightness") return (options.mode === 0 || options.mode === 2) && options.trail;
    if (key === "rainbow") return options.mode !== 3;
    if (key === "first" || key === "second") {
      if (options.mode === 3 && options.finish === 4 && !options.autoColors) return false;
      if (key === "second") return options.mode !== 0 && options.secondEnabled;
    }
  }
  if (["minBrightness", "maxBrightness", "breatheSpeed"].includes(key)) return options.breathe;
  if (key === "contrast") return options.colorMode === 2;
  if (key === "blendWidth") return options.softEdge;
  if (key === "clearSpeed") return options.run !== 1 && options.clear !== 0;
  if (["clear", "accumulated", "fillSpeed"].includes(key)) return options.run !== 1;
  return true;
}

export function renderAdvanced(host, effect, values, t, onChange = () => {}) {
  host.replaceChildren();
  const layout = layouts[effect];
  if (!layout || !values) return null;
  const fields = new Map();
  const spiralGroups = new Map();
  if (effect === "spiral") {
    for (const id of ["basic", "colors", "opposing", "finish", "fireworks"]) {
      const section = document.createElement("details");
      section.open = true;
      section.style.flex = "1 1 100%";
      section.style.border = "1px solid var(--divider-color)";
      section.style.borderRadius = "8px";
      section.style.padding = "9px";
      const caption = document.createElement("summary");
      caption.textContent = t("advanced.spiralGroup." + id);
      caption.style.cursor = "pointer";
      caption.style.fontWeight = "600";
      const content = document.createElement("div");
      content.className = "row";
      section.append(caption, content);
      host.append(section);
      spiralGroups.set(id, content);
    }
  }
  const spiralGroup = key => {
    if (["first", "second", "background", "autoColors", "rainbow", "contrast", "crossing"].includes(key)) return "colors";
    if (["secondEnabled", "speedSecond", "widthSecond", "lengthSecond",
      "synchronous", "symmetric", "phaseOffset", "collision"].includes(key)) return "opposing";
    if (["finish", "holdSeconds", "rotationSpeed", "reverseRotation"].includes(key)) return "finish";
    if (["sparkCount", "sparkDuration", "pauseOnCollision"].includes(key)) return "fireworks";
    return "basic";
  };
  const refreshVisibility = () => {
    for (const [key, field] of fields) field.hidden = !visible(key, values, effect);
    if (colors) colors.hidden = effect === "spiral" ? values.autoColors || values.finish !== 4 || values.mode !== 3 : values.colorMode === 2;
    for (const content of spiralGroups.values())
      content.parentElement.hidden = ![...content.children].some(child => !child.hidden);
    onChange(values);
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
    let timing;
    const updateTiming = () => {
      if (!timing) return;
      const speed = Number(input.value);
      const seconds = Math.floor(450000000 / (10000 + 19 * speed * speed)) / 1000;
      timing.textContent = speed ? t("advanced.cycleSeconds", {seconds: seconds.toFixed(1)}) : t("advanced.motionStopped");
    };
    if (effect === "spiral" && ["speedSecond", "rotationSpeed"].includes(key)) {
      timing = document.createElement("output");
      area.append(timing);
      input.addEventListener("input", updateTiming);
      input.addEventListener("change", updateTiming);
      updateTiming();
    }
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
    const parent = effect === "spiral" ? spiralGroups.get(spiralGroup(key)) : host;
    fields.set(key, field(parent, label, type, maximum, t("advanced." + label + ".name"),
      values[key], value => { values[key] = value; }));
  }

  if ((effect === "paint" || effect === "spiral") && Array.isArray(values.colors)) {
    colors = document.createElement("div");
    colors.className = "row";
    (effect === "spiral" ? spiralGroups.get("colors") : host).append(colors);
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
      if (effect === "spiral" && values.mode === 3 && values.finish === 4 && !values.autoColors) {
        const colors = values.colors;
        const distance = (a, b) => Math.max(...[16, 8, 0].map(shift => Math.abs((a >> shift & 255) - (b >> shift & 255))));
        const threshold = Math.floor(values.contrast * 255 / 100);
        if (colors.length < 4 || colors.length % 2 || colors.some((color, i) => {
          const pair = i - i % 2;
          return distance(color, colors[pair + (i % 2 ? 0 : 1)]) < threshold ||
            [2, 1].some(back => distance(color, colors[(pair + colors.length - back) % colors.length]) < threshold);
        })) throw localizedError("advanced.colorCycleError");
      }
      return structuredClone(values);
    },
  };
}
