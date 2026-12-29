// The decompiler engine (the C++ core from Ghidra, compiled in) behind a two-function door.
#pragma once
#include "finder.hpp"
#include <memory>
#include <string>

class Decompiler {
public:
    Decompiler(const Image &image, Finder &finder, const std::string &specDir);
    ~Decompiler();
    std::string decompile(uint32_t rva);     // C code, or a comment saying why not
    std::string signature(uint32_t rva);     // a fresh unique byte pattern for this address, or ""

private:
    struct State;
    std::unique_ptr<State> state;
};
