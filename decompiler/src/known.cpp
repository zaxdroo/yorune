#include "known.hpp"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

static std::string trim(const std::string &s) {
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// Two numbers in the file's head that change with every build of the game.
static std::string identity(const std::string &game) {
    char head[4096] = {};
    std::ifstream(game, std::ios::binary).read(head, sizeof(head));
    uint32_t pe, made, size;
    std::memcpy(&pe, head + 0x3C, 4);
    if (pe > sizeof(head) - 100) return "";
    std::memcpy(&made, head + pe + 8, 4);
    std::memcpy(&size, head + pe + 24 + 56, 4);
    char b[40];
    std::snprintf(b, sizeof(b), "%x | %x", made, size);
    return b;
}

static bool load(const fs::path &file, const std::string &who, Known &out) {
    std::ifstream in(file);
    bool right = false;
    for (std::string line; std::getline(in, line);) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> part;
        for (size_t at = 0; at != std::string::npos && part.size() < 4;) {
            size_t bar = part.size() == 3 ? std::string::npos : line.find('|', at);
            part.push_back(trim(line.substr(at, bar == std::string::npos ? bar : bar - at)));
            at = bar == std::string::npos ? bar : bar + 1;
        }
        if (part.size() < 3) continue;
        if (part[0] == "game") right = part[1] + " | " + part[2] == who;
        else if (part[0] == "lost") out.lost.push_back(part[1] + " - " + part[2]);
        else out.items.push_back({part[0], part[1], part.size() > 3 ? part[3] : "", (uint32_t)std::strtoul(part[2].c_str(), nullptr, 16)});
    }
    if (!right) out = Known();
    return right;
}

static bool runQuietly(std::string command, const fs::path &folder) {
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::string in = folder.string();
    if (!CreateProcessA(nullptr, &command[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, in.c_str(), &si, &pi)) return false;
    DWORD code = 1;
    if (WaitForSingleObject(pi.hProcess, 180000) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code);
    else TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code == 0;
}

Known readKnown(const Image &, const std::string &game, const std::string &homeFolder, bool quiet) {
    Known known;
    fs::path home = homeFolder, file = home / "known.txt";
    std::string who = identity(game);
    if (load(file, who, known)) {
        known.state = "from known.txt";
        return known;
    }
    if (quiet) return known;                                              // a helper process: the first one has made it already
    auto first = [&](std::initializer_list<const char *> names) {
        for (const char *n : names)
            if (fs::exists(home / n)) return fs::weakly_canonical(home / n);
        return fs::path();
    };
    fs::path tool = first({"yorune-names.exe", "../yorune-porter/target/release/porter.exe", "../porter/target/release/porter.exe"});
    fs::path client = first({"Yorune_26_71.dll", "../Yorune_26_71.dll", "../client/Yorune_26_71.dll"});
    fs::path names = first({"offsets.json", "../yorune-launcher/assets/offsets.json", "../launcher/assets/offsets.json"});
    if (tool.empty() || client.empty() || names.empty()) {
        known.state = "none: the updater, the client or its list of names is not beside this folder";
        return known;
    }
    fs::path part = home / "known.new";
    std::string q = "\"", command = q + tool.string() + "\" names \"" + fs::absolute(game).string() + "\" \"" + client.string() + "\" \"" + names.string() + "\" \"" + part.string() + q;
    std::error_code ignore;
    if (runQuietly(command, home) && load(part, who, known)) {
        fs::rename(part, file, ignore);
        known.state = "new, by the updater's fingerprints";
    } else {
        fs::remove(part, ignore);
        known.state = "none: the updater could not read this game";
    }
    return known;
}

// Names that only say "something at this place" would hide better ones.
static bool nameless(const std::string &name) {
    size_t dot = name.rfind('.');
    std::string last = name.substr(dot == std::string::npos ? 0 : dot + 1);
    for (const char *word : {"hook", "function", "value", "place"}) {
        size_t n = std::strlen(word);
        if (last.size() > n && last.compare(0, n, word) == 0 && last.find_first_not_of("0123456789ABCDEF", n) == std::string::npos) return true;
    }
    return false;
}

static std::string withColons(std::string name) {
    size_t dot = name.rfind('.');
    if (dot != std::string::npos) name.replace(dot, 1, "::");
    for (char &c : name)
        if (c == '.') c = '_';
    return name;
}

static bool canBeRenamed(const Func &f) {
    return f.name.empty() || f.how == "class table" || f.name.compare(0, 7, "client_") == 0;
}

static void forget(Important &found, const std::string &name) {            // it is not missing any more
    auto &m = found.missing;
    m.erase(std::remove_if(m.begin(), m.end(), [&](const std::string &s) { return s.compare(0, name.size() + 3, name + " - ") == 0; }), m.end());
}

void addKnownTables(const Finder &finder, Important &found, const Known &known) {
    for (const Known::Item &k : known.items) {
        if (k.kind != "table" || k.name.compare(0, 6, "table ") == 0) continue;
        std::string name = k.name == "PacketSender" ? "LoopbackPacketSender" : k.name;
        const Important::Table *have = found.table(name);
        if (have) {
            uint32_t slots = finder.tableSize(k.value);
            if (have->rva == k.value || slots < 2) continue;
            for (Important::Table &t : found.tables)
                if (t.name == name) {
                    found.notes.push_back(name + " - the rule in important.txt points at another table; the fingerprint's is used");
                    t = {name, "fingerprint", k.value, slots};
                }
            continue;
        }
        uint32_t slots = finder.tableSize(k.value);
        if (slots < 2) continue;
        found.tables.push_back({name, "fingerprint", k.value, slots});
        forget(found, name);
    }
}

void addKnownNames(const Image &img, Finder &finder, Important &found, const Known &known) {
    // the same thing under the name the rules have for it
    static const std::map<std::string, std::string> same{{"Actor.state", "Actor.stateVector"}, {"Actor.box", "Actor.aabbShape"}};
    auto addFunction = [&](const std::string &name, uint32_t rva) {
        if (!img.isCode(rva)) return;
        for (auto &f : found.functions)
            if (f.name == name || f.rva == rva) return;
        found.functions.push_back({name, rva});
        forget(found, name);
    };
    for (const Known::Item &k : known.items) {
        if (k.kind == "func") {
            if (nameless(k.name)) continue;
            uint32_t rva = finder.funcs.count(k.value) ? k.value : finder.owner(k.value);
            if (!rva) continue;                                            // a text, not a function
            std::string name = withColons(k.name);
            Func &f = finder.funcs[rva];
            if (k.value == rva && canBeRenamed(f)) {
                f.name = name;
                f.how = "fingerprint";
            }
            if (k.value == rva) addFunction(f.name, rva);
        } else if (k.kind == "slot") {
            uint32_t slot = k.value / 8;
            std::string owner = k.name.substr(0, k.name.find('.'));
            if (k.name == "ClientInstance.getLocalPlayer" && !found.field("ClientInstance", "getLocalPlayerSlotOffset")) {
                found.fields.push_back({"ClientInstance", "getLocalPlayerSlotOffset", "fingerprint", k.value, "where getLocalPlayer is in the class's table"});
                forget(found, "ClientInstance.getLocalPlayerSlotOffset");
            }
            if (nameless(k.name)) continue;
            std::string name = withColons(k.name);
            const Important::Table *t = found.table(owner);
            if (!t || slot >= t->slots) t = found.table("LocalPlayer");
            if ((!t || slot >= t->slots) || (owner != t->name && owner != "Actor" && owner != "Player" && owner != "Mob")) continue;
            uint32_t rva = finder.tableEntry(t->rva, slot);
            auto it = finder.funcs.find(rva);
            if (it != finder.funcs.end() && canBeRenamed(it->second) && finder.timesListed(rva) < 40) {      // a shared "return true" is not it
                it->second.name = name;
                it->second.how = "fingerprint";
            }
            if (it != finder.funcs.end() && it->second.name == name) addFunction(name, rva);
            // the player's own version of it, where that is another function
            const Important::Table *lp = found.table("LocalPlayer");
            if (lp && lp != t && slot < lp->slots && (owner == "Actor" || owner == "Player" || owner == "Mob")) {
                uint32_t own = finder.tableEntry(lp->rva, slot);
                auto o = finder.funcs.find(own);
                if (own != rva && o != finder.funcs.end() && canBeRenamed(o->second) && finder.timesListed(own) < 40) {
                    o->second.name = "LocalPlayer::" + name.substr(name.find("::") + 2);
                    o->second.how = "fingerprint";
                    addFunction(o->second.name, own);
                }
            }
        } else if (k.kind == "field") {
            auto s = same.find(k.name);
            std::string full = s == same.end() ? k.name : s->second, owner = full.substr(0, full.find('.')), name = full.substr(full.find('.') + 1);
            bool there = false;
            for (Important::Field &f : found.fields) {
                if (f.owner != owner || (f.name != name && f.offset != k.value)) continue;
                there = true;
                if (f.name == name && f.offset != k.value) {
                    char b[96];
                    std::snprintf(b, sizeof(b), "%s says +0x%X, the fingerprint +0x%X; the fingerprint's is used", f.how.c_str(), f.offset, k.value);
                    found.notes.push_back(full + " - " + b);
                    f.offset = k.value;
                    f.how = "fingerprint";
                }
                if (f.about.empty()) f.about = k.about;
                if (f.how.compare(0, 5, "slot ") == 0) f.how = "fingerprint";
            }
            if (there) continue;
            found.fields.push_back({owner, name, "fingerprint", k.value, k.about});
            forget(found, full);
        }
    }
    // a place in a class table moves when the game adds a function before it
    for (const Important::Field &f : found.fields)
        if (!known.empty() && f.how.compare(0, 5, "slot ") == 0)
            found.notes.push_back(f.owner + "." + f.name + " - read by the function in " + f.how + ", which nothing else confirms; check it after a game update");
}

uint32_t knownSignature(const Image &img, const Finder &finder, const Known &known, const std::string &name) {
    size_t digits = name.find_last_not_of("0123456789");
    if (name.compare(0, 7, "client_") || digits == std::string::npos || digits + 1 == name.size()) return 0;
    for (const Known::Item &k : known.items) {
        if (k.kind != "sig" || k.name != name.substr(digits + 1)) continue;
        if (finder.funcs.count(k.value)) return k.value;
        if (img.isCode(k.value) && img.read<uint8_t>(k.value) == 0xE8) {                                      // the pattern was a call: its goal
            uint32_t goal = k.value + 5 + img.read<uint32_t>(k.value + 1);
            if (finder.funcs.count(goal)) return goal;
        }
        return finder.owner(k.value);
    }
    return 0;
}
