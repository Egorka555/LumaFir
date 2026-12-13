// Playlists and weekly schedule as the firmware stores them
// (firmware/include/playback_json.h, weekly_schedule.h), with the same
// validation, so the app reports problems before the controller rejects them.

export interface Cue {
  effect: string;
  seconds: number; // 0 = playlist default
  favorite: boolean;
  excluded: boolean;
}

export interface Playlist {
  seconds: number;
  transition_ms: number;
  shuffle: boolean;
  favorites_only: boolean;
  cues: Cue[];
}

export interface ScheduleEvent {
  minute: number; // local minute of the day, 0..1439
  days: number; // bit 0 = Monday … bit 6 = Sunday
  on: boolean;
}

export interface Schedule {
  enabled: boolean;
  timezone: string; // POSIX TZ rule, e.g. EET-2EEST,M3.5.0/3,M10.5.0/4
  events: ScheduleEvent[];
}

export const limits = {
  playlists: 4,
  steps: 12,
  holdSeconds: 3600,
  transitionMs: 5000,
  events: 14,
  timezone: 63,
} as const;

const integer = (value: unknown, min: number, max: number) =>
  Number.isInteger(value) && (value as number) >= min && (value as number) <= max;

// Returns a translation key for the first problem, or "" when valid.
export function playlistProblem(list: Playlist): string {
  if (!integer(list.seconds, 1, limits.holdSeconds)) return "auto.errDuration";
  if (!integer(list.transition_ms, 0, limits.transitionMs)) return "auto.errTransition";
  if (list.cues.length > limits.steps) return "auto.errSteps";
  if (list.cues.some(cue => !cue.effect || !integer(cue.seconds, 0, limits.holdSeconds))) return "auto.errCue";
  return "";
}

// A playlist can be started only if at least one step would play.
export function playable(list: Playlist): boolean {
  return list.cues.some(cue => !cue.excluded && (!list.favorites_only || cue.favorite));
}

export function scheduleProblem(schedule: Schedule): string {
  const zone = schedule.timezone;
  if (!zone || zone.length > limits.timezone || !/^[A-Za-z0-9+\-:,.<>/]+$/.test(zone)) return "auto.errZone";
  if (schedule.events.length > limits.events) return "auto.errEvents";
  for (let i = 0; i < schedule.events.length; i++) {
    const event = schedule.events[i];
    if (!integer(event.minute, 0, 1439)) return "auto.errTime";
    if (!integer(event.days, 1, 127)) return "auto.errDays";
    for (let j = 0; j < i; j++) {
      const earlier = schedule.events[j];
      if (earlier.minute === event.minute && (earlier.days & event.days)) return "auto.errClash";
    }
  }
  return "";
}

export function minuteToClock(minute: number): string {
  return [Math.floor(minute / 60), minute % 60].map(part => String(part).padStart(2, "0")).join(":");
}

export function clockToMinute(value: string): number {
  const match = /^(\d{1,2}):(\d{2})$/.exec(value);
  if (!match) return -1;
  const hour = Number(match[1]);
  const minute = Number(match[2]);
  return hour < 24 && minute < 60 ? hour * 60 + minute : -1;
}

// POSIX rules for the zones the app suggests from the phone's IANA zone.
export const posixZones: Record<string, string> = {
  "Europe/Vilnius": "EET-2EEST,M3.5.0/3,M10.5.0/4",
  "Europe/Riga": "EET-2EEST,M3.5.0/3,M10.5.0/4",
  "Europe/Tallinn": "EET-2EEST,M3.5.0/3,M10.5.0/4",
  "Europe/Helsinki": "EET-2EEST,M3.5.0/3,M10.5.0/4",
  "Europe/Kyiv": "EET-2EEST,M3.5.0/3,M10.5.0/4",
  "Europe/Kiev": "EET-2EEST,M3.5.0/3,M10.5.0/4",
  "Europe/Warsaw": "CET-1CEST,M3.5.0,M10.5.0/3",
  "Europe/Berlin": "CET-1CEST,M3.5.0,M10.5.0/3",
  "Europe/Minsk": "<+03>-3",
  "Europe/Moscow": "MSK-3",
  "Europe/London": "GMT0BST,M3.5.0/1,M10.5.0",
  UTC: "UTC0",
};

export function suggestedZone(iana: string): string {
  return posixZones[iana] || "";
}
