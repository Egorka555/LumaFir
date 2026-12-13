import type { CapacitorConfig } from "@capacitor/cli";

const config: CapacitorConfig = {
  appId: "lt.lumafir.app",
  appName: "LumaFir",
  webDir: "dist",
  android: {
    // The controller speaks plain HTTP on the home LAN; requests go through
    // the native HTTP stack, never through the WebView.
    allowMixedContent: false,
  },
  plugins: {
    CapacitorHttp: { enabled: false },
  },
};

export default config;
