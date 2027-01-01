"""Reads every module of the client with its settings, limits and choices, by running the code that makes it.
Writes yorune-launcher/assets/modules.json, which the launcher's Modules page is built from."""
import json, re, struct, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
if (ROOT / "client").is_dir(): ROOT /= "client"
sys.path.insert(0, str(ROOT)); sys.dont_write_bytecode = True
import check_modules_26_71 as c
from unicorn import *
from unicorn.x86_const import *
BASE = c.BASE; CTOR, NEW, FREE = BASE + 0x181B10, BASE + 0x2BE4F0, BASE + 0x2BE540
d = c.Dll(ROOT / "Yorune_26_71.dll"); names = d._module_names()
STUB, DONE, TLS = 0x700000, 0x700100, 0x710000
KIND = {0: "float", 3: "int", 4: "bool", 6: "choice"}

mu = Uc(UC_ARCH_X86, UC_MODE_64)
mu.mem_map(0, 0x10000); mu.mem_map(0x100000, 0x200000); mu.mem_map(0x700000, 0x100000); mu.mem_map(0x1000000, 0x6000000); mu.mem_map(BASE, 0x600000)
for vs, va, rs, raw in d.secs.values(): mu.mem_write(BASE + va, d.d[raw:raw + min(rs, vs)])
mu.mem_write(STUB, b"\x31\xc0\xc3"); mu.mem_write(TLS, struct.pack("<Q", TLS + 0x1000) * 64)
mu.reg_write(UC_X86_REG_GS_BASE, TLS); mu.mem_write(TLS + 0x58, struct.pack("<Q", TLS + 0x200)); mu.mem_write(TLS + 0x200, struct.pack("<Q", TLS + 0x1000) * 16)
# every function the client gets from Windows does nothing
vs, va, rs, raw = d.secs[".rdata"]
for i in range(0x339000, 0x33B000, 8):
    v = d.qword(BASE + i)
    if v and v < 0x1000000: mu.mem_write(BASE + i, struct.pack("<Q", STUB))
heap = [0x1000000]; made = []
def q(at): return struct.unpack("<Q", mu.mem_read(at, 8))[0]
def ret(value=None):
    sp = mu.reg_read(UC_X86_REG_RSP); mu.reg_write(UC_X86_REG_RIP, q(sp)); mu.reg_write(UC_X86_REG_RSP, sp + 8)
    if value is not None: mu.reg_write(UC_X86_REG_RAX, value)
def on_new(u, *_): n = u.reg_read(UC_X86_REG_RCX); at = heap[0]; heap[0] += (n + 47) & ~15; ret(at)
def on_free(u, *_): ret()
def on_ctor(u, *_): made.append((u.reg_read(UC_X86_REG_RCX), u.reg_read(UC_X86_REG_R8) & 0xFF, text(u.reg_read(UC_X86_REG_R9))))
def text(at):
    n, cap = struct.unpack("<QQ", mu.mem_read(at + 16, 16)); src = at if cap < 16 else q(at)
    return bytes(mu.mem_read(src, min(n, 400))).decode("utf-8", "replace")
for at, f in ((NEW, on_new), (FREE, on_free), (CTOR, on_ctor)): mu.hook_add(UC_HOOK_CODE, f, begin=at, end=at)
def unmapped(u, access, at, size, value, _):
    if at < 0x7FFFFFFF0000: u.mem_map(at & ~0xFFFF, 0x10000); return True
    return False
mu.hook_add(UC_HOOK_MEM_UNMAPPED, unmapped)
def run(func, rcx, rdx=0, budget=1_500_000):
    sp = 0x2F0000 - 8; mu.mem_write(0x280000, bytes(0x70000)); mu.mem_write(sp, struct.pack("<Q", DONE))
    for r, v in ((UC_X86_REG_RSP, sp), (UC_X86_REG_RCX, rcx), (UC_X86_REG_RDX, rdx), (UC_X86_REG_RBP, 0)): mu.reg_write(r, v)
    try: mu.emu_start(func, DONE, timeout=4_000_000, count=budget)
    except UcError as e: return f"{e} at {mu.reg_read(UC_X86_REG_RIP):#x}"
    return None if mu.reg_read(UC_X86_REG_RIP) == DONE else f"stopped at {mu.reg_read(UC_X86_REG_RIP):#x}"

def settings(mod):
    out = []; a, b = q(mod + 0x48), q(mod + 0x50)
    for p in range(a, min(b, a + 8 * 64), 8) if a and b > a else ():
        e = q(p); kind = KIND.get(struct.unpack("<I", mu.mem_read(e + 0x40, 4))[0]); name = text(e)
        value, default, low, high, extra = (q(e + o) for o in (0x48, 0x50, 0x58, 0x60, 0x68))
        if name.lower() in ("enabled", "keybind"): continue
        if kind is None: out.append(dict(name=name, kind="other")); continue
        fmt = {"float": "<f", "int": "<i", "bool": "<?", "choice": "<i"}[kind]; size = struct.calcsize(fmt)
        get = lambda at: struct.unpack(fmt, mu.mem_read(at, size))[0] if at else None
        s = dict(name=name, kind=kind, tip=text(e + 0x20))
        s["default"] = get(default) if default else get(value)
        if kind in ("float", "int"): s["min"], s["max"] = get(low), get(high)
        if kind == "choice":
            first, last = q(extra + 8), q(extra + 16)
            s["choices"] = [dict(name=text(x), value=mu.mem_read(x + 0x40, 1)[0]) for x in range(first, min(last, first + 0x70 * 24), 0x70)] if first else []
        out.append(s)
    return out

if __name__ == "__main__":
    found, trouble = {}, []
    vs, va, rs, raw = d.secs[".text"]; code = d.d[raw:raw + rs]; i = 0; funcs = []
    while (i := code.find(b"\xE8", i)) >= 0 and i + 5 <= len(code):
        at = BASE + va + i
        if at + 5 + struct.unpack_from("<i", code, i + 1)[0] == CTOR: funcs.append(d.func(at)[0])
        i += 1
    for f in dict.fromkeys(funcs):
        made.clear(); obj = heap[0]; heap[0] += 0x4000
        error = run(f, obj, obj + 0x3000)
        for mod, cat, tip in made:
            name = names.get(q(mod), "")
            name = name or {0x180175C00: "Glide", 0x1801A2520: "Automatic", 0x1801B4DD0: "Reducer"}.get(f, "")
            if not name: trouble.append((hex(f), "no name", error)); continue
            try: s = settings(mod)
            except Exception as e: s = []; error = error or repr(e)
            if error: trouble.append((name, error))
            found[name] = dict(name=name, category=cat, tip=tip, settings=s)
    # three name themselves in another way: recognised by where they are made
    # my own modules, from their source
    LINE = re.compile(r'add_(bool|float)\((?:base, )?\w+, (?:[\w +]+, )?"([^"]+)",\s*"([^"]*)",(.*)\);')
    def own(source, start, end, name, cat, tip):
        body = source[source.index(start):]; body = body[:body.index(end)]; out = [dict(name="Visible", kind="bool", tip="Show it in the module list", default=True)]
        for kind, n, t, rest in LINE.findall(body):
            v = [float(x.rstrip("f")) for x in re.findall(r"(?<![\w.])-?\d+(?:\.\d+)?f?(?![\w.])", rest)]
            out.append(dict(name=n, kind="bool", tip=t, default=bool(v[-1])) if kind == "bool" else dict(name=n, kind="float", tip=t, default=v[-3], min=v[-2], max=v[-1]))
        found[name] = dict(name=name, category=cat, tip=tip, settings=out)
    hb, ex, bots = ((ROOT / f).read_text(encoding="utf-8") for f in ("hitbox_bow_ext_26_71.c", "yorune_extras_26_71.c", "yorune_bots_26_71.c"))
    own(hb, "static void swordbot_register_internal(uint8_t *base, void *modmgr) {", "uint32_t hash = SWORDBOT_HASH", "SwordBot", 0, "Fights with a sword for you")
    own(hb, "void automace_register(void *modmgr) {", "uint32_t hash = AUTOMACE_HASH", "AutoMace", 0, "Handles mace hits for you")
    ex += "\n" + bots[bots.index("void bots_register("):]
    marks = list(re.finditer(r'add_module\(manager, \w+, (\d), "(\w+)", "([^"]*)"', ex))
    for m, nxt in zip(marks, marks[1:] + [None]): own(ex[m.start():nxt.start() if nxt else m.start() + 4000] + "#END#", "add_module", "#END#", m.group(2), int(m.group(1)), m.group(3))
    found["Hitbox"]["settings"].append(dict(name="ServerSide", kind="bool", tip="Your own worlds: the server takes every hit of yours, and arrows land on the bigger boxes too", default=True))      # serverhit_26_71.h
    found["Fly"]["settings"].append(dict(name="ServerSide", kind="bool", tip="Your own worlds: the server lets you fly and does not put you back", default=True))      # serverfly_26_71.h
    print(len(found), "modules,", sum(len(m["settings"]) for m in found.values()), "settings,", len(trouble), "with trouble")
    for t in trouble[:20]: print("  ", t)
    # two that build themselves in a way this cannot follow: their switches, by hand
    yes = lambda n, tip="", on=True: dict(name=n, kind="bool", tip=tip, default=on)
    found["MurderTool"] = dict(name="MurderTool", category=5, tip="Finds the murderer in murder mystery games", settings=[yes("Visible", "Show it in the module list"), yes("Murderer"), yes("Sheriff"), yes("Magnifying glass"), yes("Coins", on=False), yes("Keys", on=False)])
    found["Automatic"]["settings"] = [yes("Visible", "Show it in the module list")] + [yes(n, on=False) for n in ("AutoGG", "AutoRQ", "AutoDodge", "Support")]
    out = sorted(found.values(), key=lambda m: m["name"].lower())
    for m in out:
        m["settings"] = [x for x in m["settings"] if x["kind"] != "other"]
        for x in m["settings"]:
            if x["kind"] == "choice": x["choices"] = [y["name"][:1].upper() + y["name"][1:] for y in x["choices"]]
            if x["kind"] in ("int", "float"): x["default"] = min(max(x["default"], x["min"]), x["max"])     # a few start outside their own limits
            for k in ("default", "min", "max"):
                if isinstance(x.get(k), float): x[k] = round(x[k], 5)
    app = next(p for p in (ROOT / "yorune-launcher", ROOT.parent / "launcher") if p.is_dir())
    (app / "assets/modules.json").write_text(json.dumps(out, separators=(",", ":"), ensure_ascii=False), encoding="utf-8")
    import os; conf = Path(os.path.expandvars("%LOCALAPPDATA%/Yorune/Configs/default.conf"))
    if conf.exists():                                      # a real settings file is the best check
        real = json.loads(conf.read_text(encoding="utf-8")); skip = ("ClickGuiMenu", "friends", "from", "prefix")
        print("in the settings file but not here:", [k for k in real if k not in found and k not in skip])
        for m in out:
            for x in m["settings"]:
                v = real.get(m["name"], {}).get(x["name"], x["default"])
                if m["name"] in real and x["name"] not in real[m["name"]]: print("not in the file:", m["name"], x["name"])
                if x["kind"] in ("int", "float") and not x["min"] - .01 <= v <= x["max"] + .01: print("out of range:", m["name"], x["name"], v, x["min"], x["max"])
                if x["kind"] == "choice" and not 0 <= v < len(x["choices"]): print("no such choice:", m["name"], x["name"], v, x["choices"])
