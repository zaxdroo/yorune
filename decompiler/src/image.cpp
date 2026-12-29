#include "image.hpp"
#include <windows.h>
#include <cstring>

Image::~Image() {
    if (data) UnmapViewOfFile(data);
    if (mapping) CloseHandle(mapping);
    if (file) CloseHandle(file);
}

bool Image::open(const std::string &path, std::string &error) {
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        error = "cannot open " + path + " (Windows error " + std::to_string(GetLastError()) + ")";
        return false;
    }
    file = h;
    LARGE_INTEGER bytes{};
    GetFileSizeEx(h, &bytes);
    length = (size_t)bytes.QuadPart;
    mapping = CreateFileMappingA(h, nullptr, PAGE_READONLY, 0, 0, nullptr);
    data = mapping ? (const uint8_t *)MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0) : nullptr;
    if (!data) {
        error = "cannot map " + path;
        return false;
    }

    auto u16 = [&](size_t o) { uint16_t v = 0; if (o + 2 <= length) std::memcpy(&v, data + o, 2); return v; };
    auto u32 = [&](size_t o) { uint32_t v = 0; if (o + 4 <= length) std::memcpy(&v, data + o, 4); return v; };
    size_t pe = u32(0x3C);
    if (u16(0) != 0x5A4D || u32(pe) != 0x4550 || u16(pe + 4) != 0x8664 || u16(pe + 24) != 0x20B) {
        error = path + " is not a 64-bit Windows program";
        return false;
    }
    size_t opt = pe + 24;
    std::memcpy(&base, data + opt + 24, 8);
    size = u32(opt + 56);
    uint32_t ndirs = u32(opt + 108);
    for (uint32_t i = 0; i < ndirs && i < 16; i++) {
        dirs[i][0] = u32(opt + 112 + 8 * i);
        dirs[i][1] = u32(opt + 116 + 8 * i);
    }
    size_t table = opt + u16(pe + 20);
    for (int i = 0; i < u16(pe + 6); i++) {
        size_t o = table + 40 * i;
        if (o + 40 > length) break;
        Section s;
        s.name.assign((const char *)data + o, strnlen((const char *)data + o, 8));
        s.vsize = u32(o + 8);
        s.rva = u32(o + 12);
        s.rawsize = u32(o + 16);
        s.raw = u32(o + 20);
        s.flags = u32(o + 36);
        if ((size_t)s.raw + s.rawsize > length) s.rawsize = s.raw < length ? (uint32_t)(length - s.raw) : 0;
        sections.push_back(s);
    }
    return true;
}

const Section *Image::section(uint32_t rva) const {
    for (const Section &s : sections)
        if (rva >= s.rva && rva - s.rva < (s.vsize ? s.vsize : s.rawsize)) return &s;
    return nullptr;
}

const Section *Image::find(const char *name) const {
    for (const Section &s : sections)
        if (s.name == name) return &s;
    return nullptr;
}

const uint8_t *Image::at(uint32_t rva, uint32_t *avail) const {
    const Section *s = section(rva);
    if (!s || rva - s->rva >= s->rawsize) return nullptr;
    if (avail) *avail = s->rawsize - (rva - s->rva);
    return data + s->raw + (rva - s->rva);
}
