// Small DOM helpers shared by the screens.

export function escape(value: unknown): string {
  return String(value ?? "").replace(/[&<>"']/g, ch => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[ch]!);
}

export function $(root: ParentNode, selector: string): HTMLElement {
  const node = root.querySelector(selector);
  if (!node) throw new Error("missing " + selector);
  return node as HTMLElement;
}

let toastTimer = 0;
export function toast(message: string, kind: "info" | "error" = "info") {
  const node = document.getElementById("toast")!;
  node.textContent = message;
  node.dataset.kind = kind;
  node.hidden = false;
  clearTimeout(toastTimer);
  toastTimer = window.setTimeout(() => { node.hidden = true; }, kind === "error" ? 5000 : 2600);
}

export function debounce<T extends unknown[]>(fn: (...args: T) => void, ms: number) {
  let timer = 0;
  return (...args: T) => {
    clearTimeout(timer);
    timer = window.setTimeout(() => fn(...args), ms);
  };
}

export const brightnessPercent = (value: number) => Math.max(1, Math.round(value * 100 / 255));
export const percentToBrightness = (percent: number) => Math.min(255, Math.max(1, Math.round(percent * 255 / 100)));
