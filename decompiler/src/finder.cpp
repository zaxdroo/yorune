#include "finder.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>

bool Pattern::parse(const std::string &text, Pattern &out) {
    out.bytes.clear();
    out.mask.clear();
    out.capture = -1;
    out.captureLength = 0;
    std::istringstream in(text);
    std::string tok;
    while (in >> tok) {
        bool closes = false;
        if (!tok.empty() && tok.front() == '[') { out.capture = (int)out.bytes.size(); tok.erase(0, 1); }
        if (!tok.empty() && tok.back() == ']') { closes = true; tok.pop_back(); }
        if (closes && out.capture >= 0) out.captureLength = (int)out.bytes.size() + 1 - out.capture;
        if (tok == "?" || tok == "??") {
            out.bytes.push_back(0);
            out.mask.push_back(0);
            continue;
        }
        if (tok.size() != 2 || !std::isxdigit((unsigned char)tok[0]) || !std::isxdigit((unsigned char)tok[1])) return false;
        out.bytes.push_back((uint8_t)std::stoul(tok, nullptr, 16));
        out.mask.push_back(1);
    }
    return !out.bytes.empty() && out.mask[0];
}

std::string Pattern::str() const {
    std::string s;
    char b[4];
    for (size_t i = 0; i < bytes.size(); i++) {
        if (mask[i]) std::snprintf(b, sizeof(b), "%02X", bytes[i]);
        else std::snprintf(b, sizeof(b), "?");
        s += (i ? " " : "") + std::string(b);
    }
    return s;
}

std::vector<uint32_t> Finder::matches(const Pattern &p, size_t limit) const {
    std::vector<uint32_t> out;
    for (const Section &s : img.sections) {
        if (!s.code()) continue;
        uint32_t avail = 0;
        const uint8_t *start = img.at(s.rva, &avail);
        if (!start || avail < p.bytes.size()) continue;
        const uint8_t *last = start + avail - p.bytes.size();
        for (const uint8_t *c = start; c <= last && out.size() < limit; c++) {
            c = (const uint8_t *)std::memchr(c, p.bytes[0], last - c + 1);
            if (!c) break;
            size_t i = 1;
            while (i < p.bytes.size() && (!p.mask[i] || c[i] == p.bytes[i])) i++;
            if (i == p.bytes.size()) out.push_back(s.rva + (uint32_t)(c - start));
        }
    }
    return out;
}

std::vector<uint32_t> Finder::pointingAt(uint32_t rva) const {
    std::vector<uint32_t> out;
    for (const Section &s : img.sections) {
        if (!s.code()) continue;
        uint32_t avail = 0;
        const uint8_t *code = img.at(s.rva, &avail);
        for (uint32_t i = 0; code && i + 7 <= avail; i++) {
            if (code[i + 1] != 0x8D || (code[i] != 0x48 && code[i] != 0x4C) || (code[i + 2] & 0xC7) != 0x05) continue;
            int32_t rel;
            std::memcpy(&rel, code + i + 3, 4);
            if (s.rva + i + 7 + (uint32_t)rel == rva) out.push_back(s.rva + i);
        }
    }
    return out;
}

std::vector<std::vector<uint32_t>> Finder::matchAll(const std::vector<Pattern> &patterns, size_t limit) const {
    std::vector<std::vector<uint32_t>> out(patterns.size());
    // which patterns can start with each pair of bytes
    std::vector<std::vector<uint16_t>> start(0x10000);
    for (size_t n = 0; n < patterns.size(); n++) {
        const Pattern &p = patterns[n];
        if (p.bytes.empty()) continue;
        bool fixed = p.bytes.size() > 1 && p.mask[1];
        for (int second = 0; second < 256; second++)
            if (!fixed || second == p.bytes[1]) start[p.bytes[0] | (second << 8)].push_back((uint16_t)n);
    }
    for (const Section &s : img.sections) {
        if (!s.code()) continue;
        uint32_t avail = 0;
        const uint8_t *code = img.at(s.rva, &avail);
        if (!code) continue;
        for (uint32_t at = 0; at + 1 < avail; at++)
            for (uint16_t n : start[code[at] | (code[at + 1] << 8)]) {
                const Pattern &p = patterns[n];
                if (out[n].size() >= limit || p.bytes.size() > avail - at) continue;
                size_t i = 1;
                while (i < p.bytes.size() && (!p.mask[i] || code[at + i] == p.bytes[i])) i++;
                if (i == p.bytes.size()) out[n].push_back(s.rva + at);
            }
    }
    return out;
}

// ---- where functions are -----------------------------------------------------------------------

// Every x64 function that touches the stack must have a record here, so these starts are exact.
// Large functions are split into several records; "chained" ones point back to the first.
void Finder::unwindTable() {
    uint32_t dir = img.dirRva(3), count = img.dirSize(3) / 12;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t begin = img.read<uint32_t>(dir + 12 * i), end = img.read<uint32_t>(dir + 12 * i + 4);
        uint32_t info = img.read<uint32_t>(dir + 12 * i + 8);
        if (!begin || end <= begin || !img.isCode(begin)) continue;
        uint32_t first = begin, firstEnd = end;
        for (int depth = 0; depth < 32; depth++) {
            if (info & 1) {  // points at another record instead of unwind data
                uint32_t other = info & ~1u;
                first = img.read<uint32_t>(other);
                firstEnd = img.read<uint32_t>(other + 4);
                info = img.read<uint32_t>(other + 8);
                continue;
            }
            if (!((img.read<uint8_t>(info) >> 3) & 4)) break;
            uint32_t codes = img.read<uint8_t>(info + 2);
            uint32_t chain = info + 4 + 2 * ((codes + 1) & ~1u);
            first = img.read<uint32_t>(chain);
            firstEnd = img.read<uint32_t>(chain + 4);
            info = img.read<uint32_t>(chain + 8);
        }
        ranges.push_back({begin, end, first});
        Func &f = funcs[first];
        f.end = firstEnd;
        f.bytes += end - begin;
    }
    std::sort(ranges.begin(), ranges.end(), [](const Range &a, const Range &b) { return a.begin < b.begin; });
}

uint32_t Finder::owner(uint32_t rva) const {
    auto it = std::upper_bound(ranges.begin(), ranges.end(), rva, [](uint32_t v, const Range &r) { return v < r.begin; });
    if (it != ranges.begin() && rva < (it - 1)->end) return (it - 1)->owner;
    auto leaf = funcs.upper_bound(rva);  // a leaf function has no record: it runs up to its padding
    if (leaf == funcs.begin()) return 0;
    --leaf;
    if (leaf->second.bytes || rva - leaf->first > 0x400) return 0;
    for (uint32_t a = leaf->first; a < rva; a++)
        if (img.read<uint8_t>(a) == 0xCC) return 0;
    return leaf->first;
}

// The compiler starts functions on 16-byte lines, after padding, a return or a jump.
bool Finder::looksLikeStart(uint32_t rva) const {
    if ((rva & 15) || !img.isCode(rva)) return false;
    auto it = std::upper_bound(ranges.begin(), ranges.end(), rva, [](uint32_t v, const Range &r) { return v < r.begin; });
    if (it != ranges.begin() && rva < (it - 1)->end) return false;
    uint8_t before = img.read<uint8_t>(rva - 1), first = img.read<uint8_t>(rva);
    if (first == 0xCC || first == 0x00) return false;
    return before == 0xCC || before == 0xC3 || img.read<uint8_t>(rva - 5) == 0xE9 ||
           (it != ranges.begin() && (it - 1)->end == rva);
}

void Finder::addLeaf(uint32_t rva, const char *how) {
    if (funcs.count(rva) || !looksLikeStart(rva)) return;
    funcs[rva].how = how;
}

// Functions without a record are found by whoever points at them: tables of addresses and direct calls.
void Finder::pointersAndCalls() {
    uint32_t dir = img.dirRva(5), end = dir + img.dirSize(5);
    while (dir + 8 <= end) {  // the relocation list names every absolute address in the file
        uint32_t page = img.read<uint32_t>(dir), bytes = img.read<uint32_t>(dir + 4);
        if (bytes < 8) break;
        for (uint32_t o = 8; o + 2 <= bytes; o += 2) {
            uint16_t e = img.read<uint16_t>(dir + o);
            if ((e >> 12) != 10) continue;
            uint32_t where = page + (e & 0xFFF);
            uint64_t value = img.read<uint64_t>(where);
            if (value < img.base || value - img.base >= img.size) continue;
            uint32_t target = (uint32_t)(value - img.base);
            if (!img.isCode(target) || img.isCode(where)) continue;
            addLeaf(target, "pointer");
            if (funcs.count(target)) pointers.push_back({where, target});
        }
        dir += bytes;
    }
    // runs of neighbouring function pointers are virtual tables
    std::sort(pointers.begin(), pointers.end());
    for (size_t i = 0; i < pointers.size();) {
        size_t j = i + 1;
        while (j < pointers.size() && pointers[j].first == pointers[j - 1].first + 8) j++;
        if (j - i >= 3)
            for (size_t k = i; k < j; k++) {
                Func &f = funcs[pointers[k].second];
                if (f.slot < 0) { f.vtable = pointers[i].first; f.slot = (int)(k - i); }
            }
        i = j;
    }

    // direct calls: new leaf functions, how often each is called, and which never come back
    std::unordered_map<uint32_t, std::pair<uint32_t, uint32_t>> after;  // target -> (calls, followed by padding)
    for (const Range &r : ranges) {
        uint32_t avail = 0;
        const uint8_t *code = img.at(r.begin, &avail);
        if (!code) continue;
        uint32_t len = std::min(r.end - r.begin, avail);
        for (uint32_t i = 0; i + 5 <= len; i++) {
            if (code[i] != 0xE8) continue;
            int32_t rel;
            std::memcpy(&rel, code + i + 1, 4);
            uint32_t target = r.begin + i + 5 + (uint32_t)rel;
            if (target >= img.size) continue;
            if (!funcs.count(target)) addLeaf(target, "call");
            if (!funcs.count(target)) continue;
            auto &n = after[target];
            n.first++;
            if (r.begin + i + 5 < img.size && img.read<uint8_t>(r.begin + i + 5) == 0xCC) n.second++;
            i += 4;
        }
    }
    for (auto &kv : after) {
        Func &f = funcs[kv.first];
        f.callers = kv.second.first;
        // the compiler puts a breakpoint after a call it knows will not return
        if (kv.second.second >= 2 && kv.second.second * 10 >= kv.second.first * 9) f.noreturn = true;
    }
}

// Tables lie back to back; a new one begins wherever code does "lea reg,[that place]".
void Finder::findTableStarts() {
    for (const Section &s : img.sections) {
        if (!s.code()) continue;
        uint32_t avail = 0;
        const uint8_t *c = img.at(s.rva, &avail);
        for (uint32_t i = 0; c && i + 7 <= avail; i++) {
            if ((c[i] != 0x48 && c[i] != 0x4C) || c[i + 1] != 0x8D || (c[i + 2] & 0xC7) != 0x05) continue;
            int32_t rel;
            std::memcpy(&rel, c + i + 3, 4);
            uint32_t target = s.rva + i + 7 + (uint32_t)rel;
            auto it = std::lower_bound(pointers.begin(), pointers.end(), std::make_pair(target, 0u));
            if (it != pointers.end() && it->first == target) tableStarts.insert(target);
        }
    }
}

void Finder::importTable() {
    uint32_t dir = img.dirRva(1);
    for (; dir; dir += 20) {
        uint32_t names = img.read<uint32_t>(dir), dll = img.read<uint32_t>(dir + 12), slots = img.read<uint32_t>(dir + 16);
        if (!dll || !slots) break;
        if (!names) names = slots;
        for (uint32_t i = 0;; i += 8) {
            uint64_t v = img.read<uint64_t>(names + i);
            if (!v) break;
            std::string n = (v >> 63) ? "ordinal_" + std::to_string(v & 0xFFFF) : textAt((uint32_t)v + 2);
            if (n.empty()) continue;
            for (char &c : n)
                if (!std::isalnum((unsigned char)c) && c != '_') c = '_';
            imports[slots + i] = n;
        }
    }
    static const char *never[] = {"_CxxThrowException", "abort", "exit", "_exit", "ExitProcess", "ExitThread",
                                  "terminate", "_invalid_parameter_noinfo_noreturn", "__std_terminate"};
    // a function that is only "jmp [import]" is that import
    for (auto &kv : funcs) {
        uint32_t a = kv.first;
        if (img.read<uint8_t>(a) == 0x48 && img.read<uint8_t>(a + 1) == 0xFF) a++;
        if (img.read<uint8_t>(a) != 0xFF || img.read<uint8_t>(a + 1) != 0x25) continue;
        auto it = imports.find(a + 6 + img.read<uint32_t>(a + 2));
        if (it == imports.end()) continue;
        kv.second.name = it->second;
        kv.second.how = "import";
        for (const char *n : never)
            if (it->second == n) kv.second.noreturn = true;
    }
}

// Compiler helpers that the decompiler has to know about to get the stack right.
void Finder::helpers() {
    struct Known { const char *name, *pattern; };
    static const Known known[] = {
        {"__chkstk", "48 83 EC 10 4C 89 14 24 4C 89 5C 24 08 4D 33 DB 4C 8D 54 24 18 4C 2B D0"},
        {"__security_check_cookie", "48 3B 0D ? ? ? ? ? ? 48 C1 C1 10 66 F7 C1 FF FF"},
    };
    for (const Known &k : known) {
        Pattern p;
        Pattern::parse(k.pattern, p);
        std::vector<uint32_t> at = matches(p, 2);
        if (at.size() != 1) continue;
        Func &f = funcs[at[0]];
        f.name = k.name;
        f.how = "compiler helper";
        f.noreturn = false;
        if (std::string(k.name) == "__chkstk") chkstk = at[0];
    }
}

uint32_t Finder::tableSize(uint32_t rva) const {
    auto it = std::lower_bound(pointers.begin(), pointers.end(), std::make_pair(rva, 0u));
    uint32_t n = 0;
    while (it != pointers.end() && it->first == rva + 8 * n && (!n || !tableStarts.count(it->first))) { n++; ++it; }
    return n;
}

uint32_t Finder::tableEntry(uint32_t rva, uint32_t slot) const {
    return (uint32_t)(img.read<uint64_t>(rva + 8 * slot) - img.base);
}

std::pair<uint32_t, uint32_t> Finder::tableHolding(uint32_t function) const {
    std::pair<uint32_t, uint32_t> best{0, 0};
    for (size_t i = 0; i < pointers.size();) {
        size_t j = i + 1;
        bool holds = pointers[i].second == function;
        while (j < pointers.size() && pointers[j].first == pointers[j - 1].first + 8 && !tableStarts.count(pointers[j].first))
            holds |= pointers[j++].second == function;
        if (holds && j - i > best.second) best = {pointers[i].first, (uint32_t)(j - i)};
        i = j;
    }
    return best;
}

std::vector<uint32_t> Finder::tablesOf(uint32_t size) const {
    std::vector<uint32_t> out;
    size_t run = 0;   // where the unbroken row of pointers began
    for (size_t i = 0; i <= pointers.size(); i++) {
        if (i < pointers.size() && i > run && pointers[i].first == pointers[i - 1].first + 8) continue;
        for (size_t k = run; k < i && i - k >= size; k++)
            if (k == run || tableStarts.count(pointers[k].first)) out.push_back(pointers[k].first);
        run = i;
    }
    return out;
}

uint32_t Finder::timesListed(uint32_t function) const {
    if (listed.empty())
        for (auto &p : pointers) listed[p.second]++;
    auto it = listed.find(function);
    return it == listed.end() ? 0 : it->second;
}

std::vector<std::pair<uint32_t, uint32_t>> Finder::placesOf(uint32_t function) const {
    std::vector<std::pair<uint32_t, uint32_t>> out;
    size_t start = 0;
    for (size_t i = 0; i < pointers.size(); i++) {
        if (i && (pointers[i].first != pointers[i - 1].first + 8 || tableStarts.count(pointers[i].first))) start = i;
        if (pointers[i].second == function) out.push_back({pointers[start].first, (uint32_t)(i - start)});
    }
    return out;
}

// ---- texts --------------------------------------------------------------------------------------

std::string Finder::textAt(uint32_t rva) const {
    uint32_t avail = 0;
    const uint8_t *p = img.at(rva, &avail);
    if (!p) return "";
    uint32_t n = 0;
    while (n < avail && n < 200 && ((p[n] >= 0x20 && p[n] < 0x7F) || p[n] == '\t' || p[n] == '\n' || p[n] == '\r')) n++;
    if (n < 3 || n >= avail || p[n] != 0) return "";
    return std::string((const char *)p, n);
}

// "lea reg, [rip + x]" pointing into read-only data is how code takes the address of a text.
template <class F> void Finder::eachStringRef(uint32_t begin, uint32_t end, F use) const {
    uint32_t avail = 0;
    const uint8_t *code = img.at(begin, &avail);
    if (!code) return;
    uint32_t len = std::min(end - begin, avail);
    for (uint32_t i = 0; i + 7 <= len; i++) {
        if ((code[i] != 0x48 && code[i] != 0x4C) || code[i + 1] != 0x8D || (code[i + 2] & 0xC7) != 0x05) continue;
        int32_t rel;
        std::memcpy(&rel, code + i + 3, 4);
        uint32_t target = begin + i + 7 + (uint32_t)rel;
        const Section *s = target < img.size ? img.section(target) : nullptr;
        if (!s || s->code() || s->writable()) continue;
        if (img.read<uint8_t>(target - 1) != 0) continue;  // the middle of a longer text, or not text at all
        std::string text = textAt(target);
        if (!text.empty()) use(target, text);
    }
}

std::vector<std::pair<uint32_t, std::string>> Finder::stringsIn(uint32_t function) const {
    std::vector<std::pair<uint32_t, std::string>> out;
    std::set<uint32_t> seen;
    auto add = [&](uint32_t at, const std::string &s) { if (seen.insert(at).second) out.push_back({at, s}); };
    bool recorded = false;
    for (const Range &r : ranges)
        if (r.owner == function) { eachStringRef(r.begin, r.end, add); recorded = true; }
    if (!recorded) eachStringRef(function, function + 0x200, add);
    return out;
}

std::map<uint32_t, std::vector<std::string>> Finder::searchStrings(const std::string &needle) const {
    auto lower = [](std::string s) { for (char &c : s) c = (char)std::tolower((unsigned char)c); return s; };
    std::string want = lower(needle);
    std::map<uint32_t, std::vector<std::string>> out;
    for (const Range &r : ranges)
        eachStringRef(r.begin, r.end, [&](uint32_t, const std::string &s) {
            if (lower(s).find(want) != std::string::npos) out[r.owner].push_back(s);
        });
    return out;
}

// A text like "Actor::tick" used by exactly one function is that function's own name (log and assert texts).
void Finder::autoNames() {
    auto nameLike = [](const std::string &s) {
        size_t sep = s.find("::");
        if (sep == std::string::npos || sep == 0 || sep + 2 >= s.size() || s.size() > 80) return false;
        for (size_t i = 0; i < s.size(); i++) {
            char c = s[i];
            if (!std::isalnum((unsigned char)c) && c != '_' && c != ':' && c != '~') return false;
        }
        return std::isupper((unsigned char)s[0]) && s.find(":::") == std::string::npos;
    };
    std::map<std::string, std::set<uint32_t>> users;
    for (const Range &r : ranges)
        eachStringRef(r.begin, r.end, [&](uint32_t, const std::string &s) {
            if (nameLike(s)) users[s].insert(r.owner);
        });
    std::map<uint32_t, std::vector<std::string>> claims;
    for (auto &kv : users)
        if (kv.second.size() == 1) claims[*kv.second.begin()].push_back(kv.first);
    for (auto &kv : claims) {
        Func &f = funcs[kv.first];
        if (kv.second.size() == 1 && f.name.empty()) {
            f.name = kv.second[0];
            f.how = "text in the function";
        }
    }
}

void Finder::run() {
    unwindTable();
    pointersAndCalls();
    findTableStarts();
    importTable();
    helpers();
    autoNames();
}

std::string Finder::nameOf(uint32_t rva) const {
    auto it = funcs.find(rva);
    if (it != funcs.end() && !it->second.name.empty()) return it->second.name;
    char b[32];
    std::snprintf(b, sizeof(b), "sub_%llx", (unsigned long long)(img.base + rva));
    return b;
}

std::vector<Finder::Hit> Finder::signatures(const std::string &path) {
    std::vector<Hit> out;
    std::ifstream in(path);
    std::string line;
    auto trim = [](std::string s) {
        size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    };
    std::vector<Pattern> patterns;
    while (std::getline(in, line)) {
        if (trim(line).empty() || trim(line)[0] == '#') continue;
        size_t one = line.find('|'), two = one == std::string::npos ? one : line.find('|', one + 1);
        Hit h;
        Pattern p;
        if (two == std::string::npos || !Pattern::parse(trim(line.substr(two + 1)), p)) {
            h.name = trim(line);
            h.note = "unreadable line";
            out.push_back(h);
            patterns.push_back(Pattern());
            continue;
        }
        h.name = trim(line.substr(0, one));
        h.kind = trim(line.substr(one + 1, two - one - 1));
        out.push_back(h);
        patterns.push_back(p);
    }
    std::vector<std::vector<uint32_t>> all = matchAll(patterns);
    for (size_t n = 0; n < out.size(); n++) {
        Hit &h = out[n];
        if (patterns[n].bytes.empty()) continue;
        const std::vector<uint32_t> &at = all[n];
        if (at.size() != 1) {
            h.note = at.empty() ? "not found (the game changed here)" : "matches more than one place";
            continue;
        }
        uint32_t where = at[0];
        if (h.kind == "call") {  // the match is a call or jump; the function wanted is where it goes
            where = at[0] + 5 + img.read<uint32_t>(at[0] + 1);
            if (!funcs.count(where)) funcs[where].how = "call";
        } else if (h.kind == "inside") {
            where = owner(at[0]);
        } else if (!funcs.count(where)) {
            uint32_t o = owner(where);
            if (o) where = o;
            else funcs[where].how = "signature";
        }
        if (!where || !img.isCode(where)) {
            h.note = "found, but not inside a function";
            continue;
        }
        h.found = true;
        h.rva = where;
        Func &f = funcs[where];
        f.name = h.name;
        f.how = "signature";
    }
    return out;
}
