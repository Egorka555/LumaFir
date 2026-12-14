// New garland setup through its temporary "LumaFir Setup" access point
// (firmware/include/setup_portal.h). A new controller opens it within seconds;
// one that lost its Wi-Fi opens it after a minute. Its portal at 192.168.4.1
// lists nearby networks and takes the home network name and password with a
// one-time nonce from the /setup page. After a successful connection the
// controller saves the network and closes the access point.

import { registerPlugin } from "@capacitor/core";
import { pairedTokens, type PairedTokens } from "./api.ts";
import { native, send } from "./transport.ts";

export const setupSsid = "LumaFir Setup";
export const portalHost = "192.168.4.1";

interface SetupPlugin {
  joinSetup(options: { ssid: string; password?: string; timeoutMs?: number }): Promise<void>;
  leaveSetup(): Promise<void>;
}

const LumaNet = registerPlugin<SetupPlugin>("LumaNet");

export class SetupError extends Error {
  code: string;
  constructor(code: string) {
    super(code);
    this.code = code;
    this.name = "SetupError";
  }
  get localKey() { return "setup.err." + this.code; }
}

// Ask Android to join the access point; the system shows its own dialog.
export async function joinSetup(password = ""): Promise<void> {
  if (!native) throw new SetupError("phoneOnly");
  try {
    await LumaNet.joinSetup({ ssid: setupSsid, password, timeoutMs: 60000 });
  } catch (error) {
    const code = (error as { code?: string })?.code;
    throw new SetupError(code === "setup_old_android" ? "oldAndroid" : "notFound");
  }
}

export async function leaveSetup(): Promise<void> {
  if (native) await LumaNet.leaveSetup().catch(() => {});
}

export function nonceFrom(html: string): string {
  return /name="nonce"\s+value="([0-9a-fA-F]+)"/.exec(html)?.[1] ?? "";
}

export async function readNonce(): Promise<string> {
  const reply = await send({ host: portalHost, method: "GET", path: "/setup", timeoutMs: 6000 });
  const nonce = reply.status === 200 && typeof reply.data === "string" ? nonceFrom(reply.data) : "";
  if (!nonce) throw new SetupError(reply.status === 0 ? "noPortal" : "portal");
  return nonce;
}

// Nearby networks seen by the controller, strongest first. The list is ready
// a few seconds after the access point opens.
export async function portalNetworks(attempts = 8): Promise<string[]> {
  for (let i = 0; i < attempts; i++) {
    const reply = await send({ host: portalHost, method: "GET", path: "/setup/networks", timeoutMs: 6000 });
    const data = reply.data as { scanning?: boolean; networks?: unknown } | null;
    if (reply.status === 200 && data && !data.scanning && Array.isArray(data.networks)) {
      return data.networks.filter((name): name is string => typeof name === "string");
    }
    await new Promise(resolve => setTimeout(resolve, 1500));
  }
  return [];
}

// First setup only: the controller hands its tokens to the phone on its own
// access point. Firmware before 0.7.0, or a controller that is already set
// up, answers 404/403 and the user pairs later on the home network.
export async function portalPair(nonce: string): Promise<PairedTokens | null> {
  const reply = await send({
    host: portalHost, method: "GET", path: "/setup/pair?nonce=" + encodeURIComponent(nonce), timeoutMs: 6000,
  });
  return reply.status === 200 ? pairedTokens(reply.data) : null;
}

export function credentialsProblem(ssid: string, password: string): string {
  const bytes = (value: string) => new TextEncoder().encode(value).length;
  if (!ssid || bytes(ssid) > 32) return "setup.err.ssid";
  if (bytes(password) < 8 || bytes(password) > 63) return "setup.err.password";
  return "";
}

export async function sendCredentials(ssid: string, password: string, nonce: string): Promise<void> {
  const reply = await send({
    host: portalHost, method: "POST", path: "/setup", form: { ssid, password, nonce }, timeoutMs: 8000,
  });
  if (reply.status === 202) return;
  throw new SetupError(reply.status === 409 ? "busy" : reply.status === 400 ? "rejected" : reply.status === 0 ? "noPortal" : "portal");
}
