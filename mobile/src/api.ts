import type { Playlist, Schedule } from "./automation.ts";
import { libraryPayload, presetSlots, type EffectPreset, type Library } from "./library.ts";

export type { Library };
import { send, type DeviceRequest } from "./transport.ts";

// Client for the LumaFir firmware HTTP API v1 (firmware/src/main.cpp,
// registerApi). Reads need the app token; writes also need X-GT-Device with
// the controller's device id. Calibration and OTA use the technical token.

export type EffectSettings = {
  speed: number;
  scale: number;
  reverse: boolean;
  palette: number;
  options?: Record<string, unknown>;
};

export interface LightState extends EffectSettings {
  device_id: string;
  on: boolean;
  brightness: number;
  effect: string;
  playlist: number;
  paused: boolean;
  preview: boolean;
  position: number;
  save_pending: boolean;
  calibrating: boolean;
  map_dimensions: number;
}

export interface Capabilities {
  api_version: number;
  firmware_version: string;
  led_count: number;
  map_dimensions: number;
  calibration: boolean;
  ota: boolean;
  setup_ap: boolean;
  pairing?: boolean;
  pairing_open?: boolean;
  pairing_seconds?: number;
  [key: string]: unknown;
}

export interface CatalogItem {
  id: string;
  category: string;
  author: string;
  version: string;
  description: string;
  dimensions: number;
  ready: boolean;
  settings?: EffectSettings;
}

export class ApiError extends Error {
  // offline | unauthorized | device_mismatch | busy | invalid | <firmware error code>
  code: string;
  status: number;
  constructor(code: string, status = 0) {
    super(code);
    this.code = code;
    this.status = status;
  }
}

const deviceIdPattern = /^esp8266-[0-9a-f]{1,6}$/;

export class LumaFirApi {
  host: string;
  deviceId: string;
  private token: string;
  private technicalToken: string;

  constructor(host: string, token: string, deviceId = "", technicalToken = "") {
    this.host = host;
    this.token = token;
    this.deviceId = deviceId;
    this.technicalToken = technicalToken;
  }

  async openPairing(): Promise<{ open: boolean; seconds: number }> {
    return this.call("POST", "pairing", { action: "open" });
  }

  get hasTechnicalToken() {
    return this.technicalToken.length > 0;
  }

  private async call<T>(method: DeviceRequest["method"], path: string, body?: unknown,
    options: { technical?: boolean; timeoutMs?: number } = {}): Promise<T> {
    const headers: Record<string, string> = {
      Authorization: `Bearer ${options.technical ? this.technicalToken : this.token}`,
    };
    if (method !== "GET" || options.technical) {
      if (!this.deviceId) throw new ApiError("device_mismatch");
      headers["X-GT-Device"] = this.deviceId;
    }
    const reply = await send({ host: this.host, method, path: "/api/v1/" + path, headers, body, timeoutMs: options.timeoutMs });
    const error = (reply.data as { error?: unknown } | null)?.error;
    if (reply.status === 0) throw new ApiError("offline");
    if (reply.status !== 200) {
      throw new ApiError(typeof error === "string" ? error : `http_${reply.status}`, reply.status);
    }
    if (!reply.data || typeof reply.data !== "object") throw new ApiError("invalid", reply.status);
    return reply.data as T;
  }

  async capabilities(): Promise<Capabilities> {
    const data = await this.call<Capabilities>("GET", "capabilities");
    if (data.api_version !== 1) throw new ApiError("unsupported_api");
    return data;
  }

  async state(): Promise<LightState> {
    return checkState(await this.call<LightState>("GET", "state"), this.deviceId);
  }

  async patchState(patch: Partial<Pick<LightState, "on" | "brightness" | "effect">>): Promise<LightState> {
    const state = checkState(await this.call<LightState>("PATCH", "state", patch), this.deviceId);
    for (const [key, value] of Object.entries(patch)) {
      if (state[key as keyof LightState] !== value) throw new ApiError("unconfirmed");
    }
    return state;
  }

  async effects(): Promise<CatalogItem[]> {
    const data = await this.call<{ effects: string[]; catalog: CatalogItem[] }>("GET", "effects", undefined, { timeoutMs: 6000 });
    if (!Array.isArray(data.catalog)) throw new ApiError("invalid");
    return data.catalog.filter(item => item && typeof item.id === "string");
  }

  library(): Promise<Library> {
    return this.call<Library>("GET", "effects-library", undefined, { timeoutMs: 6000 });
  }

  // Replaces palettes, library presets and favourites in one request.
  saveLibrary(library: Library): Promise<Library> {
    return this.call<Library>("PUT", "effects-library", libraryPayload(library), { timeoutMs: 8000 });
  }

  async effectPresets(effect: string): Promise<(EffectPreset | null)[]> {
    const data = await this.call<{ slots: (EffectPreset | null)[] }>("GET",
      "effect-presets?effect=" + encodeURIComponent(effect), undefined, { timeoutMs: 6000 });
    if (!Array.isArray(data.slots) || data.slots.length !== presetSlots) throw new ApiError("invalid");
    return data.slots;
  }

  // One slot change. "expected" is the slot as last read: the controller
  // refuses with 409 preset_changed if someone changed it meanwhile.
  async changePreset(effect: string, slot: number, expected: EffectPreset | null,
    change: { operation: "save"; preset: EffectPreset } | { operation: "rename"; name: string } | { operation: "delete" }) {
    const data = await this.call<{ slots: (EffectPreset | null)[] }>("PUT",
      "effect-presets?effect=" + encodeURIComponent(effect), { slot, expected, ...change }, { timeoutMs: 8000 });
    if (!Array.isArray(data.slots) || data.slots.length !== presetSlots) throw new ApiError("invalid");
    return data.slots;
  }

  async playlists(): Promise<Playlist[]> {
    const data = await this.call<{ playlists: Playlist[] }>("GET", "playlists", undefined, { timeoutMs: 6000 });
    if (!Array.isArray(data.playlists)) throw new ApiError("invalid");
    return data.playlists;
  }

  // Replaces all four playlists; the controller restarts playback.
  async savePlaylists(playlists: Playlist[]): Promise<Playlist[]> {
    const data = await this.call<{ playlists: Playlist[] }>("PUT", "playlists", { playlists }, { timeoutMs: 8000 });
    if (!Array.isArray(data.playlists)) throw new ApiError("invalid");
    return data.playlists;
  }

  schedule(): Promise<Schedule> {
    return this.call<Schedule>("GET", "schedule", undefined, { timeoutMs: 6000 });
  }

  saveSchedule(schedule: Schedule): Promise<Schedule> {
    const { enabled, timezone, events } = schedule;
    return this.call<Schedule>("PUT", "schedule", { enabled, timezone, events }, { timeoutMs: 8000 });
  }

  preview(effect: string, settings: EffectSettings, seconds = 30): Promise<LightState> {
    return this.call<LightState>("POST", "preview", { effect, seconds, settings });
  }

  keepPreview(): Promise<LightState> {
    return this.call<LightState>("PUT", "preview");
  }

  cancelPreview(): Promise<LightState> {
    return this.call<LightState>("DELETE", "preview");
  }

  playback(action: "pause" | "resume" | "next" | "previous"): Promise<LightState> {
    return this.call<LightState>("POST", "playback", { action });
  }

  activatePlaylist(playlist: number): Promise<LightState> {
    return this.call<LightState>("POST", "playback", { action: "activate", playlist });
  }

  // Calibration session: the tree goes dark and the playlist pauses; PUT
  // lights one LED (index -1 = none); DELETE restores the normal effect. The
  // controller ends an idle session itself after 12 s.
  calibrationStart(): Promise<{ session: number; led_count: number }> {
    return this.call("POST", "calibration", undefined, { technical: true });
  }

  calibrationLed(session: number, index: number): Promise<{ index: number }> {
    return this.call("PUT", "calibration", { session, index }, { technical: true });
  }

  calibrationFinish(session: number): Promise<{ restored: boolean }> {
    return this.call("DELETE", "calibration", { session }, { technical: true });
  }

  // The controller's current map as packed bytes in hex (empty when none).
  spatialMap(): Promise<{ dimensions: number; points: string }> {
    return this.call("GET", "spatial-map", undefined, { technical: true, timeoutMs: 8000 });
  }

  saveSpatialMap(map: { dimensions: number; points: string }): Promise<{ dimensions: number; led_count: number }> {
    return this.call("PUT", "spatial-map", map, { technical: true, timeoutMs: 10000 });
  }

  // The OTA status read is harmless and needs the technical token, so it
  // proves the token without starting calibration. 409 ota_unavailable still
  // means the token itself was accepted.
  async checkTechnicalToken(token: string): Promise<boolean> {
    const probe = new LumaFirApi(this.host, this.token, this.deviceId, token);
    try {
      await probe.call("GET", "ota", undefined, { technical: true });
      return true;
    } catch (error) {
      if (error instanceof ApiError && error.code === "ota_unavailable") return true;
      if (error instanceof ApiError && (error.code === "unauthorized" || error.status === 401)) return false;
      throw error;
    }
  }
}

export function checkState(data: LightState, deviceId = ""): LightState {
  if (!data || typeof data !== "object" || typeof data.device_id !== "string" ||
      !deviceIdPattern.test(data.device_id) || typeof data.on !== "boolean" ||
      !Number.isInteger(data.brightness) || data.brightness < 1 || data.brightness > 255 ||
      typeof data.effect !== "string") {
    throw new ApiError("invalid");
  }
  if (deviceId && data.device_id !== deviceId) throw new ApiError("device_mismatch");
  return data;
}

// Connect to a controller with an app token: proves the token and learns the
// device id that every write must carry.
export interface PairedTokens {
  device_id: string;
  api_token: string;
  technical_token?: string;
}

export function pairedTokens(data: unknown): PairedTokens | null {
  const value = data as Partial<PairedTokens> | null;
  if (!value || typeof value.api_token !== "string" || value.api_token.length < 32 ||
      typeof value.device_id !== "string" || !deviceIdPattern.test(value.device_id)) return null;
  const technical = typeof value.technical_token === "string" && value.technical_token.length >= 32 ? value.technical_token : "";
  return { device_id: value.device_id, api_token: value.api_token, technical_token: technical };
}

// Ask a controller on the home network for its tokens. It answers only while
// its pairing window is open (after first setup, a 5 s button hold, or when
// a paired phone opens it).
export async function pairOverNetwork(host: string): Promise<PairedTokens> {
  const reply = await send({ host, method: "POST", path: "/api/v1/pair", timeoutMs: 5000 });
  if (reply.status === 0) throw new ApiError("offline");
  const error = (reply.data as { error?: unknown } | null)?.error;
  if (reply.status !== 200) throw new ApiError(typeof error === "string" ? error : `http_${reply.status}`, reply.status);
  const tokens = pairedTokens(reply.data);
  if (!tokens) throw new ApiError("invalid", reply.status);
  return tokens;
}

export async function identify(host: string, token: string) {
  const api = new LumaFirApi(host, token);
  const capabilities = await api.capabilities();
  const state = await api.state();
  api.deviceId = state.device_id;
  return { api, capabilities, state };
}
