// What the client's updater recognises in the game by fingerprint (known.txt, made by `porter names`). Byte patterns break
// as soon as the game's code changes a little; fingerprints of whole functions survive most updates.
#pragma once
#include "important.hpp"
#include <map>
#include <string>
#include <vector>

struct Known {
    struct Item { std::string kind, name, about; uint32_t value = 0; };   // kind: table, func, slot, field, sig
    std::vector<Item> items;
    std::vector<std::string> lost;
    std::string state;                                                    // for people: where it came from, or why there is none
    bool empty() const { return items.empty(); }
};

// Reads known.txt when it belongs to this very game file. Otherwise asks the updater for a new one, if it is there.
Known readKnown(const Image &img, const std::string &game, const std::string &home, bool quiet);

void addKnownTables(const Finder &finder, Important &found, const Known &known);
void addKnownNames(const Image &img, Finder &finder, Important &found, const Known &known);
// For signatures.txt: where a pattern that no longer matches is now. 0 = not known.
uint32_t knownSignature(const Image &img, const Finder &finder, const Known &known, const std::string &name);
