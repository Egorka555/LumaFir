// Effects library (custom palettes, library presets, favourites) and the
// per-effect preset banks, with the firmware's rules
// (firmware/include/effects_library_json.h, effect_presets.h).

export interface PaletteStop {
  position: number; // 0..255, strictly increasing, first 0 and last 255
  rgb: number; // 0xRRGGBB
}

export interface Palette {
  name: string;
  stepped: boolean;
  stops: PaletteStop[];
}

export interface PresetSettings {
  speed: number;
  scale: number;
  reverse: boolean;
  palette: number;
  options?: Record<string, unknown>;
}

export interface LibraryPreset {
  name: string;
  effect: string;
  settings: PresetSettings;
}

export interface Library {
  palettes: (Palette | null)[]; // 4 custom slots, ids 4..7
  presets: (LibraryPreset | null)[];
  favorites: string[];
}

export interface EffectPreset {
  name: string;
  settings: PresetSettings;
}

export const presetSlots = 10;
export const paletteSlots = 4;
export const builtinPalettes = 4; // ids 0..3
export const maxStops = 8;

export function nameProblem(name: string): string {
  const bytes = new TextEncoder().encode(name).length;
  return name.trim() && name === name.trim() && bytes <= 24 ? "" : "errors.shortName";
}

export function paletteProblem(palette: Palette): string {
  const problem = nameProblem(palette.name);
  if (problem) return problem;
  const stops = palette.stops;
  if (stops.length < 2 || stops.length > maxStops) return "errors.stops";
  if (stops[0].position !== 0 || stops.at(-1)!.position !== 255 ||
      stops.some((stop, i) => !Number.isInteger(stop.position) || (i > 0 && stop.position <= stops[i - 1].position))) {
    return "errors.positions";
  }
  if (stops.some(stop => !Number.isInteger(stop.rgb) || stop.rgb < 0 || stop.rgb > 0xffffff)) return "errors.stops";
  return "";
}

// Colors spread evenly over 0..255, as Studio's simple editor does.
export function evenStops(colors: number[]): PaletteStop[] {
  return colors.map((rgb, i) => ({ position: Math.round(i * 255 / (colors.length - 1)), rgb }));
}

export function toggleFavorite(library: Library, effect: string): Library {
  const favorites = library.favorites.includes(effect)
    ? library.favorites.filter(id => id !== effect)
    : [...library.favorites, effect];
  return { ...library, favorites };
}

// Exactly the three keys the firmware accepts, without extra fields.
export function libraryPayload(library: Library): Library {
  return {
    palettes: library.palettes.map(item => item && { name: item.name, stepped: item.stepped,
      stops: item.stops.map(stop => ({ position: stop.position, rgb: stop.rgb })) }),
    presets: library.presets.map(item => item && { name: item.name, effect: item.effect, settings: item.settings }),
    favorites: [...library.favorites],
  };
}

// Palette ids that effect settings may use: built-ins and filled custom slots.
export function paletteChoices(library: Library | null): number[] {
  const custom = (library?.palettes || []).flatMap((item, i) => item ? [builtinPalettes + i] : []);
  return [0, 1, 2, 3, ...custom];
}

export const hex = (rgb: number) => "#" + rgb.toString(16).padStart(6, "0");
export const fromHex = (value: string) => parseInt(value.slice(1), 16);

export function gradient(palette: Palette): string {
  const stops = palette.stops;
  if (palette.stepped) {
    const parts = stops.slice(0, -1).map((stop, i) =>
      `${hex(stop.rgb)} ${(stop.position / 2.55).toFixed(1)}% ${(stops[i + 1].position / 2.55).toFixed(1)}%`);
    return `linear-gradient(90deg, ${parts.join(", ")}, ${hex(stops.at(-1)!.rgb)} 100%)`;
  }
  return `linear-gradient(90deg, ${stops.map(stop => `${hex(stop.rgb)} ${(stop.position / 2.55).toFixed(1)}%`).join(", ")})`;
}
