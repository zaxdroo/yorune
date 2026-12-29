#!/usr/bin/env python3
"""Live module test: switch every module on and off in the running game and record what breaks.

Usage: py live_test_26_71.py [--all] [--only Name,Name]
The script starts Minecraft if needed, injects Yorune_26_71.dll, waits until you are standing in a
world, then tests one module at a time by giving it a spare keybind (F13) and pressing it. Use a
throwaway local world: some modules break blocks or move the player. Never run it on a server.
Results are saved after every module, so a crash loses nothing and the next run carries on.
"""
import argparse
import ctypes
import json
import subprocess
import sys
import time
from ctypes import wintypes
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT))
import check_modules_26_71 as check  # noqa: E402  (module names come from the DLL itself)

DLL = ROOT / "Yorune_26_71.dll"
RESULTS = ROOT / "live_test_results.json"
GAME_EXE = "Minecraft.Windows.exe"
APP = r"shell:AppsFolder\MICROSOFT.MINECRAFTUWP_8wekyb3d8bbwe!Game"
MODULE_MAP_HEAD, LOCAL_PLAYER = 0x3D8CB0, 0x3BA1D8
KEYBIND, ENABLED = 0x08, 0x40
TEST_KEY = 0x7C                                  # F13: no keyboard game binds it
WATCH_SECONDS = 4.0
SKIP = {"Crasher": "built to crash the game", "AutoDisconnect": "leaves the world",
        "FollowPath": "switches itself off until a destination is set"}
FIRST = ["CustomSkin", "AutoMine", "Swing", "HUD", "Radar", "Twerk", "BlockESP", "NoRender"]   # recently repaired
LAST = ["ClickGui"]                              # opens a menu that takes the keyboard
WITH_ANTIBOT = ["Killaura", "TriggerBot", "TPAura", "ESP", "NameTags", "Radar", "HideAndSeekTool",
                "ReachDisplay", "Breaker", "PearlTracker"]   # fixed by the object audit

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
u32 = ctypes.WinDLL("user32", use_last_error=True)
for name, result, args in (
        ("OpenProcess", wintypes.HANDLE, [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]),
        ("CreateToolhelp32Snapshot", wintypes.HANDLE, [wintypes.DWORD, wintypes.DWORD]),
        ("ReadProcessMemory", wintypes.BOOL, [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                              ctypes.c_void_p]),
        ("WriteProcessMemory", wintypes.BOOL, [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                               ctypes.c_void_p]),
        ("VirtualAllocEx", ctypes.c_void_p, [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_size_t, wintypes.DWORD,
                                             wintypes.DWORD]),
        ("CreateRemoteThread", wintypes.HANDLE, [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p,
                                                 ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p]),
        ("GetModuleHandleW", ctypes.c_void_p, [wintypes.LPCWSTR]),
        ("GetProcAddress", ctypes.c_void_p, [ctypes.c_void_p, ctypes.c_char_p]),
        ("WaitForSingleObject", wintypes.DWORD, [wintypes.HANDLE, wintypes.DWORD]),
        ("CloseHandle", wintypes.BOOL, [wintypes.HANDLE])):
    function = getattr(k32, name)
    function.restype, function.argtypes = result, args


for name, args in (("GetWindowThreadProcessId", [wintypes.HWND, ctypes.c_void_p]),
                   ("IsWindowVisible", [wintypes.HWND]), ("GetWindowTextLengthW", [wintypes.HWND]),
                   ("IsHungAppWindow", [wintypes.HWND])):     # window handles can be wider than a C int
    getattr(u32, name).argtypes = args


class ProcessEntry(ctypes.Structure):
    _fields_ = [("dwSize", wintypes.DWORD), ("cntUsage", wintypes.DWORD), ("pid", wintypes.DWORD),
                ("heap", ctypes.c_size_t), ("module", wintypes.DWORD), ("threads", wintypes.DWORD),
                ("parent", wintypes.DWORD), ("priority", wintypes.LONG), ("flags", wintypes.DWORD),
                ("exe", wintypes.WCHAR * 260)]


class ModuleEntry(ctypes.Structure):
    _fields_ = [("dwSize", wintypes.DWORD), ("module_id", wintypes.DWORD), ("pid", wintypes.DWORD),
                ("glbl", wintypes.DWORD), ("proc", wintypes.DWORD), ("base", ctypes.c_void_p),
                ("size", wintypes.DWORD), ("handle", ctypes.c_void_p), ("name", wintypes.WCHAR * 256),
                ("path", wintypes.WCHAR * 260)]


# Minecraft opens its pause menu whenever it loses focus, and the client ignores keys while a menu is open. During the
# test the running client is told keys are always usable. Only the game's memory changes, and it is put back at the end.
ALWAYS_KEYS = ((0x9CDE0, bytes.fromhex("488b05"), bytes.fromhex("b001c3")),                          # canUseKeys getter
               (0x424478, bytes.fromhex("440fb68000020000"), bytes.fromhex("41b8010000006690")))     # keybind handler


class Crashed(Exception):
    pass


def say(text):
    print(f"[{time.strftime('%H:%M:%S')}] {text}", flush=True)


def snapshot(flags, pid, entry, first, following):
    handle = k32.CreateToolhelp32Snapshot(flags, pid)
    entry.dwSize = ctypes.sizeof(entry)
    ok = getattr(k32, first)(handle, ctypes.byref(entry))
    while ok:
        yield entry
        ok = getattr(k32, following)(handle, ctypes.byref(entry))
    k32.CloseHandle(handle)


def game_pid():
    for entry in snapshot(0x2, 0, ProcessEntry(), "Process32FirstW", "Process32NextW"):
        if entry.exe.lower() == GAME_EXE.lower():
            return entry.pid


class Game:
    def __init__(self, pid):
        self.pid = pid
        self.handle = k32.OpenProcess(0x0010043A, False, pid)  # thread, VM read/write, query, synchronize
        if not self.handle:
            raise RuntimeError(f"cannot open the game process (error {ctypes.get_last_error()})")
        self.base = None

    def alive(self):
        return k32.WaitForSingleObject(self.handle, 0) == 0x102

    def read(self, address, size):
        buffer = ctypes.create_string_buffer(size)
        if not k32.ReadProcessMemory(self.handle, address, buffer, size, None):
            if not self.alive():
                raise Crashed
            return bytes(size)
        return buffer.raw

    def write(self, address, data):
        if not k32.WriteProcessMemory(self.handle, address, data, len(data), None) and not self.alive():
            raise Crashed

    def u64(self, address):
        return int.from_bytes(self.read(address, 8), "little")

    def module(self, name):
        for entry in snapshot(0x18, self.pid, ModuleEntry(), "Module32FirstW", "Module32NextW"):
            if entry.name.lower() == name.lower():
                return entry.base, entry.path

    def inject(self):
        path = ctypes.create_unicode_buffer(str(DLL))
        remote = k32.VirtualAllocEx(self.handle, None, ctypes.sizeof(path), 0x3000, 0x04)
        self.write(remote, bytes(path))
        load = k32.GetProcAddress(k32.GetModuleHandleW("kernel32.dll"), b"LoadLibraryW")
        thread = k32.CreateRemoteThread(self.handle, None, 0, load, remote, 0, None)
        if not thread:
            raise RuntimeError(f"could not start the loader thread (error {ctypes.get_last_error()})")
        k32.WaitForSingleObject(thread, 30000)
        k32.CloseHandle(thread)

    def always_keys(self, on):
        for at, normal, forced in ALWAYS_KEYS:
            now = self.read(self.base + at, len(normal))
            if now not in (normal, forced):
                raise RuntimeError(f"unexpected code at {at:#x}: {now.hex()}")
            self.write(self.base + at, forced if on else normal)

    def modules(self, names):
        """{name: address} from the client's module map."""
        head = self.u64(self.base + MODULE_MAP_HEAD)
        found, todo, seen = {}, [self.u64(head + 8)] if head else [], set()
        while todo and len(seen) < 600:
            node = todo.pop()
            if not node or node in seen or self.read(node + 0x19, 1) != b"\0":
                continue
            seen.add(node)
            module = self.u64(node + 0x20)
            name = names.get(self.u64(module) - self.base)
            if name:
                found[name] = module
            todo += [self.u64(node), self.u64(node + 0x10)]
        return found

    def window(self):
        found = []

        @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
        def each(hwnd, _):
            pid = wintypes.DWORD()
            u32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
            if pid.value == self.pid and u32.IsWindowVisible(hwnd) and u32.GetWindowTextLengthW(hwnd):
                found.append(hwnd)
            return True

        u32.EnumWindows(each, 0)
        return found[0] if found else None


def stale(game):
    """True if the game holds an older build of the client than the file on disk."""
    loaded = game.module(DLL.name)
    if not loaded:
        return False
    def checksum(read):
        pe = int.from_bytes(read(0x3C, 4), "little")
        return read(pe + 0x58, 4)
    disk = DLL.read_bytes()
    return checksum(lambda at, n: game.read(loaded[0] + at, n)) != checksum(lambda at, n: disk[at:at + n])


def other_players(game):
    """How many other players the world holds. Anything above 0 means a server or a shared world."""
    u32_at = lambda a: int.from_bytes(game.read(a, 4), "little")

    def pool(registry, key):
        first, last, nodes = game.u64(registry + 0x48), game.u64(registry + 0x50), game.u64(registry + 0x68)
        count = (last - first) // 8
        i = game.u64(first + 8 * (key & (count - 1))) if 0 < count < 1 << 20 else 2 ** 64 - 1
        for _ in range(64):
            if i == 2 ** 64 - 1:
                break
            if u32_at(nodes + 32 * i + 8) == key:
                return game.u64(nodes + 32 * i + 0x10)
            i = game.u64(nodes + 32 * i)
        return 0

    def component(store, entity, stride):
        pages, end, page = game.u64(store + 8), game.u64(store + 0x10), (entity & 0x3FFFF) >> 11
        if not store or page >= (end - pages) // 8:
            return 0
        dense = u32_at(game.u64(pages + 8 * page) + 4 * (entity & 0x7FF))
        if (entity & 0xFFFC0000) ^ dense > 0x3FFFE:
            return 0
        data = game.u64(game.u64(store + 0x50) + 8 * ((dense & 0x3FFFF) >> 7))
        return data + (dense & 0x7F) * stride if data else 0

    me = game.u64(game.base + LOCAL_PLAYER)
    if not me:
        return 0
    registry = game.u64(me + 0x10)
    owners, types = pool(registry, 0x85B93800), pool(registry, 0x4F6BA419)     # ActorOwner, ActorType
    first, last = game.u64(owners + 0x20), game.u64(owners + 0x28)
    if not first or not 0 <= last - first <= 400000:
        return 0
    entities = game.read(first, last - first)
    found = 0
    for at in range(0, len(entities), 4):
        entity = int.from_bytes(entities[at:at + 4], "little")
        if entity >= 0xFFFC0000:
            continue
        actor = game.u64(component(owners, entity, 8))
        found += bool(actor) and actor != me and u32_at(component(types, entity, 4)) == 319
    return found


def post_key(game, down):
    """Deliver a key to the game window only; nothing else on the desktop can receive it."""
    scan = u32.MapVirtualKeyW(TEST_KEY, 0)
    lparam = 1 | scan << 16 | (0 if down else 0xC0000000)
    u32.PostMessageW(game.window(), 0x100 if down else 0x101, TEST_KEY, ctypes.c_ssize_t(lparam))


def watch(game, seconds):
    end, hung = time.time() + seconds, 0
    while time.time() < end:
        time.sleep(0.25)
        if not game.alive():
            raise Crashed
        hung = hung + 0.25 if u32.IsHungAppWindow(game.window()) else 0
        if hung > 8:
            raise Crashed


def enabled(game, module):
    return game.read(module + ENABLED, 1) != b"\0"


def press(game, down, pause=0.4):
    post_key(game, down)
    watch(game, pause)


def tap(game):
    press(game, True, 0.2)
    press(game, False, 0.4)


def test_module(game, module):
    """Switch one module on, watch, switch it off. Returns a short verdict."""
    old_key = game.read(module + KEYBIND, 4)
    was_on = enabled(game, module)
    game.write(module + KEYBIND, TEST_KEY.to_bytes(4, "little"))
    try:
        if was_on:
            tap(game)
        press(game, True, 0.4)
        switched_on = enabled(game, module)
        watch(game, WATCH_SECONDS)
        press(game, False, 0.5)
        if enabled(game, module):
            tap(game)
        stuck = enabled(game, module)
        if stuck and not was_on:                 # never leave a module running behind the test
            game.write(module + ENABLED, b"\0")
        if was_on and not stuck:
            tap(game)
            if not enabled(game, module):        # the key was lost to a menu: leave it as it was found
                game.write(module + ENABLED, b"\1")
        watch(game, 1.0)
    finally:
        if game.alive():
            game.write(module + KEYBIND, old_key)
    if not switched_on:
        return "did not switch on"
    return "switched on but would not switch off" if stuck else "ok"


def in_front(game):
    u32.GetForegroundWindow.restype = wintypes.HWND
    return u32.GetForegroundWindow() == game.window()


LAST_WAIT = ("starting", 0.0)                    # the reason last reported, and when


def aloud(text):
    """Speak to the player, who cannot see this window from inside the game."""
    script = f"Add-Type -AssemblyName System.Speech; (New-Object System.Speech.Synthesis.SpeechSynthesizer).Speak('{text}')"
    return subprocess.Popen(["powershell", "-NoProfile", "-Command", script], creationflags=0x08000000)  # no window


def wait_for_play(game, modules):
    """Block until Minecraft is in front and a keybind really works (no pause menu or chat open)."""
    global LAST_WAIT
    probe, blocked = modules["AutoSprint"], 0
    deadline = time.time() + 1800
    while time.time() < deadline:
        if other_players(game):
            why = "other players are in this world; open your own local world"
        else:
            watch(game, 2)                       # give the pause menu time to be closed
            old, before = game.read(probe + KEYBIND, 4), enabled(game, probe)
            game.write(probe + KEYBIND, TEST_KEY.to_bytes(4, "little"))
            tap(game)
            works = enabled(game, probe) != before
            if works:
                tap(game)                        # put it back
            if enabled(game, probe) != before:   # a menu opened in between, so the key was lost
                game.write(probe + ENABLED, bytes([before]))
            game.write(probe + KEYBIND, old)
            if works:
                if LAST_WAIT[0]:
                    aloud("Testing. You do not need to do anything.")
                LAST_WAIT = ("", 0.0)
                return
            blocked += 1
            if blocked % 5 == 3:
                aloud("The test is stuck. Please go back to the chat.")
            why = "the test key does nothing"
        if why != LAST_WAIT[0] or time.time() - LAST_WAIT[1] > 60:
            say(f">>> Waiting: {why}. <<<")
            LAST_WAIT = (why, time.time())
        watch(game, 1)
    raise RuntimeError("Minecraft was never in front and playable within 30 minutes")


def crash_record():
    """The newest Windows crash entry for the game from the last three minutes."""
    script = ("Get-WinEvent -FilterHashtable @{LogName='Application';Id=1000;StartTime=(Get-Date).AddMinutes(-3)} "
              "-ErrorAction SilentlyContinue | Where-Object { $_.Message -match 'Minecraft' } | Select-Object -First 1 "
              "| ForEach-Object { '{0} code {1} offset 0x{2}' -f $_.Properties[3].Value, $_.Properties[6].Value, "
              "$_.Properties[7].Value.TrimStart('0') }")
    for _ in range(8):
        time.sleep(2)
        out = subprocess.run(["powershell", "-NoProfile", "-Command", script], capture_output=True, text=True).stdout
        if out.strip():
            return out.strip()
    return "no Windows crash entry (it closed or froze)"


def prepare(names):
    """A running game with the client loaded and the player in a world."""
    pid = game_pid()
    if pid and stale(Game(pid)):
        say(">>> Close Minecraft. It still has the old client loaded. It is reopened by itself. <<<")
        deadline = time.time() + 3600
        while game_pid():
            if time.time() > deadline:
                raise RuntimeError("Minecraft was not closed within an hour")
            time.sleep(2)
        time.sleep(5)
        pid = None
    if not pid:
        say("starting Minecraft")
        subprocess.Popen(["explorer.exe", APP])
        while not (pid := game_pid()):
            time.sleep(1)
    game = Game(pid)
    while not game.window():
        time.sleep(1)
        if not game.alive():
            raise Crashed
    loaded = game.module(DLL.name)
    if not loaded:
        say("waiting 25 s for the menu, then injecting")
        watch(game, 25)
        game.inject()
        watch(game, 8)
        loaded = game.module(DLL.name)
        if not loaded:
            raise RuntimeError("the client did not stay loaded; see %LOCALAPPDATA%\\Yorune\\logs.txt")
    game.base = loaded[0]
    say(">>> Open a throwaway LOCAL world now. Testing starts by itself once you are in it. <<<")
    deadline, stable = time.time() + 900, 0
    while stable < 8:
        watch(game, 1)
        stable = stable + 1 if game.u64(game.base + LOCAL_PLAYER) else 0
        if time.time() > deadline:
            raise RuntimeError("no world was opened within 15 minutes")
    modules = game.modules(names)
    if len(modules) < 100:
        raise RuntimeError(f"only {len(modules)} modules visible; the client is not fully set up")
    game.always_keys(True)
    say(f"in a world, {len(modules)} modules found")
    return game, modules


def save(results):
    RESULTS.write_text(json.dumps(results, indent=2), encoding="utf-8")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--all", action="store_true", help="forget earlier results")
    parser.add_argument("--only", help="comma separated module names")
    args = parser.parse_args()

    dll = check.Dll(DLL)
    names = {vtable - check.BASE: name for vtable, name in dll.modules.items()}
    results = {} if args.all or not RESULTS.exists() else json.loads(RESULTS.read_text(encoding="utf-8"))
    config = Path.home() / "AppData/Local/Yorune/Configs/default.conf"
    backup = ROOT / "live_test_config_backup.conf"
    if config.exists() and not backup.exists():
        backup.write_bytes(config.read_bytes())

    everything = sorted(set(names.values()))
    order = [n for n in FIRST if n in everything]
    order += [n for n in everything if n not in order and n not in LAST] + LAST
    cases = order + ["ToggleSounds click"]
    cases += [f"AntiBot + {n}" for n in WITH_ANTIBOT]   # AntiBot's filter only runs while it is on
    if args.only:
        cases = [c for c in cases if c in args.only.split(",")]
    cases = [c for c in cases if c not in SKIP and results.get(c) is None]

    crashes, game, modules, retried = 0, None, None, set()
    while cases and crashes < 6:
        case = cases[0]
        try:
            if game is None or not game.alive():
                game, modules = prepare(names)
            wait_for_play(game, modules)
            if case == "ToggleSounds click":      # the reported crash: toggle anything while it is on
                sounds, other = modules["ToggleSounds"], modules["AutoSprint"]
                old = game.read(sounds + KEYBIND, 4)
                game.write(sounds + KEYBIND, TEST_KEY.to_bytes(4, "little"))
                tap(game)
                heard = enabled(game, sounds) or bool(tap(game)) or enabled(game, sounds)
                game.write(sounds + KEYBIND, old)
                verdict = test_module(game, other) if heard else "did not switch on"
                game.write(sounds + KEYBIND, TEST_KEY.to_bytes(4, "little"))
                if enabled(game, sounds):
                    tap(game)
                game.write(sounds + KEYBIND, old)
                game.write(sounds + ENABLED, b"\0")  # in case the key was lost to a menu
            elif case.startswith("AntiBot + "):
                bot = modules["AntiBot"]
                old, was_on = game.read(bot + KEYBIND, 4), enabled(game, bot)
                game.write(bot + KEYBIND, TEST_KEY.to_bytes(4, "little"))
                if not was_on:
                    tap(game)
                armed = enabled(game, bot)
                game.write(bot + KEYBIND, old)
                verdict = test_module(game, modules[case[10:]]) if armed else "AntiBot did not switch on"
                if not was_on and enabled(game, bot):
                    game.write(bot + KEYBIND, TEST_KEY.to_bytes(4, "little"))
                    tap(game)
                    game.write(bot + KEYBIND, old)
                    game.write(bot + ENABLED, b"\0")
            else:
                verdict = test_module(game, modules[case])
            if verdict != "ok" and case not in retried:   # an open menu swallows the key: only believe it twice
                retried.add(case)
                say(f"{case}: {verdict}, trying once more")
                continue
        except Crashed:
            crashes += 1
            verdict = "CRASH: " + crash_record()
            game = None
        results[case] = verdict
        save(results)
        say(f"{case}: {verdict}   ({len(cases) - 1} left)")
        cases.pop(0)
        if cases and len(cases) % 20 == 0:
            aloud(f"{len(cases)} checks left.")

    if game and game.alive():
        game.always_keys(False)
    aloud("The test is completely finished. You can go back to the chat now.").wait()
    bad = {name: verdict for name, verdict in results.items() if verdict != "ok"}
    say(f"tested {len(results)}, ok {len(results) - len(bad)}, problems {len(bad)}")
    for name, verdict in bad.items():
        print(f"  {name}: {verdict}")
    print("not tested on purpose: " + ", ".join(f"{n} ({why})" for n, why in SKIP.items()))


if __name__ == "__main__":
    if "--restore" in sys.argv:                  # after stopping a test early
        left = Game(game_pid())
        left.base = left.module(DLL.name)[0]
        left.always_keys(False)
    else:
        main()
