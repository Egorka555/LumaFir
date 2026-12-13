import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import test from "node:test";
import { credentialsProblem, nonceFrom } from "../src/setup.ts";

test("nonce is read from the firmware setup page", () => {
  const source = readFileSync(new URL("../../firmware/include/setup_page.h", import.meta.url), "utf8");
  const start = /setupPageStart\[\] PROGMEM = R"HTML\(([\s\S]*?)\)HTML"/.exec(source)![1];
  const end = /setupPageEnd\[\] PROGMEM = R"HTML\(([\s\S]*?)\)HTML"/.exec(source)![1];
  assert.equal(nonceFrom(start + "3fa9c01b77e2d405" + end), "3fa9c01b77e2d405");
  assert.equal(nonceFrom("<html></html>"), "");
});

test("home network details follow the firmware limits", () => {
  assert.equal(credentialsProblem("Namai", "12345678"), "");
  assert.equal(credentialsProblem("", "12345678"), "setup.err.ssid");
  assert.equal(credentialsProblem("x".repeat(33), "12345678"), "setup.err.ssid");
  assert.equal(credentialsProblem("Namai", "1234567"), "setup.err.password");
  assert.equal(credentialsProblem("Namai", "x".repeat(64)), "setup.err.password");
});
