"""Reads every module's name, category and description out of the client DLL -> modules_raw.json"""
import bisect, json, struct, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
ROOT /= "client"; sys.path.insert(0, str(ROOT)); sys.dont_write_bytecode = True
import check_modules_26_71 as c
from capstone import CS_ARCH_X86, CS_MODE_64, Cs
from unicorn import *
from unicorn.x86_const import *
d = c.Dll(ROOT / "Yorune_26_71.dll"); names = d._module_names(); BASE = c.BASE; CTOR = BASE + 0x181B10
md = Cs(CS_ARCH_X86, CS_MODE_64); md.detail = True
out, sites = {}, 0
text = next(v for k, v in d.secs.items() if "text" in str(k))
vs, va, rs, raw = text
code = d.d[raw:raw + rs]
i = 0
while True:
    i = code.find(b"\xE8", i)
    if i < 0 or i + 5 > len(code): break
    at = BASE + va + i
    if at + 5 + struct.unpack_from("<i", code, i + 1)[0] == CTOR:
        sites += 1
        s, e = d.func(at)
        ins = list(md.disasm(d.d[d.off(s):d.off(s) + e - s], s))
        k = next((n for n, x in enumerate(ins) if x.address == at), None)
        if k is None: i += 1; continue
        vt = None
        for x in ins[k:k + 60]:
            if x.mnemonic == "lea" and "rip" in x.op_str:
                t = x.address + x.size + x.operands[1].mem.disp
                if t in names: vt = t; break
        cat = None
        for x in reversed(ins[max(0, k - 25):k]):
            if x.operands and x.reg_name(x.operands[0].reg if x.operands[0].type == 1 else 0) in ("r8d", "r8"):
                cat = 0 if x.mnemonic == "xor" else (x.operands[1].imm if x.operands[1].type == 2 else x.op_str); break
        # run up to the call to see the description text
        emu = Uc(UC_ARCH_X86, UC_MODE_64); emu.mem_map(BASE, 0x500000)
        for a, b, r, w in d.secs.values(): emu.mem_write(BASE + b, d.d[w:w + min(r, a)])
        emu.mem_map(0x10000, 0x200000); emu.mem_map(0x400000, 0x400000); heap = [0x500000]
        emu.mem_map(0, 0x10000)
        tip = [None]
        def hook(u, addr, size, _):
            if addr == CTOR:
                p = u.reg_read(UC_X86_REG_R9); q = u.reg_read(UC_X86_REG_R8) & 0xFFFFFFFF
                n, cap = struct.unpack("<QQ", u.mem_read(p + 16, 16)); 
                src = p if cap < 16 else struct.unpack("<Q", u.mem_read(p, 8))[0]
                tip[0] = (q, bytes(u.mem_read(src, min(n, 200))).decode("latin1")); u.emu_stop()
            elif addr == BASE + 0x2BE4F0:
                n = u.reg_read(UC_X86_REG_RCX); sp = u.reg_read(UC_X86_REG_RSP); ret = struct.unpack("<Q", u.mem_read(sp, 8))[0]
                u.reg_write(UC_X86_REG_RAX, heap[0]); heap[0] += (n + 31) & ~15; u.reg_write(UC_X86_REG_RSP, sp + 8); u.reg_write(UC_X86_REG_RIP, ret)
        emu.hook_add(UC_HOOK_CODE, hook)
        emu.reg_write(UC_X86_REG_RSP, 0x150008); emu.reg_write(UC_X86_REG_RCX, 0x420000); emu.reg_write(UC_X86_REG_RDX, 0x480000)
        try: emu.emu_start(s, 0x15F000, timeout=300000, count=60000)
        except UcError: pass
        out[names.get(vt, hex(at))] = dict(cat=cat, tip=tip[0])
    i += 1
print(len(names), "names", sites, "sites", len(out), "read", sum(1 for v in out.values() if v["tip"]), "with text")
json.dump(out, open(Path(__file__).with_name("modules_raw.json"), "w"), indent=1)
for k, v in out.items(): print(k, v["cat"], v["tip"])
print("missing", sorted(set(names.values()) - set(out)))
