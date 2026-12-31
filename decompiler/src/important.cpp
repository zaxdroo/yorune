#include "important.hpp"
#include "known.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

const Important::Table *Important::table(const std::string &name) const {
    for (const Table &t : tables)
        if (t.name == name) return &t;
    return nullptr;
}

const Important::Field *Important::field(const std::string &owner, const std::string &name) const {
    for (const Field &f : fields)
        if (f.owner == owner && f.name == name) return &f;
    return nullptr;
}

const Important::Slot *Important::slot(const std::string &name) const {
    for (const Slot &s : slots)
        if (s.name == name) return &s;
    return nullptr;
}

const Important::Component *Important::component(const std::string &name) const {
    for (const Component &c : components)
        if (c.name == name) return &c;
    return nullptr;
}

// The game keys its registry by the 32-bit FNV-1a hash of the component's name.
static uint32_t componentKey(const std::string &name) {
    uint32_t h = 0x811C9DC5u;
    for (unsigned char c : name) h = (h ^ c) * 0x01000193u;
    return h;
}

static std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof(b), "0x%llX", (unsigned long long)v);
    return b;
}

// What a tiny function does, when it is nothing but reading or writing one field of `this`.
static std::string tiny(const Image &img, uint32_t rva) {
    uint8_t c[12] = {};
    uint32_t avail = 0;
    const uint8_t *p = img.at(rva, &avail);
    if (!p) return "";
    std::memcpy(c, p, std::min<uint32_t>(avail, sizeof(c)));
    if (c[0] == 0xC3) return "does nothing";
    if (c[0] == 0xB0 && c[2] == 0xC3) return c[1] ? "returns true" : "returns false";
    if ((c[0] == 0x32 || c[0] == 0x33) && c[1] == 0xC0 && c[2] == 0xC3) return "returns 0";
    struct Shape { std::vector<uint8_t> op; const char *what; };
    static const Shape shapes[] = {
        {{0x48, 0x8B}, "returns the 8 bytes at"},   {{0x8B}, "returns the int at"},
        {{0x0F, 0xB6}, "returns the byte at"},      {{0x48, 0x8D}, "returns the address of"},
        {{0xF3, 0x0F, 0x10}, "returns the float at"}, {{0x48, 0x89}, "stores 8 bytes at"},
        {{0x89}, "stores an int at"},               {{0x88}, "stores a byte at"},
    };
    for (const Shape &s : shapes) {
        size_t n = s.op.size();
        if (std::memcmp(c, s.op.data(), n)) continue;
        uint8_t mod = c[n];
        if ((mod & 7) != 1) continue;  // only [rcx + x]
        uint32_t off;
        size_t end;
        if ((mod >> 6) == 1) { off = c[n + 1]; end = n + 2; }
        else if ((mod >> 6) == 2) { std::memcpy(&off, c + n + 1, 4); end = n + 5; }
        else continue;
        if (c[end] != 0xC3) continue;
        return std::string(s.what) + " +" + hex(off);
    }
    return "";
}

// The displacement of the first "[this + x]" load among the function's first instructions.
static bool firstLoad(const Image &img, uint32_t rva, uint32_t &offset) {
    uint32_t avail = 0;
    const uint8_t *c = img.at(rva, &avail);
    if (!c || avail < 8 || c[0] != 0x48 || (c[1] != 0x8B && c[1] != 0x8D) || (c[2] & 7) != 1) return false;
    if ((c[2] >> 6) == 1) offset = c[3];
    else if ((c[2] >> 6) == 2) std::memcpy(&offset, c + 3, 4);
    else return false;
    return true;
}

// The biggest class table a constructor stores ("lea reg,[table]" then "mov [this], reg").
static std::pair<uint32_t, uint32_t> storedTable(const Image &img, const Finder &finder, uint32_t function) {
    std::pair<uint32_t, uint32_t> best{0, 0};
    uint32_t avail = 0;
    const uint8_t *c = img.at(function, &avail);
    if (!c) return best;
    uint32_t len = std::min<uint32_t>(avail, 0x3000);
    for (uint32_t i = 0; i + 11 <= len; i++) {
        if (finder.owner(function + i) != function) continue;
        if ((c[i] != 0x48 && c[i] != 0x4C) || c[i + 1] != 0x8D || (c[i + 2] & 0xC7) != 0x05) continue;
        const uint8_t *m = c + i + 7;
        bool store = (m[0] == 0x48 || m[0] == 0x49 || m[0] == 0x4C || m[0] == 0x4D) && m[1] == 0x89 &&
                     ((m[2] >> 6) == 0 || ((m[2] >> 6) == 1 && m[3] == 0));
        if (!store) continue;
        int32_t rel;
        std::memcpy(&rel, c + i + 3, 4);
        uint32_t target = function + i + 7 + (uint32_t)rel;
        uint32_t size = finder.tableSize(target);
        if (size >= 40 && size > best.second) best = {target, size};
    }
    return best;
}

// A constructor's first job is to call its parent's constructor, which stores the parent's table.
static void parents(const Image &img, const Finder &finder, Important &found, const Important::Table &child,
                    uint32_t constructor, const std::vector<std::string> &names) {
    uint32_t current = child.rva, limit = child.slots, fn = constructor;
    size_t next = 0;
    for (int depth = 0; depth < 8 && next < names.size(); depth++) {
        uint32_t avail = 0, parent = 0;
        const uint8_t *c = img.at(fn, &avail);
        std::pair<uint32_t, uint32_t> table;
        for (uint32_t i = 0; c && i + 5 <= std::min<uint32_t>(avail, 0x600) && !parent; i++) {
            if (c[i] != 0xE8 || finder.owner(fn + i) != fn) continue;
            int32_t rel;
            std::memcpy(&rel, c + i + 1, 4);
            uint32_t target = fn + i + 5 + (uint32_t)rel;
            if (target == fn || !finder.funcs.count(target)) continue;
            table = storedTable(img, finder, target);
            if (table.first && table.second <= limit) parent = target;
        }
        if (!parent) break;
        fn = parent;
        if (table.first == current) continue;  // a constructor that hands on to another of the same class
        current = table.first;
        limit = table.second;
        found.tables.push_back({names[next++], "parent constructor", table.first, table.second});
    }
    for (; next < names.size(); next++) found.missing.push_back(names[next] + " - parent constructor not found");
}

// The same for a table that was found without its constructor: look for the functions that store it. The destructor does
// too, and also goes on to the parent's, so either will do; the one that gets furthest is used.
static void parentsOf(const Image &img, const Finder &finder, Important &found, const std::string &child, const std::vector<std::string> &names) {
    const Important::Table *known = found.table(child);
    if (!known) return;
    const Important::Table table = *known;
    std::set<uint32_t> functions;
    for (uint32_t at : finder.pointingAt(table.rva)) functions.insert(finder.owner(at));
    Important best;
    for (uint32_t f : functions) {
        if (!f || storedTable(img, finder, f).first != table.rva) continue;
        Important tried;
        parents(img, finder, tried, table, f, names);
        if (tried.tables.size() > best.tables.size()) best = tried;
    }
    for (const Important::Table &t : best.tables)
        if (!found.table(t.name)) found.tables.push_back(t);
    for (size_t i = best.tables.size(); i < names.size(); i++) found.missing.push_back(names[i] + " - parent constructor not found");
}

Important findImportant(const Image &img, Finder &finder, const std::string &path, const Known &known) {
    struct Rule { std::string name, kind, data; Pattern pattern; std::vector<uint32_t> at; std::string near; int away = 0; bool anywhere = false; };
    Important found;
    std::vector<Rule> rules;
    std::ifstream in(path);
    std::string line;
    auto trim = [](std::string s) {
        size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    };
    while (std::getline(in, line)) {
        if (trim(line).empty() || trim(line)[0] == '#') continue;
        size_t one = line.find('|'), two = one == std::string::npos ? one : line.find('|', one + 1);
        if (two == std::string::npos) { found.missing.push_back(trim(line) + " - unreadable line"); continue; }
        Rule r;
        r.name = trim(line.substr(0, one));
        r.kind = trim(line.substr(one + 1, two - one - 1));
        r.data = trim(line.substr(two + 1));
        if (r.kind == "beside" || r.kind == "callee") {
            std::istringstream words(r.data);
            words >> r.near;
            if (r.kind == "beside") words >> r.away;
            std::getline(words, r.data);
            r.data = trim(r.data);
            if (r.data.compare(0, 3, "...") == 0) { r.anywhere = true; r.data = trim(r.data.substr(3)); }
        }
        if ((r.kind == "table" || r.kind == "func" || r.kind == "virtual" || r.kind == "beside" || r.kind == "callee" || r.kind == "field") && r.data.find('{') == std::string::npos && !Pattern::parse(r.data, r.pattern)) {
            found.missing.push_back(r.name + " - unreadable pattern");
            continue;
        }
        rules.push_back(r);
    }
    found.wanted = rules.size();

    std::vector<Pattern> patterns;
    for (Rule &r : rules) patterns.push_back(r.pattern);
    auto all = finder.matchAll(patterns, 8);
    for (size_t i = 0; i < rules.size(); i++) rules[i].at = all[i];

    auto miss = [&](const Rule &r, const std::string &why) { found.missing.push_back(r.name + " - " + why); };
    auto found_or_not = [&](const Rule &r) { miss(r, r.at.empty() ? "not found (the game changed here)" : "matches several places"); };

    // Several lines with one name are tried in turn; it is only missing when none of them fits.
    auto hasFunction = [&](const std::string &name) {
        return std::any_of(found.functions.begin(), found.functions.end(), [&](auto &f) { return f.name == name; });
    };

    auto fits = [&](const Pattern &p, uint32_t rva) {
        for (size_t i = 0; i < p.bytes.size(); i++)
            if (p.mask[i] && img.read<uint8_t>(rva + (uint32_t)i) != p.bytes[i]) return false;
        return true;
    };
    auto name = [&](const std::string &name, uint32_t rva, const char *how) {
        Func &f = finder.funcs[rva];
        f.name = name;
        f.how = how;
        found.functions.push_back({name, rva});
    };

    // functions first: a class can be picked out by a function it holds
    for (const Rule &r : rules)
        if (r.kind == "func") {
            if (hasFunction(r.name)) continue;
            if (r.at.size() != 1) { found_or_not(r); continue; }
            name(r.name, r.at[0], "signature");
        }

    for (const Rule &r : rules) {
        if (r.kind == "table") {
            if (r.at.size() != 1) { found_or_not(r); continue; }
            uint32_t at = r.at[0], target = at + 7 + img.read<uint32_t>(at + 3);
            uint32_t slots = finder.tableSize(target);
            if (slots < 4) { miss(r, "the match does not point at a function table"); continue; }
            found.tables.push_back({r.name, "pattern", target, slots});
            for (const Rule &p : rules)
                if (p.kind == "parents" && p.name == r.name) {
                    std::istringstream words(p.data);
                    std::vector<std::string> names;
                    for (std::string w; words >> w;) names.push_back(w);
                    parents(img, finder, found, found.tables.back(), finder.owner(at), names);
                }
        } else if (r.kind == "after") {   // a subclass whose table sits right behind its parent's
            const Important::Table *t = found.table(r.data);
            uint32_t target = t ? t->rva + 8 * t->slots : 0, slots = t ? finder.tableSize(target) : 0, same = 0;
            for (uint32_t i = 0; t && i < t->slots && i < slots; i++)
                same += finder.tableEntry(t->rva, i) == finder.tableEntry(target, i);
            if (!same) miss(r, "the table behind " + r.data + " shares nothing with it");
            else found.tables.push_back({r.name, "follows " + r.data, target, slots});
        } else if (r.kind == "holder") {
            uint32_t function = 0;
            for (auto &kv : finder.funcs)
                if (kv.second.name == r.data) function = kv.first;
            auto table = function ? finder.tableHolding(function) : std::pair<uint32_t, uint32_t>{0, 0};
            if (!table.first) miss(r, "no table holds " + r.data);
            else found.tables.push_back({r.name, "holds " + r.data, table.first, table.second});
        }
    }

    addKnownTables(finder, found, known);
    for (const Rule &r : rules)
        if (r.kind == "parents") {
            std::istringstream words(r.data);
            std::vector<std::string> names;
            for (std::string w; words >> w;) names.push_back(w);
            bool any = false;
            for (auto &n : names) any |= found.table(n) != nullptr;
            if (!any) parentsOf(img, finder, found, r.name, names);
        }

    for (const Rule &r : rules) {
        if (r.kind != "virtual" || hasFunction(r.name)) continue;
        const Important::Table *t = found.table(r.name.substr(0, r.name.find("::")));
        if (!t) { miss(r, "class table not found"); continue; }
        std::set<uint32_t> hits;
        for (uint32_t slot = 0; slot < t->slots; slot++) {
            uint32_t rva = finder.tableEntry(t->rva, slot);
            if (fits(r.pattern, rva)) hits.insert(rva);
        }
        if (hits.size() != 1) { miss(r, hits.empty() ? "no function of the class matches" : "several functions of the class match"); continue; }
        name(r.name, *hits.begin(), "signature");
    }

    for (const Rule &r : rules) {
        size_t dot = r.name.find('.');
        if ((r.kind != "field" && r.kind != "slot") || r.data.find('{') != std::string::npos) continue;
        std::string owner = r.name.substr(0, dot), name = dot == std::string::npos ? "" : r.name.substr(dot + 1);
        if (found.field(owner, name)) continue;
        if (r.kind == "field") {
            if (r.at.empty() || r.pattern.capture < 0) { found_or_not(r); continue; }
            std::set<uint32_t> values;
            for (uint32_t at : r.at) {
                uint32_t v = 0;
                for (int i = 0; i < r.pattern.captureLength && i < 4; i++)
                    v |= (uint32_t)img.read<uint8_t>(at + r.pattern.capture + i) << (8 * i);
                values.insert(v);
            }
            if (values.size() != 1) { miss(r, "the matches disagree"); continue; }
            found.fields.push_back({owner, name, "read from code", *values.begin()});
        } else {
            const Important::Table *t = found.table(owner);
            uint32_t slot = (uint32_t)std::strtoul(r.data.c_str(), nullptr, 10), offset = 0;
            if (!t || slot >= t->slots) { miss(r, "class table not found"); continue; }
            if (!firstLoad(img, finder.tableEntry(t->rva, slot), offset)) { miss(r, "that slot no longer reads a field"); continue; }
            found.fields.push_back({owner, name, "slot " + r.data, offset});
        }
    }

    for (const Rule &r : rules) {
        if (r.kind != "component") continue;
        Important::Component c{r.data, componentKey(r.data), 0};
        Pattern p;
        for (int i = 0; i < 4; i++) {
            p.bytes.push_back((uint8_t)(c.key >> (8 * i)));
            p.mask.push_back(1);
        }
        c.uses = finder.matches(p, 1000000).size();
        if (!c.uses) miss(r, "the game's code never uses this key");
        else found.components.push_back(c);
    }

    addKnownNames(img, finder, found, known);

    // patterns with a value in them that is known by now: "48 8B B1 {MinecraftGame.clientInstances}"
    for (const Rule &r : rules) {
        size_t dot = r.name.find('.');
        if (r.kind != "field" || r.data.find('{') == std::string::npos || dot == std::string::npos) continue;
        if (found.field(r.name.substr(0, dot), r.name.substr(dot + 1))) continue;
        std::string text = r.data, rest, needs;
        for (size_t open; (open = text.find('{')) != std::string::npos && needs.empty();) {
            size_t close = text.find('}', open);
            std::string what = text.substr(open + 1, close == std::string::npos ? close : close - open - 1);
            bool small = what.size() > 2 && what.compare(what.size() - 2, 2, ":1") == 0;
            if (small) what.resize(what.size() - 2);
            const Important::Field *f = found.field(what.substr(0, what.find('.')), what.substr(what.find('.') + 1));
            if (!f || close == std::string::npos || (small && f->offset > 127)) { needs = what; break; }
            char bytes[16];
            std::snprintf(bytes, sizeof(bytes), small ? "%02X" : "%02X %02X %02X %02X", f->offset & 255, f->offset >> 8 & 255, f->offset >> 16 & 255, f->offset >> 24);
            text.replace(open, close - open + 1, bytes);
        }
        if (!needs.empty()) { miss(r, "needs " + needs); continue; }
        if (size_t gap = text.find("..."); gap != std::string::npos) { rest = text.substr(gap + 3); text = text.substr(0, gap); }
        Pattern p, q;
        if (!Pattern::parse(text, p) || !(rest.empty() || Pattern::parse(rest, q)) || (rest.empty() ? p : q).capture < 0) { miss(r, "unreadable pattern"); continue; }
        std::map<uint32_t, int> votes;
        int all = 0;
        for (uint32_t at : finder.matches(p, 64)) {
            const Pattern &c = rest.empty() ? p : q;
            if (!rest.empty()) {                                          // the second part follows within 128 bytes
                uint32_t from = at + (uint32_t)p.bytes.size(), n = 0;
                auto fits = [&](uint32_t to) {
                    for (size_t i = 0; i < q.bytes.size(); i++)
                        if (q.mask[i] && img.read<uint8_t>(to + (uint32_t)i) != q.bytes[i]) return false;
                    return true;
                };
                while (n < 128 && !fits(from + n)) n++;
                if (n == 128) continue;
                at = from + n;
            }
            uint32_t v = 0;
            for (int i = 0; i < c.captureLength && i < 4; i++) v |= (uint32_t)img.read<uint8_t>(at + c.capture + i) << (8 * i);
            votes[v]++;
            all++;
        }
        auto best = std::max_element(votes.begin(), votes.end(), [](auto &a, auto &b) { return a.second < b.second; });
        if (votes.empty() || best->second * 2 <= all) { miss(r, votes.empty() ? "not found (the game changed here)" : "the matches disagree"); continue; }
        if (best->second < all) found.notes.push_back(r.name + " - " + std::to_string(best->second) + " of " + std::to_string(all) + " places in the code say +" + hex(best->first) + ", which is used");
        found.fields.push_back({r.name.substr(0, dot), r.name.substr(dot + 1), "read from code", best->first});
    }

    // functions known by their place in the class: so many slots from another one, or the slot code calls
    for (const Rule &r : rules) {
        if ((r.kind != "beside" && r.kind != "called" && r.kind != "callee") || hasFunction(r.name)) continue;
        if (r.kind == "callee") {
            uint32_t from = 0, avail = 0;
            for (const Important::Function &f : found.functions)
                if (f.name == r.near) from = f.rva;
            const uint8_t *c = from ? img.at(from, &avail) : nullptr;
            std::set<uint32_t> hits;
            for (uint32_t i = 0; c && i + 5 <= std::min<uint32_t>(avail, 0x3000); i++) {
                if (c[i] != 0xE8 || finder.owner(from + i) != from) continue;
                int32_t rel;
                std::memcpy(&rel, c + i + 1, 4);
                uint32_t target = from + i + 5 + (uint32_t)rel;
                if (finder.funcs.count(target) && fits(r.pattern, target)) hits.insert(target);
            }
            if (hits.size() == 1) name(r.name, *hits.begin(), "called by a known function");
            else miss(r, !from ? "needs " + r.near : r.near + (hits.empty() ? " calls nothing like it" : " calls several like it"));
            continue;
        }
        const Important::Table *t = found.table(r.name.substr(0, r.name.find("::")));
        if (!t) { miss(r, "class table not found"); continue; }
        uint32_t slot = t->slots;
        if (r.kind == "called") {
            if (const Important::Field *f = found.field(r.data.substr(0, r.data.find('.')), r.data.substr(r.data.find('.') + 1))) slot = f->offset / 8;
        } else
            for (const Important::Function &f : found.functions)
                for (uint32_t i = 0; f.name == r.near && i < t->slots && slot == t->slots; i++)
                    if (finder.tableEntry(t->rva, i) == f.rva) slot = i + r.away;
        if (slot >= t->slots) { miss(r, "needs " + (r.kind == "called" ? r.data : r.near)); continue; }
        uint32_t rva = finder.tableEntry(t->rva, slot), last = 0;
        auto f = finder.funcs.find(rva);
        if (r.anywhere && f != finder.funcs.end() && f->second.end > rva + r.pattern.bytes.size())
            last = f->second.end - rva - (uint32_t)r.pattern.bytes.size();
        bool same = false;
        for (uint32_t from = 0; from <= last && !same; from++) same = fits(r.pattern, rva + from);
        if (!same) { miss(r, "the function in slot " + std::to_string(slot) + " does something else"); continue; }
        name(r.name, rva, "its place in the class");
    }

    std::set<std::string> told;
    found.missing.erase(std::remove_if(found.missing.begin(), found.missing.end(), [&](const std::string &m) {
        std::string name = m.substr(0, m.find(" - "));
        size_t dot = name.find('.');
        bool have = hasFunction(name) || found.table(name) || (dot != std::string::npos && found.field(name.substr(0, dot), name.substr(dot + 1)));
        return have || !told.insert(name).second;
    }), found.missing.end());

    // a function's place in its class's table is how code calls it
    for (const Important::Function &f : found.functions) {
        const Important::Table *t = found.table(f.name.substr(0, f.name.find("::")));
        if (!t) continue;
        for (uint32_t i = 0; i < t->slots; i++)
            if (finder.tableEntry(t->rva, i) == f.rva) {
                found.slots.push_back({f.name, i});
                break;
            }
    }

    // name the virtual functions, parents first so inherited ones carry the parent's name
    std::vector<const Important::Table *> order;
    for (const char *n : {"Actor", "Mob", "Player", "LocalPlayer", "GameMode"})
        if (const Important::Table *t = found.table(n)) order.push_back(t);
    for (const Important::Table &t : found.tables)
        if (t.name != "Actor" && t.name != "Mob" && t.name != "Player" && t.name != "LocalPlayer" && t.name != "GameMode") order.push_back(&t);
    for (const Important::Table *t : order)
        for (uint32_t slot = 0; slot < t->slots; slot++) {
            auto it = finder.funcs.find(finder.tableEntry(t->rva, slot));
            if (it == finder.funcs.end() || !it->second.name.empty() || !tiny(img, it->first).empty()) continue;
            it->second.name = t->name + "::vf" + std::to_string(slot);
            it->second.how = "class table";
        }
    return found;
}

static std::string identifier(const std::string &name) {
    std::string out;
    for (char c : name)
        if (std::isalnum((unsigned char)c)) out += c;
        else if (out.empty() || out.back() != '_') out += '_';
    return out;
}

static void writeSdk(const Important &found, const std::filesystem::path &out) {
    std::ofstream h(out / "sdk.hpp", std::ios::binary);
    h << "// Made by yorune-decompile from the installed game. Addresses are offsets from Minecraft.Windows.exe.\n"
         "// Run the tool again after a game update.\n#pragma once\n#include <cstddef>\n#include <cstdint>\n\n"
         "namespace sdk {\n\nnamespace table {  // virtual function tables\n";
    for (auto &t : found.tables)
        h << "    constexpr uintptr_t " << identifier(t.name) << " = " << hex(t.rva) << ";  // " << t.slots << " functions\n";
    h << "}\n\nnamespace function {\n";
    for (auto &f : found.functions) h << "    constexpr uintptr_t " << identifier(f.name) << " = " << hex(f.rva) << ";\n";
    h << "}\n\n";
    std::vector<std::string> owners;
    for (auto &f : found.fields)
        if (std::find(owners.begin(), owners.end(), f.owner) == owners.end()) owners.push_back(f.owner);
    for (auto &owner : owners) {
        h << "namespace " << owner << " {  // field offsets\n";
        for (auto &f : found.fields)
            if (f.owner == owner) h << "    constexpr size_t " << identifier(f.name) << " = " << hex(f.offset) << ";" << (f.about.empty() ? "" : "  // " + f.about) << "\n";
        h << "}\n";
    }
    h << "namespace slot {  // position in the class's virtual function table\n";
    for (auto &s : found.slots) h << "    constexpr size_t " << identifier(s.name) << " = " << s.index << ";\n";
    h << "}\nnamespace component {  // registry keys\n";
    for (auto &c : found.components) h << "    constexpr uint32_t " << identifier(c.name) << " = " << hex(c.key) << ";\n";
    h << "}\n";
    if (found.field("MinecraftGame", "clientInstances") && found.field("MapNode", "clientInstance") &&
        found.field("ClientInstance", "getLocalPlayerSlotOffset")) {
        h << R"(
// ---- getting the local player -----------------------------------------------------------------
// minecraftGame is `this` in MinecraftGame::onTick. Both functions return null when there is none.
inline void *clientInstance(void *minecraftGame) {
    // a std::map of the screens' clients: its head node's first link is the first entry
    char *head = *reinterpret_cast<char **>(static_cast<char *>(minecraftGame) + MinecraftGame::clientInstances);
    char *first = *reinterpret_cast<char **>(head);
    return first == head ? nullptr : *reinterpret_cast<void **>(first + MapNode::clientInstance);
}
inline void *localPlayer(void *client) {
    if (!client) return nullptr;
    void **table = *reinterpret_cast<void ***>(client);
    auto get = reinterpret_cast<void *(*)(void *)>(table[ClientInstance::getLocalPlayerSlotOffset / sizeof(void *)]);
    return get(client);
}
)";
    }
    if (found.field("Actor", "stateVector") && found.field("Actor", "aabbShape")) {
        h << R"(
struct Vec3 { float x, y, z; };
struct StateVector { Vec3 position; Vec3 previous; Vec3 velocity; };  // what getPosition and setVelocity touch
struct AABBShape { Vec3 lower, upper; };
inline StateVector *stateVector(void *actor) { return *reinterpret_cast<StateVector **>(static_cast<char *>(actor) + Actor::stateVector); }
inline AABBShape *aabb(void *actor) { return *reinterpret_cast<AABBShape **>(static_cast<char *>(actor) + Actor::aabbShape); }
)";
    }
    if (found.field("Actor", "registry") && found.field("Actor", "entityId") && found.component("ActorOwnerComponent") &&
        found.component("ActorTypeComponent")) {
        h << R"(
// ---- every actor in the world ------------------------------------------------------------------
// The registry is an EnTT one; this is its layout as the game has it (the same the client walks).
namespace entt {
inline char *read(const void *at) { return *static_cast<char *const *>(at); }
inline uint32_t read32(const void *at) { return *static_cast<const uint32_t *>(at); }
// the storage of one component kind, or null
inline char *pool(char *registry, uint32_t key) {
    char *buckets = read(registry + 0x48), *bucketsEnd = read(registry + 0x50), *nodes = read(registry + 0x68);
    size_t count = static_cast<size_t>(bucketsEnd - buckets) / 8;
    if (!count) return nullptr;
    uint64_t i = *reinterpret_cast<uint64_t *>(buckets + 8 * (key & (count - 1)));
    for (int guard = 0; guard < 64 && i != ~0ull; guard++) {
        char *node = nodes + 32 * i;
        if (read32(node + 8) == key) return read(node + 0x10);
        i = *reinterpret_cast<uint64_t *>(node);
    }
    return nullptr;
}
// this entity's component in a storage, or null
inline char *get(char *storage, uint32_t entity, size_t stride) {
    if (!storage) return nullptr;
    char *pages = read(storage + 8), *pagesEnd = read(storage + 0x10);
    size_t page = (entity & 0x3FFFF) >> 11;
    if (page >= static_cast<size_t>(pagesEnd - pages) / 8 || !read(pages + 8 * page)) return nullptr;
    uint32_t dense = read32(read(pages + 8 * page) + 4 * (entity & 0x7FF));
    if (((entity & 0xFFFC0000) ^ dense) > 0x3FFFE) return nullptr;
    return read(read(storage + 0x50) + 8 * ((dense & 0x3FFFF) >> 7)) + (dense & 0x7F) * stride;
}
}  // namespace entt

inline char *registryOf(void *actor) { return entt::read(static_cast<char *>(actor) + Actor::registry); }
inline uint32_t entityOf(void *actor) { return entt::read32(static_cast<char *>(actor) + Actor::entityId); }

// Calls use(actor) for every actor in the same world as `actor`, itself included.
template <class Use> void forEachActor(void *actor, Use use) {
    char *storage = entt::pool(registryOf(actor), component::ActorOwnerComponent);
    if (!storage) return;
    char *entity = entt::read(storage + 0x20), *end = entt::read(storage + 0x28);
    for (; entity < end; entity += 4) {
        uint32_t id = entt::read32(entity);
        if (id >= 0xFFFC0000) continue;   // a freed place
        if (char *owner = entt::get(storage, id, 8))
            if (void *other = entt::read(owner)) use(other);
    }
}

constexpr int PLAYER_TYPE = 319;
inline int actorType(void *actor) {
    char *type = entt::get(entt::pool(registryOf(actor), component::ActorTypeComponent), entityOf(actor), 4);
    return type ? static_cast<int>(entt::read32(type)) : 0;
}
inline bool isPlayer(void *actor) { return actorType(actor) == PLAYER_TYPE; }
)";
    }
    if (found.field("Player", "gameMode") && found.field("Actor", "stateVector") && found.slot("GameMode::attack") &&
        found.slot("LocalPlayer::swing")) {
        h << R"(
// ---- attacking ---------------------------------------------------------------------------------
// Call this on the game's own thread (from a hook). It swings, then attacks, as the client's Killaura does.
inline void attack(void *localPlayer, void *target) {
    void **playerTable = *static_cast<void ***>(localPlayer);
    reinterpret_cast<void (*)(void *, uint8_t, uint64_t)>(playerTable[slot::LocalPlayer_swing])(localPlayer, 4, 0);
    void *gameMode = *reinterpret_cast<void **>(static_cast<char *>(localPlayer) + Player::gameMode);
    void **modeTable = *static_cast<void ***>(gameMode);
    reinterpret_cast<bool (*)(void *, void *, const Vec3 *)>(modeTable[slot::GameMode_attack])(gameMode, target,
                                                                                             &stateVector(target)->position);
}
)";
    }
    h << "\n}  // namespace sdk\n";
}

void writeImportant(const Image &img, const Finder &finder, const Important &found, const std::filesystem::path &out) {
    std::filesystem::create_directories(out / "classes");
    std::ofstream f(out / "important.txt", std::ios::binary);
    f << "CLASSES (virtual function tables; every function of each is listed in classes\\)\n";
    for (auto &t : found.tables) {
        char b[160];
        std::snprintf(b, sizeof(b), "  %-16s %-12s %4u functions   found by %s\n", t.name.c_str(), hex(img.base + t.rva).c_str(), t.slots,
                      t.how.c_str());
        f << b;
    }
    f << "\nFUNCTIONS\n";
    for (auto &fn : found.functions) {
        const Important::Slot *s = found.slot(fn.name);
        f << "  " << hex(img.base + fn.rva) << "  " << fn.name;
        if (s) f << "   (slot " << s->index << " of its class)";
        f << "\n";
    }
    if (!found.components.empty()) {
        f << "\nREGISTRY COMPONENTS (key = hash of the name)\n";
        for (auto &c : found.components)
            f << "  " << hex(c.key) << "  " << c.name << "   used " << c.uses << " times in the game's code\n";
    }
    f << "\nFIELDS (offset inside the object)\n";
    for (auto &x : found.fields) {
        char b[160];
        std::snprintf(b, sizeof(b), "  %-44s +%-7s %-16s", (x.owner + "." + x.name).c_str(), hex(x.offset).c_str(), x.how.c_str());
        f << b << x.about << "\n";
    }
    if (!found.notes.empty()) {
        f << "\nNOTES\n";
        for (auto &m : found.notes) f << "  " << m << "\n";
    }
    if (!found.missing.empty()) {
        f << "\nMISSING\n";
        for (auto &m : found.missing) f << "  " << m << "\n";
    }

    for (auto &t : found.tables) {
        std::ofstream c(out / "classes" / (t.name + ".txt"), std::ios::binary);
        c << "# " << t.name << ": table " << hex(img.base + t.rva) << ", " << t.slots << " virtual functions\n"
          << "# slot  offset  address      name, or what a one-line function does\n";
        for (uint32_t slot = 0; slot < t.slots; slot++) {
            uint32_t rva = finder.tableEntry(t.rva, slot);
            std::string what = tiny(img, rva), name = finder.nameOf(rva);
            auto it = finder.funcs.find(rva);
            bool named = it != finder.funcs.end() && !it->second.name.empty();
            char b[96];
            std::snprintf(b, sizeof(b), "%5u  +%-6s %-12s ", slot, hex(slot * 8).c_str(), hex(img.base + rva).c_str());
            c << b << (what.empty() ? name : (named ? name + "  -  " + what : what)) << "\n";
        }
    }
    writeSdk(found, out);
}
