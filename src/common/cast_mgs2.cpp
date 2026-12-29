// Metal Gear Solid 2's characters. A body is triangle strips a bone at a time, its points measured from the bone, with one
// weight: how much of the point moves with the bone, the rest with the bone's parent. Hair, coats and the bodies of the
// cutscenes are of another kind, with up to four bones a point; strands of hair are fixed to the head here.
// The pictures of an archive are a piece of the PlayStation 2's video memory, uploaded as 32-bit pixels and read back as 8-
// or 4-bit ones: the order of its blocks and columns is in Sony's public "Graphics Synthesizer User's Manual", chapter 8.
#include "cast_mgs2.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>

namespace cast {

namespace {
struct Le {
    const Bytes& b;
    bool bad = false;
    bool room(size_t o, size_t n) {
        if (o + n <= b.size() && o + n >= o) return true;
        bad = true;
        return false;
    }
    uint32_t u32(size_t o) { return room(o, 4) ? b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (uint32_t(b[o + 3]) << 24) : 0; }
    int32_t s32(size_t o) { return int32_t(u32(o)); }
    int16_t s16(size_t o) { return room(o, 2) ? int16_t(b[o] | (b[o + 1] << 8)) : int16_t(0); }
    uint8_t u8(size_t o) { return room(o, 1) ? b[o] : uint8_t(0); }
    float f(size_t o) {
        const uint32_t v = u32(o);
        float r;
        memcpy(&r, &v, 4);
        return r;
    }
};

// where a pixel is in video memory: its block in a page, its place in the block
const uint8_t kBlock32[4][8] = {{0, 1, 4, 5, 16, 17, 20, 21}, {2, 3, 6, 7, 18, 19, 22, 23}, {8, 9, 12, 13, 24, 25, 28, 29}, {10, 11, 14, 15, 26, 27, 30, 31}};
const uint8_t kBlock4[8][4] = {{0, 2, 8, 10}, {1, 3, 9, 11}, {4, 6, 12, 14}, {5, 7, 13, 15}, {16, 18, 24, 26}, {17, 19, 25, 27}, {20, 22, 28, 30}, {21, 23, 29, 31}};
const uint8_t kColumn32[2][8] = {{0, 1, 4, 5, 8, 9, 12, 13}, {2, 3, 6, 7, 10, 11, 14, 15}};
const uint8_t kColumn8[4][16] = {{0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54},
                                 {8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62},
                                 {33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23},
                                 {41, 45, 57, 61, 9, 13, 25, 29, 43, 47, 59, 63, 11, 15, 27, 31}};
const uint8_t kColumn4[4][8] = {{0, 8, 32, 40, 64, 72, 96, 104}, {16, 24, 48, 56, 80, 88, 112, 120}, {65, 73, 97, 105, 1, 9, 33, 41}, {81, 89, 113, 121, 17, 25, 49, 57}};
uint32_t at32(uint32_t x, uint32_t y, uint32_t bp, uint32_t bw) {
    return (bp + ((y / 32) * bw + x / 64) * 32 + kBlock32[(y / 8) % 4][(x / 8) % 8]) * 64 + ((y / 2) % 4) * 16 + kColumn32[y % 2][x % 8];
}
uint32_t at8(uint32_t x, uint32_t y, uint32_t bp, uint32_t bw) {
    const uint32_t c = (y / 4) % 4;
    return (bp + ((y / 64) * (bw / 2) + x / 128) * 32 + kBlock32[(y / 16) % 4][(x / 16) % 8]) * 256 + c * 64 + kColumn8[y % 4][(c % 2 ? x ^ 4 : x) % 16];
}
uint32_t at4(uint32_t x, uint32_t y, uint32_t bp, uint32_t bw) {
    const uint32_t c = (y / 4) % 4, q = (c % 2 ? x ^ 4 : x) % 32;
    return (bp + ((y / 128) * (bw / 2) + x / 128) * 32 + kBlock4[(y / 16) % 8][(x / 32) % 4]) * 512 + c * 128 + kColumn4[y % 4][q % 8] + (q / 8) * 2;
}
Bytes upload(const uint8_t* from, size_t bytes) {  // as 32-bit pixels into rows of 64
    const uint32_t rows = uint32_t(bytes / 256);
    Bytes m;
    for (uint32_t y = 0; y < rows; y++)
        for (uint32_t x = 0; x < 64; x++) {
            const size_t to = size_t(at32(x, y, 0, 1)) * 4;
            if (to + 4 > m.size()) m.resize((to + 0x2000) & ~size_t(0x1FFF));
            memcpy(&m[to], from + (size_t(y) * 64 + x) * 4, 4);
        }
    return m;
}
}  // namespace

// The archive: eight words (blocks of 256 bytes of pixels, of palettes, the number of pictures, where both are), then a
// record for each picture: its place in a bigger one, its name, and the graphics registers to set for it (value, number).
bool Ps2Textures::open(Bytes file, bool wide) {
    Le in{file};
    const uint32_t pixels = in.u32(4) * 256, pal = in.u32(12) * 256, count = in.u32(16), pixelsAt = in.u32(24), palAt = in.u32(28);
    const size_t each = wide ? 0xC0 : 0xA0;
    if (in.bad || count > 2000 || pixelsAt > file.size() || palAt > file.size()) return false;
    for (uint32_t i = 0; i < count; i++) {
        const size_t o = 0x20 + each * i;
        Entry e{};
        for (int k = 0; k < 4; k++) e.rect[k] = in.f(o + 4 * k);
        const uint32_t name = in.u32(o + 16);
        for (size_t q = o + 0x20; q + 16 <= o + each; q += 8)
            if (in.u32(q + 8) == 6 && in.u32(q + 12) == 0) e.tex0 = in.u32(q) | (uint64_t(in.u32(q + 4)) << 32);
        if (e.tex0) entries_[name] = e;
    }
    if (in.bad) return false;
    video_ = upload(&file[pixelsAt], std::min<size_t>(pixels, file.size() - pixelsAt));
    palettes_ = upload(&file[palAt], std::min<size_t>(pal, file.size() - palAt));
    return true;
}

bool Ps2Textures::picture(uint32_t name, Picture& out) const {
    const auto it = entries_.find(name);
    if (it == entries_.end()) return false;
    const uint64_t t = it->second.tex0;
    const uint32_t bp = t & 0x3FFF, bw = (t >> 14) & 63, format = (t >> 20) & 63, tw = 1u << ((t >> 26) & 15), th = 1u << ((t >> 30) & 15);
    const uint32_t cbp = (t >> 37) & 0x3FFF, csa = (t >> 56) & 31;
    const float* r = it->second.rect;
    const int x0 = std::max(int(std::lround(r[0] * tw - 0.5f)), 0), y0 = std::max(int(std::lround(r[1] * th - 0.5f)), 0);
    out.w = std::min<int>(int(std::lround(r[2] * tw)) + 1, int(tw) - x0), out.h = std::min<int>(int(std::lround(r[3] * th)) + 1, int(th) - y0);
    if (out.w <= 0 || out.h <= 0 || out.w > 1024 || out.h > 1024) return false;
    out.rgba.assign(size_t(out.w) * out.h * 4, 0);
    uint32_t pal[256] = {};
    const uint32_t colors = format == 0x13 ? 256 : 16;
    if (format == 0x13 || format == 0x14)
        for (uint32_t k = 0; k < colors; k++) {
            // (the palette's rows are 16 wide; of a 256-color one the second and third eight of each 32 are swapped)
            const uint32_t q = colors == 256 ? (k & ~0x18u) | ((k & 8) << 1) | ((k & 16) >> 1) : k;
            const uint32_t x = colors == 256 ? q % 16 : csa % 2 * 8 + q % 8, y = colors == 256 ? q / 16 : csa / 2 % 8 * 2 + q / 8;
            const size_t at = size_t(at32(x, y, cbp, 1)) * 4;
            if (at + 4 <= palettes_.size()) memcpy(&pal[k], &palettes_[at], 4);
        }
    for (int y = 0; y < out.h; y++)
        for (int x = 0; x < out.w; x++) {
            uint32_t c = 0;
            const uint32_t px = uint32_t(x0 + x), py = uint32_t(y0 + y);
            if (format == 0x13) {
                const uint32_t a = at8(px, py, bp, bw);
                if (a < video_.size()) c = pal[video_[a]];
            } else if (format == 0x14) {
                const uint32_t a = at4(px, py, bp, bw);
                if (a / 2 < video_.size()) c = pal[(video_[a / 2] >> ((a & 1) * 4)) & 15];
            } else if (format <= 1) {
                const size_t a = size_t(at32(px, py, bp, bw)) * 4;
                if (a + 4 <= video_.size()) memcpy(&c, &video_[a], 4);
                if (format == 1) c |= 0x80000000u;
            } else {
                return false;
            }
            const uint32_t alpha = std::min<uint32_t>((c >> 24) * 255 / 128, 255);
            c = (c & 0xFFFFFF) | (alpha << 24);
            memcpy(&out.rgba[(size_t(y) * out.w + x) * 4], &c, 4);
        }
    return true;
}

namespace {

// Strips as the machine drew them (a point can say that no triangle ends at it) into strips whose front is where the
// normals point
}  // namespace
void addStrips(Mesh& m, const std::vector<bool>& ends, size_t from) {
    auto facing = [&](uint16_t a, uint16_t b, uint16_t c) {
        const Vertex &x = m.verts[a], &y = m.verts[b], &z = m.verts[c];
        float u[3], v[3], n[3] = {};
        for (int k = 0; k < 3; k++) u[k] = y.pos[k] - x.pos[k], v[k] = z.pos[k] - x.pos[k], n[k] = x.nrm[k] + y.nrm[k] + z.nrm[k];
        return (u[1] * v[2] - u[2] * v[1]) * n[0] + (u[2] * v[0] - u[0] * v[2]) * n[1] + (u[0] * v[1] - u[1] * v[0]) * n[2];
    };
    const size_t count = m.verts.size() - from;
    for (size_t i = 2; i < count;) {
        if (!ends[i]) {
            i++;
            continue;
        }
        size_t to = i;
        while (to < count && ends[to]) to++;
        // points i-2 .. to-1
        float turn = 0;
        for (size_t k = i; k < to; k++) turn += facing(uint16_t(from + k - 2), uint16_t(from + k - 1), uint16_t(from + k)) * ((k - i) & 1 ? -1.f : 1.f);
        std::vector<uint16_t> s;
        if (turn < 0) s.push_back(uint16_t(from + i - 2));
        for (size_t k = i - 2; k < to; k++) s.push_back(uint16_t(from + k));
        m.strips.push_back(std::move(s));
        i = to;
    }
}

namespace {
struct Pictures {
    std::vector<Ps2Textures> sets;
    std::map<std::pair<uint32_t, uint32_t>, int> made;
    std::set<uint32_t> missing;
    // The color picture with its creases (the overlay, drawn over it on the same coordinates) already on it
    int get(uint32_t color, uint32_t overlay, Body& body) {
        const auto key = std::pair(color, overlay);
        if (auto it = made.find(key); it != made.end()) return it->second;
        Picture p, o;
        int at = -1;
        for (const auto& s : sets)
            if (s.picture(color, p)) {
                at = int(body.pictures.size());
                break;
            }
        if (at < 0) {
            missing.insert(color);
            return made[key] = -1;
        }
        if (overlay)
            for (const auto& s : sets)
                if (s.picture(overlay, o)) {
                    // (creases drawn finer than the color stay as fine)
                    if (o.w * o.h > p.w * p.h) {
                        Picture big{o.w, o.h, Bytes(size_t(o.w) * o.h * 4)};
                        for (int y = 0; y < o.h; y++)
                            for (int x = 0; x < o.w; x++) {
                                const float fx = std::clamp((x + 0.5f) * p.w / o.w - 0.5f, 0.f, float(p.w - 1)), fy = std::clamp((y + 0.5f) * p.h / o.h - 0.5f, 0.f, float(p.h - 1));
                                const int ix = std::min(int(fx), std::max(p.w - 2, 0)), iy = std::min(int(fy), std::max(p.h - 2, 0));
                                const float ax = fx - ix, ay = fy - iy;
                                const int jx = std::min(ix + 1, p.w - 1), jy = std::min(iy + 1, p.h - 1);
                                for (int c = 0; c < 4; c++) {
                                    auto q = [&](int a, int b) { return float(p.rgba[(size_t(b) * p.w + a) * 4 + c]); };
                                    big.rgba[(size_t(y) * o.w + x) * 4 + c] = uint8_t((q(ix, iy) * (1 - ax) + q(jx, iy) * ax) * (1 - ay) + (q(ix, jy) * (1 - ax) + q(jx, jy) * ax) * ay + 0.5f);
                                }
                            }
                        p = std::move(big);
                    }
                    for (int y = 0; y < p.h; y++)
                        for (int x = 0; x < p.w; x++) {
                            const uint8_t* s4 = &o.rgba[(size_t(y * o.h / p.h) * o.w + x * o.w / p.w) * 4];
                            uint8_t* d4 = &p.rgba[(size_t(y) * p.w + x) * 4];
                            for (int c = 0; c < 3; c++) d4[c] = uint8_t((d4[c] * (255 - s4[3]) + s4[c] * s4[3] + 127) / 255);
                        }
                    break;
                }
        body.pictures.push_back(std::move(p));
        return made[key] = at;
    }
};

}  // namespace
Mesh::Alpha alphaOf(const Picture& p) {
    size_t clear = 0;
    for (size_t i = 3; i < p.rgba.size(); i += 4) clear += p.rgba[i] < 128;
    return clear * 200 > p.rgba.size() / 4 ? Mesh::kCutout : Mesh::kOpaque;
}

namespace {
bool readKms(const Bytes& file, bool wide, Pictures& pics, Body& body, bool whole, int fixed, std::string& err) {
    Le in{file};
    const uint32_t bones = in.u32(4), parts = in.u32(8);
    const size_t boneSize = wide ? 0x50 : 0x40, meshSize = wide ? 0x60 : 0x30;
    if (in.bad || !bones || parts < bones || parts > 100 || (whole && bones != uint32_t(kBones))) return (err = "not a body of this game's"), false;
    std::vector<Bone> all;
    for (uint32_t i = 0; i < parts; i++) {
        const size_t o = 0x40 + boneSize * i;
        Bone b;
        b.parent = in.s32(o + 44);
        if (b.parent >= int(i)) return (err = "a damaged body"), false;
        for (int k = 0; k < 3; k++) b.off[k] = in.f(o + 32 + 4 * k), b.org[k] = b.off[k] + (b.parent >= 0 ? all[b.parent].org[k] : 0);
        // (a part after the skeleton's is a second one of the bone it names: at its place, whatever it says of its own)
        if (i >= bones && b.parent >= 0) memcpy(b.org, all[b.parent].org, sizeof b.org);
        all.push_back(b);
    }
    if (whole) body.bones.assign(all.begin(), all.begin() + kBones);
    for (uint32_t i = 0; i < parts; i++) {
        const size_t o = 0x40 + boneSize * i;
        const uint32_t count = in.u32(o + 4), first = in.u32(o + 48);
        if (count > 1000) return (err = "a damaged body"), false;
        // (parts after the skeleton's hang on one of its bones)
        int own = int(i);
        while (own >= int(bones)) own = all[own].parent;
        for (uint32_t k = 0; k < count; k++) {
            const size_t q = first + meshSize * k;
            const uint32_t flags = in.u32(q), n = in.u32(q + 4);
            const uint32_t color = in.u32(q + 8), over = in.u32(q + (wide ? 16 : 12));
            const uint32_t pos = in.u32(q + (wide ? 32 : 20)), nrm = in.u32(q + (wide ? 40 : 24)), uv = in.u32(q + (wide ? 48 : 28));
            if (in.bad || n > 4096) return (err = "a damaged body"), false;
            Mesh m;
            m.bone = whole ? std::max(own, 0) : fixed;
            m.picture = pics.get(color, over, body);
            if (m.picture < 0) continue;
            m.alpha = alphaOf(body.pictures[m.picture]);
            std::vector<bool> ends;
            const int parent = whole ? (own >= 0 ? all[own].parent : -1) : -1;
            for (uint32_t v = 0; v < n; v++) {
                Vertex x;
                const float* base = whole ? all[i].org : body.bones[fixed].org;
                for (int c = 0; c < 3; c++) {
                    x.pos[c] = in.s16(pos + 8 * v + 2 * c) + base[c] + (whole ? 0 : all[i].org[c]);
                    x.nrm[c] = -in.s16(nrm + 8 * v + 2 * c) / 4096.f;
                }
                for (int c = 0; c < 2 && uv; c++) x.uv[c] = in.s16(uv + 4 * v + 2 * c) / 4096.f;
                const int w = flags & 1 && parent >= 0 ? std::clamp((in.s16(pos + 8 * v + 6) + 16) / 32, 0, 128) : 128;
                x.bone[0] = uint8_t(m.bone), x.weight[0] = uint8_t(w);
                if (w < 128) x.bone[1] = uint8_t(parent), x.weight[1] = uint8_t(128 - w);
                if (!w) x.bone[0] = uint8_t(parent), x.weight[0] = 128, x.bone[1] = 0xFF, x.weight[1] = 0;
                m.verts.push_back(x);
                ends.push_back(!(uint16_t(in.s16(nrm + 8 * v + 6)) & 0x8000));
            }
            addStrips(m, ends, 0);
            if (!m.strips.empty()) body.meshes.push_back(std::move(m));
        }
    }
    return in.bad ? (err = "a damaged body", false) : true;
}

// Hair, coats, and the bodies of cutscenes: points measured from the model's own origin, in sixteenths of a millimeter, each
// moved by up to four bones of the eight in a list its mesh has. body has its bones already (whole: takes them from here, the first 21
// of the model's; what hangs on those, the face, the fingers, stays with them).
bool readEvm(const Bytes& file, bool wide, Pictures& pics, Body& body, bool whole, std::string& err) {
    Le in{file};
    const uint32_t bones = in.u32(4), meshes = in.u32(wide ? 0x2C : 0x28), first = in.u32(wide ? 0x30 : 0x2C);
    if (in.bad || meshes > 1000 || !bones || bones > 200 || (whole && bones < uint32_t(kBones))) return (err = "not a model of this game's"), false;
    std::vector<Bone> own;
    for (uint32_t i = 0; i < bones; i++) {
        const size_t o = (wide ? 0x40 : 0x30) + 0x40 * size_t(i);
        Bone b;
        b.parent = in.s32(o + 4);
        if (b.parent >= int(i)) return (err = "a damaged model"), false;
        for (int k = 0; k < 3; k++) b.off[k] = in.f(o + 8 + 4 * k), b.org[k] = b.off[k] + (b.parent >= 0 ? own[b.parent].org[k] : 0);
        own.push_back(b);
    }
    // which of the body's bones each of its bones is, or hangs on
    std::vector<int> as(bones, 0);
    float at[3] = {};
    if (whole) {
        body.bones.assign(own.begin(), own.begin() + kBones);
        for (uint32_t i = 0; i < bones; i++) as[i] = i < uint32_t(kBones) ? int(i) : as[std::max(own[i].parent, 0)];
    } else {
        // hair and coats begin at some bone of the body, and go on with the bones after it where they lie on them: at the one
        // where the most of theirs fit, the head when none does
        int best = -1;
        for (int root : {12, 11, 2, 0, 1}) {
            std::vector<int> to(bones, root);
            int fit = 0;
            for (uint32_t i = 1; i < bones; i++) {
                const int up = to[std::max(own[i].parent, 0)];
                to[i] = up;
                for (int b = 0; b < kBones; b++) {
                    if (body.bones[b].parent != up || as.size() != bones) continue;
                    float d = 0;
                    for (int k = 0; k < 3; k++) d = std::max(d, std::fabs(body.bones[b].off[k] - own[i].off[k]));
                    if (d < 1.5f) to[i] = b, fit++;
                }
            }
            if (fit > best) best = fit, as = to;
        }
        memcpy(at, body.bones[as[0]].org, sizeof at);
    }
    for (uint32_t i = 0; i < meshes; i++) {
        const size_t q = first + (wide ? 0x70 : 0x40) * size_t(i);
        const uint32_t color = in.u32(q + (wide ? 8 : 4)), over = in.u32(q + (wide ? 16 : 8)), n = in.u32(q + (wide ? 32 : 16));
        const uint32_t pos = in.u32(q + (wide ? 0x30 : 0x20)), nrm = in.u32(q + (wide ? 0x38 : 0x24)), uv = in.u32(q + (wide ? 0x40 : 0x28));
        const uint32_t wgt = in.u32(q + (wide ? 0x58 : 0x34));
        if (in.bad || n > 4096) return (err = "a damaged model"), false;
        int list[8];
        for (int k = 0; k < 8; k++) {
            const uint8_t b = in.u8(q + (wide ? 0x28 : 0x18) + k);
            list[k] = b < bones ? as[b] : -1;
        }
        Mesh m;
        m.twoSided = !whole;
        m.picture = pics.get(color, over, body);
        if (m.picture < 0) continue;
        m.alpha = alphaOf(body.pictures[m.picture]);
        std::vector<bool> ends;
        float most[kBones] = {};
        for (uint32_t v = 0; v < n; v++) {
            Vertex x;
            for (int c = 0; c < 3; c++) {
                x.pos[c] = in.s16(pos + 8 * v + 2 * c) / 16.f + at[c];
                x.nrm[c] = -in.s16(nrm + 8 * v + 2 * c) / 4096.f;
            }
            for (int c = 0; c < 2 && uv; c++) x.uv[c] = in.s16(uv + 8 * v + 2 * c) / 4096.f;
            float w[kBones] = {}, all = 0;
            for (int k = 0; k < 4 && wgt; k++) {  // (four weights, then which of the list's bones each is for, times 4)
                const int b = list[(in.u8(wgt + 8 * v + 4 + k) >> 2) & 7], much = in.u8(wgt + 8 * v + k);
                if (much && b >= 0) w[b] += much, all += much;
            }
            if (all <= 0) w[list[0] >= 0 ? list[0] : 0] = all = 1;
            // the four that move it most, together 128
            float kept = 0;
            for (int k = 0; k < 4; k++) {
                const int b = int(std::max_element(w, w + kBones) - w);
                x.bone[k] = w[b] > 0 ? uint8_t(b) : uint8_t(0xFF), x.weight[k] = uint8_t(std::min(255.f, w[b] * 128 / all)), kept += x.weight[k];
                most[b] += w[b] / all, w[b] = 0;
            }
            x.weight[0] = uint8_t(x.weight[0] + 128 - kept);
            m.verts.push_back(x);
            ends.push_back(!(uint16_t(in.s16(pos + 8 * v + 6)) & 0x8000));
        }
        m.bone = int(std::max_element(most, most + kBones) - most);
        addStrips(m, ends, 0);
        if (!m.strips.empty()) body.meshes.push_back(std::move(m));
    }
    return in.bad ? (err = "a damaged model", false) : true;
}
}  // namespace

bool readMgs2(Files& files, const std::vector<Wear>& parts, Body& out, std::string& err) {
    out = Body();
    Pictures pics;
    std::set<uint32_t> opened;
    auto open = [&](uint32_t set) {
        Bytes tri;
        if (!opened.insert(set).second || !files.read('t', set, tri)) return;
        Ps2Textures t;
        if (t.open(std::move(tri), files.wide())) pics.sets.push_back(std::move(t));
    };
    std::vector<Bytes> data(parts.size());
    for (size_t i = 0; i < parts.size(); i++) {
        const Wear& p = parts[i];
        if (p.kind == 't') {
            open(nameHash(p.name));
            continue;
        }
        if (!files.read(p.kind, nameHash(p.name), data[i])) {
            if (!i) return (err = std::string("no ") + p.name + " there"), false;
            continue;
        }
        Le h{data[i]};
        open((p.kind == 'k' ? h.u32(files.wide() ? 16 : 12) : h.u32(files.wide() ? 0x20 : 0x24)) & 0xFFFFFF);
    }
    if (pics.sets.empty()) return (err = std::string("no textures for ") + parts[0].name + " there"), false;
    for (size_t i = 0; i < parts.size(); i++) {
        if (data[i].empty()) continue;
        std::string e;
        const bool ok = parts[i].kind == 'k' ? readKms(data[i], files.wide(), pics, out, !i, parts[i].bone, e) : readEvm(data[i], files.wide(), pics, out, !i, e);
        if (!ok && !i) return (err = e), false;
    }
    if (out.meshes.empty()) return (err = std::string("nothing to draw in ") + parts[0].name), false;
    err.clear();
    for (uint32_t id : pics.missing) {
        char b[16];
        snprintf(b, sizeof b, " %06X", id);
        err += (err.empty() ? "left out what has a texture that is not there:" : "") + std::string(b);
    }
    return true;
}

}  // namespace cast
