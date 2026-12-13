import en from "./locales/en.json";
import lt from "./locales/lt.json";
import ru from "./locales/ru.json";

// App strings live here; effect names, settings and help texts come from the
// Studio translations shared with Home Assistant (public/studio/locales).

export type Translate = (key: string, args?: Record<string, string | number>) => string;
export const languages = ["ru", "lt", "en"] as const;
export type Language = (typeof languages)[number];

const app: Record<Language, Record<string, string>> = { ru, lt, en };

interface StudioI18n {
  translator(code: string): Promise<(key: string, args?: Record<string, unknown>) => string>;
}

export function languageOf(value: string): Language {
  const code = value.toLowerCase().split(/[-_]/)[0];
  return (languages as readonly string[]).includes(code) ? (code as Language) : "en";
}

const studioModule = "/studio/i18n.mjs";

export async function createTranslator(code: Language): Promise<Translate> {
  const studio = (await import(/* @vite-ignore */ studioModule)) as StudioI18n;
  const shared = await studio.translator(code);
  return (key, args = {}) => {
    const own = app[code][key] ?? app.en[key];
    if (own === undefined) return shared(key, args);
    return own.replace(/\{(\w+)\}/g, (token, name) => String(args[name] ?? token));
  };
}

export function errorText(error: unknown, t: Translate): string {
  const code = (error as { code?: string; localKey?: string })?.localKey
    ?? (error as { code?: string })?.code ?? "unknown";
  if (code.includes(".")) return t(code);
  const key = "err." + code;
  const text = t(key);
  return text === key ? t("err.generic", { code }) : text;
}
