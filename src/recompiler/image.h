// DOL executable image.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../common/disc_image.h"
#include "../common/rel_link.h"

struct Section {
    std::string name;
    uint32_t addr = 0, size = 0, fileOff = 0;
    bool text = false;
    uint32_t end() const { return addr + size; }
};

// FNV-1a, 64 bits: the build's record of the files it was made from (gen/table.cpp), which the
// runtime compares with the disc it runs (its session log says whether they match).
inline uint64_t fnv1a64(const uint8_t* p, size_t n) {
    uint64_t h = 0xCBF29CE484222325ull;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001B3ull;
    return h;
}

struct Image {
    std::vector<uint8_t> file;
    std::vector<Section> sections;
    uint32_t entry = 0, bssAddr = 0, bssSize = 0;

    bool load(const std::string& path) {
        FILE* f = fopen(path.c_str(), "rb");
        if (!f) return false;
        fseek(f, 0, SEEK_END);
        file.resize(size_t(ftell(f)));
        fseek(f, 0, SEEK_SET);
        if (fread(file.data(), 1, file.size(), f) != file.size()) {
            fclose(f);
            return false;
        }
        fclose(f);
        // A disc image (ISO/GCM with the GameCube magic, RVZ/WIA or GCZ): take its main.dol.
        const bool rvz = file.size() >= 4 && (!memcmp(file.data(), "RVZ\x01", 4) || !memcmp(file.data(), "WIA\x01", 4) ||
                                              !memcmp(file.data(), "\x01\xC0\x0B\xB1", 4));
        const bool iso = file.size() > 0x440 && file[0x1C] == 0xC2 && file[0x1D] == 0x33 && file[0x1E] == 0x9F && file[0x1F] == 0x3D;
        sourcePath = path;
        if (rvz || iso) {
            std::string err, dol;
            file.clear();
            auto disc = disc::open(path, err);
            if (!disc || !disc::readDol(*disc, dol, err)) {
                fprintf(stderr, "%s: %s\n", path.c_str(), err.c_str());
                return false;
            }
            file.assign(dol.begin(), dol.end());
            fromDisc = true;
            fprintf(stderr, "main.dol from the %s image (%zu bytes)\n", disc->kind(), file.size());
        }
        if (file.size() < 0x100) return false;
        dolHash = fnv1a64(file.data(), file.size());
        auto be = [&](size_t o) {
            return uint32_t(file[o]) << 24 | uint32_t(file[o + 1]) << 16 | uint32_t(file[o + 2]) << 8 | file[o + 3];
        };
        for (int i = 0; i < 18; i++) {
            Section s;
            s.fileOff = be(i * 4);
            s.addr = be(0x48 + i * 4);
            s.size = be(0x90 + i * 4);
            s.text = i < 7;
            s.name = (i < 7 ? "T" : "D") + std::to_string(i < 7 ? i : i - 7);
            if (s.size) sections.push_back(s);
        }
        bssAddr = be(0xD8);
        bssSize = be(0xDC);
        entry = be(0xE0);
        return true;
    }
    // Factor 5's Rogue Leader (the Red Two port this runtime comes from) embeds a second DOL-format image (its main code and data) inside one of
    // the DOL's sections and maps it to virtual addresses (0x7FC00000+) with its own MMU
    // page tables. Add that image's sections at their virtual addresses; the container
    // section stops being code.
    bool addEmbedded(uint32_t at) {
        const Section* c = find(at);
        if (!c) return false;
        const uint32_t base = c->fileOff + (at - c->addr);
        auto be = [&](size_t o) {
            o += base;
            return uint32_t(file[o]) << 24 | uint32_t(file[o + 1]) << 16 | uint32_t(file[o + 2]) << 8 | file[o + 3];
        };
        std::vector<Section> add;
        for (int i = 0; i < 18; i++) {
            Section s;
            s.fileOff = base + be(i * 4);
            s.addr = be(0x48 + i * 4);
            s.size = be(0x90 + i * 4);
            s.text = i < 7;
            s.name = std::string("V") + (i < 7 ? "T" : "D") + std::to_string(i < 7 ? i : i - 7);
            if (!s.size) continue;
            if (s.fileOff + s.size > c->fileOff + c->size) return false;
            add.push_back(s);
        }
        for (auto& s : sections)
            if (s.addr == c->addr) s.text = false;
        sections.insert(sections.end(), add.begin(), add.end());
        embeddedBss.push_back({be(0xD8), be(0xDC)});
        return true;
    }
    std::vector<std::pair<uint32_t, uint32_t>> embeddedBss;

    // A relocatable module (REL) the game links at run time, here linked ahead of time at the
    // addresses it gets (layout.txt "rel <disc path> <module addr> <bss addr>"). The Twin Snakes'
    // own code is shared/mgso.rel: main.dol only holds the SDK and a loader that copies the
    // module to 0x7F008000 (virtual memory), allocates its bss on the heap and calls OSLink.
    // Its relocations are applied here exactly as OSLink applies them at run time (main.dol is
    // module 0: its symbols are absolute addresses), so the code and data the analysis reads
    // are what the game runs. The module's prolog, epilog and unresolved entries become
    // function entries (the loader calls them through pointers).
    std::string sourcePath;  // the disc image or main.dol given on the command line
    bool fromDisc = false;
    std::vector<uint32_t> moreEntries;
    uint64_t dolHash = 0;
    std::vector<uint64_t> relHashes;  // per addRel, of the file as read

    bool readModule(const std::string& name, std::vector<uint8_t>& out, std::string& err) const {
        std::string data;
        if (fromDisc) {
            auto disc = disc::open(sourcePath, err);
            if (!disc || !disc::readFile(*disc, name, data, err)) return false;
        } else {
            // a main.dol on its own: the module next to it (its file name only)
            std::string dir = sourcePath;
            const size_t slash = dir.find_last_of("/\\");
            dir = slash == std::string::npos ? std::string() : dir.substr(0, slash + 1);
            const size_t ns = name.find_last_of('/');
            const std::string p = dir + (ns == std::string::npos ? name : name.substr(ns + 1));
            FILE* f = fopen(p.c_str(), "rb");
            if (!f) {
                err = "cannot open " + p;
                return false;
            }
            fseek(f, 0, SEEK_END);
            data.resize(size_t(ftell(f)));
            fseek(f, 0, SEEK_SET);
            const bool ok = fread(data.data(), 1, data.size(), f) == data.size();
            fclose(f);
            if (!ok) {
                err = "cannot read " + p;
                return false;
            }
        }
        out.assign(data.begin(), data.end());
        return true;
    }

    bool addRel(const std::string& name, uint32_t moduleAddr, uint32_t bssAddr, std::string& err) {
        std::vector<uint8_t> file;
        if (!readModule(name, file, err)) return false;
        relHashes.push_back(fnv1a64(file.data(), file.size()));
        rel::Linked linked;
        if (!rel::link(file, moduleAddr, bssAddr, linked, err, name)) return false;
        // the module's sections join the image (its bytes appended to the file)
        const uint32_t base = uint32_t(this->file.size());
        this->file.insert(this->file.end(), file.begin(), file.end());
        for (const auto& ls : linked.sections) {
            if (!ls.fileOff) continue;
            Section s;
            s.fileOff = base + ls.fileOff;
            s.addr = ls.addr;
            s.size = ls.size;
            s.text = ls.exec;
            s.name = std::string("R") + std::to_string(ls.index);
            sections.push_back(s);
        }
        moreEntries.insert(moreEntries.end(), linked.entries.begin(), linked.entries.end());
        fprintf(stderr, "module %s (id %u): linked at %08X, bss at %08X (%u bytes)\n", name.c_str(), linked.id, moduleAddr,
                bssAddr, linked.bssSize);
        return true;
    }

    // The program with its modules linked, as one DOL (tools/decomp.py reads the game's code and data from it).
    // main.dol's sections keep their slots, a module's take the free ones.
    std::vector<uint8_t> linkedDol() const {
        std::vector<uint8_t> out = file;
        auto put = [&](size_t o, uint32_t v) {
            for (int k = 0; k < 4; k++) out[o + size_t(k)] = uint8_t(v >> (24 - 8 * k));
        };
        for (const auto& s : sections) {
            if (s.name[0] != 'R') continue;
            for (int i = s.text ? 0 : 7; i < (s.text ? 7 : 18); i++) {
                const size_t sz = size_t(0x90 + i * 4);
                if (out[sz] | out[sz + 1] | out[sz + 2] | out[sz + 3]) continue;
                put(size_t(i) * 4, s.fileOff);
                put(size_t(0x48 + i * 4), s.addr);
                put(sz, s.size);
                break;
            }
        }
        return out;
    }

    const Section* find(uint32_t a) const {
        for (auto& s : sections)
            if (a >= s.addr && a < s.end()) return &s;
        return nullptr;
    }
    bool isText(uint32_t a) const {
        auto* s = find(a);
        return s && s->text;
    }
    uint32_t word(uint32_t a) const {
        auto* s = find(a);
        if (!s || a + 4 > s->end()) return 0;
        const uint8_t* p = &file[s->fileOff + (a - s->addr)];
        return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
    }
};
