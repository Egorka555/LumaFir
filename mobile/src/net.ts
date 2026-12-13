// Pure IPv4 helpers used by discovery (no platform imports, unit-tested).

export interface NetworkInfo {
  address: string;
  prefixLength: number;
}

export function maskLength(netmask: string): number {
  return netmask.split(".").reduce((bits, part) => bits + (Number(part) >>> 0).toString(2).replace(/0/g, "").length, 0);
}

function toNumber(address: string): number {
  return address.split(".").reduce((value, part) => value * 256 + Number(part), 0);
}

function toAddress(value: number): string {
  return [24, 16, 8, 0].map(shift => Math.floor(value / 2 ** shift) % 256).join(".");
}

export function isIpv4(value: string): boolean {
  const parts = value.split(".");
  return parts.length === 4 && parts.every(part => /^\d{1,3}$/.test(part) && Number(part) <= 255);
}

// "192.168.1.72" or "192.168.1.72:8080" → normalized host, or "" if invalid.
export function normalizeHost(value: string): string {
  const match = /^\s*(?:https?:\/\/)?([\d.]+)(?::(\d{1,5}))?\/?\s*$/.exec(value);
  if (!match || !isIpv4(match[1])) return "";
  const port = match[2] ? Number(match[2]) : 80;
  if (port < 1 || port > 65535) return "";
  return port === 80 ? match[1] : `${match[1]}:${port}`;
}

// Hosts of the subnet, nearest to the phone first. Larger networks are
// limited to the phone's /24 to keep the scan short.
export function subnetHosts(network: NetworkInfo): string[] {
  const prefix = Math.min(Math.max(network.prefixLength, 24), 30);
  const size = 2 ** (32 - prefix);
  const own = toNumber(network.address);
  const base = own - (own % size);
  const hosts: string[] = [];
  for (let value = base + 1; value < base + size - 1; value++) {
    if (value !== own) hosts.push(toAddress(value));
  }
  return hosts.sort((a, b) => Math.abs(toNumber(a) - own) - Math.abs(toNumber(b) - own));
}
