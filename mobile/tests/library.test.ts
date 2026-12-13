import { test } from "node:test";
import assert from "node:assert/strict";
import { evenStops, libraryPayload, nameProblem, paletteChoices, paletteProblem, toggleFavorite, type Library } from "../src/library.ts";

test("palette rules match the firmware", () => {
  const ok = { name: "Лёд", stepped: false, stops: evenStops([0x0000ff, 0x00ffff, 0xffffff]) };
  assert.deepEqual(ok.stops.map(stop => stop.position), [0, 128, 255]);
  assert.equal(paletteProblem(ok), "");
  assert.equal(paletteProblem({ ...ok, stops: evenStops([0xff0000]) }), "errors.stops");
  assert.equal(paletteProblem({ ...ok, stops: evenStops(Array(9).fill(0)) }), "errors.stops");
  assert.equal(paletteProblem({ ...ok, stops: [{ position: 0, rgb: 0 }, { position: 200, rgb: 0 }] }), "errors.positions");
  assert.equal(paletteProblem({ ...ok, name: "" }), "errors.shortName");
});

test("names are limited to 24 UTF-8 bytes", () => {
  assert.equal(nameProblem("Снегопад вечерний"), "errors.shortName"); // 33 bytes
  assert.equal(nameProblem("Снег вечером"), "");
  assert.equal(nameProblem(" padded"), "errors.shortName");
});

test("favourites toggle and payload keeps only firmware keys", () => {
  const library: Library = {
    palettes: [{ name: "A", stepped: true, stops: evenStops([1, 2]), extra: 1 } as never, null, null, null],
    presets: [null], favorites: ["fire"],
  };
  assert.deepEqual(toggleFavorite(library, "fire").favorites, []);
  assert.deepEqual(toggleFavorite(library, "snake").favorites, ["fire", "snake"]);
  assert.deepEqual(Object.keys(libraryPayload(library).palettes[0]!), ["name", "stepped", "stops"]);
  assert.deepEqual(paletteChoices(library), [0, 1, 2, 3, 4]);
});
