// Garbage collection on the settings page: "Kalender prüfen" and the list of
// bins entered by hand.

const g = (key, vars) => t("garbage." + key, vars);
const KINDS = ["general", "organic", "paper", "packaging", "glass", "garden", "other"];
const $g = (id) => $("garbage-" + id);
const dayText = (iso) => new Date(iso + "T12:00:00").toLocaleDateString(lang === "en" ? "en-GB" : "de-DE",
  { weekday: "short", day: "numeric", month: "numeric", year: "numeric" });

// "Kalender prüfen": the display reads the links typed in, without saving.
async function check(w, b) {
  if (b.classList.contains("busy")) return;
  const out = $g("checked"), urls = ["url", "url2"].map((k) => w.input(k).value.trim());
  out.replaceChildren();
  if (!urls.some((u) => u)) return out.append(el("p", { class: "err" }, g("noUrl")));
  busy(b, true);
  try {
    for (const [i, url] of urls.entries()) {
      if (!url) continue;
      const r = await api("api/garbage/check", { method: "POST", json: { url }, signal: AbortSignal.timeout(45000) });
      const lead = urls[1] ? g("nth", { n: i + 1 }) : "";
      if (!r.ok) out.append(el("p", { class: "err" }, lead + g("err_" + r.error)));
      else if (!r.bins.length) out.append(el("p", { class: "err" }, lead + g("none")));
      else out.append(el("p", { class: "okmsg" }, lead + g("found", { last: dayText(r.last) })),
        el("ul", { class: "steps" }, r.bins.map((x) => el("li", {}, el("b", {}, x.name), " – " + g("next", { day: dayText(x.next) })))));
    }
  } catch (e) {
    if (!(e instanceof HttpError && e.status === 401)) out.append(el("p", { class: "err" }, t("testNoAnswer")));
  } finally {
    busy(b, false);
  }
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
  check: (w) => {
    const b = el("button", { type: "button", id: "garbage-check", "data-t": "garbage.check", onclick: () => check(w, b) });
    return [el("div", { class: "actions" }, b), el("div", { id: "garbage-checked", role: "status" })];
  },
  bins: () => [el("p", { class: "hint", "data-t": "garbage.ownHint" }), el("div", { id: "garbage-list" }),
    el("p", { id: "garbage-listErr", class: "err", hidden: true, "data-err": "" }),
    el("div", { class: "actions" }, el("button", { type: "button", "data-t": "garbage.add", onclick: () => {
      if ($g("list").children.length >= 6) return say($g("listErr"), g("tooMany"));
      addRow({ name: g("kind_packaging"), kind: "packaging", weeks: 2 });
      setDirty(true);
    } }))],
};

return {
  part: (name, w) => parts[name](w),
  fill(c) {
    $g("list").replaceChildren();
    $g("checked").replaceChildren();
    for (const bin of Array.isArray(c.bins) ? c.bins : []) if (bin && typeof bin === "object") addRow(bin);
  },
  collect(k, errors) {
    for (const key of ["url", "url2"]) if (k[key] && !/^(https|webcal):\/\//i.test(k[key])) errors.push(["garbage-" + key, g("badUrl")]);
    const bins = [...$g("list").children].map((r) => r.read());
    if (bins.some((b) => !b.name || bytes(b.name) > 32 || !b.date)) errors.push(["garbage-listErr", g("badBin")]);
    if (bins.length) k.bins = bins; else delete k.bins;
  },
  needsSetup: (w) => !w.input("url").value.trim() && !w.input("url2").value.trim() && !$g("list").children.length,
  summary(w) {
    const n = $g("list").children.length;
    const text = [w.input("url").value.trim() || w.input("url2").value.trim() ? g("sumLinks") : "", n ? g("sumOwn", { n }) : ""].filter(Boolean).join(" + ");
    return [w.page.provider, text || g("sumNone")];
  },
};
