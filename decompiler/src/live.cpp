#include "live.hpp"
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

struct Game {
    HANDLE process = nullptr;
    uint64_t base = 0;
    bool read(uint64_t at, void *out, size_t n) const {
        SIZE_T got = 0;
        return at && ReadProcessMemory(process, (const void *)at, out, n, &got) && got == n;
    }
    uint64_t pointer(uint64_t at) const {
        uint64_t v = 0;
        return read(at, &v, 8) ? v : 0;
    }
};

bool open(Game &g) {
    HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 p{};
    p.dwSize = sizeof(p);
    DWORD pid = 0;
    for (BOOL ok = Process32First(list, &p); ok && !pid; ok = Process32Next(list, &p))
        if (!_stricmp(p.szExeFile, "Minecraft.Windows.exe")) pid = p.th32ProcessID;
    CloseHandle(list);
    if (!pid) return false;
    HANDLE modules = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    MODULEENTRY32 m{};
    m.dwSize = sizeof(m);
    if (modules != INVALID_HANDLE_VALUE && Module32First(modules, &m)) g.base = (uint64_t)m.modBaseAddr;
    if (modules != INVALID_HANDLE_VALUE) CloseHandle(modules);
    g.process = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (g.process && g.base) std::printf("  reading Minecraft (process %lu), loaded at 0x%llX\n", pid, (unsigned long long)g.base);
    return g.process && g.base;
}

// every object in the game's own memory that starts with one of these table pointers
void findObjects(const Game &g, const uint64_t *wanted, std::vector<uint64_t> *out, int kinds) {
    MEMORY_BASIC_INFORMATION r{};
    std::vector<uint64_t> chunk(1 << 17);
    for (uint64_t at = 0x10000; VirtualQueryEx(g.process, (const void *)at, &r, sizeof(r)); at = (uint64_t)r.BaseAddress + r.RegionSize) {
        if (r.State != MEM_COMMIT || r.Type != MEM_PRIVATE || r.Protect != PAGE_READWRITE) continue;
        for (uint64_t off = 0; off < r.RegionSize; off += chunk.size() * 8) {
            size_t n = (size_t)std::min<uint64_t>(chunk.size() * 8, r.RegionSize - off);
            if (!g.read((uint64_t)r.BaseAddress + off, chunk.data(), n)) continue;
            for (size_t i = 0; i < n / 8; i++)
                for (int k = 0; k < kinds; k++)
                    if (chunk[i] == wanted[k] && out[k].size() < 4096) out[k].push_back((uint64_t)r.BaseAddress + off + i * 8);
        }
    }
}

bool sane(const float *v, int n) {
    for (int i = 0; i < n; i++)
        if (!std::isfinite(v[i]) || std::fabs(v[i]) > 4.0e7f) return false;
    return true;
}

// the same walk sdk.hpp does inside the game, done from outside it
uint64_t registryPool(const Game &g, uint64_t registry, uint32_t key) {
    uint64_t buckets = g.pointer(registry + 0x48), end = g.pointer(registry + 0x50), nodes = g.pointer(registry + 0x68);
    uint64_t count = (end - buckets) / 8;
    if (!count || count > (1u << 20)) return 0;
    uint64_t i = g.pointer(buckets + 8 * (key & (count - 1)));
    for (int guard = 0; guard < 64 && i != ~0ull; guard++) {
        uint32_t k = 0;
        g.read(nodes + 32 * i + 8, &k, 4);
        if (k == key) return g.pointer(nodes + 32 * i + 0x10);
        if (!g.read(nodes + 32 * i, &i, 8)) break;
    }
    return 0;
}

uint64_t component(const Game &g, uint64_t storage, uint32_t entity, size_t stride) {
    uint64_t pages = g.pointer(storage + 8), end = g.pointer(storage + 0x10), page = (entity & 0x3FFFF) >> 11;
    if (!storage || page >= (end - pages) / 8) return 0;
    uint32_t dense = 0;
    if (!g.read(g.pointer(pages + 8 * page) + 4 * (entity & 0x7FF), &dense, 4)) return 0;
    if (((entity & 0xFFFC0000) ^ dense) > 0x3FFFE) return 0;
    uint64_t data = g.pointer(g.pointer(storage + 0x50) + 8 * ((dense & 0x3FFFF) >> 7));
    return data ? data + (dense & 0x7F) * stride : 0;
}

void showActors(const Game &g, const Important &found, uint64_t self, uint64_t stateVector, const float *here) {
    const Important::Field *reg = found.field("Actor", "registry");
    const Important::Component *owners = found.component("ActorOwnerComponent"), *types = found.component("ActorTypeComponent");
    if (!reg || !owners || !types) return;
    uint64_t registry = g.pointer(self + reg->offset);
    uint64_t storage = registryPool(g, registry, owners->key), typed = registryPool(g, registry, types->key);
    uint64_t first = g.pointer(storage + 0x20), last = g.pointer(storage + 0x28);
    if (!first || last < first || last - first > 4 * 100000) {
        std::printf("    other actors  the registry could not be walked\n");
        return;
    }
    std::vector<uint32_t> ids((last - first) / 4);
    if (ids.empty() || !g.read(first, ids.data(), ids.size() * 4)) return;
    std::vector<float> players;
    size_t actors = 0, others = 0;
    bool seenSelf = false;
    for (uint32_t id : ids) {
        if (id >= 0xFFFC0000) continue;
        uint64_t actor = g.pointer(component(g, storage, id, 8));
        if (!actor) continue;
        actors++;
        if (actor == self) { seenSelf = true; continue; }
        int type = 0;
        g.read(component(g, typed, id, 4), &type, 4);
        if (type != 319) { others++; continue; }
        float p[3] = {};
        if (g.read(g.pointer(actor + stateVector), p, sizeof(p)) && sane(p, 3))
            players.push_back(std::sqrt((p[0] - here[0]) * (p[0] - here[0]) + (p[1] - here[1]) * (p[1] - here[1]) +
                                        (p[2] - here[2]) * (p[2] - here[2])));
    }
    std::sort(players.begin(), players.end());
    std::printf("    actor list    %zu actors, you among them: %s\n", actors, seenSelf ? "checks out" : "NO (check the offsets)");
    std::printf("    other players %zu", players.size());
    if (!players.empty()) {
        std::printf(", nearest at");
        for (size_t i = 0; i < players.size() && i < 5; i++) std::printf(" %.1f", players[i]);
        std::printf(" blocks");
    }
    std::printf("\n    other actors  %zu\n", others);
}

void showGameMode(const Game &g, const Important &found, uint64_t self) {
    const Important::Field *mode = found.field("Player", "gameMode"), *back = found.field("GameMode", "player");
    const Important::Slot *attack = found.slot("GameMode::attack");
    if (!mode || !back || !attack) return;
    uint64_t object = g.pointer(self + mode->offset), table = g.pointer(object);
    uint32_t wanted = 0;
    for (auto &f : found.functions)
        if (f.name == "GameMode::attack") wanted = f.rva;
    bool mine = object && g.pointer(object + back->offset) == self;
    bool ok = mine && g.pointer(table + 8 * attack->index) == g.base + wanted;
    // In survival the game mode is a subclass: its table follows GameMode's, and it has its own attack.
    const Important::Table *plain = found.table("GameMode");
    bool survival = !ok && mine && plain && table == g.base + plain->rva + 8ull * plain->slots &&
                    g.pointer(table + 8 * 3) == g.pointer(g.base + plain->rva + 8 * 3);
    std::printf("    game mode     %s\n", ok ? "belongs to you, attack is where expected: checks out"
                                          : survival ? "survival mode, belongs to you, with its own attack: checks out"
                                                     : "does NOT match (attack may have moved)");
}

}  // namespace

int showLive(const Important &found) {
    const Important::Table *lpTable = found.table("LocalPlayer"), *ciTable = found.table("ClientInstance"), *level = found.table("Level");
    auto field = [&](const char *o, const char *n, uint64_t &v) {
        const Important::Field *f = found.field(o, n);
        if (f) v = f->offset;
        return f != nullptr;
    };
    uint64_t sv = 0, box = 0, lvl = 0, mcg = 0, list = 0, node = 0;
    if (!lpTable || !ciTable || !field("Actor", "stateVector", sv) || !field("Actor", "aabbShape", box)) {
        std::printf("  the classes or fields needed are missing: see output\\important.txt\n");
        return 1;
    }
    Game g;
    if (!open(g)) {
        std::printf("  Minecraft is not running (or cannot be opened)\n");
        return 1;
    }
    uint64_t wanted[2] = {g.base + lpTable->rva, g.base + ciTable->rva};
    std::vector<uint64_t> objects[2];
    findObjects(g, wanted, objects, 2);

    // the way the game itself gets from its main object to the client
    bool chain = field("ClientInstance", "minecraftGame", mcg) && field("MinecraftGame", "clientInstances", list) &&
                 field("MapNode", "clientInstance", node);
    for (uint64_t ci : objects[1]) {
        if (!chain) break;
        uint64_t game = g.pointer(ci + mcg), head = g.pointer(game + list), first = g.pointer(head);
        if (first && first != head && g.pointer(first + node) == ci) {
            std::printf("\n  MinecraftGame   0x%llX\n  ClientInstance  0x%llX   (game -> client list -> this object: checks out)\n",
                        (unsigned long long)game, (unsigned long long)ci);
            break;
        }
    }

    int players = 0;
    for (uint64_t lp : objects[0]) {
        float state[9] = {}, b[6] = {};
        if (!g.read(g.pointer(lp + sv), state, sizeof(state)) || !g.read(g.pointer(lp + box), b, sizeof(b))) continue;
        float width = b[3] - b[0], height = b[4] - b[1];
        // a real player's position is inside its own box, which is about a player's size
        if (!sane(state, 9) || !sane(b, 6) || width <= 0.1f || width > 2.0f || height <= 0.1f || height > 3.0f) continue;
        if (std::fabs((b[0] + b[3]) / 2 - state[0]) > 1.0f || std::fabs((b[2] + b[5]) / 2 - state[2]) > 1.0f) continue;
        players++;
        std::printf("\n  LocalPlayer     0x%llX\n", (unsigned long long)lp);
        std::printf("    position      %.2f  %.2f  %.2f\n", state[0], state[1], state[2]);
        std::printf("    velocity      %.3f  %.3f  %.3f\n", state[6], state[7], state[8]);
        std::printf("    box           %.2f wide, %.2f tall, holds the position: checks out\n", width, height);
        if (level && found.field("Actor", "level") && field("Actor", "level", lvl))
            std::printf("    level         %s\n", g.pointer(g.pointer(lp + lvl)) == g.base + level->rva
                                                  ? "points at a world object of the expected class: checks out"
                                                  : "does NOT point at the expected world class");
        showGameMode(g, found, lp);
        showActors(g, found, lp, sv, state);
    }
    if (!players)
        std::printf("\n  no local player right now (%zu possible objects seen): join a world and run this again\n", objects[0].size());
    CloseHandle(g.process);
    return 0;
}
