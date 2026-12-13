import { Capacitor, CapacitorHttp } from "@capacitor/core";

// One HTTP request to a controller on the home network. On the phone the
// native HTTP stack is used (no CORS, plain HTTP allowed for the LAN). In a
// desktop browser during development the Vite dev server forwards requests.

export interface DeviceRequest {
  host: string; // "192.168.1.72" or "192.168.1.72:8080"
  method: "GET" | "PATCH" | "POST" | "PUT" | "DELETE";
  path: string; // "/api/v1/state"
  headers?: Record<string, string>;
  body?: unknown;
  form?: Record<string, string>; // sent as application/x-www-form-urlencoded
  timeoutMs?: number;
}

export interface DeviceResponse {
  status: number; // 0 = no answer (offline, timeout, refused)
  data: unknown;
}

export const native = Capacitor.isNativePlatform();

export async function send(request: DeviceRequest): Promise<DeviceResponse> {
  const timeout = request.timeoutMs ?? 4000;
  const headers: Record<string, string> = { ...request.headers };
  if (request.body !== undefined) headers["Content-Type"] = "application/json";
  if (request.form) headers["Content-Type"] = "application/x-www-form-urlencoded";
  try {
    if (native) {
      const reply = await CapacitorHttp.request({
        url: `http://${request.host}${request.path}`,
        method: request.method,
        headers,
        data: request.form ?? request.body,
        connectTimeout: timeout,
        readTimeout: timeout,
        responseType: "json",
      });
      return { status: reply.status, data: parse(reply.data) };
    }
    const controller = new AbortController();
    // The dev server enforces the real timeout; the browser queues requests
    // (6 per origin), so its own limit only guards against a stuck server.
    const timer = setTimeout(() => controller.abort(), timeout + 30000);
    try {
      const reply = await fetch(`/__device/${request.host}${request.path}`, {
        method: request.method,
        headers: { ...headers, "X-Lumafir-Timeout": String(timeout) },
        body: request.form ? new URLSearchParams(request.form).toString()
          : request.body === undefined ? undefined : JSON.stringify(request.body),
        cache: "no-store",
        signal: controller.signal,
      });
      if (reply.status === 504) return { status: 0, data: null };
      return { status: reply.status, data: parse(await reply.text()) };
    } finally {
      clearTimeout(timer);
    }
  } catch {
    return { status: 0, data: null };
  }
}

function parse(value: unknown): unknown {
  if (typeof value !== "string") return value ?? null;
  if (!value) return null;
  try {
    return JSON.parse(value);
  } catch {
    return value;
  }
}
