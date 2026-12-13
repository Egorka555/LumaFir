import { registerPlugin } from "@capacitor/core";
import { maskLength, type NetworkInfo } from "./net.ts";
import { native, send } from "./transport.ts";

export type { NetworkInfo };

// The firmware has no mDNS, so the app probes the phone's Wi-Fi subnet.
// An unauthenticated request to a LumaFir controller answers 401 with
// {"error":"unauthorized"}; the token then confirms the device.

interface LumaNetPlugin {
  wifi(): Promise<{ address?: string; prefixLength?: number }>;
}

const LumaNet = registerPlugin<LumaNetPlugin>("LumaNet");

export async function localNetworks(): Promise<NetworkInfo[]> {
  try {
    if (native) {
      const info = await LumaNet.wifi();
      return info.address ? [{ address: info.address, prefixLength: info.prefixLength || 24 }] : [];
    }
    const reply = await fetch("/__net", { cache: "no-store" });
    const list = (await reply.json()) as { address: string; netmask: string }[];
    return list.map(item => ({ address: item.address, prefixLength: maskLength(item.netmask) }));
  } catch {
    return [];
  }
}

export async function looksLikeController(host: string, timeoutMs = 1500): Promise<boolean> {
  const reply = await send({ host, method: "GET", path: "/api/v1/capabilities", timeoutMs });
  return reply.status === 401 && (reply.data as { error?: string } | null)?.error === "unauthorized";
}

export async function scan(hosts: string[], onFound: (host: string) => void,
  onProgress: (done: number, total: number) => void, signal?: { cancelled: boolean }, parallel = 24): Promise<string[]> {
  const found: string[] = [];
  let next = 0;
  let done = 0;
  const worker = async () => {
    while (next < hosts.length && !signal?.cancelled) {
      const host = hosts[next++];
      if (await looksLikeController(host)) {
        found.push(host);
        onFound(host);
      }
      onProgress(++done, hosts.length);
    }
  };
  await Promise.all(Array.from({ length: Math.min(parallel, hosts.length) }, worker));
  return found;
}
