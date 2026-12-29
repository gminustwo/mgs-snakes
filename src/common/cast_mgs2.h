#pragma once
// Metal Gear Solid 2's bodies (.kms), hair and coats (.evm) and textures (.tri), from its disc or the Master Collection
#include <initializer_list>

#include "cast_files.h"

namespace cast {

// What a character is put together from: first the body, then hair, glasses, a coat. kind: 'k' .kms, 'e' .evm, 't' a texture
// archive (where a model names one that is not there). What is missing after the body is left out.
struct Wear {
    const char* name = nullptr;
    char kind = 'k';
    int bone = kHead;  // ('k' after the body: the bone it is fixed to; hair and coats know theirs)
};
// true with something in err: read, but for what err says
bool readMgs2(Files& files, const std::vector<Wear>& parts, Body& out, std::string& err);

// The textures of a PlayStation 2 archive (.tri), used by both games
class Ps2Textures {
public:
    bool open(Bytes file, bool wide);
    bool has(uint32_t name) const { return entries_.count(name) != 0; }
    bool picture(uint32_t name, Picture& out) const;  // alpha: 255 is solid

private:
    struct Entry {
        float rect[4];
        uint64_t tex0;
    };
    std::map<uint32_t, Entry> entries_;
    Bytes video_, palettes_;  // the machine's video memory as the archive fills it
};

// Strips as the machine drew them (ends: whether a triangle ends at the point) into the mesh's own; whether a picture has holes
void addStrips(Mesh& m, const std::vector<bool>& ends, size_t from);
Mesh::Alpha alphaOf(const Picture& p);

}  // namespace cast
