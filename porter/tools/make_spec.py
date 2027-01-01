"""Lists every game address and offset inside Yorune_26_71.dll, which bytes hold it and which modules need it.

Usage: py make_spec.py <out.json>     (then: porter make <game.exe> <client.dll> <out.json> <client.dll>)
Run it after every change to the client; build_port.py does both steps.
"""
import bisect, hashlib, json, re, struct, subprocess, sys, tempfile
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
CLIENT = Path(__file__).resolve().parents[2]
if (CLIENT / "client").is_dir(): CLIENT /= "client"
sys.path.insert(0, str(CLIENT)); sys.dont_write_bytecode = True
OUT = Path(sys.argv[1]); del sys.argv[1:]          # the other scripts read a game path from there
import audit_objects_26_71 as audit
import check_modules_26_71 as check
import deep_checks_26_71 as deep
import patch_yorune_26_71 as patch
import test_modules_26_71 as crash
from capstone import CS_ARCH_X86, CS_MODE_64, Cs
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_REG_RIP

md = Cs(CS_ARCH_X86, CS_MODE_64); md.detail = True
DLL = CLIENT / "Yorune_26_71.dll"
dll, game = check.Dll(DLL), deep.Game()
dump = json.loads(check.DUMP.read_text(encoding="utf-8"))
manifest = json.loads(check.MANIFEST.read_text(encoding="utf-8"))
hooks = {int(h["detour_va"], 16): h["hook_idx"] for h in dump["hooks_init_75"]}
def insn(va): return next(md.disasm(dll.d[dll.off(va):dll.off(va) + 16], va))
def game_insn(rva): return next(md.disasm(game.read(rva, 16), rva))
def lea_target(rva):
    i = game_insn(rva); assert i.mnemonic == "lea"; return rva + i.size + i.operands[1].mem.disp

sigs = {r["sig_idx"]: r for r in manifest["signature_resolvers"]}
sig_rva = {i: int(r["mc_26_71_rva"], 16) for i, r in sigs.items() if r["mc_26_71_rva"]}

# ---- class tables of the game -------------------------------------------------------------------------------------
def table_len(rva):
    n = 0
    while n < 500 and 0x1000 <= struct.unpack("<Q", game.read(rva + 8 * n, 8))[0] - 0x140000000 < 0x10101000: n += 1
    return n
TABLES = {"LocalPlayer": (0x10450F70, 246), "ClientInstance": (0x105DB3E0, 379), "Level": (0x10483270, 412),
          "GameMode": (0x1046FB70, 20), "MinecraftGame": (0x10346FC0, 230), "Minecraft": (0x1039E420, 7),
          "LevelRenderer": (0x1051AB40, 31), "LevelRendererPlayer": (0x1051B550, 33), "Options": (0x10463A30, 331),
          "PacketSender": (0x103E3E80, 11), "Inventory": (0x10417060, 55), "BlockSource": (0x10487740, 67), "Dimension": (0x1047C100, 45),
          "Item": (0x10403450, 131)}
TABLES["SurvivalMode"] = (0x1046FC10, 20)
TABLES["BlockType"] = (0x1070A5F0, 133)
for name, sig in (("UiContext", 70), ("PackA", 64), ("PackB", 65)):
    if sig in sig_rva:
        t = lea_target(sig_rva[sig]); TABLES[name] = (t, min(table_len(t), 8 if name.startswith("Pack") else 500))

wants, sites, where = {}, {}, defaultdict(set)
def want(id, name, kind, old, **more):
    w = wants.setdefault(id, dict(id=id, name=name, kind=kind, old=old, core=False, modules=set(), **more))
    assert w["old"] == old, (id, w["old"], old); return id
def site(at, width, want, add=0, without=None, va=None):
    """at: position in the file; va: the function it belongs to, to know who needs it."""
    old = int.from_bytes(dll.d[at:at + width], "little")
    expect = (wants[want]["old"] + add) & (1 << 8 * width) - 1
    assert old == expect, (want, hex(at), hex(old), hex(expect))
    if at in sites: assert sites[at]["want"] == want, (hex(at), sites[at]["want"], want); return
    sites[at] = dict(at=at, width=width, want=want, add=add, without=without)
    if va: where[want].add(va)

PLAYER = {"Actor", "Player", "LocalPlayer", "Mob"}
CLASS = {"Actor": "LocalPlayer", "Player": "LocalPlayer", "Mob": "LocalPlayer"}
def value(cls, kind, number, **more):
    cls = CLASS.get(cls, cls); v = kind == "v"
    table = cls if cls in TABLES else ""
    if number in WITH.get(f"{cls}.{kind}", {}): more["with"] = f"{cls}.{kind}.{WITH[cls + '.' + kind][number]:x}"
    return want(f"{cls}.{kind}.{number:x}", f"{cls} {'function ' + str(number // 8) if v else 'value +' + hex(number)}",
                "Virtual" if v else "Field", number, group=f"{cls}.{kind}", table=table, **more)

# ---- 1. addresses the client looks up -----------------------------------------------------------------------------
SPAN = {103: 0x1C, 117: 8, 122: 0x1E}        # the client overwrites this many bytes there
for i, rva in sig_rva.items():
    r = sigs[i]; start = int(r["body_start_va"], 16); at = dll.off(start)
    note = patch.EXTRA_RESOLVED_SIGS.get(i, (0, ""))[1] or f"address {i}"
    want(f"sig.{i}", note.split("(")[0].strip()[:60] or f"address {i}", "Address", rva, span=SPAN.get(i, 0), **({"bytes": game.read(rva, SPAN[i]).hex()} if i == 117 else {}))     # 117: written over with code for the same registers
    end = int(r["post_scan_va"], 16)
    site(at + 10, 4, f"sig.{i}", without=(10, patch.build_resolver_patch(start, end, None).hex()))
# ... and those used directly, without a lookup
DIRECT = {0xBC4A90: ("alloc", "the game's memory allocator"), 0xBC4AD0: ("free", "the game's memory release"),
          0x5E1A030: ("mesh_plain", "MeshHelpers::renderMeshImmediately"), 0x5E1A450: ("mesh_textured", "MeshHelpers::renderMeshImmediately, textured"),
          0x5E1A1D0: ("mesh_query", "mesh supplementary fields"), 0x2238370: ("tess_end", "Tessellator::end"),
          0x4B64A00: ("mesh_free", "Mesh::~Mesh"), 0x10813DD4: ("mesh_text", "text \"RenderMeshImmediately\""),
          0x33A4D90: ("break_speed", "Player block breaking speed"), 0x33CEA30: ("game_type", "Player game type"),
          0x2B8A550: ("create_packet", "MinecraftPackets::createPacket"), 0xE662270: ("item_icon", "the drawing of an item in a menu"),
          0x3279210: ("item_name", "the name of an item"), 0x32789F0: ("save_enchants", "saving an item's enchantments"),
          0x325FAF0: ("max_stack", "the biggest stack of an item"), 0x357F860: ("drop_slot", "throwing a stack out of the inventory"),
          0x32D6A70: ("hit_check", "how the server judges a hit"), 0x5131A70: ("shot_tick", "one step of an arrow's flight"), 0x53B36B0: ("shot_owner", "who shot an arrow"),
          0xA4D570: ("bones", "the bones of a body, right before it is drawn"), 0x6242A20: ("place_bones", "where everybody's bones are, right before they are drawn"), 0x5C13550: ("skin_drop", "letting go of a skin's picture"), 0x5C10440: ("skin_make", "making a skin ready to be drawn"), 0x5C13920: ("skin_wear", "putting a skin on a player"), 0x5C132C0: ("look_tell", "telling a player when a look is ready"), 0x104E490: ("name_copy", "copying a name"), 0x3FEC5F0: ("light", "how light it is somewhere"), 0xC9C96C0: ("move_check", "how the server judges where a player is"), 0x2091870: ("send_bag", "the server sending all of a player's bag"), 0x20FEBF0: ("open_bag", "what the inventory key does"), 0x5F96160: ("block_look", "what a block looks like"), 0x2B96420: ("send_bytes", "sending the bytes of a packet"), 0x3A9F070: ("use_item", "using what is held, as the mouse button does"),
          0x1675820: ("chest_slot", "what is in a place of an open chest's screen"), 0x169BC20: ("chest_place", "a shift-click in an open chest's screen")}
LEFT_OUT = {"bones", "place_bones", "skin_drop", "skin_make", "skin_wear", "light", "send_bag", "hit_check", "shot_tick", "shot_owner", "move_check", "use_item", "chest_slot", "chest_place", "send_bytes", "open_bag", "block_look"}          # a zero instead: then the client does without
code_ranges = [(n, *dll.secs[n]) for n in (".text", ".hbext", ".cgui")]
for rva, (id, name) in DIRECT.items():
    want(f"game.{id}", name, "Address", rva)
    n = 0
    for sec, vs, va, rs, raw in code_ranges:
        for m in re.finditer(re.escape(struct.pack("<I", rva)), dll.d[raw:raw + rs]):
            at = raw + m.start()
            if at in sites: continue
            site(at, 4, f"game.{id}", va=check.BASE + va + m.start(), without=(0, "00000000") if id in LEFT_OUT else None); n += 1
    assert n, name

LATER = [q for q in manifest["null_safety_guards"] + manifest["companion_offsets"] if q["length"] > 4]
# ---- 2. offsets in the client's own code ----------------------------------------------------------------------------
def operand_site(va, number, id):
    i = insn(va)
    if i.disp_size and any(o.type == X86_OP_MEM and o.mem.disp == number for o in i.operands):
        site(dll.off(va) + i.disp_offset, i.disp_size, id, va=va)
    elif i.imm_size and any(o.type == X86_OP_IMM and o.imm == number for o in i.operands):
        site(dll.off(va) + i.imm_offset, i.imm_size, id, va=va)
    elif any(int(q["file_off"], 16) <= dll.off(va) < int(q["file_off"], 16) + q["length"] for q in LATER): return      # replaced by a later patch
    else: raise SystemExit(f"{va:#x} {i.mnemonic} {i.op_str}: no {number:#x}")
CHAIN = {"GameRenderer": [0x1680], "ServerInstance": [0x16B8], "LevelRenderer": [0x1F0], "Minecraft": [0x1E0]}
# parts of a bigger value: they move together
WITH = {"ClientInstance.f": {**{v: 0x388 for v in (0x3D0, 0x3D8, 0x3E0, 0x3E8, 0x400)}, 0x490: 0x488, 0x4A8: 0x4A0},
        "MinecraftGame.f": {0x288: 0x278, 0x290: 0x278, 0x6D0: 0x6C8}, "Level.f": {0x1A0: 0x198}, "Minecraft.f": {0x100: 0xF8}}
INTO = {"LevelRenderer": [0x654, 0x658, 0x65C, 0x664]}
ALIKE = {"LevelData": [0x600, 0x5D8, 0x5E8, 0x5C0, 0x598, 0x5A8], "LayeredAbilities": [0x174, 0x178, 0x180, 0x184, 0x1A4, 0x1A8]}
more_for = lambda c: ({"through": CHAIN[c]} if c in CHAIN else {}) | ({"into": INTO[c]} if c in INTO else {}) | ({"beside": ALIKE[c]} if c in ALIKE else {})
def by_label(va, number, label):
    first = re.split(r"[^A-Za-z]", label.replace("DrawUtils::setCtx ClientInstance", "ClientInstance"))[0]
    if first == "WorldGenerator": cls = "WorldGenerator"
    else: cls = first
    kind = "v" if "vt+0x" in label.split("(")[0] or "vtable" in label or "slot" in label else "f"
    if first == "MinecraftGame" and "isLoading" in label: kind = "v"
    if first == "ClientInstance" and "getLocalPlayer" in label: kind = "v"
    operand_site(va, number, value(cls, kind, number, **more_for(cls)))
for va, new, label in patch.CURRENT_NUMBERS: by_label(va, new, label)
for q in manifest["client_instance_members"] + manifest["get_local_player_vt"]:
    va = int(q["label"].split("@")[1].strip(), 16); at = int(q["file_off"], 16)
    number = int.from_bytes(bytes.fromhex(q["new_hex"]), "little")
    if dll.d[at:at + 4] != bytes.fromhex(q["new_hex"]): continue          # replaced by a later patch
    site(at, 4, value("ClientInstance", "v" if "vt+" in q["label"] else "f", number), va=va)

auditor = audit.Audit(dll); auditor.run()
for (cls, kind, number), places in auditor.uses.items():
    if cls.startswith("ref:"): continue
    if cls == "GameMode" and kind == "call" and number < 0x8: continue
    for va in places:
        i = insn(va)
        if i.disp_size and dll.off(va) + i.disp_offset not in sites:
            operand_site(va, number, value(cls, "v" if kind == "call" else "f", number))
# class table positions used while setting up hooks
HOOK_SLOTS = {0x1800A625A: ("LocalPlayer", 0xC0), 0x1800A62C6: ("LocalPlayer", 0xC8), 0x1800A6332: ("LocalPlayer", 0xF8),
              0x1800A639E: ("LocalPlayer", 0x310), 0x1800A640A: ("LocalPlayer", 0x338), 0x1800A6476: ("LocalPlayer", 0x368),
              0x1800A64E2: ("LocalPlayer", 0x3C8), 0x1800A654E: ("LocalPlayer", 0x598), 0x1800A679A: ("SurvivalMode", 0x50),
              0x1800A6965: ("MinecraftGame", 0x438), 0x1800A6B9A: ("PackA", 0x28), 0x1800A6E2A: ("PackB", 0x28),
              0x1800A5F09: ("PacketSender", 0x20), 0x1800A718A: ("UiContext", 0x28), 0x1800A71F3: ("UiContext", 0x40),
              0x1800A725C: ("UiContext", 0x48), 0x18000BF1A: ("UiContext", 0x38), 0x18000C2E9: ("UiContext", 0x30),
              0x18000E0E5: ("UiContext", 0x100)}
for va, (cls, number) in HOOK_SLOTS.items(): operand_site(va, number, value(cls, "v", number))
# numbers inside longer patches: (instruction, class, kind, number)
for va, cls, number in ((0x1801B9B1A, "GameMode", -0x78), (0x1801C2D1C, "GameMode", -0x78), (0x1801209C9, "MinecraftGame", 0x278), (0x180189BEB, "MinecraftGame", 0x278), (0x1801A8CF1, "MinecraftGame", 0x278),
                        (0x1801AD70C, "MinecraftGame", 0x278), (0x180233449, "MinecraftGame", 0x278), (0x180278D59, "MinecraftGame", 0x278),
                        (0x18022E3F0, "MinecraftGame", 0x278), (0x18010B4FC, "ClientInstance", 0x448), (0x180139D63, "ClientInstance", 0x448)):
    operand_site(va, abs(number), value(cls, "v" if number < 0 else "f", abs(number)))

# ---- the movement keys of an actor (MoveInputComponent): how big they are in the game's store of them, and the flags at the end
want("BlockState.f.f8", "how a block is saved", "Field", 0xF8, group="BlockState.f", evidence=[0x21ABE60])
want("BlockState.f.128", "the number of a block's state", "Field", 0x128, group="BlockState.f", evidence=[0x8C41193])
want("MoveInput.f.64", "size of an actor's movement keys", "Field", 0x64, group="MoveInput.f", size_of=0x018B1887)
want("MoveInput.f.60", "movement flags", "Field", 0x60, group="MoveInput.f", evidence=[0x98D6FD1, 0xF29F8A4], **{"with": "MoveInput.f.64"})      # they are the last thing in it
key = struct.pack("<I", 0x018B1887); n = 0
text = dll.d[dll.off(dll.tstart):dll.off(dll.tend - 1)]
for f in sorted({dll.func(dll.tstart + m.start())[0] for m in re.finditer(re.escape(key), text)}):
    for i in md.disasm(dll.d[dll.off(f):dll.off(dll.func(f)[1])], f):
        if i.mnemonic == "imul" and len(i.operands) == 3 and i.operands[2].imm == 0x64: operand_site(i.address, 0x64, "MoveInput.f.64"); n += 1
        if i.mnemonic == "test" and i.op_str.endswith("+ 0x60], 1"): operand_site(i.address, 0x60, "MoveInput.f.60")
for va in (0x180173E70, 0x180173E7F): operand_site(va, 0x60, "MoveInput.f.60")        # Fly gets them handed over
assert n == 22 and len(where["MoveInput.f.60"]) == 3, n

# ---- 3. offsets in the added C code: build it again with each number changed and see which bytes move ----------------
C_FUNCTIONS = {}
BLOBS = {"hitbox_bow_ext_26_71": ("build_hbext.sh", ".hbext", 0), "yorune_fix_26_71": ("build_fix.sh", ".hbext", 0xAD00),
         "yorune_extras_26_71": ("build_extras.sh", ".cgui", 0x34000), "clickgui_sidebar_26_71": ("build_menu.sh", ".cgui", 0),
         "yorune_bots_26_71": ("build_bots.sh", ".cgui", 0xC8000), "yorune_own_26_71": ("build_own.sh", ".cgui", 0x60000)}
C_VALUES = {   # name in the C code -> (class, kind)
    "VT_BLOCK_VARIANT": ("BlockType", "v"), "VT_BLOCK_SIDE": ("BlockType", "v"), "VT_BLOCK_BOX": ("BlockType", "v"), "OFF_LEVEL_BLOCKS": ("Level", "f"), "OFF_BLOCKS_LIST": ("BlockPalette", "f"), "VT_UI_PICTURE": ("UiContext", "v"),
    "VT_PLACED": ("BlockType", "v"), "VT_BUILD_STOP": ("GameMode", "v"), "OFF_BLOCK_TAG": ("BlockState", "f"), "OFF_BLOCK_NUMBER": ("BlockState", "f"),
    "OFF_LEVEL_DATA": ("Level", "f"), "OFF_LEVEL_VALUES": ("LevelData", "f"), "OFF_DIMENSION": ("Actor", "f"), "OFF_DIM_LOW": ("Dimension", "f"),
    "OFF_CI_GET_LP_VT": ("ClientInstance", "v"), "OFF_MG_SERVER_INST": ("MinecraftGame", "f"), "OFF_SI_MINECRAFT": ("ServerInstance", "f"),
    "OFF_MC_GAME_SESSION": ("Minecraft", "f"), "OFF_LEVEL_FETCH_VT": ("Level", "v"), "OFF_ACTOR_SV": ("Actor", "f"), "OFF_ACTOR_AABB": ("Actor", "f"),
    "OFF_PLAYER_SUPPLIES": ("Player", "f"), "OFF_ACTOR_ROT": ("Actor", "f"), "OFF_LEVEL": ("Actor", "f"), "OFF_CATEGORIES": ("Actor", "f"),
    "OFF_STATE": ("Actor", "f"), "OFF_REMOVED": ("Actor", "f"), "OFF_SUPPLIES": ("Player", "f"), "OFF_GAME_MODE": ("Player", "f"),
    "OFF_TICKS": ("Actor", "f"), "OFF_HURT": ("Actor", "f"), "OFF_BOX": ("Actor", "f"), "OFF_ROTATION": ("Actor", "f"),
    "OFF_CI_CURSOR_POS": ("ClientInstance", "f"), "OFF_CI_GUI_DATA": ("ClientInstance", "f"), "OFF_MG_CHAT_FILTER": ("MinecraftGame", "f"),
    "OFF_MG_TEXTURES": ("MinecraftGame", "f"), "OFF_CI_MINECRAFT": ("ClientInstance", "f"), "OFF_LRP_ORIGIN": ("LevelRendererPlayer", "f"), "OFF_CI_SENDER": ("ClientInstance", "f"), "OFF_CI_GUI": ("ClientInstance", "f"),
    "VT_CI_OPTIONS": ("ClientInstance", "v"), "VT_CI_NUMBER": ("ClientInstance", "v"), "VT_LOCAL_PLAYER": ("ClientInstance", "v"), "VT_BODY": ("LocalPlayer", "v"), "VT_VIEW_GET": ("Options", "v"), "VT_VIEW_SET": ("Options", "v"), "VT_LEVEL_TIME": ("Level", "v"), "VT_SWING": ("LocalPlayer", "v"), "VT_SPRINT": ("LocalPlayer", "v"), "VT_ARMOR": ("LocalPlayer", "v"),
    "VT_ATTACK": ("GameMode", "v"), "VT_USE_ITEM": ("GameMode", "v"), "VT_BUILD": ("GameMode", "v"), "VT_RELEASE": ("GameMode", "v"), "VT_GM_TICK": ("GameMode", "v"),
    "MOVE_INPUT_SIZE": ("MoveInput", "f"), "VT_LEVEL_IS_CLIENT": ("Level", "v"), "AB_FLYING_KIND": ("LayeredAbilities", "f"), "AB_FLYING": ("LayeredAbilities", "f"), "AB_MAY_FLY_KIND": ("LayeredAbilities", "f"), "AB_MAY_FLY": ("LayeredAbilities", "f"), "AB_INSTANT_KIND": ("LayeredAbilities", "f"), "AB_INSTANT": ("LayeredAbilities", "f"), "AB_SPEED_KIND": ("LayeredAbilities", "f"), "AB_SPEED": ("LayeredAbilities", "f"), "OFF_PLAYER_CREATIVE": ("Player", "f"), "OFF_PLAYER_SKIN": ("Player", "f"), "OFF_PLAYER_NAME": ("Player", "f"), "OFF_DIGGING": ("Player", "f"), "VT_DIG_START": ("GameMode", "v"), "VT_DIG_GO": ("GameMode", "v"), "VT_DIG_STOP": ("GameMode", "v"), "VT_ITEM_DAMAGE": ("Item", "v"), "OFF_MC_REGISTRY": ("Minecraft", "f"), "OFF_LEVEL_HIT": ("Level", "f")}
ROOMY = {"VT_BLOCK_BOX", "OFF_BLOCKS_LIST", "VT_BUILD_STOP", "VT_ATTACK", "VT_GM_TICK", "VT_BUILD", "VT_DIG_START", "VT_DIG_GO", "VT_DIG_STOP", "VT_LOCAL_PLAYER"}               # stored in four bytes although small
def compile_blob(source, script, names=False):
    """names: remember where the functions are. Only for the real code: in a changed one they are elsewhere."""
    with tempfile.TemporaryDirectory() as t:
        t = Path(t)
        (t / "cgui.ld").write_bytes((CLIENT / "cgui.ld").read_bytes())
        for f in CLIENT.glob("*.h"): (t / f.name).write_bytes(f.read_bytes())
        (t / script).write_bytes((CLIENT / script).read_bytes().replace(b"-Wall", b"-w"))
        name = {"build_hbext.sh": "hitbox_bow_ext_26_71", "build_fix.sh": "yorune_fix_26_71", "build_extras.sh": "yorune_extras_26_71", "build_menu.sh": "clickgui_sidebar_26_71", "build_bots.sh": "yorune_bots_26_71", "build_own.sh": "yorune_own_26_71"}[script]
        (t / f"{name}.c").write_text(source, encoding="utf-8")
        s = (t / script).read_bytes().replace(b'rm -rf "$t"', b'nm "$t"/*.exe > names.txt; rm -rf "$t"'); (t / script).write_bytes(s)
        subprocess.run(["bash", script], cwd=t, check=True, capture_output=True)
        for l in (t / "names.txt").read_text().split("\n") if names else ():
            l = l.split()
            if len(l) == 3 and l[1] in "tT": C_FUNCTIONS.setdefault(int(l[0], 16), l[2])
        return (t / f"{name}.bin").read_bytes()
def moved_bytes(plain, other, number, width, step):
    """Where the number is: {position: what is added to it}, or None when the compiler built the code differently."""
    if len(other) != len(plain): return None
    out, i = {}, 0
    while i < len(plain):
        if plain[i] == other[i]: i += 1; continue
        for at in range(i, max(i - width, -1), -1):
            old, new = int.from_bytes(plain[at:at + width], "little"), int.from_bytes(other[at:at + width], "little")
            if new - old == step and 0 <= old - number < 0x40 and at + width > i: break
        else: return None
        out[at] = old - number; i = at + width
    return out
CACHE_FILE = Path(__file__).with_name("compiled.json")          # the answers for code that has not changed
CACHE = json.loads(CACHE_FILE.read_text()) if CACHE_FILE.exists() else {}
KEPT = set()
pool = ThreadPoolExecutor(8)
def sites_of(name, script, text, plain, macro):
    key = hashlib.sha256(f"{macro}|{text}|{plain.hex()}".encode()).hexdigest()
    if key not in CACHE: CACHE[key] = look_for(name, script, text, plain, macro)
    KEPT.add(key); got = CACHE[key]
    return got and (got[0], got[1], {int(k): v for k, v in got[2].items()})
def look_for(name, script, text, plain, macro):
    m = re.search(rf"^#define {macro}[ \t]+0x([0-9A-Fa-f]+)u?", text, re.M)
    if not m: return None
    number = int(m.group(1), 16); width = 4 if number >= 0x80 or macro in ROOMY else 1
    seen = []
    for step in (8, 0x10, 0x18, 0x20, 0x40, 0x100):          # two different numbers have to point at the same bytes
        if width == 1 and number + step > 0x7F: continue
        found = moved_bytes(plain, compile_blob(text[:m.start(1)] + f"{number + step:X}" + text[m.end(1):], script), number, width, step)
        if found is not None and found in seen: return number, width, found
        seen.append(found)
    raise SystemExit(f"{name}: cannot tell where {macro} is used")
jobs = {}
for name, (script, section, place) in BLOBS.items():
    text = (CLIENT / f"{name}.c").read_text(encoding="utf-8")
    shared = '#include "yorune_shared_26_71.h"\n'                       # its numbers have to be found too
    own_text = text.replace(shared, ""); text = text.replace(shared, (CLIENT / "yorune_shared_26_71.h").read_text(encoding="utf-8"))
    plain = compile_blob(text, script, names=True)
    jobs[name] = plain, own_text, {m: pool.submit(sites_of, name, script, text, plain, m) for m in C_VALUES}
for name, (plain, text, macros) in jobs.items():
    script, section, place = BLOBS[name]
    raw = dll.secs[section][3] + place; va0 = check.BASE + dll.secs[section][1] + place
    different = sum(a != b for a, b in zip(dll.d[raw:raw + len(plain)], plain))
    assert different <= 16, f"{name}: the client was built from different code"      # the patch script changes one call
    for macro, job in macros.items():
        if job.result() is None: continue
        number, width, found = job.result(); cls, kind = C_VALUES[macro]
        assert found or len(re.findall(rf"\b{macro}\b", text)) <= 1, (name, macro)      # defined but never used; one from the shared file may belong to a helper this file does not call
        for at, add in found.items(): site(raw + at, width, value(cls, kind, number), add, va=va0 + at)

CACHE_FILE.write_text(json.dumps({k: CACHE[k] for k in KEPT}))

# ---- 4. component keys: made from their names, so they only need to still exist -------------------------------------
names = {}
for line in (CLIENT / ("yorune-decompiler" if (CLIENT / "yorune-decompiler").is_dir() else "../decompiler") / "components.txt").read_text().split("\n"):
    line = line.strip()
    if line and not line.startswith("#"):
        h = 0x811C9DC5
        for c in line.encode(): h = ((h ^ c) * 0x01000193) & 0xFFFFFFFF
        names[h] = line
for sec, vs, va, rs, raw in code_ranges:
    for i in range(rs - 4):
        n = names.get(struct.unpack_from("<I", dll.d, raw + i)[0])
        if n: where[want(f"key.{n}", n, "Key", struct.unpack_from("<I", dll.d, raw + i)[0])].add(check.BASE + va + i)

# a field whose class never uses it itself: look for code that uses it together with the class's other fields
for w in wants.values():
    if w["kind"] == "Field" and "beside" not in w:
        others = [o["old"] for o in wants.values() if o["kind"] == "Field" and o["group"] == w["group"] and o is not w and o["old"] >= 0x100]
        if len(others) > 7: w["beside"] = others

COMMANDS = {}
# ---- who needs what -----------------------------------------------------------------------------------------------
C_OWNER = [(r"^automace", "AutoMace"), (r"^sb_|^swordbot", "SwordBot"), (r"^autotool", "AutoTool"), (r"^refill", "Refill"), (r"^saver", "ToolSaver"),
           (r"^info", "BlockInfo"), (r"^alert", "PlayerAlert"), (r"^low", "LowHealth"), (r"^crit", "Criticals"), (r"^wtap", "WTap"), (r"^reset", "JumpReset"),
           (r"^strafe", "TargetStrafe"), (r"^crystal", "CrystalAura"), (r"^target", "TargetHUD"), (r"^fly_sp", "Fly"), (r"^freecam", "Freecam"), (r"^hitbox", "Hitbox"),
           (r"^weapon", "AutoWeapon"), (r"^keeprange", "KeepRange"), (r"^juke", "Juke"), (r"^hittimer", "HitTimer"), (r"^speed", "Speed"), (r"^longjump", "LongJump"),
           (r"^airstrafe", "AirStrafe"), (r"^fastfall", "FastFall"), (r"^parkour", "Parkour"), (r"^fastswim", "FastSwim"),
           (r"^would_be|^block_is|^tag_find|^click_find|^bots_build|^build_|^bag_|^job_|^cell_state|^quads|^place_tick|^fetch|^look|^sheet|^icon|^aimed|^picture_of|^make_way|^bag_row|^bag_worked|^bag_try|^lies_there|^refused_by|^bar_room|^hand|^stack_|^creative_find|^store|^climb|^covered|^count_bag|^plan_|^own_world|^stands_in|^read_me|^file_no", "Build menu"), (r"^bot_|^needs_|^way_count|^shelter|^picks_of|^why_|^click_on|^dig|^follow|^defend|^plan_|^search_some|^pick_target|^explore", "XrayBot"), (r"^base_|^found|^next_chunk", "BaseFinder"), (r"^aim_", "AimAssist"), (r"^lag_", "LagSwitch"), (r"^popper", "AutoCrystal"),
           (r"^im_|^render_items|^cgui_items", "Items menu"), (r"^bots_seed|^world_seed|^which_dimension", "Seed menu")]
def owners(va):
    """(modules, is it part of the client itself)"""
    if va >= check.BASE + 0x41C000:                             # added code: the function's name says whose it is
        f = max((a for a in C_FUNCTIONS if a <= va), default=None)
        name = next((m for pattern, m in C_OWNER if f and re.match(pattern, C_FUNCTIONS[f])), None)
        return ({name}, False) if name else (set(), True)
    names, via = dll.users(dll.func(va)[0], hooks)
    if not names and not via: names = commands(dll.func(va)[0]) or beside_modules(dll.func(va)[0])
    return names, bool(via) or not names or len(names) > 40
def beside_modules(func):
    """The functions of one module are stored together: a loose one belongs to the modules around it."""
    if not OWN: OWN.extend(sorted(((f, n) for f, n in dll.by_slot_fn.items() if len(n) == 1), key=lambda x: x[0]))
    i = bisect.bisect_left([o[0] for o in OWN], func)
    if not 0 < i < len(OWN): return set()
    before, after = OWN[i - 1], OWN[i]
    return before[1] | after[1] if after[0] - before[0] < 0x4000 else set()
OWN = []
def commands(func):
    """Chat commands are run through their tables: functions in their part of the client that nothing calls by address."""
    seen, front, roots = {func}, [func], set()
    while front and len(seen) < 200:
        f = front.pop(); up = [c for c in dll.called_by.get(f, ()) if c != f]
        if not up: roots.add(f)
        front += [c for c in up if c not in seen]; seen.update(up)
    if roots and all(0x18021F000 <= f < 0x180280000 for f in roots):
        for f in roots: COMMANDS[f"chat command {f:x}"] = f
        return {f"chat command {f:x}" for f in roots}
    return set()
for id, places in where.items():
    for va in places:
        m, core = owners(va)
        wants[id]["modules"] |= m; wants[id]["core"] |= core
# looked up addresses: follow a missing one through the client's code and see what would crash
ESSENTIAL = {23, 26, 29, 62, 67, 86, 119}                         # drawing, ticking, input
vsize, vaddr = dll.secs[".data"][:2]
for i in sig_rva:
    w = wants[f"sig.{i}"]
    if i in ESSENTIAL: w["core"] = True
    ex = crash.Explorer(dll)
    ex.getters = {dll.func(int(u["enclosing_fn"], 16))[0] for u in dump["signatures"][i]["all_uses"]} - {check.HOOKS_INIT}
    for caller in sorted(set().union(*(dll.called_by.get(g, ()) for g in ex.getters), set())): ex.test(caller, {})
    null = {int(h["hook_storage_va"], 16) for h in dump["hooks_init_75"] if h["sig_idx"] == i and h.get("hook_storage_va")}
    null |= {g for g in ex.null_globals if check.BASE + vaddr <= g < check.BASE + vaddr + vsize}
    for f in sorted(crash.readers(dll, null)):
        if f != check.HOOKS_INIT and f not in hooks: ex.test(f, {("g", g): 0 for g in null})
    for f, _ in ex.faults.values():
        m, core = owners(f); w["modules"] |= m; w["core"] |= core
    for h in dump["hooks_init_75"]:                               # without its hook a module does nothing: say so
        if h["sig_idx"] == i and int(h["detour_va"], 16) != check.RETURN_TRUE:
            f = int(h["detour_va"], 16)
            w["modules"] |= set().union(*(dll.looked_up(x) for x in (f, *dll.calls.get(f, ())))) if not w["core"] else set()

for i, name in ((103, "Swing"), (117, "SafeWalk"), (122, "Freecam")):        # these do their work by writing over the game's code
    if f"sig.{i}" in wants: wants[f"sig.{i}"]["modules"].add(name)
# Only the code that works out how high water stands uses this one, and nothing uses that code.
unused = 0x18004CF30
assert not any(unused in t for t in dll.calls.values()) and struct.pack("<Q", unused) not in dll.d
wants["sig.116"].update(core=False, modules=set())
for id in LEFT_OUT: wants[f"game.{id}"].update(core=False, modules=set())        # Hitbox and Fly themselves go on without their server side
wants["game.hit_check"]["needs"] = wants["game.move_check"]["needs"] = "Level.v.9e8"; wants["game.shot_tick"]["needs"] = "game.shot_owner"; wants["game.shot_owner"]["needs"] = "Level.v.9e8"; wants["Level.v.9e8"].update(core=False, modules=set())
# the Locker is left out as a whole when one of these is missing; without the light everything is bright
wants["game.bones"]["needs"] = "Options.v.3b0"; wants["Options.v.3b0"]["needs"] = "Options.v.3a8"; wants["Options.v.3a8"]["needs"] = "ClientInstance.v.4a8"; wants["game.light"]["needs"] = "Level.v.410"; wants["game.place_bones"]["needs"] = "LocalPlayer.v.358"
for id in ("Options.v.3b0", "Options.v.3a8", "ClientInstance.v.4a8", "LocalPlayer.v.358"):
    assert where[id] and min(where[id]) >= check.BASE + 0x4F0000, id          # nobody else uses them
    wants[id].update(core=False, modules=set())
wants["game.send_bytes"]["modules"] = {"Blink"}              # LagSwitch is not there at all then
wants["MoveInput.f.60"].update(core=False, modules={"Fly"})
wants["WorldGenerator.v.188"].update(core=False, modules={"chat command 180252900"})      # .locate
assert "chat command 180252900" in COMMANDS
# ---- switching a module off: its own functions go back to the plain ones, and it always says it is off ---------------
PLAIN = check.BASE + 0x317F50; NOTHING = check.BASE + 0x15BB0
code = dll.d[dll.off(dll.tstart):dll.off(dll.tend - 1)]
says_no = next(dll.tstart + m.start() for m in re.finditer(rb"\xcc\x31\xc0\xc3\xcc", code)) + 1
modules = []
for vt, name in sorted(dll.modules.items(), key=lambda x: x[1]):
    off = []
    for slot in (0x40, 0x48, 0x58, 0x60, 0x68, 0x70, 0x78, 0x80, 0x88, 0xB8, 0xC0, 0xC8, 0xD8):
        to = says_no if slot == 0xC8 else NOTHING if slot in (0xB8, 0xC0) else dll.qword(PLAIN + slot)
        if dll.qword(vt + slot) != to: off.append((dll.off(vt + slot), struct.pack("<Q", to).hex()))
    modules.append(dict(name=name, off=off))

# the Items tab finds no player, and says so
modules.append(dict(name="Items menu", off=[(dll.off(next(a for a, n in C_FUNCTIONS.items() if n == "im_player")), "31c0c3")]))
modules.append(dict(name="Build menu", off=[(dll.off(next(a for a, n in C_FUNCTIONS.items() if n == "bots_build")), "31c0c3")]))
modules.append(dict(name="Seed menu", off=[(dll.off(next(a for a, n in C_FUNCTIONS.items() if n == "bots_seed")), "31c0c3")]))

# a hook on a class table's function: without its number the hook is left out, like one whose table was not found
for sig, slot in ((63, "SurvivalMode.v.50"), (64, "PackA.v.28"), (65, "PackB.v.28")):
    if f"sig.{sig}" in wants and slot in wants: wants[f"sig.{sig}"]["needs"] = slot; wants[slot]["core"] = False
for name, f in COMMANDS.items(): modules.append(dict(name=name, off=[(dll.off(f), "31c0c3")]))       # "it did not work"
for w in wants.values():
    if w["id"].startswith("key.MinecraftCamera::"):        # shared helpers use them, but only the camera modules need them
        w["core"] = False; w["modules"] = {"CameraNoClip"} if "Avoidance" in w["id"] or "Orbit" in w["id"] else {"CameraNoClip", "Freecam"}
    w["modules"] = [] if w["core"] else sorted(w["modules"])
# the version the client asks the game for at the start ("26" and "7" of 26.71), and the version it shows
ask = insn(0x1801EA580), insn(0x1801EA585)
assert [i.mnemonic for i in ask] == ["mov", "mov"] and [i.operands[1].imm for i in ask] == [26, 7]
sec = dll.secs[".cgui"]
texts = [sec[3] + m.start() for m in re.finditer(rb"(?<![0-9.])26\.71(?=\x00)", dll.d[sec[3]:sec[3] + sec[2]])]
assert texts
spec = dict(game=manifest["target_mc_version"].split()[0],
            version=dict(major_at=dll.off(0x1801EA580) + 1, tens_at=dll.off(0x1801EA585) + 1, texts=texts, shown="26.71"), tables=[dict(name=n, rva=r, count=c) for n, (r, c) in TABLES.items()],
            wants=list(wants.values()), sites=sorted(sites.values(), key=lambda s: s["at"]), modules=modules)
OUT.write_text(json.dumps(spec, indent=1), encoding="utf-8")
core = sum(w["core"] for w in wants.values())
print(f"{len(wants)} values ({core} needed by the whole client), {len(sites)} places, {len(modules)} modules, {len(TABLES)} tables")
