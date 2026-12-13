import { SecureStoragePlugin } from "capacitor-secure-storage-plugin";

// Saved controllers. Addresses and names are plain settings; the tokens go
// to the platform's secure storage (Android Keystore) and never to logs.

export interface SavedDevice {
  id: string; // esp8266-xxxxxx
  host: string;
  name: string;
  firmware: string;
  ledCount: number;
}

const devicesKey = "lumafir.devices";
const activeKey = "lumafir.active";

export function savedDevices(): SavedDevice[] {
  try {
    const list = JSON.parse(localStorage.getItem(devicesKey) || "[]");
    return Array.isArray(list) ? list : [];
  } catch {
    return [];
  }
}

export function saveDevice(device: SavedDevice) {
  const list = savedDevices().filter(item => item.id !== device.id);
  list.push(device);
  localStorage.setItem(devicesKey, JSON.stringify(list));
}

export async function forgetDevice(id: string) {
  localStorage.setItem(devicesKey, JSON.stringify(savedDevices().filter(item => item.id !== id)));
  if (activeDeviceId() === id) localStorage.removeItem(activeKey);
  for (const kind of ["app", "technical"]) {
    await SecureStoragePlugin.remove({ key: `${id}.${kind}` }).catch(() => undefined);
  }
}

export function activeDeviceId(): string {
  return localStorage.getItem(activeKey) || "";
}

export function setActiveDevice(id: string) {
  localStorage.setItem(activeKey, id);
}

export async function readToken(id: string, kind: "app" | "technical"): Promise<string> {
  try {
    return (await SecureStoragePlugin.get({ key: `${id}.${kind}` })).value || "";
  } catch {
    return "";
  }
}

export async function writeToken(id: string, kind: "app" | "technical", value: string) {
  if (value) await SecureStoragePlugin.set({ key: `${id}.${kind}`, value });
  else await SecureStoragePlugin.remove({ key: `${id}.${kind}` }).catch(() => undefined);
}

export function preferredLanguage(): string {
  return localStorage.getItem("lumafir.language") || navigator.language || "ru";
}

export function setPreferredLanguage(code: string) {
  localStorage.setItem("lumafir.language", code);
}
