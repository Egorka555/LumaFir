import assert from "node:assert/strict";
import test from "node:test";
import { isIpv4, maskLength, normalizeHost, subnetHosts } from "../src/net.ts";

test("mask length", () => {
  assert.equal(maskLength("255.255.255.0"), 24);
  assert.equal(maskLength("255.255.252.0"), 22);
  assert.equal(maskLength("255.255.255.252"), 30);
});

test("ipv4 validation and host normalization", () => {
  assert.ok(isIpv4("192.168.1.72"));
  assert.ok(!isIpv4("192.168.1.256"));
  assert.ok(!isIpv4("192.168.1"));
  assert.equal(normalizeHost(" http://192.168.1.72/ "), "192.168.1.72");
  assert.equal(normalizeHost("192.168.1.72:80"), "192.168.1.72");
  assert.equal(normalizeHost("192.168.1.72:8080"), "192.168.1.72:8080");
  assert.equal(normalizeHost("lumafir.local"), "");
  assert.equal(normalizeHost("192.168.1.72:70000"), "");
});

test("subnet hosts skip own, network and broadcast; nearest first", () => {
  const hosts = subnetHosts({ address: "192.168.1.50", prefixLength: 24 });
  assert.equal(hosts.length, 253);
  assert.ok(!hosts.includes("192.168.1.50"));
  assert.ok(!hosts.includes("192.168.1.0"));
  assert.ok(!hosts.includes("192.168.1.255"));
  assert.deepEqual(hosts.slice(0, 2).sort(), ["192.168.1.49", "192.168.1.51"]);
});

test("wide networks are limited to the phone's /24", () => {
  const hosts = subnetHosts({ address: "10.0.5.9", prefixLength: 16 });
  assert.equal(hosts.length, 253);
  assert.ok(hosts.every(host => host.startsWith("10.0.5.")));
});
