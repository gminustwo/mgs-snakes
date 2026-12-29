// cast_mgs3.cpp - Metal Gear Solid 3's characters, from its PlayStation 2 disc.
//
// A model ("MDC ") has bones by name (89 in cutscenes: fingers and a face; 55 or 23 in play), and meshes of packets: a
// texture, points (sixteenths of a millimeter in the body, not in a bone) and what moves them. Its body stands with the arms
// held out; here they hang down, as The Twin Snakes' motions expect of a body.
#include "cast_mgs3.h"

#include "cast_mgs2.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <set>

namespace cast {
namespace {
struct Le {
    const Bytes& b;
    bool bad = false;
    uint32_t u32(size_t o) {
        if (o + 4 > b.size() || o + 4 < o) return bad = true, 0;
        return b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (uint32_t(b[o + 3]) << 24);
    }
    uint16_t u16(size_t o) {
        if (o + 2 > b.size() || o + 2 < o) return bad = true, uint16_t(0);
        return uint16_t(b[o] | (b[o + 1] << 8));
    }
    int16_t s16(size_t o) { return int16_t(u16(o)); }
    uint8_t u8(size_t o) { return o < b.size() ? b[o] : (bad = true, uint8_t(0)); }
    float f(size_t o) {
        const uint32_t v = u32(o);
        float r;
        memcpy(&r, &v, 4);
        return r;
    }
};

// Its bones that are the 21 of the other games (the rest go with the one they hang on). -x, +x as in cast_model.h's order
struct Named {
    uint32_t name;
    int bone;
};
const Named kNamed[] = {{0x72662D, 0},  {0x39E5BE, 1},  {0x35D6AC, 2},                                                    // hips, waist, chest
                        {0x2B713D, 3},  {0x2C5646, 4},  {0x24D686, 5},  {0x2B0E05, 5},  {0x25D67D, 6},                    // an arm (two bones to the forearm)
                        {0xCB693C, 7},  {0xCC4E45, 8},  {0xC4CE85, 9},  {0xCB0604, 9},  {0xC5CE7C, 10},                   // the other
                        {0xC7226C, 11}, {0xC42227, 12},                                                                   // neck, head
                        {0x801C4D, 13}, {0xC93FA4, 14}, {0x251E2D, 15}, {0xC960E6, 16},                                   // a leg
                        {0x7F1C41, 17}, {0xC63F64, 18}, {0xC5162C, 19}, {0xC660A6, 20},
                        {0x35D62C, 2},  {0xC72268, 11}, {0xC42223, 12}, {0xC4221F, 12}};                                  // as hair names them
const int kParents[kBones] = {-1, 0, 1, 2, 3, 4, 5, 2, 7, 8, 9, 2, 11, 0, 13, 14, 15, 0, 17, 18, 19};

struct V3 {
    float x = 0, y = 0, z = 0;
    V3 operator+(V3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(V3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(float s) const { return {x * s, y * s, z * s}; }
};
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 unit(V3 a) {
    const float l = std::sqrt(dot(a, a));
    return l > 0 ? a * (1 / l) : V3{0, -1, 0};
}
struct Turn {  // a rotation, by its rows
    V3 r[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    V3 operator()(V3 v) const { return {dot(r[0], v), dot(r[1], v), dot(r[2], v)}; }
};
Turn then(const Turn& a, const Turn& b) {  // a, then b
    Turn t;
    for (int i = 0; i < 3; i++) t.r[i] = a.r[0] * b.r[i].x + a.r[1] * b.r[i].y + a.r[2] * b.r[i].z;
    return t;
}
Turn fromTo(V3 a, V3 b) {  // the shortest turn of a onto b
    a = unit(a), b = unit(b);
    const V3 v = cross(a, b);
    const float c = dot(a, b), k = 1 / std::max(1 + c, 1e-4f);
    return {{{c + v.x * v.x * k, v.x * v.y * k - v.z, v.x * v.z * k + v.y},
             {v.x * v.y * k + v.z, c + v.y * v.y * k, v.y * v.z * k - v.x},
             {v.x * v.z * k - v.y, v.y * v.z * k + v.x, c + v.z * v.z * k}}};
}

// This game's millimeters are longer: Naked Snake's legs and Solid Snake's
constexpr float kScale = 1.156f;
constexpr float kShoulder = 0.4f;  // radians
}  // namespace

bool readMgs3(Files& files, const std::vector<Wear>& parts, Body& out, std::string& err) {
    out = Body();
    out.bones.resize(kBones);
    std::set<uint32_t> missing;
    Turn turn[kBones];
    V3 from[kBones], to[kBones];
    for (size_t part = 0; part < parts.size(); part++) {
        Bytes data;
        const std::string name = parts[part].name;
        const size_t colon = name.find(':');
        files.lookIn(name.substr(0, colon));
        const uint32_t id = colon == name.npos ? 0 : uint32_t(strtoul(name.c_str() + colon + 1, nullptr, 16));
        if (!files.read('m', id, data) || data.size() < 0x40 || memcmp(data.data(), "MDC ", 4)) {
            if (!part) return (err = std::string("no model ") + parts[part].name + " there"), false;
            continue;
        }
        Le in{data};
        const uint32_t bones = in.u32(4), meshes = in.u32(12), set = in.u32(16), bonesAt = in.u32(20), meshesAt = in.u32(28);
        if (bones > 250 || meshes > 1000) return (err = "a damaged model"), false;
        std::vector<int> as(bones, 0);  // which of the 21 each bone is, or hangs on
        std::vector<bool> itself(bones);
        V3 at[kBones];
        bool known[kBones] = {};
        for (uint32_t i = 0; i < bones; i++) {
            const size_t o = bonesAt + 0x50 * size_t(i);
            const uint32_t name = in.u32(o);
            const int32_t parent = int32_t(in.u32(o + 8));
            if (parent >= int32_t(i)) return (err = "a damaged model"), false;
            as[i] = parent >= 0 ? as[parent] : part ? parts[part].bone : 0;
            for (const Named& n : kNamed)
                if (n.name == name) as[i] = n.bone, itself[i] = true;
            if (itself[i] && !known[as[i]]) known[as[i]] = true, at[as[i]] = V3{in.f(o + 32), in.f(o + 36), in.f(o + 40)} * kScale;
        }
        // (what is worn has its first bone at 0: where that bone of the body is)
        V3 shift;
        if (part && bones) shift = from[as[0]] - V3{in.f(bonesAt + 32), in.f(bonesAt + 36), in.f(bonesAt + 40)} * kScale;
        if (!part) {
            for (int i = 0; i < kBones; i++)
                if (!known[i]) return (err = "not a person's body"), false;
            for (int i = 0; i < kBones; i++) {
                const int p = kParents[i];
                from[i] = at[i];
                to[i] = p < 0 ? V3{} : to[p] + turn[p](from[i] - from[p]);
                // the arms: the shoulder falls with the arm, the upper arm straight down, the forearm a little out and forward,
                // the hand as the forearm
                if (i == 3 || i == 7) {
                    const float side = i < 7 ? -1.f : 1.f, c = std::cos(kShoulder), s = std::sin(kShoulder) * side;
                    turn[i] = Turn{{{c, s, 0}, {-s, c, 0}, {0, 0, 1}}};
                } else if (i == 4 || i == 8 || i == 5 || i == 9) {
                    const float side = i < 7 ? -1.f : 1.f;
                    const Turn down{{{0, side, 0}, {-side, 0, 0}, {0, 0, 1}}};  // (side, 0, 0) to (0, -1, 0)
                    const V3 want = i == 4 || i == 8 ? V3{0, -1, 0} : V3{side * 43, -223, 58};
                    turn[i] = then(down, fromTo(down(at[i + 1] - at[i]), want));
                } else if (p >= 0) {
                    turn[i] = i == 6 || i == 10 ? turn[p] : Turn();
                }
                Bone& b = out.bones[i];
                b.parent = p;
                b.org[0] = to[i].x, b.org[1] = to[i].y, b.org[2] = to[i].z;
                for (int k = 0; k < 3; k++) b.off[k] = b.org[k] - (p >= 0 ? out.bones[p].org[k] : 0);
            }
        }
        // Its textures: the set it names, else any other of the stage's
        std::vector<uint32_t> order{set & 0xFFFFFF};
        for (uint32_t s : files.textureSets()) order.push_back(s);
        std::map<uint32_t, Ps2Textures> sets;
        std::map<uint32_t, int> made;
        for (uint32_t m = 0; m < meshes; m++) {
            const size_t q = meshesAt + 0x40 * size_t(m);
            const uint32_t flags = in.u32(q + 4), packets = in.u32(q + 8), first = in.u32(q + 12);
            const bool four = flags & 1;  // points of up to four bones, the bones in each packet; else two, in the mesh
            if (in.bad || packets > 2000) return (err = "a damaged model"), false;
            for (uint32_t j = 0; j < packets; j++) {
                const size_t k = first + 0x20 * size_t(j);
                const uint32_t count = in.u32(k + (four ? 12 : 4)) & 0xFFFF, texture = in.u32(k + (four ? 16 : 12)), points = in.u32(k + (four ? 28 : 24));
                // (a point's size in eights of bytes: more than the usual with a second texture on it, which is left out)
                const size_t each = 8 * size_t(four ? in.u16(k + 14) : in.u32(k + 8)), list = four ? k + 4 : q + 24;
                if (in.bad || count > 4096 || each < (four ? 48u : 24u) || each > 128 || points + each * count > data.size()) return (err = "a damaged model"), false;
                auto it = made.find(texture);
                if (it == made.end()) {
                    Picture p;
                    int number = -1;
                    for (uint32_t s : order) {
                        if (number >= 0) break;
                        if (!sets.count(s)) {
                            Bytes tri;
                            Ps2Textures& t = sets[s];
                            if (files.read('t', s, tri)) t.open(std::move(tri), false);
                        }
                        if (sets[s].picture(texture, p)) number = int(out.pictures.size()), out.pictures.push_back(std::move(p));
                    }
                    if (number < 0) missing.insert(texture);
                    it = made.emplace(texture, number).first;
                }
                if (it->second < 0) continue;
                Mesh mesh;
                mesh.picture = it->second;
                mesh.alpha = alphaOf(out.pictures[mesh.picture]);
                std::vector<bool> ends;
                std::vector<Vertex> moved;
                float most[kBones] = {};
                for (uint32_t v = 0; v < count; v++) {
                    const size_t o = points + each * v;
                    const V3 p = V3{float(in.s16(o)), float(in.s16(o + 2)), float(in.s16(o + 4))} * (kScale / 16) + shift;
                    const V3 n{-in.s16(o + 8) / 4096.f, -in.s16(o + 10) / 4096.f, -in.s16(o + 12) / 4096.f};
                    float w[kBones] = {}, all = 0;
                    auto add = [&](uint32_t pick, float much) {
                        const uint8_t b = in.u8(list + (pick / 4 & 7));
                        if (much > 0 && b < bones) w[as[b]] += much, all += much;
                    };
                    if (four) {
                        const size_t picks[4] = {o + 14, o + 22, o + 30, o + 38};
                        for (int c = 0; c < 4; c++) add(in.u16(picks[c]), in.s16(o + 40 + 2 * c) / 4096.f);
                    } else {
                        const float much = std::clamp(in.s16(o + 14) / 4096.f, 0.f, 1.f);
                        add(0, much), add(in.u16(o + 22), 1 - much);
                    }
                    if (all <= 0) w[as[std::min<uint32_t>(in.u8(list), bones - 1)]] = all = 1;
                    V3 np, nn;
                    for (int b = 0; b < kBones; b++)
                        if (w[b] > 0) np = np + (to[b] + turn[b](p - from[b])) * (w[b] / all), nn = nn + turn[b](n) * (w[b] / all);
                    nn = unit(nn);
                    Vertex x;
                    x.pos[0] = p.x, x.pos[1] = p.y, x.pos[2] = p.z;
                    x.nrm[0] = n.x, x.nrm[1] = n.y, x.nrm[2] = n.z;
                    x.uv[0] = in.s16(o + 16) / 4096.f, x.uv[1] = in.s16(o + 18) / 4096.f;
                    int kept = 0;
                    for (int c = 0; c < 4; c++) {
                        const int b = int(std::max_element(w, w + kBones) - w);
                        x.bone[c] = w[b] > 0 ? uint8_t(b) : uint8_t(0xFF), x.weight[c] = uint8_t(w[b] * 128 / all), kept += x.weight[c];
                        most[b] += w[b] / all, w[b] = 0;
                    }
                    x.weight[0] = uint8_t(x.weight[0] + 128 - kept);
                    mesh.verts.push_back(x);
                    x.pos[0] = np.x, x.pos[1] = np.y, x.pos[2] = np.z;
                    x.nrm[0] = nn.x, x.nrm[1] = nn.y, x.nrm[2] = nn.z;
                    moved.push_back(x);
                    ends.push_back(!(in.u16(o + 6) & 0x8000));
                }
                mesh.bone = int(std::max_element(most, most + kBones) - most);
                addStrips(mesh, ends, 0);  // (which side is the front: as it stood there; with the arms down, the armpits fold)
                mesh.verts = std::move(moved);
                if (!mesh.strips.empty()) out.meshes.push_back(std::move(mesh));
            }
        }
        if (in.bad) return (err = "a damaged model"), false;
    }
    if (out.meshes.empty()) return (err = std::string("no textures for ") + parts[0].name + " there"), false;
    files.lookIn("");
    err.clear();
    for (uint32_t id : missing) {
        char b[16];
        snprintf(b, sizeof b, " %06X", id);
        err += (err.empty() ? "left out what has a texture that is not there:" : "") + std::string(b);
    }
    return true;
}

}  // namespace cast
