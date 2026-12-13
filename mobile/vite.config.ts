import { cpSync, existsSync, readFileSync } from "node:fs";
import { request } from "node:http";
import { extname, join, normalize } from "node:path";
import { networkInterfaces } from "node:os";
import { defineConfig, type Plugin } from "vite";

// Development only: lets the app run in a desktop browser against a real
// controller. The browser cannot call the controller directly (no CORS), so
// the dev server forwards /__device/<private-ipv4>/<path> to http://<ip>/<path>.
// On the phone the native HTTP stack is used instead and this is not bundled.
const privateIpv4 = /^(10\.\d{1,3}|172\.(1[6-9]|2\d|3[01])|192\.168)\.\d{1,3}\.\d{1,3}$/;

// Development only: when LUMAFIR_LOCAL_CONFIG points to the private
// firmware/include/local_config.h, the token fields accept the placeholders
// "@local_config:GT_API_TOKEN#dev-only" and
// "@local_config:GT_CALIBRATION_TOKEN#dev-only". The dev server swaps them for
// the real values, so the tokens never reach the browser or the screen.
function localToken(authorization: string): string {
  const match = /^Bearer @local_config:(GT_API_TOKEN|GT_CALIBRATION_TOKEN)#dev-only$/.exec(authorization);
  const path = process.env.LUMAFIR_LOCAL_CONFIG;
  if (!match || !path || !existsSync(path)) return authorization;
  const value = new RegExp("^#define " + match[1] + " \"([^\"]*)\"", "m").exec(readFileSync(path, "utf8"))?.[1];
  return value ? "Bearer " + value : authorization;
}

function deviceProxy(): Plugin {
  return {
    name: "lumafir-device-proxy",
    configureServer(server) {
      server.middlewares.use("/__net", (_req, res) => {
        const result = Object.values(networkInterfaces()).flat()
          .filter(item => item && item.family === "IPv4" && !item.internal && privateIpv4.test(item.address))
          .map(item => ({ address: item!.address, netmask: item!.netmask }));
        res.setHeader("Content-Type", "application/json");
        res.end(JSON.stringify(result));
      });
      server.middlewares.use("/__device/", async (req, res) => {
        const match = /^\/([\d.]+)(?::(\d{1,5}))?(\/.*)$/.exec(req.url || "");
        if (!match || !privateIpv4.test(match[1])) {
          res.statusCode = 400;
          res.end("bad device address");
          return;
        }
        const headers: Record<string, string> = {};
        for (const name of ["authorization", "content-type", "x-gt-device"]) {
          const value = req.headers[name];
          if (typeof value === "string") headers[name] = value;
        }
        if (headers.authorization) headers.authorization = localToken(headers.authorization);
        // ESP8266WebServer does not accept chunked bodies: send it whole.
        const chunks: Buffer[] = [];
        for await (const chunk of req) chunks.push(chunk as Buffer);
        const body = Buffer.concat(chunks);
        if (body.length || req.method !== "GET") headers["content-length"] = String(body.length);
        const upstream = request({
          host: match[1], port: Number(match[2] || 80), path: match[3], method: req.method,
          headers, timeout: Number(req.headers["x-lumafir-timeout"]) || 4000,
        }, reply => {
          res.statusCode = reply.statusCode || 502;
          const type = reply.headers["content-type"];
          if (type) res.setHeader("Content-Type", type);
          reply.pipe(res);
        });
        upstream.on("timeout", () => upstream.destroy(new Error("timeout")));
        upstream.on("error", () => {
          if (!res.headersSent) res.statusCode = 504;
          res.end();
        });
        upstream.end(body);
      });
    },
  };
}

// Studio modules shared with the Home Assistant panel (copied to .studio by
// scripts/sync-studio.mjs) are served and shipped unbundled at /studio/, so
// their relative imports and locale fetches work exactly as in Studio.
function studioModules(): Plugin {
  const folder = join(import.meta.dirname, ".studio");
  const types: Record<string, string> = {
    ".mjs": "text/javascript", ".json": "application/json", ".png": "image/png", ".txt": "text/plain",
  };
  return {
    name: "lumafir-studio-modules",
    configureServer(server) {
      server.middlewares.use("/studio/", (req, res, next) => {
        const file = normalize(join(folder, (req.url || "").split("?")[0]));
        if (!file.startsWith(folder) || !existsSync(file)) return next();
        res.setHeader("Content-Type", types[extname(file)] || "application/octet-stream");
        res.setHeader("Cache-Control", "no-cache");
        res.end(readFileSync(file));
      });
    },
    writeBundle(options) {
      cpSync(folder, join(options.dir || "dist", "studio"), { recursive: true });
    },
  };
}

export default defineConfig({
  plugins: [deviceProxy(), studioModules()],
  build: { target: "es2022" },
});
