// The game's .exe, mapped read-only and addressed by RVA (offset from where it loads).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct Section {
    std::string name;
    uint32_t rva, vsize, raw, rawsize, flags;
    bool code() const { return (flags & 0x20000000u) != 0; }      // IMAGE_SCN_MEM_EXECUTE
    bool writable() const { return (flags & 0x80000000u) != 0; }  // IMAGE_SCN_MEM_WRITE
};

class Image {
public:
    ~Image();
    bool open(const std::string &path, std::string &error);

    uint64_t base = 0;
    uint32_t size = 0;
    std::vector<Section> sections;

    // Bytes at an RVA, or nullptr where the file has none; *avail is how many follow in the section.
    const uint8_t *at(uint32_t rva, uint32_t *avail = nullptr) const;
    const Section *section(uint32_t rva) const;
    const Section *find(const char *name) const;
    bool isCode(uint32_t rva) const {
        const Section *s = section(rva);
        return s && s->code();
    }
    uint32_t dirRva(int i) const { return dirs[i][0]; }
    uint32_t dirSize(int i) const { return dirs[i][1]; }

    template <class T> T read(uint32_t rva) const {
        uint32_t avail = 0;
        const uint8_t *p = at(rva, &avail);
        T value{};
        if (p && avail >= sizeof(T)) __builtin_memcpy(&value, p, sizeof(T));
        return value;
    }

private:
    const uint8_t *data = nullptr;
    size_t length = 0;
    void *file = nullptr, *mapping = nullptr;
    uint32_t dirs[16][2] = {};
};
