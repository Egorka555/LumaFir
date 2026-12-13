// Copy the Home Assistant Studio modules that the app reuses as-is, so the
// phone and the dashboard share one implementation and one set of translations.
import { cpSync, mkdirSync, rmSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const root = dirname(dirname(fileURLToPath(import.meta.url)));
const source = join(root, "..", "custom_components", "gyvertwink_custom", "frontend");
const target = join(root, ".studio");
rmSync(target, { recursive: true, force: true });
mkdirSync(join(target, "locales"), { recursive: true });
for (const file of ["advanced-options.mjs", "i18n.mjs", "range.mjs", "vision.mjs", "greed54-MIT-LICENSE.txt"]) {
  cpSync(join(source, file), join(target, file));
}
cpSync(join(source, "brand", "lumafir-128.png"), join(target, "lumafir-128.png"));
for (const code of ["en", "ru", "lt"]) {
  cpSync(join(source, "locales", code + ".json"), join(target, "locales", code + ".json"));
}
console.log("Studio modules copied to .studio");
