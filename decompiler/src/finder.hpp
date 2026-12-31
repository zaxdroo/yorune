// Finds every function in the game and gives the recognisable ones a name.
#pragma once
#include "image.hpp"
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct Func {
    uint32_t end = 0;       // end of its first piece
    uint32_t bytes = 0;     // all pieces together; 0 for a leaf with no unwind record
    std::string name;       // empty = sub_<address>
    std::string how;        // where the name came from
    bool noreturn = false;
    uint32_t callers = 0;
    uint32_t vtable = 0;    // a virtual function table that holds it, and the slot
    int slot = -1;
};

struct Pattern {
    std::vector<uint8_t> bytes, mask;
    int capture = -1, captureLength = 0;   // the bytes written inside [ ]
    static bool parse(const std::string &text, Pattern &out);
    std::string str() const;
};

class Finder {
public:
    explicit Finder(const Image &image) : img(image) {}
    void run();

    std::map<uint32_t, Func> funcs;
    std::map<uint32_t, std::string> imports;   // import table slot -> "Name"
    uint32_t chkstk = 0;                       // the stack probe needs telling to the decompiler

    uint32_t owner(uint32_t rva) const;        // start of the function holding rva, or 0
    uint32_t tableSize(uint32_t rva) const;    // how many function pointers in a row start here
    uint32_t tableEntry(uint32_t rva, uint32_t slot) const;
    std::pair<uint32_t, uint32_t> tableHolding(uint32_t function) const;   // biggest (table, size)
    std::vector<uint32_t> tablesOf(uint32_t size) const;   // starts of all tables with at least this many functions
    std::vector<std::pair<uint32_t, uint32_t>> placesOf(uint32_t function) const;   // (table, slot) wherever it is listed
    uint32_t timesListed(uint32_t function) const;         // in how many table places it appears
    std::string nameOf(uint32_t rva) const;    // the function's name, or sub_<address>
    std::vector<uint32_t> pointingAt(uint32_t rva) const;  // every "lea reg,[rva]" in the code
    std::vector<uint32_t> matches(const Pattern &p, size_t limit = 8) const;
    // the same for many patterns in one pass over the code
    std::vector<std::vector<uint32_t>> matchAll(const std::vector<Pattern> &patterns, size_t limit = 3) const;

    // signatures.txt lines: name | func|call|inside | pattern
    struct Hit { std::string name, kind, note; uint32_t rva = 0; bool found = false; };
    std::vector<Hit> signatures(const std::string &path);

    // Functions whose code refers to a text containing `needle`: function -> the texts.
    std::map<uint32_t, std::vector<std::string>> searchStrings(const std::string &needle) const;
    // (address of the text, text) for everything one function refers to.
    std::vector<std::pair<uint32_t, std::string>> stringsIn(uint32_t function) const;
    std::string textAt(uint32_t rva) const;    // "" unless a readable zero-ended string starts here

private:
    const Image &img;
    struct Range { uint32_t begin, end, owner; };
    std::vector<Range> ranges;                 // sorted by begin
    std::vector<std::pair<uint32_t, uint32_t>> pointers;   // (where, function), sorted by where
    std::unordered_set<uint32_t> tableStarts;              // places in it that code takes the address of
    mutable std::unordered_map<uint32_t, uint32_t> listed;
    void findTableStarts();
    void unwindTable();
    void importTable();
    void pointersAndCalls();
    void addLeaf(uint32_t rva, const char *how);
    bool looksLikeStart(uint32_t rva) const;
    void helpers();
    void autoNames();
    template <class F> void eachStringRef(uint32_t begin, uint32_t end, F use) const;
};
