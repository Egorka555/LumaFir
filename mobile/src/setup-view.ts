// Screens for adding a new garland through its setup access point:
// join "LumaFir Setup", pick the home network and type its password,
// send them, return to the home network and find the garland there.

import { identify, type PairedTokens } from "./api.ts";
import { localNetworks, scan } from "./discovery.ts";
import { errorText, type Translate } from "./i18n.ts";
import { subnetHosts } from "./net.ts";
import { credentialsProblem, joinSetup, leaveSetup, portalNetworks, portalPair, readNonce, sendCredentials, setupSsid } from "./setup.ts";
import { $, escape, toast } from "./ui.ts";

export interface SetupContext {
  t: Translate;
  root: HTMLElement;
  knownHosts(): string[];
  back(): void;
  found(host: string): void; // continue with the pairing / token form
  paired(host: string, tokens: PairedTokens): Promise<void>; // save and open the garland
}

export function openSetup(ctx: SetupContext) {
  const { t, root } = ctx;
  let cancelled = false;

  const frame = (body: string, backable = true) => {
    root.innerHTML = `
      <header class="top"><button class="ghost" id="setupBack" ${backable ? "" : "hidden"}>‹ ${escape(t("connect.back"))}</button></header>
      <main class="page">
        <h2>${escape(t("setup.title"))}</h2>
        ${body}
      </main>`;
    const back = root.querySelector<HTMLElement>("#setupBack");
    if (back) back.onclick = () => { cancelled = true; void leaveSetup(); ctx.back(); };
  };
  const fail = (error: unknown) => {
    void leaveSetup();
    toast(errorText(error, t), "error");
    intro();
  };

  function intro() {
    frame(`
      <section class="card stack">
        <ol class="steps-list">
          <li>${escape(t("setup.step1"))}</li>
          <li>${escape(t("setup.step2", { ssid: setupSsid }))}</li>
          <li>${escape(t("setup.step3"))}</li>
        </ol>
        <label class="field">${escape(t("setup.apPassword"))}
          <input id="apPassword" type="password" autocomplete="off" spellcheck="false" placeholder="${escape(t("setup.apPasswordHint"))}"></label>
        <button id="join" class="primary wide">${escape(t("setup.join", { ssid: setupSsid }))}</button>
        <p class="muted small">${escape(t("setup.joinNote"))}</p>
      </section>`);
    $(root, "#join").onclick = async () => {
      const password = ($(root, "#apPassword") as HTMLInputElement).value;
      if (password && (password.length < 8 || password.length > 63)) return toast(t("setup.err.apPassword"), "error");
      joining();
      try {
        await joinSetup(password);
        if (cancelled) return;
        const nonce = await readNonce();
        const tokens = await portalPair(nonce).catch(() => null);
        const networks = await portalNetworks();
        if (!cancelled) choose(nonce, networks, tokens);
      } catch (error) {
        if (!cancelled) fail(error);
      }
    };
  }

  function joining() {
    frame(`<section class="card"><div class="loading" aria-busy="true"></div>
      <p class="status" role="status">${escape(t("setup.joining", { ssid: setupSsid }))}</p></section>`);
  }

  function choose(nonce: string, networks: string[], tokens: PairedTokens | null) {
    frame(`
      <section class="card stack">
        <p class="status">${escape(t("setup.connected", { ssid: setupSsid }))}</p>
        <form id="wifiForm" class="stack">
          ${networks.length ? `<label class="field">${escape(t("setup.network"))}
            <select id="network">${networks.map(name => `<option>${escape(name)}</option>`).join("")}
              <option value="" data-manual="true">${escape(t("setup.otherNetwork"))}</option></select></label>` : ""}
          <label class="field" id="manualLabel" ${networks.length ? "hidden" : ""}>${escape(t("setup.networkName"))}
            <input id="ssid" maxlength="32" autocomplete="off" spellcheck="false"></label>
          <label class="field">${escape(t("setup.wifiPassword"))}
            <input id="wifiPassword" type="password" maxlength="63" autocomplete="off" spellcheck="false"></label>
          <label class="check"><input type="checkbox" id="showPassword"> ${escape(t("connect.show"))}</label>
          <button class="primary wide">${escape(t("setup.send"))}</button>
          <p class="muted small">${escape(t("setup.sendNote"))}</p>
        </form>
      </section>`);
    const select = root.querySelector<HTMLSelectElement>("#network");
    const manual = $(root, "#manualLabel");
    if (select) select.onchange = () => { manual.hidden = select.value !== ""; };
    const password = $(root, "#wifiPassword") as HTMLInputElement;
    ($(root, "#showPassword") as HTMLInputElement).onchange = event => {
      password.type = (event.target as HTMLInputElement).checked ? "text" : "password";
    };
    ($(root, "#wifiForm") as HTMLFormElement).onsubmit = async event => {
      event.preventDefault();
      const ssid = select && select.value ? select.value : ($(root, "#ssid") as HTMLInputElement).value.trim();
      const problem = credentialsProblem(ssid, password.value);
      if (problem) return toast(t(problem), "error");
      const secret = password.value;
      password.value = "";
      try {
        await sendCredentials(ssid, secret, nonce);
      } catch (error) {
        return fail(error);
      }
      await leaveSetup();
      void waitForGarland(ssid, tokens);
    };
  }

  async function waitForGarland(ssid: string, tokens: PairedTokens | null) {
    const show = (text: string) => frame(`<section class="card"><div class="loading" aria-busy="true"></div>
      <p class="status" role="status">${escape(text)}</p></section>`);
    show(t("setup.waiting", { ssid }));
    // The controller tries the network for up to 20 s before keeping it.
    await new Promise(resolve => setTimeout(resolve, 25000));
    const known = new Set(ctx.knownHosts());
    for (let attempt = 1; attempt <= 3 && !cancelled; attempt++) {
      show(t("setup.searching", { attempt }));
      const networks = await localNetworks();
      const hosts = [...new Set(networks.flatMap(subnetHosts))];
      const found = (await scan(hosts, () => {}, () => {})).filter(host => !known.has(host));
      if (cancelled) return;
      if (tokens) {
        // The tokens came from the setup network: find the garland they belong to.
        for (const host of found) {
          const match = await identify(host, tokens.api_token).then(({ state }) => state.device_id === tokens.device_id).catch(() => false);
          if (cancelled) return;
          if (match) return ctx.paired(host, tokens);
        }
      }
      if (found.length === 1) return ctx.found(found[0]);
      if (found.length > 1) return pick(found);
      await new Promise(resolve => setTimeout(resolve, 8000));
    }
    if (!cancelled) notFound(ssid);
  }

  function pick(hosts: string[]) {
    frame(`<section class="card"><p class="status">${escape(t("setup.foundSeveral"))}</p>
      <ul class="list">${hosts.map(host => `<li><button class="row-button" data-host="${escape(host)}"><strong>LumaFir</strong><span>${escape(host)}</span></button></li>`).join("")}</ul></section>`);
    for (const button of root.querySelectorAll<HTMLElement>("[data-host]")) button.onclick = () => ctx.found(button.dataset.host!);
  }

  function notFound(ssid: string) {
    frame(`<section class="card stack"><p class="status">${escape(t("setup.notFound", { ssid }))}</p>
      <button id="retry" class="primary wide">${escape(t("setup.retry"))}</button></section>`);
    $(root, "#retry").onclick = () => intro();
  }

  intro();
}
