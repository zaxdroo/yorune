// yorune-decompile: find the game's functions and write them out as C.
#include "decompiler.hpp"
#include "important.hpp"
#include "known.hpp"
#include "live.hpp"
#include "things.hpp"
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

static const char *DEFAULT_GAME = "C:\\XboxGames\\Minecraft for Windows\\Content\\Minecraft.Windows.exe";

static const char *HELP =
    "yorune-decompile [options] [command]\n"
    "\n"
    "  (no command)        write all the lists, and decompile the game's own named functions, packet handlers and buttons\n"
    "  at <address|name>   decompile these (address as 0x141bdcdc0 or 0x1bdcdc0)\n"
    "  search <text>       decompile the functions that use a text containing <text>\n"
    "  packet <name|all>   decompile everything about a network packet: create, write, read, and who handles it\n"
    "  uses <address|name> list everything that calls or mentions a function or a piece of data\n"
    "  field <class> <offset>  list the class's functions that read or write that field, e.g. field Player 0x5F8\n"
    "  makesig <address>   make a fresh byte pattern for an address, ready for signatures.txt\n"
    "  list                only write the lists: functions, packets, buttons, components, classes, sdk.hpp\n"
    "  live                find the local player in the running game and print where it is (read-only)\n"
    "  class <name>        decompile every virtual function of a class (LocalPlayer, ClientInstance, ...)\n"
    "  all                 decompile every function (long; --jobs sets how many run at once)\n"
    "\n"
    "  --game <file>       the .exe to read (default: the installed Minecraft)\n"
    "  --out <folder>      where results go (default: output, next to this program)\n"
    "  --jobs <n>          for `all`\n";

static std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof(b), "0x%llx", (unsigned long long)v);
    return b;
}

static std::string fileName(const std::string &name, uint32_t rva) {
    std::string out;
    for (char c : name) out += (std::isalnum((unsigned char)c) || c == '_' || c == '-') ? c : '_';
    if (out.size() > 80) out.resize(80);
    char b[16];
    std::snprintf(b, sizeof(b), "_%x", rva);
    return out + (name.rfind("sub_", 0) == 0 ? "" : b) + ".c";
}

static std::string header(const Image &img, const Finder &finder, uint32_t rva) {
    std::string h = "// " + finder.nameOf(rva) + "\n// address " + hex(img.base + rva) + "  (game + " + hex(rva) + ")";
    auto it = finder.funcs.find(rva);
    if (it != finder.funcs.end()) {
        const Func &f = it->second;
        if (f.bytes) h += ", " + std::to_string(f.bytes) + " bytes";
        if (!f.how.empty()) h += "\n// found by: " + f.how;
        if (f.callers) h += "\n// called directly from " + std::to_string(f.callers) + " places";
        if (f.slot >= 0) h += "\n// virtual function: slot " + std::to_string(f.slot) + " of the table at " + hex(img.base + f.vtable);
    }
    auto strings = finder.stringsIn(rva);
    for (size_t i = 0; i < strings.size() && i < 8; i++) {
        std::string s = strings[i].second;
        for (char &c : s)
            if (c == '\n' || c == '\r') c = ' ';
        h += "\n// uses text: \"" + s + "\"";
    }
    return h + "\n";
}

static void writeList(const Image &img, const Finder &finder, const fs::path &out) {
    std::ofstream f(out / "functions.txt", std::ios::binary);
    f << "# address          bytes   name   [found by]\n";
    for (auto &kv : finder.funcs) {
        char b[64];
        std::snprintf(b, sizeof(b), "%-18s %6u  ", hex(img.base + kv.first).c_str(), kv.second.bytes);
        f << b << finder.nameOf(kv.first);
        if (!kv.second.how.empty()) f << "  [" << kv.second.how << "]";
        f << "\n";
    }
}

static const Things *layout = nullptr;     // set for a normal run, which sorts its results into folders
static fs::path target(const Finder &finder, const fs::path &dir, uint32_t rva) {
    fs::path file = fileName(finder.nameOf(rva), rva);
    if (!layout) return dir / file;
    auto it = layout->folder.find(rva);
    return dir / (it == layout->folder.end() ? "functions" : it->second) / file;
}

static std::string decompiled(const Image &img, Finder &finder, Decompiler &d, const Important &important, const Things &things, uint32_t rva) {
    return annotate(d.decompile(rva), rva, img, finder, important, things);
}

static void decompileInto(const Image &img, Finder &finder, Decompiler &d, const Important &important, const Things &things,
                          const std::vector<uint32_t> &list, const fs::path &dir, int first, int step, bool report) {
    for (size_t i = first; i < list.size(); i += step) {
        fs::path file = target(finder, dir, list[i]);
        if (fs::exists(file)) continue;
        std::ofstream(file, std::ios::binary) << header(img, finder, list[i]) << "// could not decompile: the engine crashed\n";
        std::string code = decompiled(img, finder, d, important, things, list[i]);
        std::ofstream(file, std::ios::binary) << header(img, finder, list[i]) << code;
        if (report) { std::printf("\r  decompiled %zu / %zu", i + 1, list.size()); std::fflush(stdout); }
    }
}

// ---- everything: split between several copies of this program ------------------------------------

static void decompileShard(const Image &img, Finder &finder, Decompiler &d, const Important &important, const Things &things,
                           const fs::path &dir, int shard, int jobs) {
    std::vector<uint32_t> list;
    for (auto &kv : finder.funcs)
        if (kv.second.how != "import") list.push_back(kv.first);
    fs::create_directories(dir);
    const size_t PER_FILE = 500;
    size_t files = (list.size() + PER_FILE - 1) / PER_FILE;
    for (size_t n = shard; n < files; n += jobs) {
        size_t first = n * PER_FILE, last = std::min(list.size(), first + PER_FILE);
        fs::path done = dir / ("functions_" + hex(img.base + list[first]) + ".c");
        if (fs::exists(done)) continue;  // lets an interrupted run carry on
        fs::path part = done, mark = done;
        part += ".part";
        mark += ".at";
        uint32_t skip = 0;  // the function that was being done when an earlier try crashed
        std::ifstream(mark) >> std::hex >> skip;
        std::ofstream out(part, std::ios::binary);
        for (size_t i = first; i < last; i++) {
            uint32_t rva = list[i];
            auto &f = finder.funcs[rva];
            out << header(img, finder, rva);
            if (rva == skip) out << "// skipped: the engine crashed on this one\n\n";
            else if (f.bytes > 0x8000) out << "// skipped: very large; use `at " << hex(img.base + rva) << "`\n\n";
            else {
                std::ofstream(mark) << std::hex << rva;
                out << decompiled(img, finder, d, important, things, rva) << "\n";
                out.flush();
            }
        }
        out.close();
        fs::rename(part, done);
        fs::remove(mark);
    }
}

// Starts `jobs` copies of this program, each doing its share, and restarts any that the engine takes down.
template <class Progress>
static void runWorkers(const std::string &commandLine, int jobs, Progress progress) {
    auto launch = [&](int shard) {
        std::string cmd = commandLine + " --jobs " + std::to_string(jobs) + " --shard " + std::to_string(shard);
        STARTUPINFOA si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (!CreateProcessA(nullptr, &cmd[0], nullptr, nullptr, FALSE, BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si, &pi))
            return (HANDLE) nullptr;
        CloseHandle(pi.hThread);
        return pi.hProcess;
    };
    std::vector<HANDLE> worker(jobs);
    std::vector<int> restarts(jobs, 0);
    for (int i = 0; i < jobs; i++) worker[i] = launch(i);
    for (bool running = true; running;) {
        Sleep(500);
        running = false;
        for (int i = 0; i < jobs; i++) {
            if (!worker[i]) continue;
            DWORD code = STILL_ACTIVE;
            GetExitCodeProcess(worker[i], &code);
            if (code == STILL_ACTIVE) { running = true; continue; }
            CloseHandle(worker[i]);
            worker[i] = nullptr;
            if (code != 0 && restarts[i]++ < 200) {
                worker[i] = launch(i);
                running = true;
            }
        }
        progress();
    }
    std::printf("\n");
}

// ---- looking around --------------------------------------------------------------------------------

template <class LookUp>
static int showUses(const Image &img, const Finder &finder, const std::vector<std::string> &args, LookUp lookUp, const fs::path &out) {
    if (args.empty()) { std::fputs(HELP, stdout); return 2; }
    std::vector<uint32_t> targets = lookUp(args[0]);
    if (targets.empty()) { std::printf("  nothing called %s\n", args[0].c_str()); return 2; }
    std::string text;
    for (uint32_t t : targets) text += "# " + finder.nameOf(t) + " at " + hex(img.base + t) + "\n";
    std::map<std::pair<uint32_t, std::string>, int> by;
    for (const Use &u : usesOf(img, targets))
        if (uint32_t owner = finder.owner(u.from)) by[{owner, u.how}]++;
    for (auto &kv : by) {
        text += "  " + hex(img.base + kv.first.first) + "  " + finder.nameOf(kv.first.first) + "  " + kv.first.second;
        if (kv.second > 1) text += " (" + std::to_string(kv.second) + " times)";
        text += "\n";
    }
    size_t tables = 0;
    for (uint32_t t : targets)
        for (auto &place : finder.placesOf(t)) {
            text += "  function table " + hex(img.base + place.first) + ", slot " + std::to_string(place.second) + "\n";
            tables++;
        }
    text += "# " + std::to_string(by.size()) + " functions, " + std::to_string(tables) + " tables\n";
    fs::create_directories(out / "uses");
    std::string file = fileName(args[0], 0);
    std::ofstream(out / "uses" / (file.substr(0, file.size() - 4) + ".txt"), std::ios::binary) << text;
    std::fputs(text.c_str(), stdout);
    return 0;
}

static int showField(const Image &img, const Finder &finder, const Important &important, const std::vector<std::string> &args,
                     const fs::path &out) {
    const Important::Table *t = args.size() < 2 ? nullptr : important.table(args[0]);
    uint32_t offset = args.size() < 2 ? 0 : (uint32_t)std::strtoul(args[1].c_str(), nullptr, 16);
    if (!t || offset < 0x80) {
        std::printf("  use: field <class> <offset of 0x80 or more>; classes:");
        for (auto &x : important.tables) std::printf(" %s", x.name.c_str());
        std::printf("\n");
        return 2;
    }
    std::string text = "# " + args[0] + " + " + hex(offset) + ", in the class's own virtual functions. It may also be the same offset of\n"
                       "# another object the function handles: check with `at`.\n";
    size_t shown = 0;
    std::map<uint32_t, uint32_t> functions;
    for (uint32_t slot = 0; slot < t->slots; slot++) functions.emplace(finder.tableEntry(t->rva, slot), slot);
    for (auto &kv : functions) {
        auto it = finder.funcs.find(kv.first);
        uint32_t len = it == finder.funcs.end() ? 0x40 : std::max<uint32_t>(it->second.bytes, 0x20), avail = 0;
        const uint8_t *c = img.at(kv.first, &avail);
        int reads = 0, writes = 0;
        for (uint32_t i = 2; c && i + 4 <= std::min(len, avail); i++) {
            uint32_t v;
            std::memcpy(&v, c + i, 4);
            if (v != offset) continue;
            uint8_t mod = c[i - 1], op = c[i - 2];
            if ((mod >> 6) != 2 || (mod & 7) == 4) {                       // [register + offset], or the same through r12
                if (c[i - 1] != 0x24 || i < 3 || (c[i - 2] >> 6) != 2 || (c[i - 2] & 7) != 4) continue;
                op = c[i - 3];
            }
            (op == 0x89 || op == 0x88 || op == 0xC7 || op == 0xC6 || op == 0x11 || op == 0x7F || op == 0x29 ? writes : reads)++;
        }
        if (!reads && !writes) continue;
        shown++;
        text += "  slot " + std::to_string(kv.second) + "  " + hex(img.base + kv.first) + "  " + finder.nameOf(kv.first) + "  " +
                (writes ? "writes" + std::string(reads ? " and reads" : "") : "reads") + "\n";
    }
    text += "# " + std::to_string(shown) + " functions\n";
    fs::create_directories(out / "uses");
    std::ofstream(out / "uses" / (args[0] + "_" + hex(offset) + ".txt"), std::ios::binary) << text;
    std::fputs(text.c_str(), stdout);
    return 0;
}

// ---- command line --------------------------------------------------------------------------------

int main(int argc, char **argv) {
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    fs::path home = fs::path(exe).parent_path();
    std::string game = DEFAULT_GAME, command;
    fs::path out = home / "output";
    int jobs = 0, shard = -1;
    std::vector<std::string> args;
    std::string typed = "\"" + std::string(exe) + "\"";
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        typed += " \"" + a + "\"";
        if ((a == "--game" || a == "--out") && i + 1 < argc) typed += " \"" + std::string(argv[i + 1]) + "\"";      // the helpers need them too
        if (a == "--game" && i + 1 < argc) game = argv[++i];
        else if (a == "--out" && i + 1 < argc) out = fs::absolute(argv[++i]);
        else if (a == "--jobs" && i + 1 < argc) jobs = std::atoi(argv[++i]);
        else if (a == "--shard" && i + 1 < argc) shard = std::atoi(argv[++i]);
        else if (a == "-h" || a == "--help" || a == "help") { std::fputs(HELP, stdout); return 0; }
        else if (command.empty()) command = a;
        else args.push_back(a);
    }
    if (!command.empty() && command != "at" && command != "search" && command != "makesig" && command != "list" && command != "all" && command != "class" && command != "live" &&
        command != "packet" && command != "uses" && command != "field") {
        std::fputs(HELP, stdout);
        return 2;
    }

    Image img;
    std::string error;
    if (!img.open(game, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    bool quiet = shard >= 0;
    auto start = std::chrono::steady_clock::now();
    if (!quiet) std::printf("reading %s\n", game.c_str());
    Finder finder(img);
    finder.run();
    std::vector<Finder::Hit> hits = finder.signatures((home / "signatures.txt").string());
    Known known = readKnown(img, game, home.string(), quiet);
    size_t helped = 0;
    for (auto &h : hits) {                                                // a pattern that broke, but whose function is known all the same
        if (h.found) continue;
        uint32_t rva = knownSignature(img, finder, known, h.name);
        if (!rva) continue;
        h.found = true;
        h.rva = rva;
        h.note = "by its fingerprint; the pattern no longer matches";
        Func &f = finder.funcs[rva];
        if (f.name.empty()) { f.name = h.name; f.how = "fingerprint"; }
        helped++;
    }
    Important important = findImportant(img, finder, (home / "important.txt").string(), known);
    Things things = findThings(img, finder, important, (home / "components.txt").string());
    if (!quiet) {
        size_t named = 0, found = 0;
        for (auto &kv : finder.funcs) named += !kv.second.name.empty();
        for (auto &h : hits) found += h.found;
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::printf("  %zu functions, %zu with names; signatures found %zu / %zu (%.1f s)\n", finder.funcs.size(), named, found,
                    hits.size(), s);
        std::printf("  important: %zu classes, %zu fields, %zu functions, %zu missing\n", important.tables.size(),
                    important.fields.size(), important.functions.size(), important.missing.size());
        std::printf("  names by fingerprint: %s", known.state.c_str());
        if (!known.empty()) std::printf(" (%zu values, %zu not recognised, %zu broken patterns repaired)", known.items.size(), known.lost.size(), helped);
        std::printf("\n");
        size_t handled = 0;
        for (auto &p : things.packets) handled += p.client || p.server;
        std::printf("  %zu packets (%zu with a known handler), %zu buttons, %zu components\n", things.packets.size(), handled,
                    things.buttons.size(), things.components.size());
    }
    fs::create_directories(out);
    if (jobs <= 0) {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        jobs = std::max(1, std::min<int>((int)si.dwNumberOfProcessors - 2, 8));
    }

    try {
        if (command == "all" && shard < 0) {
            writeList(img, finder, out);
            size_t functions = 0;
            for (auto &kv : finder.funcs) functions += kv.second.how != "import";
            size_t files = (functions + 499) / 500;
            std::printf("  %zu functions into %zu files, %d at a time\n", functions, files, jobs);
            fs::path dir = out / "all";
            fs::create_directories(dir);
            auto begun = std::chrono::steady_clock::now();
            auto last = begun;
            runWorkers(typed, jobs, [&] {
                auto now = std::chrono::steady_clock::now();
                if (now - last < std::chrono::seconds(3)) return;
                last = now;
                size_t done = 0;
                for (auto &e : fs::directory_iterator(dir)) done += e.path().extension() == ".c";
                std::printf("\r  %zu / %zu files, %.0f s", done, files, std::chrono::duration<double>(now - begun).count());
                std::fflush(stdout);
            });
            return 0;
        }
        if (command == "live") return showLive(important);
        if (command == "list") {
            writeList(img, finder, out);
            writeImportant(img, finder, important, out);
            writeThings(img, finder, things, out);
            std::printf("  wrote %s\n", out.string().c_str());
            return 0;
        }

        std::string specs = (home / "specs").string();
        if (command == "all") {
            Decompiler d(img, finder, specs);
            decompileShard(img, finder, d, important, things, out / "all", shard, jobs);
            return 0;
        }
        if (command == "makesig") {
            Decompiler d(img, finder, specs);
            for (const std::string &a : args) {
                uint64_t v = std::strtoull(a.c_str(), nullptr, 16);
                uint32_t rva = (uint32_t)(v >= img.base ? v - img.base : v);
                std::string sig = img.isCode(rva) ? d.signature(rva) : "";
                const char *kind = img.read<uint8_t>(rva) == 0xE8 ? "call" : (finder.funcs.count(rva) ? "func" : "inside");
                if (sig.empty()) std::printf("  %s: no unique pattern\n", a.c_str());
                else std::printf("%s | %s | %s\n", finder.nameOf(rva).c_str(), kind, sig.c_str());
            }
            return 0;
        }

        // an address or a name -> an offset in the game; 0 if there is no such thing
        auto lookUp = [&](const std::string &a) -> std::vector<uint32_t> {
            std::vector<uint32_t> result;
            for (auto &kv : finder.funcs)
                if (kv.second.name == a) result.push_back(kv.first);
            if (!result.empty()) return result;
            char *end = nullptr;
            uint64_t v = std::strtoull(a.c_str(), &end, 16);
            if (end && !*end && v) result.push_back((uint32_t)(v >= img.base ? v - img.base : v));
            return result;
        };
        if (command == "uses") return showUses(img, finder, args, lookUp, out);
        if (command == "field") return showField(img, finder, important, args, out);

        std::vector<uint32_t> list;
        fs::path dir = out / "named";
        if (command.empty()) {
            if (!quiet) {
                writeList(img, finder, out);
                writeImportant(img, finder, important, out);
                writeThings(img, finder, things, out);
            }
            std::ofstream report;
            if (!quiet) report.open(out / "signatures_found.txt", std::ios::binary);
            for (auto &h : hits) {
                report << (h.found ? hex(img.base + h.rva) : std::string("MISSING   ")) << "  " << h.name;
                if (!h.note.empty()) report << "   - " << h.note;
                report << "\n";
            }
            std::vector<std::string> libraries;
            std::ifstream in(home / "libraries.txt");
            for (std::string line; std::getline(in, line);) {
                while (!line.empty() && std::isspace((unsigned char)line.back())) line.pop_back();
                if (!line.empty() && line[0] != '#') libraries.push_back(line);
            }
            for (const char *name : {"GameMode", "SurvivalMode"})
                if (const Important::Table *t = important.table(name))
                    for (uint32_t slot = 0; slot < t->slots; slot++) things.folder.emplace(finder.tableEntry(t->rva, slot), "game_mode");
            for (auto &f : important.functions) things.folder.emplace(f.rva, "important");
            for (auto &h : hits)
                if (h.found && finder.funcs.count(h.rva)) things.folder.emplace(h.rva, "important");
            layout = &things;
            size_t left = 0, large = 0;
            for (auto &kv : finder.funcs) {
                const Func &f = kv.second;
                bool wanted = things.folder.count(kv.first) != 0;
                if (!wanted) {
                    if (f.name.empty() || f.how == "import" || f.how == "compiler helper" || f.how == "class table" || f.how == "packet list") continue;
                    bool library = false;
                    for (auto &l : libraries) library |= f.name.compare(0, l.size(), l) == 0;
                    if (library) { left++; continue; }
                }
                if (f.bytes > 0x6000) { large++; continue; }   // minutes each, for very little
                list.push_back(kv.first);
            }
            if (!quiet) std::printf("  left out: %zu library functions, %zu very large ones (`at <name>` still does them)\n", left, large);
        } else if (command == "at") {
            dir = out / "picked";
            for (const std::string &a : args) {
                size_t before = list.size();
                for (auto &kv : finder.funcs)
                    if (kv.second.name == a) list.push_back(kv.first);
                if (list.size() != before) continue;
                char *end = nullptr;
                uint64_t v = std::strtoull(a.c_str(), &end, 16);
                if (!end || *end || !v) { if (!quiet) std::printf("  no function called %s\n", a.c_str()); continue; }
                uint32_t rva = (uint32_t)(v >= img.base ? v - img.base : v);
                uint32_t start_of = finder.funcs.count(rva) ? rva : finder.owner(rva);
                list.push_back(start_of ? start_of : rva);
            }
        } else if (command == "packet") {
            std::string which = args.empty() ? "" : args[0];
            for (auto &p : things.packets) {
                if (which != "all" && p.name != which && p.name != which + "Packet") continue;
                for (uint32_t f : {p.create, p.write, p.read, p.client, p.server})
                    if (f) list.push_back(f);
                if (!quiet && which != "all") std::printf("  %s, id %d\n", p.name.c_str(), p.id);
            }
            if (list.empty()) {
                if (!quiet) std::printf("  no such packet; packets.txt lists them (made by `list`)\n");
                return 2;
            }
            std::sort(list.begin(), list.end());
            list.erase(std::unique(list.begin(), list.end()), list.end());
            dir = out / "packet" / which;
        } else if (command == "class") {
            if (!quiet) writeImportant(img, finder, important, out);
            const Important::Table *t = args.empty() ? nullptr : important.table(args[0]);
            if (!t) {
                if (!quiet) {
                    std::printf("  classes:");
                    for (auto &x : important.tables) std::printf(" %s", x.name.c_str());
                    std::printf("\n");
                }
                return args.empty() ? 0 : 2;
            }
            for (uint32_t slot = 0; slot < t->slots; slot++) list.push_back(finder.tableEntry(t->rva, slot));
            std::sort(list.begin(), list.end());
            list.erase(std::unique(list.begin(), list.end()), list.end());
            dir = out / "class" / t->name;
        } else if (command == "search") {
            if (args.empty()) { std::fputs(HELP, stdout); return 2; }
            auto found = finder.searchStrings(args[0]);
            if (!quiet) std::printf("  %zu function(s) use a text containing \"%s\"\n", found.size(), args[0].c_str());
            for (auto &kv : found) {
                if (list.size() == 100) { if (!quiet) std::printf("  only the first 100 are decompiled; use a longer text\n"); break; }
                list.push_back(kv.first);
            }
            std::string safe = fileName(args[0], 0);
            dir = out / "search" / safe.substr(0, safe.size() - 4);
        }
        if (list.empty()) return 0;
        fs::create_directories(dir);
        if (shard >= 0) {
            Decompiler d(img, finder, specs);
            decompileInto(img, finder, d, important, things, list, dir, shard, jobs, false);
            return 0;
        }
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());
        for (uint32_t rva : list) {
            fs::create_directories(target(finder, dir, rva).parent_path());
            fs::remove(target(finder, dir, rva));
        }
        auto begun = std::chrono::steady_clock::now();
        auto seconds = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count(); };
        if (list.size() > 8 && jobs > 1) {
            runWorkers(typed, jobs, [&] {
                size_t done = 0;
                for (uint32_t rva : list) done += fs::exists(target(finder, dir, rva));
                std::printf("\r  decompiled %zu / %zu, %.0f s", done, list.size(), seconds());
                std::fflush(stdout);
            });
        } else {
            Decompiler d(img, finder, specs);
            decompileInto(img, finder, d, important, things, list, dir, 0, 1, true);
            std::printf("\n");
        }
        size_t failed = 0;
        for (uint32_t rva : list) {
            std::ifstream in(target(finder, dir, rva));
            std::string text((std::istreambuf_iterator<char>(in)), {});
            failed += text.empty() || text.find("\n// could not decompile") != std::string::npos ||
                      text.find("\n// the engine stopped") != std::string::npos;
        }
        std::printf("  %zu function(s) in %.1f s into %s%s\n", list.size(), seconds(), dir.string().c_str(),
                    failed ? (" (" + std::to_string(failed) + " failed)").c_str() : "");
    } catch (std::exception &e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
