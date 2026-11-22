#pragma once

namespace gyvertwink {
constexpr char setupPageStart[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>LumaFir Setup</title>
<style>
body { margin: 24px auto; padding: 0 16px; max-width: 26rem; font: 1rem system-ui, sans-serif; }
label { display: block; margin: 0 0 16px; }
label[hidden] { display: none; }
input, select, button { box-sizing: border-box; width: 100%; margin-top: 4px; padding: 10px; font: inherit; }
</style>
<h1>LumaFir Wi-Fi</h1>
<form method="post" action="/setup">
<label id="pick" hidden>Wi-Fi network
<select id="networks"><option>Scanning…</option></select>
</label>
<label id="manual">Network name
<input id="ssid" name="ssid" required maxlength="32">
</label>
<label>Password
<input name="password" type="password" required minlength="8" maxlength="63">
</label>
<input type="hidden" name="nonce" value=")HTML";

constexpr char setupPageEnd[] PROGMEM = R"HTML(">
<button id="connect">Connect</button>
</form>
<script>
const pick = document.getElementById("pick");
const list = document.getElementById("networks");
const manual = document.getElementById("manual");
const ssid = document.getElementById("ssid");
const connect = document.getElementById("connect");

function selectNetwork() {
    const other = list.selectedOptions[0]?.dataset.manual === "true";
    manual.hidden = !other;
    ssid.value = other ? "" : list.value;
    connect.disabled = !other && !list.value;
}

function setNetworks(networks) {
    list.replaceChildren(new Option("Select a network", ""));
    for (const name of networks) list.add(new Option(name, name));
    const other = new Option("Other or hidden network", "");
    other.dataset.manual = "true";
    list.add(other);
    list.selectedIndex = networks.length ? 0 : list.options.length - 1;
    list.disabled = false;
    selectNetwork();
}

async function loadNetworks() {
    try {
        for (let attempt = 0; attempt < 12; attempt++) {
            const response = await fetch("/setup/networks", {cache: "no-store"});
            if (!response.ok) break;
            const data = await response.json();
            if (!data.scanning) return setNetworks(data.networks);
            await new Promise(resolve => setTimeout(resolve, 500));
        }
    } catch (error) {
        // Preserve manual entry if the local scan is unavailable.
    }
    setNetworks([]);
}

pick.hidden = false;
manual.hidden = true;
list.disabled = true;
connect.disabled = true;
list.addEventListener("change", selectNetwork);
loadNetworks();
</script>
</html>)HTML";
}  // namespace gyvertwink
