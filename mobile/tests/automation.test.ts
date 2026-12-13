import assert from "node:assert/strict";
import test from "node:test";
import { clockToMinute, minuteToClock, playable, playlistProblem, scheduleProblem, suggestedZone, type Playlist, type Schedule } from "../src/automation.ts";

const list = (patch: Partial<Playlist> = {}): Playlist => ({
  seconds: 30, transition_ms: 0, shuffle: false, favorites_only: false,
  cues: [{ effect: "rainbow", seconds: 0, favorite: false, excluded: false }], ...patch,
});

test("playlist limits match the firmware", () => {
  assert.equal(playlistProblem(list()), "");
  assert.equal(playlistProblem(list({ seconds: 0 })), "auto.errDuration");
  assert.equal(playlistProblem(list({ seconds: 3601 })), "auto.errDuration");
  assert.equal(playlistProblem(list({ transition_ms: 5001 })), "auto.errTransition");
  assert.equal(playlistProblem(list({ cues: Array(13).fill(list().cues[0]) })), "auto.errSteps");
  assert.equal(playlistProblem(list({ cues: [{ effect: "fire", seconds: -1, favorite: false, excluded: false }] })), "auto.errCue");
});

test("playable follows excluded and favourites-only", () => {
  assert.ok(playable(list()));
  assert.ok(!playable(list({ cues: [] })));
  assert.ok(!playable(list({ cues: [{ effect: "fire", seconds: 0, favorite: false, excluded: true }] })));
  assert.ok(!playable(list({ favorites_only: true })));
  assert.ok(playable(list({ favorites_only: true, cues: [{ effect: "fire", seconds: 0, favorite: true, excluded: false }] })));
});

test("schedule validation matches the firmware", () => {
  const base: Schedule = { enabled: true, timezone: "EET-2EEST,M3.5.0/3,M10.5.0/4", events: [{ minute: 1080, days: 127, on: true }] };
  assert.equal(scheduleProblem(base), "");
  assert.equal(scheduleProblem({ ...base, timezone: "" }), "auto.errZone");
  assert.equal(scheduleProblem({ ...base, timezone: "Europe Vilnius" }), "auto.errZone");
  assert.equal(scheduleProblem({ ...base, events: [{ minute: 1440, days: 1, on: true }] }), "auto.errTime");
  assert.equal(scheduleProblem({ ...base, events: [{ minute: 10, days: 0, on: true }] }), "auto.errDays");
  assert.equal(scheduleProblem({ ...base, events: [{ minute: 10, days: 3, on: true }, { minute: 10, days: 2, on: false }] }), "auto.errClash");
  assert.equal(scheduleProblem({ ...base, events: [{ minute: 10, days: 1, on: true }, { minute: 10, days: 2, on: false }] }), "");
  assert.equal(scheduleProblem({ ...base, events: Array.from({ length: 15 }, (_, i) => ({ minute: i, days: 1, on: true })) }), "auto.errEvents");
});

test("clock conversion", () => {
  assert.equal(minuteToClock(0), "00:00");
  assert.equal(minuteToClock(1439), "23:59");
  assert.equal(clockToMinute("18:05"), 1085);
  assert.equal(clockToMinute("24:00"), -1);
  assert.equal(clockToMinute(""), -1);
  assert.equal(suggestedZone("Europe/Vilnius"), "EET-2EEST,M3.5.0/3,M10.5.0/4");
  assert.equal(suggestedZone("Mars/Base"), "");
});
