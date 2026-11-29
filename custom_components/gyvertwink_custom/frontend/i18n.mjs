const supported = ["en", "ru", "lt"];
const dictionaries = new Map();

export function language(value) {
  const code = String(value || "").toLowerCase().split(/[-_]/)[0];
  return supported.includes(code) ? code : "en";
}

function dictionary(code) {
  if (!dictionaries.has(code)) {
    const request = fetch(new URL("./locales/" + code + ".json?v=0.8.0", import.meta.url), {cache: "no-cache"})
      .then(response => {
        if (!response.ok) throw Error("Localization is unavailable");
        return response.json();
      });
    dictionaries.set(code, request);
    request.catch(() => dictionaries.delete(code));
  }
  return dictionaries.get(code);
}

export async function translator(code) {
  const base = await dictionary("en");
  const local = code === "en" ? base : await dictionary(code).catch(() => base);
  return (key, args = {}) => (local[key] ?? base[key] ?? key)
    .replace(/\{(\w+)\}/g, (token, name) => args[name] ?? token);
}

export function help(control, key, t) {
  const anchor = control.closest("label") || control;
  let details = anchor.nextElementSibling;
  if (!details?.classList.contains("gt-help")) {
    details = document.createElement("details");
    details.className = "gt-help";
    const icon = document.createElement("summary");
    icon.textContent = "i";
    details.append(icon, document.createElement("span"));
    anchor.after(details);
  }
  const label = t(key + ".name");
  const description = t(key + ".help");
  details.firstElementChild.title = description;
  details.firstElementChild.setAttribute("aria-label", t("help.name", {name: label}));
  details.lastElementChild.textContent = description;
}

export function localize(root, t) {
  for (const node of root.querySelectorAll("[data-text]")) node.textContent = t(node.dataset.text);
  for (const node of root.querySelectorAll("[data-label]")) node.setAttribute("aria-label", t(node.dataset.label));
  for (const node of root.querySelectorAll("[data-placeholder]")) node.placeholder = t(node.dataset.placeholder);
  for (const node of root.querySelectorAll("[data-help]")) help(node, node.dataset.help, t);
}

export function problem(error, t) {
  return t(error?.code === "unauthorized" ? "errors.unauthorized"
    : error?.localKey || "errors.request");
}

export function localizedError(localKey) {
  return Object.assign(new Error(localKey), {localKey});
}

export const helpStyles = `
  .gt-help{display:inline-block;color:var(--secondary-text-color);font-size:.85rem;max-width:100%}
  .gt-help summary{cursor:pointer;display:inline-grid;place-items:center;border:1px solid currentColor;
    width:1.25rem;height:1.25rem;border-radius:50%;font-weight:600;list-style:none}
  .gt-help summary::-webkit-details-marker{display:none}
  .gt-help[open]{flex-basis:100%;padding-bottom:.35rem}
  .gt-help span{display:block;margin-top:.35rem;line-height:1.4;overflow-wrap:anywhere}
  [hidden]{display:none !important}
`;
