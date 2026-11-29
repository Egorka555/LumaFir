import { help } from "./i18n.mjs?v=0.7.1";
import { linkRange } from "./range.mjs";

function action(key, parent, t, run) {
  const button = document.createElement("button");
  button.type = "button";
  button.textContent = t(key + ".name");
  button.onclick = run;
  parent.append(button);
  help(button, key, t);
  return button;
}

function field(key, parent, t, type, value, change, options = []) {
  const label = document.createElement("label");
  label.textContent = t(key + ".name");
  const input = document.createElement(type === "select" ? "select" : "input");
  if (type === "select") input.replaceChildren(...options.map(([id, title]) => new Option(title, id)));
  else input.type = type;
  if (type === "checkbox") input.checked = value;
  else input.value = value || (type === "number" ? 0 : "");
  input.onchange = () => {
    if ((type === "number" || type === "time") && !input.reportValidity()) return;
    change(type === "checkbox" ? input.checked : type === "number" ? input.valueAsNumber : input.value);
  };
  label.append(input);
  parent.append(label);
  help(input, key, t);
  return input;
}

function group(parent, title) {
  const section = document.createElement("fieldset");
  const legend = document.createElement("legend");
  legend.textContent = title;
  section.append(legend);
  parent.append(section);
  const row = document.createElement("div");
  row.className = "row";
  section.append(row);
  return {section, row};
}

function valid(section) {
  return Array.from(section.querySelectorAll("input, select")).every(input => input.reportValidity());
}

export class Playlists {
  constructor(card) {
    this.card = card;
    this.index = 0;
  }

  async load() {
    const [lists, schedule] = await Promise.all([this.card.ws("playlists"), this.card.ws("schedule")]);
    this.lists = lists.playlists;
    this.schedule = schedule;
    this.render();
  }

  render() {
    const card = this.card;
    if (!card.t || !this.lists || !this.schedule || card.tab !== "playlists") return;
    const t = card.t;
    const host = card.node("playlistEditor");
    host.replaceChildren();
    const list = this.lists[this.index];
    const run = (handler, confirmation) => () => card.run(handler, confirmation);
    const service = (name, data) => card.service(name, data);
    const change = (object, key) => value => { object[key] = value; };
    const number = (key, parent, target, prop, min, max) => {
      const input = field(key, parent, t, "number", target[prop], change(target, prop));
      input.min = min;
      input.max = max;
      input.required = true;
      linkRange(input, t(key + ".name"));
    };

    const playlist = group(host, t("tabs.playlists.name"));
    field("playlist.slot", playlist.row, t, "select", String(this.index), value => {
      this.index = Number(value);
      this.render();
    }, this.lists.map((_, i) => [i, t("playlist.number", {number: i + 1})]));
    action("playlist.reload", playlist.row, t, run(() => this.load()));
    number("playlist.duration", playlist.row, list, "seconds", 1, 3600);
    number("playlist.transition", playlist.row, list, "transition_ms", 0, 5000);
    field("playlist.shuffle", playlist.row, t, "checkbox", list.shuffle, change(list, "shuffle"));
    field("playlist.favorites", playlist.row, t, "checkbox", list.favorites_only, change(list, "favorites_only"));

    list.cues.forEach((cue, index) => {
      const step = group(playlist.section, t("playlist.step", {number: index + 1}));
      const effects = [...new Set([...card.snapshot.effects, cue.effect])];
      field("control.effect", step.row, t, "select", cue.effect, change(cue, "effect"),
        effects.map(id => [id, t("effect." + id)]));
      number("playlist.cueDuration", step.row, cue, "seconds", 0, 3600);
      field("playlist.favorite", step.row, t, "checkbox", cue.favorite, change(cue, "favorite"));
      field("playlist.exclude", step.row, t, "checkbox", cue.excluded, change(cue, "excluded"));
      action("playlist.up", step.row, t, () => {
        [list.cues[index - 1], list.cues[index]] = [list.cues[index], list.cues[index - 1]];
        this.render();
      }).disabled = index === 0;
      action("playlist.remove", step.row, t, () => { list.cues.splice(index, 1); this.render(); });
    });

    const listActions = document.createElement("div");
    listActions.className = "row";
    playlist.section.append(listActions);
    action("playlist.add", listActions, t, () => {
      list.cues.push({effect: card.snapshot.effects[0], seconds: 0, favorite: false, excluded: false});
      this.render();
    }).disabled = list.cues.length >= 12;
    action("playlist.save", listActions, t, run(async () => {
      if (!valid(playlist.section)) return;
      await service("set_playlists", {playlists: this.lists});
      card.status(t("confirmations.saved"));
    }, "confirmations.playlists"));

    const schedule = this.schedule;
    const editor = group(host, t("schedule.title"));
    field("schedule.enabled", editor.row, t, "checkbox", schedule.enabled, change(schedule, "enabled"));
    const zone = field("schedule.zone", editor.row, t, "text", schedule.timezone, change(schedule, "timezone"));
    zone.maxLength = 63;
    zone.required = true;
    schedule.events.forEach((event, index) => {
      const row = group(editor.section, t("schedule.event", {number: index + 1})).row;
      const clock = [Math.floor(event.minute / 60), event.minute % 60]
        .map(part => String(part).padStart(2, "0")).join(":");
      const time = field("schedule.time", row, t, "time", clock, value => {
        const [hour, minute] = value.split(":").map(Number);
        event.minute = hour * 60 + minute;
      });
      time.required = true;
      linkRange(time, t("schedule.time.name"));
      field("schedule.action", row, t, "select", event.on ? "on" : "off",
        value => { event.on = value === "on"; }, [["on", t("state.on")], ["off", t("state.off")]]);
      for (let day = 0; day < 7; day++) {
        const mask = 1 << day;
        field("day." + day, row, t, "checkbox", Boolean(event.days & mask),
          checked => { event.days = checked ? event.days | mask : event.days & ~mask; });
      }
      action("schedule.remove", row, t, () => { schedule.events.splice(index, 1); this.render(); });
    });
    const scheduleActions = document.createElement("div");
    scheduleActions.className = "row";
    editor.section.append(scheduleActions);
    action("schedule.add", scheduleActions, t, () => {
      schedule.events.push({minute: 18 * 60, days: 127, on: true});
      this.render();
    }).disabled = schedule.events.length >= 14;
    action("schedule.save", scheduleActions, t, run(async () => {
      if (!valid(editor.section)) return;
      if (schedule.events.some(event => !event.days)) {
        card.status(t("errors.days"));
        return;
      }
      await service("set_schedule", schedule);
      card.status(t("confirmations.saved"));
    }, "confirmations.schedule"));
  }
}
