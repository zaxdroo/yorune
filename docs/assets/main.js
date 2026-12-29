// The launcher's own eight themes: paper, deep, light, ink, soft, accent, text on accent
const LOOKS = {
  Yorune:   ["#F1ECE0", "#E5DECD", "#FAF7EF", "#15120F", "#5A5349", "#FF6244"],
  Sakura:   ["#F6EEF0", "#EADCE0", "#FCF8F9", "#1C1418", "#635159", "#F26D96"],
  Matcha:   ["#EDF1E8", "#DEE5D6", "#F6F9F3", "#161B15", "#515D4E", "#4EA358"],
  Cobalt:   ["#ECF0F6", "#DCE3EE", "#F7F9FC", "#121824", "#4D586B", "#3B82F6"],
  Amber:    ["#F4ECE0", "#E8DCC8", "#FBF7F0", "#1E170F", "#645542", "#E89B22"],
  Lavender: ["#F0ECF6", "#E3DCEE", "#F8F6FC", "#171320", "#5B506B", "#9666F5"],
  Slate:    ["#1B1E24", "#252A33", "#2D333E", "#ECEFF4", "#A0A8B8", "#48E0F5"],
  Obsidian: ["#141211", "#1E1B19", "#26221F", "#F1ECE0", "#A69C8E", "#FF6244"],
};
const $ = (s) => document.querySelector(s);
const el = (tag, props = {}, ...kids) => { const e = Object.assign(document.createElement(tag), props); e.append(...kids); return e; };
const store = { get: (k) => { try { return localStorage.getItem(k); } catch { return null; } }, set: (k, v) => { try { localStorage.setItem(k, v); } catch {} } };

function wear(name) {
  const dark = name === "Slate" || name === "Obsidian";
  ["paper", "deep", "light", "ink", "soft", "accent"].forEach((k, i) => document.documentElement.style.setProperty("--" + k, LOOKS[name][i]));
  document.documentElement.dataset.dark = dark;
  store.set("look", name);
}
const saved = LOOKS[store.get("look")] ? store.get("look") : "Yorune";
for (const [name, c] of Object.entries(LOOKS)) {
  const input = el("input", { type: "radio", name: "look", value: name, checked: name === saved });
  input.addEventListener("change", () => wear(name));
  const dot = el("span"); dot.style.setProperty("--a", c[5]); dot.style.setProperty("--p", c[0]);
  $("#looks").append(el("label", {}, input, dot, name));
}
wear(saved);

// menu
const on = new Set(["Criticals", "AutoTotem", "Fullbright", "AutoSprint", "TargetHUD"]);
let tab = "Combat";
const tabs = Object.keys(MODULES).map((name) => {
  const n = el("b"), b = el("button", { type: "button" }, name, n);
  b.addEventListener("click", () => { tab = name; $("#q").value = ""; draw(); $("#mods").scrollTop = 0; });
  $("#tabs").append(b);
  return { name, n, b };
});
function counts() {
  for (const t of tabs) {
    const names = Object.keys(MODULES[t.name]), k = names.filter((m) => on.has(m)).length;
    t.n.textContent = k || names.length; t.n.className = k ? "on" : ""; t.n.title = k ? `${k} on` : `${names.length} modules`;
  }
  $("#count").textContent = `${on.size} on`;
}
function draw() {
  const q = $("#q").value.trim().toLowerCase();
  const pool = q ? Object.assign({}, ...Object.values(MODULES)) : MODULES[tab];
  const list = Object.entries(pool).filter(([m, d]) => !q || (m + " " + d).toLowerCase().includes(q))
    .sort(([a], [b]) => (q ? b.toLowerCase().startsWith(q) - a.toLowerCase().startsWith(q) : 0) || a.localeCompare(b));
  tabs.forEach((t) => t.b.setAttribute("aria-pressed", !q && t.name === tab));
  $("#mods").replaceChildren(...list.map(([m, d]) => {
    const b = el("button", { type: "button" , className: "mod" }, el("strong", { textContent: m }), el("small", { textContent: d }), el("i"));
    b.setAttribute("role", "switch"); b.setAttribute("aria-checked", on.has(m));
    b.addEventListener("click", () => { on.has(m) ? on.delete(m) : on.add(m); b.setAttribute("aria-checked", on.has(m)); counts(); });
    return b;
  }), ...(list.length ? [] : [el("p", { className: "none", textContent: "No module matches that. Try “totem” or “fly”." })]));
  counts();
}
$("#q").addEventListener("input", draw);
draw();

// poking her
const LINES = ["mm. five more minutes", "that's my good ear", "press Launch, not me", "I'm guarding the letters", "…zzz", "ok that one was nice"];
let line = 0, hide;
$("#poke").addEventListener("click", () => {
  const cat = $("#poke"), b = $("#bubble");
  b.textContent = LINES[line++ % LINES.length]; b.classList.add("on");
  cat.classList.remove("poked"); void cat.offsetWidth; cat.classList.add("poked");
  clearTimeout(hide); hide = setTimeout(() => b.classList.remove("on"), 2600);
});
