// The local player and friends: class tables, field offsets and key functions, read out of the game.
#pragma once
#include "finder.hpp"
#include <filesystem>
#include <string>
#include <vector>

struct Important {
    struct Table { std::string name, how; uint32_t rva; uint32_t slots; };
    struct Field { std::string owner, name, how; uint32_t offset; };
    struct Function { std::string name; uint32_t rva; };
    struct Component { std::string name; uint32_t key; size_t uses; };
    struct Slot { std::string name; uint32_t index; };   // where a function sits in its class's table
    std::vector<Component> components;
    std::vector<Slot> slots;
    const Slot *slot(const std::string &name) const;
    const Component *component(const std::string &name) const;
    std::vector<Table> tables;
    std::vector<Field> fields;
    std::vector<Function> functions;
    std::vector<std::string> missing;   // "name - why"

    const Table *table(const std::string &name) const;
    const Field *field(const std::string &owner, const std::string &name) const;
    size_t wanted = 0;
};

// Reads the rules, names what it finds in `finder` (Class::vf12 for unnamed virtual functions).
Important findImportant(const Image &img, Finder &finder, const std::string &rules);

// important.txt, sdk.hpp and classes\<Class>.txt
void writeImportant(const Image &img, const Finder &finder, const Important &found, const std::filesystem::path &out);
