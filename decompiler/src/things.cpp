#include "things.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <regex>
#include <set>

static std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof(b), "0x%llX", (unsigned long long)v);
    return b;
}

static bool starts(const std::string &s, const std::string &with) { return s.compare(0, with.size(), with) == 0; }

std::vector<Use> usesOf(const Image &img, const std::vector<uint32_t> &targets) {
    std::vector<bool> wanted(img.size + 16);
    for (uint32_t t : targets)
        if (t < img.size) wanted[t] = true;
    std::vector<Use> out;
    for (const Section &s : img.sections) {
        if (!s.code()) continue;
        uint32_t avail = 0;
        const uint8_t *c = img.at(s.rva, &avail);
        for (uint32_t i = 3; c && i + 4 <= avail; i++) {
            int32_t rel;
            std::memcpy(&rel, c + i, 4);
            uint32_t end = s.rva + i + 4, t = end + (uint32_t)rel;
            if (t < img.size && wanted[t]) {
                uint8_t op = c[i - 2], mod = c[i - 1];
                if (mod == 0xE8) out.push_back({s.rva + i - 1, t, "calls it"});
                else if (mod == 0xE9) out.push_back({s.rva + i - 1, t, "jumps to it"});
                else if (op == 0x0F && mod >= 0x80 && mod <= 0x8F) out.push_back({s.rva + i - 2, t, "jumps to it"});
                else if ((mod & 0xC7) == 0x05) {
                    const char *how = op == 0x8D ? "takes its address" : op == 0x89 || op == 0x88 || op == 0x11 || op == 0x7F || op == 0x29 ? "writes it"
                                      : op == 0xFF && (mod >> 3 & 7) == 2 ? "calls through it" : "reads it";
                    out.push_back({s.rva + i - 2, t, how});
                }
            }
            // an instruction that ends in a constant counts its offset from after the constant
            for (uint32_t extra : {1u, 4u}) {
                uint32_t u = t + extra;
                if (u >= img.size || !wanted[u] || (c[i - 1] & 0xC7) != 0x05) continue;
                uint8_t op = c[i - 2];
                if (extra == 1 && (op == 0x80 || op == 0x83 || op == 0xC6)) out.push_back({s.rva + i - 2, u, op == 0xC6 ? "writes it" : "reads it"});
                if (extra == 4 && (op == 0x81 || op == 0xC7)) out.push_back({s.rva + i - 2, u, op == 0xC7 ? "writes it" : "reads it"});
            }
        }
    }
    return out;
}

namespace {

// Raw looks at x86 code: enough for the fixed shapes a compiler gives these little functions.
struct Code {
    const Image &img;
    uint32_t avail = 0, rva;
    const uint8_t *p;
    Code(const Image &i, uint32_t at) : img(i), rva(at) { p = img.at(at, &avail); }
    bool has(uint32_t i, uint32_t n) const { return p && i + n <= avail; }
    uint32_t rel(uint32_t i) const {  // the address a 4-byte offset at i leads to
        int32_t r;
        std::memcpy(&r, p + i, 4);
        return rva + i + 4 + (uint32_t)r;
    }
    uint32_t word(uint32_t i) const {
        uint32_t v;
        std::memcpy(&v, p + i, 4);
        return v;
    }
    bool lea(uint32_t i) const { return has(i, 7) && (p[i] == 0x48 || p[i] == 0x4C) && p[i + 1] == 0x8D && (p[i + 2] & 0xC7) == 0x05; }
};

uint32_t lengthOf(const Finder &finder, uint32_t rva, uint32_t fallback) {
    auto it = finder.funcs.find(rva);
    return it == finder.funcs.end() ? fallback : std::max<uint32_t>(it->second.bytes, it->second.end > rva ? it->second.end - rva : 0);
}

uint32_t entry(const Image &img, uint32_t table, int slot) {
    uint64_t v = img.read<uint64_t>(table + 8 * slot);
    return v > img.base && v - img.base < img.size && img.isCode((uint32_t)(v - img.base)) ? (uint32_t)(v - img.base) : 0;
}

bool returnsNumber(const Image &img, uint32_t rva, uint32_t n) {   // mov eax, n; ret
    Code c(img, rva);
    return c.has(0, 6) && c.p[0] == 0xB8 && c.word(1) == n && c.p[5] == 0xC3;
}

// The text a "return a fixed name" function refers to.
std::string returnedText(const Image &img, const Finder &finder, uint32_t rva) {
    Code c(img, rva);
    for (uint32_t i = 2; i < 90 && c.has(i, 5); i++) {
        if ((c.p[i] & 0xC7) != 0x05) continue;
        uint32_t t = c.rel(i + 1);
        const Section *s = t < img.size ? img.section(t) : nullptr;
        if (!s || s->code() || s->writable()) continue;
        std::string text = finder.textAt(t);
        if (text.size() > 6 && text.size() < 80 && text.find("Packet") != std::string::npos) return text;
    }
    return "";
}

void name(Finder &finder, uint32_t rva, const std::string &text, const char *how) {
    auto it = finder.funcs.find(rva);
    if (finder.timesListed(rva) > 40) return;   // one that a great many classes share, such as "do nothing"
    if (it == finder.funcs.end() || (!it->second.name.empty() && it->second.how != "class table")) return;
    it->second.name = text;
    it->second.how = how;
}

// ---- packets --------------------------------------------------------------------------------------

void findPackets(const Image &img, Finder &finder, Important &important, Things &things) {
    // createPacket(id): cmp edx, last; ja; mov eax, edx; lea rcx, [cases]; movsxd rax, [rcx + rax*4]; add; jmp
    Pattern shape;
    Pattern::parse("56 48 83 EC 20 48 89 CE 81 FA ? ? 00 00 77 ? 89 D0 48 8D 0D ? ? ? ? 48 63 04 81 48 01 C8 FF E0", shape);
    auto at = finder.matches(shape, 8);
    uint32_t cases = 0, last = 0, maker = 0;
    for (uint32_t m : at) {
        Code c(img, m);
        uint32_t table = c.rel(21), first = table + img.read<uint32_t>(table + 4);
        Code f(img, first);
        if (f.has(0, 8) && f.p[0] == 0x48 && f.p[3] == 0xE8 && c.word(10) > last) { cases = table; last = c.word(10); maker = m; }
    }
    if (!cases) {
        // Compiled differently now, but a function called createPacket is known, or many functions have such a list: the
        // right one is where nearly every case makes an object ("mov rcx, rsi; call").
        std::vector<uint32_t> look;
        for (auto &f : important.functions)
            if (f.name == "game::createPacket") look.push_back(f.rva);
        Pattern jump;
        Pattern::parse("48 63 04 81 48 01 C8 FF E0", jump);
        for (uint32_t m : finder.matches(jump, 100000)) look.push_back(finder.owner(m));
        uint32_t most = 100;
        for (uint32_t fn : look) {
            Code c(img, fn);
            uint32_t table = 0, top = 0;
            for (uint32_t i = 0; fn && i < 0x60 && c.has(i, 8); i++) {
                if (c.p[i] == 0x81 && c.p[i + 1] >= 0xF8 && c.word(i + 2) < 2000) top = c.word(i + 2);
                if (c.lea(i) && c.rel(i + 3) < img.size && !img.isCode(c.rel(i + 3))) table = c.rel(i + 3);
            }
            uint32_t good = 0;
            for (uint32_t id = 0; table && id <= top; id++) {
                uint32_t to = table + img.read<uint32_t>(table + 4 * id);
                if (!img.isCode(to)) continue;
                Code f(img, to);
                for (uint32_t i = 0; i < 12 && f.has(i, 5); i++)
                    if (f.p[i] == 0xE8 && finder.funcs.count(f.rel(i + 1))) { good++; break; }
            }
            if (good > most && good * 2 > top) { most = good; cases = table; last = top; maker = fn; }
        }
    }
    if (!cases) { important.missing.push_back("packets - the function that creates them was not found"); return; }
    name(finder, maker, "MinecraftPackets::createPacket", "packet list");

    for (uint32_t id = 0; id <= last; id++) {
        Code c(img, cases + img.read<uint32_t>(cases + 4 * id));
        uint32_t call = 0;                                             // usually "mov rcx, rsi; call"
        while (call < 12 && c.has(call, 8) && !(c.p[call] == 0xE8 && finder.funcs.count(c.rel(call + 1)))) call++;
        if (call == 12 || !c.has(call, 8)) continue;
        Things::Packet p;
        p.id = (int)id;
        p.create = c.rel(call + 1);
        // its class table: one whose function 1 is "return id"
        std::vector<uint32_t> look{p.create};
        std::vector<uint32_t> inside;
        {
            Code f(img, p.create);
            uint32_t len = lengthOf(finder, p.create, 0x200);
            for (uint32_t i = 0; i < len && f.has(i, 7); i++) {
                if (f.p[i] == 0xE8 && finder.funcs.count(f.rel(i + 1))) look.push_back(f.rel(i + 1));
                if (f.lea(i)) inside.push_back(f.rel(i + 3));
            }
        }
        for (size_t n = 0; n < look.size() && !p.table; n++) {
            Code f(img, look[n]);
            uint32_t len = std::min<uint32_t>(lengthOf(finder, look[n], 0x200), 0x1000);
            for (uint32_t i = 0; i < len && f.has(i, 7) && !p.table; i++) {
                if (!f.lea(i)) continue;
                uint32_t t = f.rel(i + 3);
                uint32_t getter = t < img.size && !img.isCode(t) ? entry(img, t, 1) : 0;
                if (getter && returnsNumber(img, getter, id)) p.table = t;
            }
        }
        for (size_t n = 0; n < look.size() && !p.table; n++) {           // the function that returns its number changed: go by the name
            Code f(img, look[n]);
            uint32_t len = std::min<uint32_t>(lengthOf(finder, look[n], 0x200), 0x1000);
            for (uint32_t i = 0; i < len && f.has(i, 7) && !p.table; i++) {
                if (!f.lea(i)) continue;
                uint32_t t = f.rel(i + 3);
                uint32_t getter = t < img.size && !img.isCode(t) ? entry(img, t, 1) : 0, text = getter ? entry(img, t, 2) : 0;
                if (text && Code(img, getter).has(0, 1) && Code(img, getter).p[0] == 0xB8 && !returnedText(img, finder, text).empty()) p.table = t;
            }
        }
        if (p.table) {
            p.name = returnedText(img, finder, entry(img, p.table, 2));
            p.write = entry(img, p.table, 6);
            p.read = entry(img, p.table, 16);
        }
        if (p.name.empty()) { important.missing.push_back("packet " + std::to_string(id) + " - its name was not found"); continue; }
        // The packet keeps a small dispatcher object; its function 1 calls the handler class: jmp [table + place]
        for (uint32_t object : inside) {
            const Section *s = object < img.size ? img.section(object) : nullptr;
            if (!s || !s->writable()) continue;
            uint64_t v = img.read<uint64_t>(object);
            uint32_t call = v > img.base && v - img.base < img.size && !img.isCode((uint32_t)(v - img.base)) ? entry(img, (uint32_t)(v - img.base), 1) : 0;
            if (!call) continue;
            Code f(img, call);
            // one packet asks which object should handle it first, and has its place as a number: mov eax, place * 8
            for (uint32_t i = 0; i < 0x80 && f.has(i, 8) && p.slot < 0 && !(f.p[i] == 0xCC && f.p[i + 1] == 0xCC); i++)
                if (f.p[i] == 0xB8 && f.word(i + 1) % 8 == 0 && f.word(i + 1) >= 0x100 && f.word(i + 1) < 0x1000) p.slot = (int)(f.word(i + 1) / 8);
            if (p.slot >= 0) break;
            for (uint32_t i = 0; i < 0x100 && f.has(i, 8) && !(f.p[i] == 0xCC && f.p[i + 1] == 0xCC); i++) {
                if (f.p[i] != 0x48 || f.p[i + 1] != 0x8B) continue;
                if (f.p[i + 2] == 0x80) p.slot = (int)(f.word(i + 3) / 8);
                else if (f.p[i + 2] == 0x40) p.slot = f.p[i + 3] / 8;
                else continue;
                break;
            }
            if (p.slot >= 0) break;
        }
        things.packets.push_back(p);
    }

    // The handler classes: tables that hold a function in every handler place, and handle what their side receives.
    int top = -1;
    std::map<std::string, int> slot;
    for (auto &p : things.packets)
        if (p.slot >= 0) { top = std::max(top, p.slot); slot[p.name] = p.slot; }
    if (top < 100) { important.missing.push_back("packet handlers - the dispatchers changed"); return; }
    const std::vector<std::string> toClient{"StartGamePacket", "AddPlayerPacket", "AddActorPacket", "UpdateBlockPacket", "SetTimePacket",
                                            "PlayStatusPacket", "DisconnectPacket", "RemoveActorPacket", "LevelChunkPacket", "SetHealthPacket"};
    // (the client also handles some a client sends, such as InventoryTransactionPacket, so those say nothing)
    const std::vector<std::string> toServer{"PlayerAuthInputPacket", "RequestChunkRadiusPacket", "LoginPacket", "ClientToServerHandshakePacket",
                                            "CommandRequestPacket", "InteractPacket", "ItemStackRequestPacket", "ResourcePackClientResponsePacket",
                                            "RequestNetworkSettingsPacket", "SubChunkRequestPacket"};
    // A place nobody handles holds a function that only returns, or one that a great many classes share.
    auto idle = [&](uint32_t f) {
        if (finder.timesListed(f) > 40) return true;
        Code c(img, f);
        return !c.has(0, 3) || c.p[0] == 0xC3 || (c.p[0] == 0x31 && c.p[1] == 0xC0 && c.p[2] == 0xC3) || (c.p[0] == 0xB0 && c.p[2] == 0xC3);
    };
    uint32_t best[2] = {0, 0};
    int score[2] = {0, 0};
    for (uint32_t table : finder.tablesOf((uint32_t)top + 1)) {
        std::map<uint32_t, int> times;
        for (auto &p : things.packets)
            if (p.slot >= 0) times[entry(img, table, p.slot)]++;
        auto handled = [&](const std::string &packet) {
            auto it = slot.find(packet);
            uint32_t f = it == slot.end() ? 0 : entry(img, table, it->second);
            return f && !idle(f) && times[f] < 4;
        };
        int c = 0, s = 0;
        for (auto &n : toClient) c += handled(n);
        for (auto &n : toServer) s += handled(n);
        int all = 0;   // the fuller table wins among equals
        for (auto &p : things.packets) all += handled(p.name);
        int asClient = 1000 * (c - 2 * s) + all, asServer = 1000 * (s - 2 * c) + all;
        if (asClient > score[0]) { score[0] = asClient; best[0] = table; }
        if (asServer > score[1]) { score[1] = asServer; best[1] = table; }
    }
    const char *names[2] = {"ClientNetworkHandler", "ServerNetworkHandler"};
    for (int side = 0; side < 2; side++) {
        int known = 0;                                                    // how many of the packets to go by were found at all
        for (auto &n : side ? toServer : toClient) known += slot.count(n) > 0;
        if (score[side] < 1000 * std::max(4, known * 6 / 10)) { important.missing.push_back(std::string(names[side]) + " - no table handles the right packets"); continue; }
        std::map<uint32_t, int> times;
        for (auto &p : things.packets)
            if (p.slot >= 0) times[entry(img, best[side], p.slot)]++;
        for (auto &p : things.packets) {
            uint32_t f = p.slot >= 0 ? entry(img, best[side], p.slot) : 0;
            if (!f || idle(f) || times[f] >= 4) continue;
            (side ? p.server : p.client) = f;
            name(finder, f, std::string(names[side]) + "::handle_" + p.name, "packet handler");
            things.folder[f] = side ? "packets_on_server" : "packets_on_client";
        }
        important.tables.push_back({names[side], "handles the packets", best[side], std::max<uint32_t>(finder.tableSize(best[side]), top + 1)});
    }
    for (auto &p : things.packets) {
        name(finder, p.create, p.name + "::create", "packet list");
        name(finder, p.write, p.name + "::write", "packet list");
        name(finder, p.read, p.name + "::read", "packet list");
    }
}

// ---- buttons --------------------------------------------------------------------------------------

// The game registers a handler (a std::function, so a class table) for each "button.something".
void findButtons(const Image &img, Finder &finder, Important &important, Things &things) {
    std::set<std::string> all;
    std::map<uint32_t, std::string> places;
    for (const Section &s : img.sections) {
        if (s.code()) continue;
        uint32_t avail = 0;
        const uint8_t *c = img.at(s.rva, &avail);
        for (uint32_t i = 1; c && i + 8 <= avail; i++)
            if (c[i] == 'b' && c[i - 1] == 0 && !std::memcmp(c + i, "button.", 7)) {
                std::string t = finder.textAt(s.rva + i);
                if (t.size() > 7) { all.insert(t); places[s.rva + i] = t; }
            }
    }
    std::vector<uint32_t> targets;
    for (auto &p : places) targets.push_back(p.first);
    std::map<uint32_t, std::set<uint32_t>> users;
    for (const Use &u : usesOf(img, targets)) users[finder.owner(u.from)].insert(u.to);
    // the registering function mentions the most of them together with handler tables
    uint32_t where = 0;
    size_t most = 0;
    auto handlerTable = [&](uint32_t t) -> uint32_t {
        const Section *s = t < img.size && t % 8 == 0 ? img.section(t) : nullptr;
        if (!s || s->code() || s->writable()) return 0;
        for (int i = 0; i < 6; i++)
            if (!entry(img, t, i)) return 0;
        return entry(img, t, 2);
    };
    for (auto &u : users) {
        if (!u.first || u.second.size() < 20) continue;
        std::set<uint32_t> handlers;
        Code c(img, u.first);
        uint32_t len = lengthOf(finder, u.first, 0);
        for (uint32_t i = 0; i < len && c.has(i, 7); i++)
            if (c.lea(i) && handlerTable(c.rel(i + 3))) handlers.insert(c.rel(i + 3));
        if (handlers.size() > most) { most = handlers.size(); where = u.first; }
    }
    if (most < 20) { important.missing.push_back("buttons - the function that registers them was not found"); return; }
    name(finder, where, "ClientInputCallbacks::registerButtons", "button list");

    Code c(img, where);
    uint32_t len = lengthOf(finder, where, 0), table = 0, size = 0, pressCall = 0;
    std::string direct;
    std::vector<std::string> pieces;
    std::set<std::string> seen;
    for (uint32_t i = 0; i < len && c.has(i, 12); i++) {
        if (c.lea(i)) {
            uint32_t t = c.rel(i + 3);
            if (places.count(t)) direct = places[t];
            else if (handlerTable(t)) { table = t; size = 0; direct.clear(); pieces.clear(); }
        } else if (c.p[i] == 0x0F && c.p[i + 1] == 0x10 && (c.p[i + 2] & 0xC7) == 0x05 && places.count(c.rel(i + 3))) {
            direct = places[c.rel(i + 3)];
        } else if ((c.p[i] == 0x48 || c.p[i] == 0x49) && c.p[i + 1] >= 0xB8 && c.p[i + 1] <= 0xBF) {   // 8 letters as a number
            std::string t((const char *)c.p + i + 2, 8);
            if (std::all_of(t.begin(), t.end(), [](char x) { return x == '.' || x == '_' || (x >= 'a' && x <= 'z') || (x >= '0' && x <= '9'); })) pieces.push_back(t);
        } else if (c.p[i] == 0x48 && c.p[i + 1] == 0xC7 && (c.p[i + 2] == 0x85 || c.p[i + 2] == 0x45) && !size) {   // the text's length
            uint32_t v = c.word(i + (c.p[i + 2] == 0x85 ? 7 : 4));
            if (v > 7 && v < 64) size = v;
        } else if (c.p[i] == 0xE8 && table && finder.funcs.count(c.rel(i + 1))) {
            std::vector<std::string> fits;
            if (!pieces.empty() || direct.empty())
                for (auto &t : all) {
                    bool ok = t.size() == size && !pieces.empty();
                    for (auto &piece : pieces) ok = ok && t.find(piece) != std::string::npos;
                    if (ok) fits.push_back(t);
                }
            std::string label = fits.size() == 1 ? fits[0] : direct.size() == size || pieces.empty() ? direct : "";
            if (label.empty()) continue;
            uint32_t callee = c.rel(i + 1);
            if (!pressCall) pressCall = callee;
            bool press = callee == pressCall;
            uint32_t handler = handlerTable(table);
            if (seen.insert(label + (press ? "+" : "-")).second) {
                things.buttons.push_back({label, press, handler});
                std::string id = label.substr(7) + (press ? "::press" : "::release");
                name(finder, handler, "Button::" + id, "button list");
                if (finder.timesListed(handler) <= 40) things.folder[handler] = "buttons";
                // most handlers only pass the client on: mov rcx, r8; jmp there
                Code h(img, handler);
                for (uint32_t k = 0; k < 12 && h.has(k, 5); k++)
                    if (h.p[k] == 0xE9 && finder.funcs.count(h.rel(k + 1))) {
                        name(finder, h.rel(k + 1), "Button::" + id + "::run", "button list");
                        things.folder[h.rel(k + 1)] = "buttons";
                        break;
                    }
            }
            table = 0;
        }
    }
}

uint32_t componentKey(const std::string &text) {
    uint32_t h = 0x811C9DC5u;
    for (unsigned char c : text) h = (h ^ c) * 0x01000193u;
    return h;
}

void findComponents(const Image &img, const std::string &path, Things &things) {
    std::ifstream in(path);
    std::map<uint32_t, Important::Component> want;
    std::vector<bool> low(1 << 16);
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && std::isspace((unsigned char)line.back())) line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        uint32_t key = componentKey(line);
        want[key] = {line, key, 0};
        low[key & 0xFFFF] = true;
    }
    for (const Section &s : img.sections) {
        if (!s.code()) continue;
        uint32_t avail = 0;
        const uint8_t *c = img.at(s.rva, &avail);
        for (uint32_t i = 0; c && i + 4 <= avail; i++) {
            uint32_t v;
            std::memcpy(&v, c + i, 4);
            if (!low[v & 0xFFFF]) continue;
            auto it = want.find(v);
            if (it != want.end()) it->second.uses++;
        }
    }
    for (auto &kv : want)
        if (kv.second.uses >= 3) things.components.push_back(kv.second);   // once or twice could be chance
    std::sort(things.components.begin(), things.components.end(), [](auto &a, auto &b) { return a.name < b.name; });
}

}  // namespace

Things findThings(const Image &img, Finder &finder, Important &important, const std::string &componentNames) {
    Things things;
    findPackets(img, finder, important, things);
    findButtons(img, finder, important, things);
    findComponents(img, componentNames, things);
    return things;
}

void writeThings(const Image &img, const Finder &finder, const Things &things, const std::filesystem::path &out) {
    auto address = [&](uint32_t rva) { return rva ? hex(img.base + rva) : std::string("-"); };
    std::ofstream p(out / "packets.txt", std::ios::binary);
    p << "# Every network packet. The last two columns are the functions that run when it arrives: on the client (sent by a\n"
         "# server) and on the server (sent by a client). See one in full:  yorune-decompile packet TextPacket\n"
         "#  id  name                                               create       write        read         on client    on server\n";
    for (auto &x : things.packets) {
        char b[256];
        std::snprintf(b, sizeof(b), "%5d  %-50s %-12s %-12s %-12s %-12s %s\n", x.id, x.name.c_str(), address(x.create).c_str(),
                      address(x.write).c_str(), address(x.read).c_str(), address(x.client).c_str(), address(x.server).c_str());
        p << b;
    }
    std::ofstream q(out / "buttons.txt", std::ios::binary);
    q << "# What the game runs for each button. Call one as  f(nullptr, nullptr, clientInstance).\n";
    for (auto &x : things.buttons) {
        char b[160];
        std::snprintf(b, sizeof(b), "%-46s %-8s %s\n", x.name.c_str(), x.press ? "press" : "release", address(x.handler).c_str());
        q << b;
    }
    std::ofstream r(out / "components.txt", std::ios::binary);
    r << "# Registry components the game uses: key (hash of the name), name, how often its code mentions the key\n";
    for (auto &x : things.components) {
        char b[160];
        std::snprintf(b, sizeof(b), "%-12s %-52s %zu\n", hex(x.key).c_str(), x.name.c_str(), x.uses);
        r << b;
    }
}

// ---- notes in the code ----------------------------------------------------------------------------

// Component keys appear as plain numbers, or as the matching negative ones.
static std::string nameKeys(const std::string &code, const Things &things) {
    static const std::regex number(R"((-?)0x([0-9a-f]{6,8})\b(?! /\*))");
    std::string out;
    size_t from = 0;
    for (std::sregex_iterator it(code.begin(), code.end(), number), end; it != end; ++it) {
        uint32_t v = (uint32_t)std::stoul((*it)[2].str(), nullptr, 16);
        if ((*it)[1].length()) v = 0u - v;
        for (auto &c : things.components) {
            if (c.key != v) continue;
            size_t after = (size_t)(it->position() + it->length());
            out += code.substr(from, after - from) + " /* " + c.name + " */";
            from = after;
            break;
        }
    }
    return out + code.substr(from);
}

std::string annotate(const std::string &plain, uint32_t rva, const Image &img, const Finder &finder, const Important &important,
                     const Things &things) {
    std::string code = nameKeys(plain, things);
    // which class each parameter is
    std::map<std::string, std::string> kinds;
    std::string self = finder.nameOf(rva), owner = self.substr(0, self.find("::"));
    if (self.find("::") != std::string::npos && important.table(owner)) kinds["param_1"] = owner;
    auto place = things.folder.find(rva);
    if (place != things.folder.end() && place->second == "buttons") {
        bool run = self.size() > 5 && self.compare(self.size() - 5, 5, "::run") == 0;
        kinds[run ? "param_1" : "param_3"] = "ClientInstance";
    }
    if (kinds.empty()) return code;
    static const std::map<std::string, std::vector<std::string>> family{
        {"LocalPlayer", {"LocalPlayer", "Player", "Mob", "Actor"}}, {"Player", {"Player", "Mob", "Actor"}}, {"Mob", {"Mob", "Actor"}},
        {"SurvivalMode", {"SurvivalMode", "GameMode"}}};
    auto line = [](const std::string &kind) {
        auto it = family.find(kind);
        return it == family.end() ? std::vector<std::string>{kind} : it->second;
    };
    auto field = [&](const std::string &kind, uint64_t offset) -> std::string {
        for (auto &k : line(kind))
            for (auto &f : important.fields)
                if (f.owner == k && f.offset == offset && f.name.find("SlotOffset") == std::string::npos) return f.name;
        return "";
    };
    auto method = [&](const std::string &kind, uint64_t offset) -> std::string {
        const Important::Table *t = important.table(kind);
        if (!t || offset % 8 || offset / 8 >= t->slots) return "";
        return finder.nameOf(finder.tableEntry(t->rva, (uint32_t)(offset / 8)));
    };
    std::string out;
    size_t from = 0;
    // *param_1 + 0x68 is a virtual call; param_1 + 0x200 a field; param_1[0x40] a field of an 8-byte pointer
    static const std::regex shape(R"((\*?)(param_\d)(?: \+ (0x[0-9a-f]+)|\[(0x[0-9a-f]+|\d+)\]))");
    for (std::sregex_iterator it(code.begin(), code.end(), shape), end; it != end; ++it) {
        const std::smatch &m = *it;
        auto kind = kinds.find(m[2].str());
        if (kind == kinds.end()) continue;
        std::string note;
        bool wide = code.find("longlong *" + kind->first) != std::string::npos;
        size_t after = (size_t)(m.position() + m.length());
        if (m[3].matched) {
            uint64_t v = std::stoull(m[3].str(), nullptr, 16);
            bool call = m[1].length() && m.position() >= 2 && code.compare(after, 2, "))") == 0;
            if (call) note = method(kind->second, v);
            else if (!m[1].length()) note = field(kind->second, wide ? 8 * v : v);
        } else if (wide) {
            note = field(kind->second, 8 * std::stoull(m[4].str(), nullptr, 0));
        }
        if (note.empty() || starts(note, "sub_")) continue;
        out += code.substr(from, after - from) + " /* " + note + " */";
        from = after;
    }
    return out + code.substr(from);
}
