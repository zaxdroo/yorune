// Things the game itself lists by name: network packets and who handles them, buttons, registry components.
#pragma once
#include "important.hpp"
#include <map>
#include <string>
#include <vector>

struct Things {
    struct Packet {
        int id = 0;
        std::string name;
        uint32_t create = 0, table = 0, write = 0, read = 0;
        int slot = -1;                       // its place in the handler classes' tables
        uint32_t client = 0, server = 0;     // what runs when it arrives; 0 = nothing
    };
    struct Button { std::string name; bool press; uint32_t handler; };
    std::vector<Packet> packets;
    std::vector<Button> buttons;
    std::vector<Important::Component> components;
    std::map<uint32_t, std::string> folder;  // where a function's .c goes in a normal run
};

// One place in the code that mentions an address.
struct Use { uint32_t from, to; const char *how; };
std::vector<Use> usesOf(const Image &img, const std::vector<uint32_t> &targets);

// Names what it finds in `finder` and adds the two packet handler classes to `important`.
Things findThings(const Image &img, Finder &finder, Important &important, const std::string &componentNames);
void writeThings(const Image &img, const Finder &finder, const Things &things, const std::filesystem::path &out);

// Adds /* what it is */ to known fields and virtual calls in decompiled code.
std::string annotate(const std::string &code, uint32_t rva, const Image &img, const Finder &finder, const Important &important,
                     const Things &things);
