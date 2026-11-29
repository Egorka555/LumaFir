// Run against firmware-produced JSON, so API/editor field drift fails CI.
import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { createRequire } from "node:module";
import { resolve } from "node:path";
const require = createRequire(resolve(process.env.JSDOM_ROOT || "firmware/.pio/ui-test", "package.json"));
const { JSDOM } = require("jsdom");
const dom = new JSDOM("<main></main>");
for (const name of ["document", "Option", "Event"]) globalThis[name] = dom.window[name];
const { renderAdvanced } = await import("../custom_components/gyvertwink_custom/frontend/advanced-options.mjs");
const fixture = JSON.parse(await readFile(process.argv[2], "utf8"));
for (const language of ["ru", "lt", "en"]) {
  const dictionary = JSON.parse(await readFile(new URL(`../custom_components/gyvertwink_custom/frontend/locales/${language}.json`, import.meta.url), "utf8"));
  const t = key => { assert.equal(typeof dictionary[key], "string", `${language}: missing ${key}`); return dictionary[key]; };
  for (const effect of ["snake", "spiral"]) {
    const values = structuredClone(fixture[effect]);
    values.secondEnabled = true;
    const host = document.querySelector("main");
    const editor = renderAdvanced(host, effect, values, t);
    if (language === "ru" && effect === "snake") assert(!/спирал/i.test(host.textContent));
    if (language === "ru") assert(!/зме/i.test(t("advanced.count.name")), "Ring count label must stay scoped to Ring");
    for (const key of Object.keys(values).filter(key => key !== "colors")) {
      assert(host.querySelector(`[data-option-key="${key}"]`), `${effect}: missing ${key}`);
    }
    assert.equal([...host.children].filter(node => node.tagName === "DETAILS" && node.open).length, 1);
    const input = key => host.querySelector(`[data-option-key="${key}"] input:not([type=range]), [data-option-key="${key}"] select`);
    const change = (key, value) => { const node = input(key); node.value = value; node.dispatchEvent(new Event("input")); };
    const hidden = key => host.querySelector(`[data-option-key="${key}"]`).hidden;
    if (effect === "spiral") {
      assert.equal(input("finish").options.length, 5);
      assert.equal(input("holdSeconds").max, "30");
      for (let mode = 0; mode < 4; ++mode) {
        change("mode", mode);
        assert.equal(editor.read().mode, mode);
        assert.equal(hidden("finish"), mode !== 3);
        for (let finish = 0; finish < 5; ++finish) {
          change("finish", finish);
          assert.equal(editor.read().finish, finish);
        }
      }
    } else {
      change("speed", 395);
      assert.equal(editor.read().speed, 395);
      assert.equal(input("length").max, "395");
    }
    // Random selection cannot lose its last enabled interaction.
    if (effect === "spiral") change("mode", 2);
    change("interaction", 3);
    const checks = [...host.querySelectorAll('[data-option-key="randomMask"] input')];
    for (const check of checks) { check.checked = false; check.dispatchEvent(new Event("change")); }
    assert(editor.read().randomMask > 0);
    assert(checks.some(check => check.checked));
  }
}
console.log("PASS: firmware/editor field parity, RU/LT/EN names and help, all modes/finishes, units, random interaction choices");
