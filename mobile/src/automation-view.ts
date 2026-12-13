import type { CatalogItem, LightState, LumaFirApi } from "./api.ts";
import {
  clockToMinute, limits, minuteToClock, playable, playlistProblem, scheduleProblem, suggestedZone,
  type Cue, type Playlist, type Schedule,
} from "./automation.ts";
import { errorText, type Translate } from "./i18n.ts";
import { escape, toast } from "./ui.ts";

// Playlists tab: edit the four playlists and the weekly schedule locally,
// then save each as a whole (PUT), as the firmware expects.

export interface AutomationContext {
  t: Translate;
  api: LumaFirApi;
  catalog: CatalogItem[];
  light: LightState | null;
  activate(playlist: number): Promise<void>;
}

interface Draft {
  deviceId: string;
  saved: { playlists: string; schedule: string };
  playlists: Playlist[];
  schedule: Schedule;
  index: number;
}

let draft: Draft | null = null;
let loading: Promise<void> | null = null;

const clone = <T>(value: T): T => JSON.parse(JSON.stringify(value));

function cleanPlaylists(lists: Playlist[]): Playlist[] {
  return lists.map(list => ({
    seconds: list.seconds, transition_ms: list.transition_ms, shuffle: list.shuffle,
    favorites_only: list.favorites_only,
    cues: list.cues.map(cue => ({ effect: cue.effect, seconds: cue.seconds, favorite: cue.favorite, excluded: cue.excluded })),
  }));
}

function cleanSchedule(schedule: Schedule): Schedule {
  return { enabled: schedule.enabled, timezone: schedule.timezone,
    events: schedule.events.map(event => ({ minute: event.minute, days: event.days, on: event.on })) };
}

const playlistsDirty = () => !!draft && JSON.stringify(cleanPlaylists(draft.playlists)) !== draft.saved.playlists;
const scheduleDirty = () => !!draft && JSON.stringify(cleanSchedule(draft.schedule)) !== draft.saved.schedule;

export function hasUnsavedAutomation() {
  return playlistsDirty() || scheduleDirty();
}

export function resetAutomation() {
  draft = null;
  loading = null;
}

async function load(ctx: AutomationContext, keepIndex = 0) {
  const [playlists, schedule] = await Promise.all([ctx.api.playlists(), ctx.api.schedule()]);
  draft = {
    deviceId: ctx.api.deviceId,
    saved: { playlists: JSON.stringify(cleanPlaylists(playlists)), schedule: JSON.stringify(cleanSchedule(schedule)) },
    playlists: cleanPlaylists(playlists),
    schedule: cleanSchedule(schedule),
    index: keepIndex,
  };
}

export function renderAutomation(host: HTMLElement, ctx: AutomationContext) {
  if (!draft || draft.deviceId !== ctx.api.deviceId) {
    host.innerHTML = `<div class="loading" aria-busy="true"></div>`;
    loading ??= load(ctx).catch(error => {
      toast(errorText(error, ctx.t), "error");
    }).finally(() => { loading = null; });
    void loading.then(() => { if (draft && host.isConnected) renderAutomation(host, ctx); });
    return;
  }
  const { t } = ctx;
  const d = draft;
  const list = d.playlists[d.index];
  const active = ctx.light?.playlist ?? 0;
  const effects = ctx.catalog.map(item => item.id);
  const effectOptions = (current: string) => [...new Set([...effects, current])]
    .map(id => `<option value="${escape(id)}" ${id === current ? "selected" : ""}>${escape(t("effect." + id))}</option>`).join("");
  const phoneZone = Intl.DateTimeFormat().resolvedOptions().timeZone;
  const zoneSuggestion = suggestedZone(phoneZone);
  host.innerHTML = `
    <section class="card">
      <div class="segmented" role="tablist">${d.playlists.map((_, i) => `<button role="tab" data-list="${i}"
        ${i === d.index ? 'aria-selected="true"' : ""}>${i + 1}${active === i + 1 ? " ▶" : ""}</button>`).join("")}</div>
      <div class="list-head">
        <h3>${escape(t("playlist.number", { number: d.index + 1 }))}</h3>
        ${active === d.index + 1 ? `<span class="badge">${escape(t("auto.playing"))}</span>`
          : `<button id="activate" class="primary" ${playable(list) && !playlistsDirty() ? "" : "disabled"}>▶ ${escape(t("auto.start"))}</button>`}
      </div>
      <div class="grid2">
        <label class="field">${escape(t("playlist.duration.name"))}
          <input id="listSeconds" type="number" inputmode="numeric" min="1" max="${limits.holdSeconds}" value="${list.seconds}"></label>
        <label class="field">${escape(t("playlist.transition.name"))}
          <input id="listTransition" type="number" inputmode="numeric" min="0" max="${limits.transitionMs}" step="100" value="${list.transition_ms}"></label>
      </div>
      <label class="check"><input type="checkbox" id="listShuffle" ${list.shuffle ? "checked" : ""}> ${escape(t("playlist.shuffle.name"))}</label>
      <label class="check"><input type="checkbox" id="listFavorites" ${list.favorites_only ? "checked" : ""}> ${escape(t("playlist.favorites.name"))}</label>
      <h3 class="group">${escape(t("auto.steps"))} · ${list.cues.length}/${limits.steps}</h3>
      ${list.cues.length ? "" : `<p class="muted">${escape(t("auto.noSteps"))}</p>`}
      <ol class="steps">${list.cues.map((cue, i) => `
        <li class="step ${cue.excluded ? "skipped" : ""}" data-step="${i}">
          <div class="step-row"><span class="step-number">${i + 1}</span>
            <select data-field="effect" aria-label="${escape(t("control.effect"))}">${effectOptions(cue.effect)}</select></div>
          <div class="step-row">
            <label class="mini">${escape(t("playlist.cueDuration.name"))}
              <input data-field="seconds" type="number" inputmode="numeric" min="0" max="${limits.holdSeconds}" value="${cue.seconds}"></label>
            <label class="check"><input type="checkbox" data-field="favorite" ${cue.favorite ? "checked" : ""}> ★</label>
            <label class="check"><input type="checkbox" data-field="excluded" ${cue.excluded ? "checked" : ""}> ${escape(t("playlist.exclude.name"))}</label>
          </div>
          <div class="step-row actions">
            <button data-move="-1" ${i === 0 ? "disabled" : ""} aria-label="${escape(t("playlist.up.name"))}">↑</button>
            <button data-move="1" ${i === list.cues.length - 1 ? "disabled" : ""} aria-label="${escape(t("auto.down"))}">↓</button>
            <button data-remove class="danger">${escape(t("playlist.remove.name"))}</button>
          </div>
        </li>`).join("")}</ol>
      <button id="addStep" class="wide" ${list.cues.length >= limits.steps ? "disabled" : ""}>+ ${escape(t("playlist.add.name"))}</button>
      ${playlistsDirty() ? `<p class="muted small">${escape(t("auto.unsaved"))} ${escape(t("auto.restartNote"))}</p>` : ""}
      <div class="button-row">
        <button id="discardLists" ${playlistsDirty() ? "" : "disabled"}>${escape(t("auto.discard"))}</button>
        <button id="saveLists" class="accent" ${playlistsDirty() ? "" : "disabled"}>${escape(t("playlist.save.name"))}</button>
      </div>
    </section>
    <section class="card">
      <h3>${escape(t("schedule.title"))}</h3>
      <label class="check"><input type="checkbox" id="scheduleEnabled" ${d.schedule.enabled ? "checked" : ""}> ${escape(t("schedule.enabled.name"))}</label>
      <label class="field">${escape(t("schedule.zone.name"))}
        <input id="zone" maxlength="${limits.timezone}" spellcheck="false" autocapitalize="off" value="${escape(d.schedule.timezone)}"></label>
      ${zoneSuggestion && zoneSuggestion !== d.schedule.timezone ? `<button id="useZone" class="link">${escape(t("auto.useZone", { zone: phoneZone }))}</button>` : ""}
      ${d.schedule.events.length ? "" : `<p class="muted">${escape(t("auto.noEvents"))}</p>`}
      <ul class="events">${d.schedule.events.map((event, i) => `
        <li class="event" data-event="${i}">
          <div class="step-row">
            <input data-field="time" type="time" value="${minuteToClock(event.minute)}" aria-label="${escape(t("schedule.time.name"))}">
            <select data-field="on" aria-label="${escape(t("schedule.action.name"))}">
              <option value="on" ${event.on ? "selected" : ""}>${escape(t("state.on"))}</option>
              <option value="off" ${event.on ? "" : "selected"}>${escape(t("state.off"))}</option></select>
            <button data-remove class="danger" aria-label="${escape(t("schedule.remove.name"))}">✕</button>
          </div>
          <div class="days" role="group" aria-label="${escape(t("auto.days"))}">${[0, 1, 2, 3, 4, 5, 6].map(day => `
            <button data-day="${day}" aria-pressed="${Boolean(event.days & (1 << day))}">${escape(t("day." + day + ".name"))}</button>`).join("")}</div>
        </li>`).join("")}</ul>
      <button id="addEvent" class="wide" ${d.schedule.events.length >= limits.events ? "disabled" : ""}>+ ${escape(t("schedule.add.name"))}</button>
      <div class="button-row">
        <button id="discardSchedule" ${scheduleDirty() ? "" : "disabled"}>${escape(t("auto.discard"))}</button>
        <button id="saveSchedule" class="accent" ${scheduleDirty() ? "" : "disabled"}>${escape(t("schedule.save.name"))}</button>
      </div>
    </section>`;

  const rerender = () => renderAutomation(host, ctx);
  const on = (selector: string, handler: (node: HTMLElement) => void) => {
    const node = host.querySelector<HTMLElement>(selector);
    if (node) handler(node);
  };
  const numberInput = (selector: string, apply: (value: number) => void) => on(selector, node => {
    (node as HTMLInputElement).onchange = () => { apply((node as HTMLInputElement).valueAsNumber); rerender(); };
  });

  for (const button of host.querySelectorAll<HTMLElement>("[data-list]")) {
    button.onclick = () => { d.index = Number(button.dataset.list); rerender(); };
  }
  on("#activate", node => {
    node.onclick = async () => { await ctx.activate(d.index + 1); };
  });
  numberInput("#listSeconds", value => { list.seconds = Number.isFinite(value) ? value : 0; });
  numberInput("#listTransition", value => { list.transition_ms = Number.isFinite(value) ? value : 0; });
  on("#listShuffle", node => { node.onchange = () => { list.shuffle = (node as HTMLInputElement).checked; rerender(); }; });
  on("#listFavorites", node => { node.onchange = () => { list.favorites_only = (node as HTMLInputElement).checked; rerender(); }; });

  for (const item of host.querySelectorAll<HTMLElement>("[data-step]")) {
    const index = Number(item.dataset.step);
    const cue = list.cues[index];
    for (const input of item.querySelectorAll<HTMLInputElement>("[data-field]")) {
      input.onchange = () => {
        const field = input.dataset.field as keyof Cue;
        if (field === "effect") cue.effect = input.value;
        else if (field === "seconds") cue.seconds = Number.isFinite(input.valueAsNumber) ? input.valueAsNumber : -1;
        else cue[field] = input.checked;
        rerender();
      };
    }
    for (const button of item.querySelectorAll<HTMLElement>("[data-move]")) {
      button.onclick = () => {
        const target = index + Number(button.dataset.move);
        [list.cues[index], list.cues[target]] = [list.cues[target], list.cues[index]];
        rerender();
      };
    }
    on(`[data-step="${index}"] [data-remove]`, button => { button.onclick = () => { list.cues.splice(index, 1); rerender(); }; });
  }
  on("#addStep", node => {
    node.onclick = () => {
      const last = list.cues.at(-1)?.effect;
      list.cues.push({ effect: last || ctx.light?.effect || effects[0] || "rainbow", seconds: 0, favorite: false, excluded: false });
      rerender();
    };
  });
  on("#discardLists", node => {
    node.onclick = () => { d.playlists = JSON.parse(d.saved.playlists); rerender(); };
  });
  on("#saveLists", node => {
    node.onclick = async () => {
      const problem = d.playlists.map(playlistProblem).find(Boolean)
        || (active && !playable(d.playlists[active - 1]) ? "auto.errActiveEmpty" : "");
      if (problem) return toast(t(problem), "error");
      if (!window.confirm(t("confirmations.playlists"))) return;
      try {
        const saved = cleanPlaylists(await ctx.api.savePlaylists(cleanPlaylists(d.playlists)));
        d.saved.playlists = JSON.stringify(saved);
        d.playlists = saved;
        toast(t("confirmations.saved"));
      } catch (error) {
        toast(errorText(error, t), "error");
      }
      rerender();
    };
  });

  on("#scheduleEnabled", node => { node.onchange = () => { d.schedule.enabled = (node as HTMLInputElement).checked; rerender(); }; });
  on("#zone", node => { node.onchange = () => { d.schedule.timezone = (node as HTMLInputElement).value.trim(); rerender(); }; });
  on("#useZone", node => { node.onclick = () => { d.schedule.timezone = zoneSuggestion; rerender(); }; });
  for (const item of host.querySelectorAll<HTMLElement>("[data-event]")) {
    const index = Number(item.dataset.event);
    const event = d.schedule.events[index];
    on(`[data-event="${index}"] [data-field=time]`, input => {
      (input as HTMLInputElement).onchange = () => { event.minute = clockToMinute((input as HTMLInputElement).value); rerender(); };
    });
    on(`[data-event="${index}"] [data-field=on]`, select => {
      (select as HTMLSelectElement).onchange = () => { event.on = (select as HTMLSelectElement).value === "on"; rerender(); };
    });
    for (const button of item.querySelectorAll<HTMLElement>("[data-day]")) {
      button.onclick = () => { event.days ^= 1 << Number(button.dataset.day); rerender(); };
    }
    on(`[data-event="${index}"] [data-remove]`, button => { button.onclick = () => { d.schedule.events.splice(index, 1); rerender(); }; });
  }
  on("#addEvent", node => {
    node.onclick = () => {
      const used = new Set(d.schedule.events.map(event => event.minute));
      let minute = 18 * 60;
      while (used.has(minute)) minute = (minute + 1) % 1440;
      d.schedule.events.push({ minute, days: 127, on: !d.schedule.events.at(-1)?.on });
      rerender();
    };
  });
  on("#discardSchedule", node => { node.onclick = () => { d.schedule = JSON.parse(d.saved.schedule); rerender(); }; });
  on("#saveSchedule", node => {
    node.onclick = async () => {
      const problem = scheduleProblem(d.schedule);
      if (problem) return toast(t(problem), "error");
      if (!window.confirm(t("confirmations.schedule"))) return;
      try {
        const saved = cleanSchedule(await ctx.api.saveSchedule(clone(d.schedule)));
        d.saved.schedule = JSON.stringify(saved);
        d.schedule = saved;
        toast(t("confirmations.saved"));
      } catch (error) {
        toast(errorText(error, t), "error");
      }
      rerender();
    };
  });
}

export async function reloadAutomation(ctx: AutomationContext) {
  await load(ctx, draft?.index ?? 0);
}
