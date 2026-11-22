const controls = new WeakMap();

function formatTime(minutes) {
  const hour = Math.floor(minutes / 60);
  const minute = minutes % 60;
  return [hour, minute].map(part => String(part).padStart(2, "0")).join(":");
}

export function linkRange(input, label) {
  let control = controls.get(input);
  if (!control) {
    const time = input.type === "time";
    const group = document.createElement("div");
    group.className = "gt-range";
    const slider = document.createElement("input");
    slider.type = "range";
    slider.min = time ? "0" : input.min;
    slider.max = time ? "1439" : input.max;
    slider.step = time ? "1" : input.step || "1";
    if (input.id) slider.id = input.id + "-slider";
    const anchor = input.closest("label") || input;
    const help = anchor.nextElementSibling;
    anchor.before(group);
    group.append(anchor);
    if (help?.classList.contains("gt-help")) group.append(help);
    group.append(slider);

    control = {group, slider, time};
    controls.set(input, control);
    input.addEventListener("input", () => syncRange(input));
    input.addEventListener("change", () => syncRange(input));
    input.addEventListener("keydown", event => {
      if (event.key === "Enter") input.blur();
    });
    slider.addEventListener("input", () => {
      input.value = time ? formatTime(slider.valueAsNumber) : slider.value;
      if (time) slider.setAttribute("aria-valuetext", input.value);
    });
    slider.addEventListener("change", () => {
      input.dispatchEvent(new Event("change", {bubbles: true}));
    });
  }
  control.slider.setAttribute("aria-label", label);
  syncRange(input);
  return control.group;
}

export function syncRange(input) {
  const control = controls.get(input);
  if (!control) return;
  const {slider, time} = control;
  slider.disabled = input.disabled;
  const value = time ? input.valueAsNumber / 60000 : input.valueAsNumber;
  if (Number.isFinite(value) && input.validity.valid) {
    slider.valueAsNumber = value;
    if (time) slider.setAttribute("aria-valuetext", formatTime(value));
  }
}

export function rangeFocused(input) {
  return controls.get(input)?.group.contains(input.getRootNode().activeElement) ?? false;
}

export const rangeStyles = `
  .gt-range{display:grid;grid-template-columns:minmax(0,1fr) auto;align-items:center;
    gap:.25rem .45rem;flex:1 1 14rem;min-width:min(100%,11rem);max-width:24rem;box-sizing:border-box}
  .gt-range > label{display:flex;gap:.4rem;align-items:center;justify-content:space-between;min-width:0;flex-wrap:wrap}
  .gt-range input[type=number],.gt-range input[type=time]{box-sizing:border-box;max-width:100%}
  .gt-range input[type=number]{width:5.2em}
  .gt-range > input[type=range]{grid-column:1/-1;grid-row:2;box-sizing:border-box;
    width:100%;min-width:0;margin:0;min-height:1.6rem;padding:0;accent-color:var(--primary-color)}
  .gt-range > .gt-help{grid-column:2;grid-row:1;justify-self:end}
  .gt-range > .gt-help[open]{grid-column:1/-1;grid-row:3;justify-self:stretch}
`;
