import { help, localizedError } from "./i18n.mjs?v=0.8.1";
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
  snake: [["first", "color"], ["length", 1, 395], ["speed", 0, 395],
    ["reverse", "checkbox"], ["smooth", "checkbox"], ["secondEnabled", "checkbox"],
    ["count", 1, 5], ["spacing", 0, 395], ["colorMode", ["singleColor", "paletteColor", "automaticColor"]],
    ["fadingTail", "checkbox"], ["background", "color"], ["backgroundBrightness", 0, 100],
    ["second", "color"], ["lengthSecond", 1, 395], ["speedSecond", 0, 395],
    ["countSecond", 1, 5], ["spacingSecond", 0, 395], ["smoothSecond", "checkbox"],
    ["fadingTailSecond", "checkbox"], ["colorModeSecond", ["singleColor", "paletteColor", "automaticColor"]],
    ["interaction", ["spiralPass", "spiralBounce", "spiralFireworks", "spiralRandom"]],
    ["randomMask", "mask"], ["overlap", ["crossBlend", "crossFirst", "crossSecond"]]],
  spiral: [["mode", ["spiralSnake", "spiralWhole", "spiralOpposing", "spiralPaint"]],
    ["first", "color"], ["turns", 1, 15], ["travelSpeed", 0, 200], ["width", 1, 100],
    ["reverseDirection", "checkbox"], ["smooth", "checkbox"], ["secondEnabled", "checkbox"],
    ["finish", ["spiralStop", "spiralRotate", "spiralUnwind", "spiralForever", "spiralRecolor"]],
    ["holdSeconds", 0, 30], ["clearMs", 100, 3000],
    ["length", 1, 100], ["count", 1, 5], ["spacing", 0, 100],
    ["second", "color"], ["widthSecond", 1, 100], ["lengthSecond", 1, 100],
    ["countSecond", 1, 5], ["spacingSecond", 0, 100], ["smoothSecond", "checkbox"],
    ["synchronous", "checkbox"], ["travelSpeedSecond", 0, 200], ["symmetric", "checkbox"], ["phaseOffset", 0, 100],
    ["rotationRate", 0, 360], ["reverseRotation", "checkbox"],
    ["interaction", ["spiralPass", "spiralBounce", "spiralFireworks", "spiralRandom"]],
    ["randomMask", "mask"], ["crossing", ["crossNearest", "crossFirst", "crossSecond", "crossBlend"]],
    ["background", "color"], ["backgroundBrightness", 0, 100],
    ["contrast", 0, 100], ["autoColors", "checkbox"], ["stepMotion", "checkbox"],
    ["fadingTail", "checkbox"], ["fadingTailSecond", "checkbox"],
    ["trail", "checkbox"], ["trailBrightness", 0, 100], ["rainbow", "checkbox"], ["topIsLowY", "checkbox"]],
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
  spiral: ["color"],
  snake: ["color"],
};

function visible(key, options, effect) {
  if (effect === "snake" || effect === "spiral") {
    if (key.startsWith("boom") || key === "randomMask") {
      if (!options.secondEnabled || (effect === "spiral" && options.mode !== 2)) return false;
      return key === "randomMask" ? options.interaction === 3 : options.interaction >= 2;
    }
    if (["second", "lengthSecond", "speedSecond", "countSecond", "spacingSecond", "smoothSecond",
      "fadingTailSecond", "colorModeSecond", "widthSecond", "travelSpeedSecond", "synchronous", "symmetric", "phaseOffset",
      "interaction", "crossing", "overlap"].includes(key) && !options.secondEnabled) return false;
    if (effect === "snake") return true;
    if (options.mode === 0 && ["secondEnabled", "second", "widthSecond", "lengthSecond", "countSecond", "spacingSecond",
      "smoothSecond", "fadingTailSecond", "travelSpeedSecond", "synchronous", "symmetric", "phaseOffset", "crossing"].includes(key)) return false;
    if (options.mode === 1 && ["travelSpeed", "travelSpeedSecond", "synchronous", "reverseDirection"].includes(key)) return false;
    if (key === "travelSpeedSecond") return !options.synchronous && options.mode !== 1;
    if (key === "phaseOffset") return !options.symmetric;
    if (["finish", "holdSeconds", "clearMs", "autoColors", "contrast"].includes(key)) {
      if (options.mode !== 3) return false;
      if (["autoColors", "contrast"].includes(key)) return options.finish === 4;
      if (key === "clearMs") return options.finish < 3;
      if (key === "holdSeconds") return options.finish !== 3;
    }
    if (["interaction", "randomMask"].includes(key)) return options.mode === 2;
    if (["length", "lengthSecond", "trail", "trailBrightness", "stepMotion"].includes(key)) return options.mode === 0 || options.mode === 2;
    return true;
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
  const moving = effect === "snake" || effect === "spiral";
  const explosion = [["boomColor", "color"], ["boomDurationMs", 100, 10000], ["boomPauseMs", 0, 10000],
    ["boomIntensity", 0, 100], ["boomRadius", 1, 100], ["boomSparks", 0, 40],
    ["boomSpeed", 1, 100], ["boomFade", 0, 100], ["boomPauseAll", "checkbox"], ["boomSpatial", "checkbox"]];
  const layout = moving ? [...layouts[effect], ...explosion] : layouts[effect];
  if (!layout || !values) return null;
  if (effect === "spiral" && values.travelSpeed === undefined) {
    host.textContent = t("advanced.engineUpgrade"); return { read() { throw localizedError("advanced.engineUpgrade"); } };
  }
  if (effect === "snake") {
    const note = document.createElement("p"); note.textContent = t("advanced.spatialFallback"); host.append(note);
  }
  const fields = new Map();
  const spiralGroups = new Map();
  if (moving) {
    for (const id of ["basic", "advanced", "colors", "opposing", "finish", "fireworks"]) {
      const section = document.createElement("details");
      section.open = id === "basic";
      section.style.flex = "1 1 100%";
      section.style.border = "1px solid var(--divider-color)";
      section.style.borderRadius = "8px";
      section.style.padding = "9px";
      const caption = document.createElement("summary");
      caption.textContent = t("advanced." + (effect === "snake" && id === "opposing" ? "snakeGroup." : "spiralGroup.") + id);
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
    if (key.startsWith("boom")) return "fireworks";
    if (["mode", "first", "length", "speed", "reverse", "travelSpeed", "turns", "width", "secondEnabled"].includes(key)) return "basic";
    if (["background", "backgroundBrightness", "autoColors", "rainbow", "contrast", "colorMode"].includes(key)) return "colors";
    if (["finish", "holdSeconds", "clearMs", "rotationRate", "reverseRotation"].includes(key)) return "finish";
    if (["second", "speedSecond", "travelSpeedSecond", "widthSecond", "lengthSecond", "countSecond", "spacingSecond",
      "smoothSecond", "fadingTailSecond", "colorModeSecond", "synchronous", "symmetric", "phaseOffset", "interaction", "randomMask"].includes(key)) return "opposing";
    return "advanced";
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
    if (type === "mask") {
      title.textContent = label;
      area.append(title);
      ["spiralPass", "spiralBounce", "spiralFireworks"].forEach((mode, i) => {
        const option = document.createElement("label");
        const check = document.createElement("input"); check.type = "checkbox"; check.checked = Boolean(value & (1 << i));
        check.onchange = () => {
          const next = check.checked ? values.randomMask | (1 << i) : values.randomMask & ~(1 << i);
          if (!next) { check.checked = true; return; }
          update(next); refreshVisibility();
        };
        option.append(check, document.createTextNode(t("advanced.mode." + mode))); area.append(option);
      });
      parent.append(area); return area;
    }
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
    const label = effect === "snake" && ["first", "second", "secondEnabled", "count"].includes(key) ? "snake" + key[0].toUpperCase() + key.slice(1)
      : effect === "fire" && key === "intensity" ? "fireIntensity"
      : effect === "spiral" && key === "mode" ? "spiralMode"
      : effect === "spiral" && key === "finish" ? "spiralFinish"
      : effect === "spiral" && key === "count" ? "spiralCount"
      : effect === "spiral" && key === "length" ? "spiralLength"
      : effect === "spiral" && key === "holdSeconds" ? "spiralHoldSeconds"
      : effect === "spiral" && key === "collision" ? "spiralCollision"
      : effect === "spiral" && key === "background" ? "spiralBackground"
      : moving && ["speed", "speedSecond", "length", "lengthSecond", "spacing", "spacingSecond"].includes(key) ? effect + key[0].toUpperCase() + key.slice(1)
      : key;
    const parent = moving ? spiralGroups.get(spiralGroup(key)) : host;
    const element = field(parent, label, type, maximum, t("advanced." + label + ".name"),
      values[key], value => { values[key] = value; });
    element.dataset.optionKey = key;
    fields.set(key, element);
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
      if (effect === "spiral" && values.mode === 3 && values.finish === 4 && values.autoColors) {
        const difference = Math.max(...[16, 8, 0].map(shift => Math.abs((values.first >> shift & 255) - (values.second >> shift & 255))));
        if (difference < Math.floor(values.contrast * 255 / 100)) throw localizedError("advanced.colorCycleError");
      }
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
