// Garbage collection on the settings page: the buttons below each calendar
// link (check, remove, upload a file instead) and the bins entered by hand.

const g = (key, vars) => t("garbage." + key, vars);
const KINDS = ["general", "organic", "paper", "packaging", "glass", "garden", "other"];
const $g = (id) => $("garbage-" + id);
const dayText = (iso) => new Date(iso + "T12:00:00").toLocaleDateString(lang === "en" ? "en-GB" : "de-DE",
  { weekday: "short", day: "numeric", month: "numeric", year: "numeric" });

const next = (r) => el("ul", { class: "steps" }, r.bins.map((x) => el("li", {}, el("b", {}, x.name), " – " + g("next", { day: dayText(x.next) }))));

// A calendar file instead of a link. The display reads it; its bins and dates
// become part of the configuration, the file itself is not kept.
const MAX_FILE = 1024 * 1024, MAX_TEXT = 60000, MAX_DATES = 5000;
const FILES = { file: "url", file2: "url2" };
const files = {};
const isFile = (f) => isObject(f) && Array.isArray(f.bins) && f.bins.every(isObject);
// Without the parts the display does not need: reminders and long texts.
const slim = (text) => text.replace(/^BEGIN:VALARM[^]*?^END:VALARM\r?\n/gim, "")
  .replace(/^(DESCRIPTION|LOCATION|X-|URL|ATTACH|COMMENT)[^\n]*\n([ \t][^\n]*\n)*/gim, "");
const lastDay = (f) => f.bins.flatMap((b) => String(b.dates || "").match(/\d{8}/g) || []).sort().pop();
const links = {};  // what a chosen file replaced, until the page is reloaded
// Below the link: the file in use and more, e.g. the answer of a check. While
// a file is used the link is greyed out.
function show(w, key, ...more) {
  const f = files[key], last = f && lastDay(f), link = w.input(FILES[key]);
  link.disabled = !!f;
  link.placeholder = f ? g("linkOff") : "";
  $g(key + "-check").hidden = $g(key + "-clear").hidden = !!f;
  $g(key + "-remove").hidden = !f;
  $g(key + "-check").disabled = $g(key + "-clear").disabled = !link.value.trim();
  $g(key + "-state").replaceChildren(...(f ? [
    el("p", {}, g("fileUsed", { name: str(f.name), last: last ? dayText(last.replace(/(....)(..)(..)/, "$1-$2-$3")) : "–" }))] : []), ...more);
}
function setLink(w, key, value) {
  files[key] = null;
  w.input(FILES[key]).value = value;
  show(w, key);
  setDirty(true);
}
async function chooseFile(w, key, b, input) {
  const file = input.files[0];
  input.value = "";
  if (!file || b.classList.contains("busy")) return;
  const fail = (text) => show(w, key, el("p", { class: "err" }, text));
  // The content counts, not the extension: a PDF is never sent to the display.
  if (!/^\s*BEGIN:VCALENDAR/i.test(await file.slice(0, 1024).text())) return fail(g("err_file"));
  if (file.size > MAX_FILE) return fail(g("fileTooBig"));
  busy(b, true);
  try {
    const text = slim(await file.text()) || " ";
    if (bytes(text) > MAX_TEXT) return fail(g("fileTooBig"));
    const r = await api("api/garbage/check", { method: "POST", json: { text }, signal: AbortSignal.timeout(45000) });
    if (!r.ok) return fail(g(r.error === "address" ? "err_file" : "err_clock"));
    if (!r.bins.length) return fail(g("none"));
    if (JSON.stringify(r.dates).length > MAX_DATES) return fail(g("fileTooBig"));
    files[key] = { name: clipBytes(file.name, 64), bins: r.dates };
    links[key] = w.input(FILES[key]).value || links[key];
    w.input(FILES[key]).value = "";
    show(w, key, next(r), el("p", { class: "hint" }, g("fileHint")));
    setDirty(true);
  } catch (e) {
    if (!(e instanceof HttpError && e.status === 401)) fail(t("testNoAnswer"));
  } finally {
    busy(b, false);
  }
}
// "Kalender prüfen": the display reads the link typed in, without saving.
async function check(w, key, b) {
  const link = w.input(FILES[key]), url = link.value.trim();
  if (!url || b.classList.contains("busy")) return;
  // Not if the link was changed meanwhile.
  const answer = (...parts) => { if (link.value.trim() === url) show(w, key, ...parts); };
  show(w, key);
  busy(b, true);
  try {
    const r = await api("api/garbage/check", { method: "POST", json: { url }, signal: AbortSignal.timeout(45000) });
    if (!r.ok) answer(el("p", { class: "err" }, g("err_" + r.error)));
    else if (!r.bins.length) answer(el("p", { class: "err" }, g("none")));
    else answer(el("p", { class: "okmsg" }, g("found", { last: dayText(r.last) })), next(r));
  } catch (e) {
    if (!(e instanceof HttpError && e.status === 401)) answer(el("p", { class: "err" }, t("testNoAnswer")));
  } finally {
    busy(b, false);
  }
}
function linkPart(w, key) {
  const input = el("input", { type: "file", id: "garbage-" + key, accept: ".ics,.ical,text/calendar", hidden: true, onchange: () => chooseFile(w, key, upload, input) });
  const button = (id, text, onclick, more) => el("button", { type: "button", id: "garbage-" + key + "-" + id, "data-t": "garbage." + text, onclick, ...more });
  const test = button("check", "check", () => check(w, key, test));
  const upload = button("upload", "upload", () => input.click());
  return [el("div", { class: "actions" }, test,
    button("clear", "clearLink", () => setLink(w, key, ""), { class: "danger" }),
    button("remove", "removeFile", () => setLink(w, key, links[key] || ""), { class: "danger" }), upload, input),
  el("div", { id: "garbage-" + key + "-state", role: "status" })];
}

// One bin: kind, name, next collection and how often.
function addRow(bin) {
  const list = $g("list");
  const select = (options, value) => el("select", {}, options.map(([v, key]) =>
    el("option", { value: v, selected: v === value, "data-t": "garbage." + key }, g(key))));
  const kind = select(KINDS.map((k) => [k, "kind_" + k]), bin.kind || "other");
  const name = el("input", { type: "text", maxlength: 32, value: bin.name });
  const date = el("input", { type: "date", min: "2020-01-01", max: "2100-12-31", value: bin.date || "" });
  const weeks = select([1, 2, 3, 4, 5, 6, 7, 8].map((n) => [n, "week" + n]), bin.weeks || 1);
  // The name follows the kind until it is changed.
  kind.onchange = () => { if (!name.value || KINDS.some((k) => g("kind_" + k) === name.value)) name.value = g("kind_" + kind.value); };
  const field = (key, control) => el("div", {}, el("label", {}, el("span", { "data-t": "garbage." + key }, g(key)), control));
  const row = el("div", { class: "chosen", style: "display:block;margin-bottom:12px" },
    el("div", { class: "row" }, field("kind", kind), field("name", name)),
    el("div", { class: "row" }, field("date", date), field("every", weeks)),
    el("div", { class: "actions" }, el("button", { type: "button", class: "danger", "data-t": "garbage.remove",
      onclick: () => { row.remove(); setDirty(true); } }, g("remove"))));
  row.read = () => Object.assign({ name: name.value.trim(), kind: kind.value, date: date.value }, weeks.value === "1" ? {} : { weeks: Number(weeks.value) });
  list.append(row);
}

const parts = {
  guide: () => [el("p", { class: "hint", "data-t": "garbage.guide" }),
    el("p", { class: "hint" }, el("a", { href: "https://www.awm-muenchen.de/abfall-entsorgen/muelltonnen/abfuhrkalender",
      target: "_blank", rel: "noopener noreferrer", "data-t": "garbage.guideLink" }))],
  file: (w) => linkPart(w, "file"),
  file2: (w) => [...linkPart(w, "file2"), el("p", { class: "hint", "data-t": "garbage.linkHint" })],
  bins: () => [el("p", { class: "hint", "data-t": "garbage.ownHint" }), el("div", { id: "garbage-list" }),
    el("p", { id: "garbage-listErr", class: "err", hidden: true, "data-err": "" }),
    el("div", { class: "actions" }, el("button", { type: "button", "data-t": "garbage.add", onclick: () => {
      if ($g("list").children.length >= 6) return say($g("listErr"), g("tooMany"));
      addRow({ name: g("kind_packaging"), kind: "packaging", weeks: 2 });
      setDirty(true);
    } }))],
};

const hasCalendar = (w) => Object.entries(FILES).some(([key, url]) => files[key] || w.input(url).value.trim());

return {
  part: (name, w) => parts[name](w),
  fill(c, w) {
    for (const [key, url] of Object.entries(FILES)) {
      files[key] = isFile(c[key]) ? c[key] : null;
      links[key] = "";
      show(w, key);
      w.input(url).oninput = () => show(w, key);
    }
    $g("list").replaceChildren();
    for (const bin of Array.isArray(c.bins) ? c.bins : []) if (bin && typeof bin === "object") addRow(bin);
  },
  collect(k, errors) {
    for (const key of Object.keys(FILES)) if (files[key]) k[key] = files[key]; else delete k[key];
    for (const key of ["url", "url2"]) if (k[key] && !/^(https|webcal):\/\//i.test(k[key])) errors.push(["garbage-" + key, g("badUrl")]);
    const bins = [...$g("list").children].map((r) => r.read());
    if (bins.some((b) => !b.name || bytes(b.name) > 32 || !b.date)) errors.push(["garbage-listErr", g("badBin")]);
    if (bins.length) k.bins = bins; else delete k.bins;
  },
  needsSetup: (w) => !hasCalendar(w) && !$g("list").children.length,
  summary(w) {
    const n = $g("list").children.length;
    const text = [hasCalendar(w) ? g("sumLinks") : "", n ? g("sumOwn", { n }) : ""].filter(Boolean).join(" + ");
    return [w.page.provider, text || g("sumNone")];
  },
};
