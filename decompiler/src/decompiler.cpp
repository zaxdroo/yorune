#include "decompiler.hpp"
#include "libdecomp.hh"
#include <cstring>
#include <set>
#include <sstream>

using namespace ghidra;

namespace {

class GameLoader : public LoadImage {
public:
    GameLoader(const Image &image) : LoadImage("game"), img(image) {
        uint32_t config = img.dirRva(10);   // IMAGE_LOAD_CONFIG_DIRECTORY64.GuardCFDispatchFunctionPointer
        uint64_t slot = config && img.read<uint32_t>(config) >= 0x80 ? img.read<uint64_t>(config + 0x78) : 0;
        if (slot > img.base && slot - img.base < img.size) guard = (uint32_t)(slot - img.base);
    }
    void loadFill(uint1 *ptr, int4 size, const Address &addr) override {
        uint64_t va = addr.getOffset();
        std::memset(ptr, 0, size);
        if (va < img.base || va - img.base >= img.size || !img.section((uint32_t)(va - img.base)))
            throw DataUnavailError("address is outside the game");
        uint32_t rva = (uint32_t)(va - img.base), avail = 0;
        const uint8_t *p = img.at(rva, &avail);
        if (!p) return;
        std::memcpy(ptr, p, std::min<uint32_t>(size, avail));
        if (guard && img.isCode(rva)) showGuardedCalls(ptr, size, rva);
    }
    string getArchType(void) const override { return "x86:LE:64:default:windows"; }
    void adjustVma(long) override {}

private:
    const Image &img;
    uint32_t guard = 0;   // the slot holding Windows' "check, then jump to rax" helper

    // Virtual calls go through that helper, which hides what is called. Read "call [helper]" as the "call rax" it
    // stands for (same for jmp, and for the helper being loaded into a register first).
    void showGuardedCalls(uint1 *out, int4 size, uint32_t rva) const {
        for (int64_t at = (int64_t)rva - 6; at < (int64_t)rva + size; at++) {
            uint32_t avail = 0;
            const uint8_t *c = at < 0 ? nullptr : img.at((uint32_t)at, &avail);
            if (!c || avail < 7) continue;
            uint8_t with[7];
            int length;
            if (c[0] == 0xFF && (c[1] == 0x15 || c[1] == 0x25)) {
                const uint8_t code[6] = {0xFF, (uint8_t)(c[1] == 0x15 ? 0xD0 : 0xE0), 0x0F, 0x1F, 0x40, 0x00};
                std::memcpy(with, code, length = 6);
            } else if ((c[0] == 0x48 || c[0] == 0x4C) && c[1] == 0x8B && (c[2] & 0xC7) == 0x05) {
                const uint8_t code[7] = {(uint8_t)(c[0] == 0x4C ? 0x49 : 0x48), 0x89, (uint8_t)(0xC0 | (c[2] >> 3 & 7)), 0x0F, 0x1F, 0x40, 0x00};
                std::memcpy(with, code, length = 7);
            } else {
                continue;
            }
            int32_t rel;
            std::memcpy(&rel, c + length - 4, 4);
            if ((uint32_t)(at + length + rel) != guard) continue;
            for (int i = 0; i < length; i++)
                if (at + i >= rva && at + i < (int64_t)rva + size) out[at + i - rva] = with[i];
        }
    }
};

class GameArchitecture : public SleighArchitecture {
public:
    GameArchitecture(const Image &image, std::ostream *err)
        : SleighArchitecture("game", "x86:LE:64:default:windows", err), img(image) {}

protected:
    void buildLoader(DocumentStorage &) override {
        collectSpecFiles(*errorstream);
        loader = new GameLoader(img);
    }
    void resolveArchitecture(void) override {
        archid = getTarget();
        SleighArchitecture::resolveArchitecture();
    }
    // the type names Ghidra users are used to
    void buildCoreTypes(DocumentStorage &) override {
        types->setCoreType("void", 1, TYPE_VOID, false);
        types->setCoreType("bool", 1, TYPE_BOOL, false);
        types->setCoreType("byte", 1, TYPE_UINT, false);
        types->setCoreType("ushort", 2, TYPE_UINT, false);
        types->setCoreType("uint", 4, TYPE_UINT, false);
        types->setCoreType("ulonglong", 8, TYPE_UINT, false);
        types->setCoreType("sbyte", 1, TYPE_INT, false);
        types->setCoreType("short", 2, TYPE_INT, false);
        types->setCoreType("int", 4, TYPE_INT, false);
        types->setCoreType("longlong", 8, TYPE_INT, false);
        types->setCoreType("float", 4, TYPE_FLOAT, false);
        types->setCoreType("double", 8, TYPE_FLOAT, false);
        types->setCoreType("float10", 10, TYPE_FLOAT, false);
        types->setCoreType("float16", 16, TYPE_FLOAT, false);
        types->setCoreType("undefined1", 1, TYPE_UNKNOWN, false);
        types->setCoreType("undefined2", 2, TYPE_UNKNOWN, false);
        types->setCoreType("undefined4", 4, TYPE_UNKNOWN, false);
        types->setCoreType("undefined8", 8, TYPE_UNKNOWN, false);
        types->setCoreType("code", 1, TYPE_CODE, false);
        types->setCoreType("char", 1, TYPE_INT, true);
        types->setCoreType("wchar_t", 2, TYPE_INT, true);
        types->setCoreType("wchar4", 4, TYPE_INT, true);
        types->cacheCoreTypes();
    }

private:
    const Image &img;
};

class Bytes : public AssemblyEmit {
public:
    void dump(const Address &, const string &, const string &) override {}
};

// Collects the fixed addresses an instruction mentions, so their bytes can be wildcarded.
class Addresses : public PcodeEmit {
public:
    std::vector<uint64_t> seen;
    void dump(const Address &, OpCode, VarnodeData *, VarnodeData *vars, int4 count) override {
        for (int4 i = 0; i < count; i++) seen.push_back(vars[i].offset);
    }
};

}  // namespace

struct Decompiler::State {
    const Image &img;
    Finder &finder;
    std::ostringstream errors;
    std::unique_ptr<GameArchitecture> arch;
    std::set<uint32_t> declared, texts;

    State(const Image &i, Finder &f) : img(i), finder(f) {}

    Address at(uint32_t rva) const { return Address(arch->getDefaultCodeSpace(), img.base + rva); }

    // Tell the engine what a function is called and whether it ever returns.
    Funcdata *declare(uint32_t rva) {
        Scope *global = arch->symboltab->getGlobalScope();
        Funcdata *fd = global->findFunction(at(rva));
        if (!fd) fd = global->addFunction(at(rva), finder.nameOf(rva))->getFunction();
        if (declared.insert(rva).second) {
            auto it = finder.funcs.find(rva);
            if (it != finder.funcs.end() && it->second.noreturn) fd->getFuncProto().setNoReturn(true);
            if (rva == finder.chkstk) {
                int4 id = arch->pcodeinjectlib->getPayloadId(InjectPayload::CALLFIXUP_TYPE, "alloca_probe");
                if (id >= 0) fd->getFuncProto().setInjectId(id);
            }
        }
        return fd;
    }

    // Name whatever the function calls and type the texts it uses, so they read as names and "strings".
    void prepare(uint32_t rva) {
        std::vector<std::pair<uint32_t, uint32_t>> pieces;
        auto it = finder.funcs.find(rva);
        uint32_t len = it != finder.funcs.end() && it->second.bytes ? std::max(it->second.bytes, it->second.end - rva) : 0x200;
        uint32_t avail = 0;
        const uint8_t *code = img.at(rva, &avail);
        if (!code) return;
        len = std::min(len, avail);
        for (uint32_t i = 0; i + 5 <= len; i++) {
            if (code[i] != 0xE8 && code[i] != 0xE9) continue;
            int32_t rel;
            std::memcpy(&rel, code + i + 1, 4);
            uint32_t target = rva + i + 5 + (uint32_t)rel;
            if (target != rva && finder.funcs.count(target)) declare(target);
        }
        for (auto &t : finder.stringsIn(rva)) {
            if (!texts.insert(t.first).second) continue;
            try {
                Datatype *chars = arch->types->getTypeArray((int4)t.second.size() + 1, arch->types->getTypeChar(1));
                char name[32];
                snprintf(name, sizeof(name), "str_%x", t.first);
                arch->symboltab->getGlobalScope()->addSymbol(name, chars, at(t.first), Address());
            } catch (LowlevelError &) {  // overlaps one already typed
            }
        }
    }
};

Decompiler::Decompiler(const Image &image, Finder &finder, const std::string &specDir) : state(new State(image, finder)) {
    static bool started = false;
    if (!started) {
        startDecompilerLibrary(std::vector<string>{specDir});
        started = true;
    }
    state->arch.reset(new GameArchitecture(image, &state->errors));
    DocumentStorage store;
    try {
        state->arch->init(store);
    } catch (LowlevelError &e) {
        throw std::runtime_error("the decompiler could not start (is the specs folder there?): " + e.explain);
    }
    state->arch->max_instructions = 200000;
    state->arch->readonlypropagate = true;  // show constants by value, not as the address they sit at

    // Anything the program cannot write is a constant: that is what resolves switch tables.
    AddrSpace *space = state->arch->getDefaultCodeSpace();
    for (const Section &s : image.sections)
        if (!s.writable() && s.vsize)
            state->arch->symboltab->setPropertyRange(Varnode::readonly,
                                                     Range(space, image.base + s.rva, image.base + s.rva + s.vsize - 1));
    // import slots: calls through them then show the imported name
    TypeFactory *types = state->arch->types;
    Datatype *pointer = types->getTypePointer(8, types->getTypeCode(), 1);
    for (auto &kv : finder.imports) {
        try {
            state->arch->symboltab->getGlobalScope()->addSymbol("imp_" + kv.second, pointer, state->at(kv.first), Address());
        } catch (LowlevelError &) {
        }
    }
}

Decompiler::~Decompiler() = default;

std::string Decompiler::decompile(uint32_t rva) {
    State &s = *state;
    if (!s.img.isCode(rva)) return "// not code\n";
    Funcdata *fd = nullptr;
    try {
        fd = s.declare(rva);
        s.prepare(rva);
        s.arch->clearAnalysis(fd);
        s.arch->allacts.getCurrent()->reset(*fd);
        if (s.arch->allacts.getCurrent()->perform(*fd) < 0) return "// the engine stopped part way\n";
        std::ostringstream out;
        s.arch->print->setOutputStream(&out);
        s.arch->print->docFunction(fd);
        s.arch->clearAnalysis(fd);
        return out.str();
    } catch (LowlevelError &e) {
        if (fd) s.arch->clearAnalysis(fd);
        return "// could not decompile: " + e.explain + "\n";
    } catch (std::exception &e) {
        if (fd) s.arch->clearAnalysis(fd);
        return std::string("// could not decompile: ") + e.what() + "\n";
    }
}

std::string Decompiler::signature(uint32_t rva) {
    State &s = *state;
    ::Pattern p;
    Bytes asmOut;
    uint32_t next = rva;
    try {
        for (int n = 0; n < 40 && p.bytes.size() < 128; n++) {
            Addresses refs;
            int4 len = s.arch->translate->oneInstruction(refs, s.at(next));
            s.arch->translate->printAssembly(asmOut, s.at(next));
            uint32_t avail = 0;
            const uint8_t *code = s.img.at(next, &avail);
            if (!code || len <= 0 || (uint32_t)len > avail) break;
            std::vector<uint8_t> mask(len, 1);
            // Displacements relative to the next instruction move on every update: wildcard them.
            for (uint64_t target : refs.seen) {
                if (target < s.img.base || target >= s.img.base + s.img.size) continue;
                uint32_t rel = (uint32_t)(target - (s.img.base + next + len));
                for (int i = 1; i + 4 <= len; i++)
                    if (!std::memcmp(code + i, &rel, 4)) std::fill(mask.begin() + i, mask.begin() + i + 4, 0);
            }
            for (int i = 0; i < len; i++) {
                p.bytes.push_back(mask[i] ? code[i] : 0);
                p.mask.push_back(mask[i]);
            }
            next += len;
            if (p.bytes.size() >= 12 && s.finder.matches(p, 2).size() == 1) return p.str();
        }
    } catch (LowlevelError &) {
    }
    return "";
}
