// The Twin Snakes' own model (.kmx) and texture archive (.tri) files, read and written. Their layout is in the
// decompilation's headers (decomp/include/Engine/Object.h, Texture.h).
#include "cast_model.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <tuple>

namespace cast {

size_t Body::triangles() const {
    size_t n = 0;
    for (const Mesh& m : meshes)
        for (const auto& s : m.strips) n += s.size() > 2 ? s.size() - 2 : 0;
    return n;
}

bool Mesh::repeats() const {
    for (const Vertex& v : verts)
        for (float x : v.uv)
            if (x < -0.05f || x > 1.05f) return true;
    return false;
}

uint32_t nameHash(const char* name) {
    uint32_t v = 0;
    for (; *name; name++) {
        v = ((v << 5) | (v >> 19)) & 0xFFFFFF;
        v = (v + uint8_t(*name)) & 0xFFFFFF;
    }
    return v;
}

namespace {

// ---- big-endian bytes ----
struct In {
    const Bytes& b;
    bool bad = false;
    uint8_t u8(size_t o) { return o < b.size() ? b[o] : (bad = true, uint8_t(0)); }
    uint16_t u16(size_t o) { return o + 2 <= b.size() ? uint16_t((b[o] << 8) | b[o + 1]) : (bad = true, uint16_t(0)); }
    int16_t s16(size_t o) { return int16_t(u16(o)); }
    uint32_t u32(size_t o) {
        return o + 4 <= b.size() ? (uint32_t(b[o]) << 24) | (uint32_t(b[o + 1]) << 16) | (uint32_t(b[o + 2]) << 8) | b[o + 3]
                                 : (bad = true, 0u);
    }
    float f(size_t o) {
        const uint32_t v = u32(o);
        float r;
        memcpy(&r, &v, 4);
        return r;
    }
};
struct Out {
    Bytes b;
    void u8(uint32_t v) { b.push_back(uint8_t(v)); }
    void u16(uint32_t v) { u8(v >> 8), u8(v); }
    void u32(uint32_t v) { u16(v >> 16), u16(v); }
    void f(float v) {
        uint32_t w;
        memcpy(&w, &v, 4);
        u32(w);
    }
    void align(size_t n) {
        while (b.size() % n) b.push_back(0);
    }
    void put32(size_t o, uint32_t v) {
        for (int i = 0; i < 4; i++) b[o + i] = uint8_t(v >> (24 - 8 * i));
    }
    size_t at() const { return b.size(); }
};

// To powers of two, between the pixels around (which begin again at the edges)
Picture grown(const Picture& p) {
    Picture o;
    o.store = p.store;
    for (o.w = 4; o.w < p.w;) o.w *= 2;
    for (o.h = 4; o.h < p.h;) o.h *= 2;
    if (o.w == p.w && o.h == p.h) return p;
    o.rgba.resize(size_t(o.w) * o.h * 4);
    for (int y = 0; y < o.h; y++)
        for (int x = 0; x < o.w; x++) {
            const float fx = (x + 0.5f) * p.w / o.w - 0.5f + p.w, fy = (y + 0.5f) * p.h / o.h - 0.5f + p.h;
            const int x0 = int(fx), y0 = int(fy);
            const float ax = fx - x0, ay = fy - y0;
            for (int k = 0; k < 4; k++) {
                auto at = [&](int dx, int dy) { return float(p.rgba[(size_t((y0 + dy) % p.h) * p.w + (x0 + dx) % p.w) * 4 + k]); };
                o.rgba[(size_t(y) * o.w + x) * 4 + k] =
                    uint8_t((at(0, 0) * (1 - ax) + at(1, 0) * ax) * (1 - ay) + (at(0, 1) * (1 - ax) + at(1, 1) * ax) * ay + 0.5f);
            }
        }
    return o;
}

uint32_t rgb565(uint16_t v) {
    const uint32_t r = (v >> 11) * 255 / 31, g = ((v >> 5) & 63) * 255 / 63, b = (v & 31) * 255 / 31;
    return r | (g << 8) | (b << 16) | 0xFF000000u;
}

// Half as large each way
Picture halved(const Picture& p) {
    Picture o;
    o.w = std::max(p.w / 2, 1), o.h = std::max(p.h / 2, 1), o.store = p.store;
    o.rgba.resize(size_t(o.w) * o.h * 4);
    for (int y = 0; y < o.h; y++)
        for (int x = 0; x < o.w; x++) {
            uint32_t c[4] = {}, there = 0;
            for (int k = 0; k < 4; k++) {
                const uint8_t* s = &p.rgba[(size_t(std::min(2 * y + k / 2, p.h - 1)) * p.w + std::min(2 * x + k % 2, p.w - 1)) * 4];
                for (int i = 0; i < 3; i++) c[i] += s[i] * uint32_t(s[3] + 1);  // (what is clear has no say in the color)
                c[3] += s[3], there += uint32_t(s[3] + 1);
            }
            uint8_t* d = &o.rgba[(size_t(y) * o.w + x) * 4];
            for (int i = 0; i < 3; i++) d[i] = uint8_t(c[i] / there);
            d[3] = uint8_t(c[3] / 4);
        }
    return o;
}

// A picture in the console's 4 bits a pixel (CMPR): tiles of 8 x 8, each of four blocks of 4 x 4 with two colors and two
// between them, or one between them and clear
void packed(const Picture& p, Bytes& out) {
    auto to565 = [](const float* c) {
        auto q = [](float v, int most) { return uint16_t(std::clamp(v, 0.f, 255.f) * most / 255 + 0.5f); };
        return uint16_t(q(c[0], 31) << 11 | q(c[1], 63) << 5 | q(c[2], 31));
    };
    auto block = [&](int x0, int y0) {
        float px[16][3], mid[3] = {}, n = 0;
        bool clear[16], any = false;
        for (int k = 0; k < 16; k++) {
            const uint8_t* s = &p.rgba[(size_t(std::min(y0 + k / 4, p.h - 1)) * p.w + std::min(x0 + k % 4, p.w - 1)) * 4];
            clear[k] = s[3] < 128, any |= clear[k];
            for (int i = 0; i < 3; i++) px[k][i] = s[i], mid[i] += clear[k] ? 0 : s[i];
            n += !clear[k];
        }
        uint16_t a = 0, b = 0;
        if (n) {
            for (float& v : mid) v /= n;
            // along the line on which the colors differ most
            float cov[6] = {}, axis[3] = {1, 1, 1};
            for (int k = 0; k < 16; k++)
                if (!clear[k]) {
                    const float r = px[k][0] - mid[0], g = px[k][1] - mid[1], u = px[k][2] - mid[2];
                    cov[0] += r * r, cov[1] += r * g, cov[2] += r * u, cov[3] += g * g, cov[4] += g * u, cov[5] += u * u;
                }
            for (int i = 0; i < 6; i++) {
                const float v[3] = {cov[0] * axis[0] + cov[1] * axis[1] + cov[2] * axis[2], cov[1] * axis[0] + cov[3] * axis[1] + cov[4] * axis[2],
                                    cov[2] * axis[0] + cov[4] * axis[1] + cov[5] * axis[2]};
                const float l = std::max({std::fabs(v[0]), std::fabs(v[1]), std::fabs(v[2])});
                if (l < 1e-3f) break;
                for (int c = 0; c < 3; c++) axis[c] = v[c] / l;
            }
            const float len = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2];
            float lo = 1e9f, hi = -1e9f;
            for (int k = 0; k < 16; k++)
                if (!clear[k]) {
                    const float t = ((px[k][0] - mid[0]) * axis[0] + (px[k][1] - mid[1]) * axis[1] + (px[k][2] - mid[2]) * axis[2]) / len;
                    lo = std::min(lo, t), hi = std::max(hi, t);
                }
            const float in = (hi - lo) / 32;  // (the ends a little inwards: closer to most of them)
            float c0[3], c1[3];
            for (int i = 0; i < 3; i++) c0[i] = mid[i] + axis[i] * (hi - in), c1[i] = mid[i] + axis[i] * (lo + in);
            a = to565(c0), b = to565(c1);
        }
        // (the larger first: four colors; the smaller or the same: three and clear)
        if (any ? a > b : a < b) std::swap(a, b);
        float pal[4][3];
        for (int i = 0; i < 2; i++) {
            const uint32_t c = rgb565(i ? b : a);
            for (int k = 0; k < 3; k++) pal[i][k] = float(c >> (8 * k) & 255);
        }
        const bool three = a <= b;
        for (int k = 0; k < 3; k++) pal[2][k] = three ? (pal[0][k] + pal[1][k]) / 2 : (pal[0][k] * 5 + pal[1][k] * 3) / 8, pal[3][k] = (pal[0][k] * 3 + pal[1][k] * 5) / 8;
        uint32_t bits = 0;
        for (int k = 0; k < 16; k++) {
            int best = 3;
            float least = 1e9f;
            for (int i = 0; i < (three ? 3 : 4) && !clear[k]; i++) {
                const float r = px[k][0] - pal[i][0], g = px[k][1] - pal[i][1], u = px[k][2] - pal[i][2], d = r * r * 0.5f + g * g + u * u * 0.3f;
                if (d < least) least = d, best = i;
            }
            bits = bits << 2 | uint32_t(best);
        }
        for (uint32_t v : {uint32_t(a >> 8), uint32_t(a & 255), uint32_t(b >> 8), uint32_t(b & 255), bits >> 24, bits >> 16 & 255, bits >> 8 & 255, bits & 255}) out.push_back(uint8_t(v));
    };
    for (int y = 0; y < p.h; y += 8)
        for (int x = 0; x < p.w; x += 8)
            for (int k = 0; k < 4; k++) block(x + 4 * (k & 1), y + 4 * (k >> 1));
}

// The strip with every triangle turned over: backwards, or with its first point twice where that alone would not do it.
// (The console's front is the side the points go round clockwise, a body's here the other one)
std::vector<uint16_t> turned(std::vector<uint16_t> s) {
    if (s.size() & 1) std::reverse(s.begin(), s.end());
    else if (!s.empty()) s.insert(s.begin(), s[0]);
    return s;
}

// Triangles (points round the front, as the console goes) into strips as long as they get, of at most ten sets of weights
// each: the chip has ten matrices at a time. Where a strip can only go on over its other edge, a point stands twice.
std::vector<std::vector<uint16_t>> makeStrips(const std::vector<std::array<uint16_t, 3>>& triangles, const std::vector<int>& sets) {
    std::map<std::pair<uint16_t, uint16_t>, std::vector<uint32_t>> edges;
    for (uint32_t i = 0; i < triangles.size(); i++)
        for (int k = 0; k < 3; k++) edges[{triangles[i][k], triangles[i][(k + 1) % 3]}].push_back(i);
    std::vector<uint32_t> usedBy(triangles.size(), 0);  // ~0: drawn; else the last try that went over it
    uint32_t tries = 0;
    auto free = [&](uint16_t a, uint16_t b, uint16_t& third) -> int {
        const auto it = edges.find({a, b});
        if (it == edges.end()) return -1;
        for (uint32_t i : it->second)
            if (usedBy[i] != ~0u && usedBy[i] != tries) {
                for (int k = 0; k < 3; k++)
                    if (triangles[i][k] == a && triangles[i][(k + 1) % 3] == b) third = triangles[i][(k + 2) % 3];
                return int(i);
            }
        return -1;
    };
    auto neighbors = [&](uint32_t i) {
        int n = 0;
        uint16_t t;
        for (int k = 0; k < 3; k++) n += free(triangles[i][(k + 1) % 3], triangles[i][k], t) >= 0;
        return n;
    };
    std::vector<std::vector<uint16_t>> out;
    size_t left = triangles.size();
    std::set<std::pair<int, uint32_t>> waiting;  // (how many neighbors are left, which)
    std::vector<int> has(triangles.size());
    tries++;
    for (uint32_t i = 0; i < triangles.size(); i++) waiting.emplace(has[i] = neighbors(i), i);
    while (left) {
        // where to begin: a triangle with the fewest neighbors left
        const int from = int(waiting.begin()->second);
        std::vector<uint16_t> best;
        std::vector<uint32_t> bestDrawn;
        for (int k = 0; k < 3; k++) {
            tries++;
            const auto& t = triangles[from];
            std::vector<uint16_t> s{t[k], t[(k + 1) % 3], t[(k + 2) % 3]};
            std::vector<uint32_t> drawn{uint32_t(from)};
            std::set<int> chip{sets[t[0]], sets[t[1]], sets[t[2]]};
            usedBy[from] = tries;
            auto go = [&](uint16_t a, uint16_t b, size_t place) {  // the triangle after a, b, drawn as the place-th of the strip
                uint16_t c = 0;
                const int i = place & 1 ? free(b, a, c) : free(a, b, c);
                if (i < 0 || (chip.size() >= 10 && !chip.count(sets[c]))) return false;
                usedBy[i] = tries, drawn.push_back(uint32_t(i)), chip.insert(sets[c]), s.push_back(c);
                return true;
            };
            while (s.size() < 4000) {
                const size_t n = s.size();
                if (go(s[n - 2], s[n - 1], n - 2)) continue;
                const uint16_t a = s[n - 3], c = s[n - 1];
                s.insert(s.end() - 1, a);
                if (!go(a, c, n - 1)) {
                    s.erase(s.end() - 2);
                    break;
                }
            }
            if (drawn.size() > bestDrawn.size() || (drawn.size() == bestDrawn.size() && s.size() < best.size())) best = std::move(s), bestDrawn = std::move(drawn);
        }
        for (uint32_t i : bestDrawn) usedBy[i] = ~0u, waiting.erase({has[i], i});
        left -= bestDrawn.size();
        tries++;
        for (uint32_t d : bestDrawn)
            for (int k = 0; k < 3; k++)
                if (const auto it = edges.find({triangles[d][(k + 1) % 3], triangles[d][k]}); it != edges.end())
                    for (uint32_t i : it->second)
                        if (usedBy[i] != ~0u)
                            if (const int n = neighbors(i); n != has[i]) waiting.erase({has[i], i}), waiting.emplace(has[i] = n, i);
        out.push_back(std::move(best));
    }
    return out;
}

// ---- GameCube pictures ----
uint32_t rgb5a3(uint16_t v) {
    if (v & 0x8000) return ((v >> 10) & 31) * 255 / 31 | ((((v >> 5) & 31) * 255 / 31) << 8) | (((v & 31) * 255 / 31) << 16) | 0xFF000000u;
    return ((v >> 8) & 15) * 17 | ((((v >> 4) & 15) * 17) << 8) | (((v & 15) * 17) << 16) | ((((v >> 12) & 7) * 255 / 7) << 24);
}
uint32_t ia8(uint16_t v) { return (v & 255) * 0x010101u | (uint32_t(v >> 8) << 24); }

// One picture of a texture palette file at `tpl`
bool readTpl(In& in, size_t tpl, uint32_t index, Picture& p) {
    if (in.u32(tpl) != 0x0020AF30 || index >= in.u32(tpl + 4)) return false;
    const size_t d = tpl + in.u32(tpl + 8) + 8 * index;
    const size_t im = tpl + in.u32(d), pa = in.u32(d + 4) ? tpl + in.u32(d + 4) : 0;
    const int h = in.u16(im), w = in.u16(im + 2);
    const uint32_t fmt = in.u32(im + 4);
    size_t at = tpl + in.u32(im + 8);
    if (in.bad || !w || !h || w > 1024 || h > 1024) return false;
    std::vector<uint32_t> pal;
    if (pa) {
        const uint32_t n = in.u16(pa), pf = in.u32(pa + 4), po = in.u32(pa + 8);
        for (uint32_t i = 0; i < n; i++) {
            const uint16_t v = in.u16(tpl + po + 2 * i);
            pal.push_back(pf == 0 ? ia8(v) : pf == 1 ? rgb565(v) : rgb5a3(v));
        }
    }
    pal.resize(256);
    int bw = 4, bh = 4;
    if (fmt == 0 || fmt == 8 || fmt == 14) bw = bh = 8;
    if (fmt == 1 || fmt == 2 || fmt == 9) bw = 8;
    p.w = w, p.h = h, p.rgba.assign(size_t(w) * h * 4, 0);
    auto set = [&](int x, int y, uint32_t c) {
        if (x < w && y < h) memcpy(&p.rgba[(size_t(y) * w + x) * 4], &c, 4);
    };
    for (int y = 0; y < h; y += bh)
        for (int x = 0; x < w; x += bw) switch (fmt) {
                case 0:
                case 8:
                    for (int r = 0; r < 8; r++)
                        for (int c = 0; c < 8; c += 2) {
                            const uint8_t v = in.u8(at++);
                            for (int k = 0; k < 2; k++) {
                                const uint32_t q = k ? v & 15 : v >> 4;
                                set(x + c + k, y + r, fmt == 8 ? pal[q] : q * 0x11111111u);
                            }
                        }
                    break;
                case 1:
                case 9:
                    for (int r = 0; r < 4; r++)
                        for (int c = 0; c < 8; c++) {
                            const uint8_t v = in.u8(at++);
                            set(x + c, y + r, fmt == 9 ? pal[v] : v * 0x01010101u);
                        }
                    break;
                case 2:
                    for (int r = 0; r < 4; r++)
                        for (int c = 0; c < 8; c++) {
                            const uint8_t v = in.u8(at++);
                            set(x + c, y + r, (v & 15) * 0x111111u | (uint32_t(v >> 4) * 17) << 24);
                        }
                    break;
                case 3:
                case 4:
                case 5:
                    for (int r = 0; r < 4; r++)
                        for (int c = 0; c < 4; c++, at += 2) {
                            const uint16_t v = in.u16(at);
                            set(x + c, y + r, fmt == 3 ? ia8(v) : fmt == 4 ? rgb565(v) : rgb5a3(v));
                        }
                    break;
                case 6:
                    for (int k = 0; k < 16; k++)
                        set(x + k % 4, y + k / 4,
                            in.u8(at + 2 * k + 1) | in.u8(at + 32 + 2 * k) << 8 | in.u8(at + 33 + 2 * k) << 16 | uint32_t(in.u8(at + 2 * k)) << 24);
                    at += 64;
                    break;
                case 14:
                    for (int by = 0; by < 8; by += 4)
                        for (int bx = 0; bx < 8; bx += 4, at += 8) {
                            const uint16_t a = in.u16(at), b = in.u16(at + 2);
                            const uint32_t bits = in.u32(at + 4);
                            uint32_t c[4] = {rgb565(a), rgb565(b), 0, 0};
                            auto mix = [&](int m, int n) {
                                uint32_t r = 0xFF000000u;
                                for (int s = 0; s < 24; s += 8) r |= (((c[0] >> s) & 255) * m + ((c[1] >> s) & 255) * n) / (m + n) << s;
                                return r;
                            };
                            c[2] = a > b ? mix(2, 1) : mix(1, 1);
                            c[3] = a > b ? mix(1, 2) : 0;
                            for (int k = 0; k < 16; k++) set(x + bx + k % 4, y + by + k / 4, c[(bits >> (30 - 2 * k)) & 3]);
                        }
                    break;
                default: return false;
            }
    return !in.bad;
}

constexpr uint32_t kPlain = 0x9576EF;  // the texture that stands for "no bump map" (2x2, gray)
constexpr uint32_t kBlack = 0x11303C;  // the one for "no shine" (2x2)

}  // namespace

namespace {
// roots: nullptr: a whole body; else something worn, whose first bones hang on these of the body's
bool readModel(const Bytes& model, const Bytes& tri, const std::vector<int>* roots, Body& out, std::string& err) {
    In m{model}, t{tri};
    const size_t lev = m.u32(0x5C), pos = lev + m.u32(0x50), nrm = lev + m.u32(0x54), tex = lev + m.u32(0x58), wgt = lev + m.u32(0x4C);
    const int parts = m.s16(lev + 8);
    const size_t part0 = lev + m.u32(lev + 0x10);
    if (m.bad || parts < (roots ? 1 : kBones) || parts > 200 || (roots && out.bones.size() != kBones)) return (err = "not a body"), false;
    // worn: which bone of the body each of its bones goes with, and how far that moves its points
    struct Hang {
        int bone = kHead;
        float by[3] = {};
    };
    std::vector<Hang> hang;
    for (int i = 0, n = 0; roots && i < parts; i++) {
        const size_t p = part0 + 0x48 * i;
        const int parent = m.s16(p + 0x3A);
        Hang h;
        if (parent >= 0 && parent < i) {
            h = hang[parent];
        } else {
            h.bone = roots->empty() ? kHead : (*roots)[std::min<size_t>(n++, roots->size() - 1)];
            for (int k = 0; k < 3; k++) h.by[k] = out.bones[h.bone].org[k] - m.f(p + 0x2C + 4 * k);
        }
        hang.push_back(h);
    }
    std::map<uint32_t, uint32_t> entries;  // a texture's name: its picture's number
    const size_t tpl = t.u32(0x18);
    for (uint32_t i = 0, n = std::min<uint32_t>(t.u32(0x10), 1000); i < n; i++) entries.emplace(t.u32(0x20 + 0x80 * i + 0x10), t.u32(0x20 + 0x80 * i + 0x1C));
    std::map<uint32_t, int> loaded;
    auto picture = [&](uint32_t name) {
        if (auto it = loaded.find(name); it != loaded.end()) return it->second;
        int at = -1;
        Picture p;
        if (auto e = entries.find(name); e != entries.end() && readTpl(t, tpl, e->second, p)) at = int(out.pictures.size()), out.pictures.push_back(std::move(p));
        t.bad = false;
        return loaded[name] = at;
    };
    for (int i = 0; i < parts; i++) {
        const size_t p = part0 + 0x48 * i;
        const int hangs = m.s16(p + 0x42);
        if (!roots && i < kBones) {
            Bone b;
            b.parent = m.s16(p + 0x3A);
            for (int k = 0; k < 3; k++) b.off[k] = m.f(p + 0x20 + 4 * k), b.org[k] = m.f(p + 0x2C + 4 * k);
            out.bones.push_back(b);
        }
        const size_t meshes = lev + m.u32(p + 0x44);
        for (int k = 0, n = m.u16(p + 0x38); k < n; k++) {
            const size_t q = meshes + 0x24 * k;
            const uint32_t flags = m.u32(q);
            Mesh mesh;
            mesh.bone = roots ? hang[i].bone : i < kBones ? i : std::clamp(hangs, 0, kBones - 1);
            mesh.twoSided = roots != nullptr;
            mesh.alpha = flags & 0x1000 ? Mesh::kBlended : flags & 0x2000 ? Mesh::kCutout : Mesh::kOpaque;
            mesh.picture = picture(m.u32(q + 8));
            const size_t uvs = lev + m.u32(q + 0x14), strips = lev + m.u32(q + 0x20);
            for (int s = 0, ns = m.u16(q + 0x10); s < ns && !m.bad; s++) {
                const size_t a = strips + 0x20 * s;
                // (a list it does not have of its own is the points')
                const uint32_t lp = m.u32(a), lt = m.u32(a + 4), ln = m.u32(a + 8);
                const size_t sp = lev + lp, st = lev + (lt ? lt : lp), sn = lev + (ln ? ln : lp), sv = lev + m.u32(a + 0x14), sw = lev + m.u32(a + 0x18);
                std::vector<uint16_t> strip;
                for (int v = 0, nv = m.u16(a + 0x1C); v < nv && !m.bad; v++) {
                    Vertex x;
                    const size_t ip = pos + 6 * m.u16(sp + 2 * v), in_ = nrm + 3 * m.u16(sn + 2 * v), it = tex + 4 * size_t(m.u16(uvs + 2 * m.u16(st + 2 * v)));
                    for (int c = 0; c < 3; c++) x.pos[c] = m.s16(ip + 2 * c), x.nrm[c] = int8_t(m.u8(in_ + c)) / 64.f;
                    for (int c = 0; c < 2; c++) x.uv[c] = m.s16(it + 2 * c) / 4096.f;
                    const int w = m.s16(sv + 2 * m.s16(sw + 2 * v));
                    if (w >= 0)
                        for (int c = 0; c < 4; c++) x.weight[c] = m.u8(wgt + 8 * w + c), x.bone[c] = m.u8(wgt + 8 * w + 4 + c);
                    if (roots) {  // (with the bone that moves it most)
                        int by = i;
                        if (w >= 0) {
                            int most = 0;
                            for (int c = 1; c < 4; c++) most = x.weight[c] > x.weight[most] ? c : most;
                            if (x.bone[most] < parts) by = x.bone[most];
                        }
                        const Hang& h = hang[by];
                        for (int c = 0; c < 3; c++) x.pos[c] += h.by[c];
                        for (int c = 0; c < 4; c++) x.weight[c] = c ? 0 : 128, x.bone[c] = c ? 0xFF : uint8_t(h.bone);
                    }
                    strip.push_back(uint16_t(mesh.verts.size()));
                    mesh.verts.push_back(x);
                }
                mesh.strips.push_back(turned(std::move(strip)));
            }
            out.meshes.push_back(std::move(mesh));
        }
    }
    return m.bad ? (err = "the model is damaged", false) : true;
}
}  // namespace

bool readGameFiles(const Bytes& model, const Bytes& tri, Body& out, std::string& err) {
    out = Body();
    return readModel(model, tri, nullptr, out, err);
}
bool addGameFiles(const Bytes& model, const Bytes& tri, const std::vector<int>& roots, Body& out, std::string& err) {
    return readModel(model, tri, &roots, out, err);
}

uint32_t modelIdOf(const std::string& name) { return 0x0A000000 | nameHash(("cast_" + name).c_str()); }

namespace {
bool write(const Body& body, const std::string& name, bool countOnly, GameFiles& out, std::string& err) {
    out.drawBytes = 0;
    if (body.bones.size() != kBones) return (err = "the body does not have 21 bones"), false;
    out.modelId = modelIdOf(name);
    out.triId = 0x13000000 | nameHash(("cast_set_" + name).c_str());
    const uint32_t set = out.triId & 0xFFFFFF;
    // (counted up from one hash: hashes of numbered names can be the same)
    auto textureName = [first = nameHash(("cast_" + name + "_").c_str())](int i) { return (first + uint32_t(i) * 0x101) & 0xFFFFFF; };

    // The game makes a matrix a frame for every set of weights the model has (its own bodies have about 140): rounded
    // until there are not many more
    auto rounded = [](const Vertex& x, int step) {
        std::array<uint8_t, 8> w;
        int left = 128, big = 0;
        for (int k = 0; k < 4; k++) {
            const int v = x.weight[k] ? std::min((x.weight[k] + step / 2) / step * step, 128) : 0;
            w[k] = uint8_t(v), left -= v;
            if (v > w[big]) big = k;
        }
        w[big] = uint8_t(w[big] + left);
        for (int k = 0; k < 4; k++) w[k + 4] = w[k] ? x.bone[k] : 0xFF;
        // (in the order of the bones, so equal ones are equal)
        for (int a = 0; a < 3; a++)
            for (int b = a + 1; b < 4; b++)
                if (w[b + 4] < w[a + 4]) std::swap(w[a], w[b]), std::swap(w[a + 4], w[b + 4]);
        return w;
    };
    int step = 1;
    for (; step < 64; step *= 2) {
        std::set<std::array<uint8_t, 8>> sets;
        for (const Mesh& m : body.meshes)
            for (const Vertex& v : m.verts) sets.insert(rounded(v, step));
        if (sets.size() <= 200) break;
    }

    // ---- the pool of points, normals, texture coordinates and weights ----
    std::map<std::array<int16_t, 3>, uint16_t> positions;
    std::map<std::array<int8_t, 3>, uint16_t> normals;
    std::map<std::array<int16_t, 2>, uint16_t> coords;
    std::map<std::array<uint8_t, 8>, uint16_t> weights;
    Out pp, pn, pt, pw;
    auto pool = [&](auto& map, const auto& key, auto&& write) -> int {
        if (auto it = map.find(key); it != map.end()) return it->second;
        if (map.size() >= 0x7FFF) return -1;
        const uint16_t i = uint16_t(map.size());
        map.emplace(key, i);
        write();
        return i;
    };
    struct Strip {
        std::vector<uint16_t> pos, nrm, uv;  // (uv: into the mesh's own list)
        std::vector<int16_t> set, which;     // the weights it uses, and which of them each point has
    };
    struct Point {
        std::array<int16_t, 3> pos;
        std::array<int8_t, 3> nrm;
        std::array<int16_t, 2> uv;
        std::array<uint8_t, 8> weight;
        bool operator<(const Point& o) const { return std::tie(pos, nrm, uv, weight) < std::tie(o.pos, o.nrm, o.uv, o.weight); }
    };
    struct OutMesh {
        uint32_t flags = 0, picture = 0;
        std::vector<Point> all;
        std::map<Point, uint16_t> known;
        std::vector<std::array<uint16_t, 3>> triangles;  // (as the console draws them)
        std::vector<uint16_t> coords;
        std::vector<Strip> strips;
        uint32_t points = 0;
    };
    std::vector<std::vector<OutMesh>> parts(kBones);
    std::array<std::array<float, 6>, kBones> box;
    for (auto& b : box) b = {1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f};
    float reach = 0;
    // (what has holes is drawn after all that covers, so in the last part: where it is clear it still hides what comes later,
    // the cloth under a badge)
    for (int pass = 0; pass < 3; pass++)
        for (const Mesh& m : body.meshes) {
            if (int(m.alpha) != pass || m.bone < 0 || m.bone >= kBones || m.picture < 0) continue;
            const int home = pass ? kBones - 1 : m.bone;
            const uint32_t flags = m.alpha == Mesh::kOpaque ? 0x1F8 : 0x21F8;
            OutMesh* o = nullptr;
            for (auto& x : parts[home])
                if (x.flags == flags && x.picture == uint32_t(m.picture)) o = &x;
            if (!o) parts[home].push_back({flags, uint32_t(m.picture)}), o = &parts[home].back();
            for (const auto& strip : m.strips)
                for (size_t i = 2; i < strip.size(); i++)
                    for (int back = 0; back <= int(m.twoSided); back++) {
                        std::array<uint16_t, 3> t{};
                        for (int c = 0; c < 3; c++) {
                            const Vertex& x = m.verts[strip[i - 2 + c]];
                            Point q;
                            for (int k = 0; k < 3; k++) {
                                const float at = std::clamp(x.pos[k], -32000.f, 32000.f);
                                q.pos[k] = int16_t(std::lround(at)), q.nrm[k] = int8_t(std::lround(std::clamp(x.nrm[k] * (back ? -64.f : 64.f), -127.f, 127.f)));
                                box[home][k] = std::min(box[home][k], at), box[home][k + 3] = std::max(box[home][k + 3], at);
                                reach = std::max(reach, std::fabs(at));
                            }
                            for (int k = 0; k < 2; k++) q.uv[k] = int16_t(std::lround(std::clamp(x.uv[k], -7.9f, 7.9f) * 4096));
                            q.weight = rounded(x, step);
                            const auto [it, isNew] = o->known.emplace(q, uint16_t(o->all.size()));
                            if (isNew) o->all.push_back(q);
                            if (o->all.size() > 0xFFF0) return (err = "the body has too many points"), false;
                            t[c] = it->second;
                        }
                        const auto &pa = o->all[t[0]].pos, &pb = o->all[t[1]].pos, &pc = o->all[t[2]].pos;
                        if (pa == pb || pb == pc || pa == pc) continue;
                        // (the console's front is the side the points go round clockwise, a body's here the other one)
                        if ((i & 1) == uint32_t(back)) std::swap(t[1], t[2]);
                        o->triangles.push_back(t);
                    }
        }
    // The game writes what a body draws into a buffer of 0x32C00 bytes and does not look whether it fits: counted here as
    // it does it (its ten matrices on the chip, the one not used for longest making room)
    size_t lists = 0;
    for (auto& part : parts) {
        std::vector<int> chip;
        for (OutMesh& o : part) {
            std::map<uint16_t, uint16_t> own;  // texture coordinates in the mesh's list
            std::vector<int> sets(o.all.size());
            for (size_t i = 0; i < o.all.size(); i++)
                if ((sets[i] = pool(weights, o.all[i].weight, [&] { for (uint8_t c : o.all[i].weight) pw.u8(c); })) < 0) return (err = "the body has too many points"), false;
            for (const auto& strip : makeStrips(o.triangles, sets)) {
                Strip s;
                for (uint16_t v : strip) {
                    const Point& x = o.all[v];
                    const int ip = pool(positions, x.pos, [&] { for (int16_t c : x.pos) pp.u16(uint16_t(c)); });
                    const int in_ = pool(normals, x.nrm, [&] { for (int8_t c : x.nrm) pn.u8(uint8_t(c)); });
                    const int it = pool(coords, x.uv, [&] { for (int16_t c : x.uv) pt.u16(uint16_t(c)); });
                    if (ip < 0 || in_ < 0 || it < 0) return (err = "the body has too many points"), false;
                    if (!own.count(uint16_t(it))) own.emplace(uint16_t(it), uint16_t(o.coords.size())), o.coords.push_back(uint16_t(it));
                    const size_t slot = size_t(std::find(s.set.begin(), s.set.end(), int16_t(sets[v])) - s.set.begin());
                    if (slot == s.set.size()) s.set.push_back(int16_t(sets[v]));
                    s.pos.push_back(uint16_t(ip)), s.nrm.push_back(uint16_t(in_)), s.uv.push_back(own[uint16_t(it)]), s.which.push_back(int16_t(slot));
                }
                for (int16_t q : s.set) {
                    const auto at = std::find(chip.begin(), chip.end(), int(q));
                    if (at == chip.end()) lists += 15;
                    if (at != chip.end()) chip.erase(at);
                    else if (chip.size() >= 10) chip.erase(chip.begin());
                    chip.push_back(q);
                }
                lists += 3 + 10 * s.pos.size();
                o.points += uint32_t(s.pos.size()), o.strips.push_back(std::move(s));
            }
            lists += 0x100;
            o.all.clear(), o.known.clear(), o.triangles.clear();
        }
        lists += 0xA0;
    }
    out.drawBytes = lists;
    if (countOnly) return true;
    if (lists > kMostDrawBytes) return (err = "the body is too big for the game (" + std::to_string(lists >> 10) + " KB to draw it, 200 is the most)"), false;

    // ---- the model file ----
    const float half = std::max(1261.f, reach * 1.25f);
    Out o;
    o.u32(nameHash(name.c_str())), o.u32(kBones), o.u32(kBones), o.u32(set), o.u32(out.modelId & 0xFFFFFF), o.u32(3);
    for (int i = 0; i < 3; i++) o.f(-half);
    for (int i = 0; i < 3; i++) o.f(half);
    for (int i = 0; i < 3; i++) o.f(0);
    o.u16(uint32_t(weights.size())), o.u16(kBones), o.u16(1), o.u16(uint32_t(positions.size())), o.u16(uint32_t(normals.size())), o.u16(uint32_t(coords.size()));
    o.u16(kBones), o.u16(uint16_t(-2));
    const size_t pointers = o.at();  // weights, positions, normals, texture coordinates, the level
    for (int i = 0; i < 5; i++) o.u32(0);
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (int i = 0; i < kBones; i++) {  // the bones once more, with their boxes in the body
        const Bone& b = body.bones[i];
        if (box[i][0] > box[i][3])
            for (int k = 0; k < 3; k++) box[i][k] = box[i][k + 3] = b.org[k];
        o.u32(0), o.u32(uint32_t(b.parent));
        for (float v : b.off) o.f(v);
        for (float v : b.org) o.f(v);
        for (int k = 0; k < 3; k++) o.f(box[i][k]);
        o.f(0);
        for (int k = 0; k < 3; k++) o.f(box[i][k + 3]);
        o.f(0);
        for (int k = 0; k < 3; k++) lo[k] = std::min(lo[k], box[i][k]), hi[k] = std::max(hi[k], box[i][k + 3]);
    }
    const size_t lev = o.at();
    float radius = 0;
    for (int k = 0; k < 3; k++) o.u16(uint16_t(int16_t((lo[k] + hi[k]) / 2))), radius += (hi[k] - lo[k]) * (hi[k] - lo[k]) / 4;
    o.u16(uint32_t(std::min(32000.f, std::sqrt(radius)))), o.u16(kBones), o.u16(0), o.u32(0), o.u32(0x14);
    const size_t part0 = o.at();
    std::array<size_t, kBones> meshPtr;
    for (int i = 0; i < kBones; i++) {
        const Bone& b = body.bones[i];
        std::map<uint16_t, int> seen;
        for (auto& m : parts[i])
            for (auto& s : m.strips)
                for (uint16_t p : s.pos) seen[p]++;
        o.u32(0), o.u32(0);
        for (int k = 0; k < 3; k++) o.f(box[i][k] - b.org[k]);
        for (int k = 0; k < 3; k++) o.f(box[i][k + 3] - b.org[k]);
        for (float v : b.off) o.f(v);
        for (float v : b.org) o.f(v);
        o.u16(uint32_t(parts[i].size())), o.u16(uint16_t(b.parent)), o.u32(0xABCDEF), o.u16(uint32_t(seen.size())), o.u16(0xFFFF);
        meshPtr[i] = o.at();
        o.u32(0);
    }
    (void)part0;
    std::vector<std::array<size_t, 2>> meshAt;  // where each mesh's list of coordinates and its strips are named
    for (int i = 0; i < kBones; i++) {
        o.put32(meshPtr[i], uint32_t(o.at() - lev));
        for (auto& m : parts[i]) {
            o.u32(m.flags), o.u32(kPlain), o.u32(textureName(int(m.picture))), o.u32(kBlack);
            o.u16(uint32_t(m.strips.size())), o.u16(uint16_t(std::min(m.points, 0xFFFFu)));
            const size_t a = o.at();
            o.u32(0), o.u32(0), o.u16(0), o.u16(3);
            meshAt.push_back({a, o.at()});
            o.u32(0);
        }
    }
    size_t mi = 0;
    for (auto& part : parts)
        for (auto& m : part) {
            o.align(4);
            o.put32(meshAt[mi][0], uint32_t(o.at() - lev));
            for (uint16_t c : m.coords) o.u16(c);
            o.align(4);
            o.put32(meshAt[mi][1], uint32_t(o.at() - lev));
            const size_t s0 = o.at();
            for (auto& s : m.strips) {
                for (int k = 0; k < 7; k++) o.u32(0);
                o.u16(uint32_t(s.pos.size())), o.u16(uint32_t(s.set.size()));
            }
            for (size_t k = 0; k < m.strips.size(); k++) {
                const Strip& s = m.strips[k];
                const size_t at = s0 + 0x20 * k;
                auto list = [&](int slot, const auto& v) {
                    o.align(4);
                    o.put32(at + 4 * slot, uint32_t(o.at() - lev));
                    for (auto x : v) o.u16(uint16_t(x));
                };
                list(0, s.pos), list(1, s.uv), list(2, s.nrm);
                list(3, std::vector<uint16_t>(s.pos.size(), 1));  // (tangents and the like: used with bump maps only)
                list(4, std::vector<uint16_t>(s.pos.size(), 2));
                list(5, s.set), list(6, s.which);
            }
            mi++;
        }
    int slot = 0;
    for (const Out* p : {&pw, &pp, &pn, &pt}) {
        o.align(32);
        o.put32(pointers + 4 * slot++, uint32_t(o.at() - lev));
        o.b.insert(o.b.end(), p->b.begin(), p->b.end());
    }
    o.put32(pointers + 16, uint32_t(lev));
    o.align(32);
    out.model = std::move(o.b);

    // ---- the texture archive: its entries, then a texture palette file ----
    struct Image {
        uint32_t name;
        int w, h;
        uint32_t fmt;
        Bytes data;
        bool repeats;
        int smaller = 0;  // how many smaller copies come after it
    };
    std::vector<Image> images;
    images.push_back({kPlain, 2, 2, 6, {}, true});
    images.push_back({kBlack, 2, 2, 6, {}, true});
    for (int i = 0; i < 2; i++)
        for (int k = 0; k < 32; k++) images[i].data.push_back(k & 1 ? (i ? 0 : 128) : 255);
    for (int i = 0; i < 2; i++) images[i].data.resize(64, i ? 0 : 128);
    std::vector<bool> used(body.pictures.size()), again(body.pictures.size());
    for (const Mesh& m : body.meshes)
        if (m.picture >= 0 && m.repeats()) again[m.picture] = true;
    for (auto& part : parts)
        for (auto& m : part) used[m.picture] = true;
    for (size_t i = 0; i < body.pictures.size(); i++) {
        if (!used[i]) continue;
        // (one that repeats: a power of two each way, as the console can only repeat those)
        const Picture p = again[i] ? grown(body.pictures[i]) : body.pictures[i];
        Image im{textureName(int(i)), p.w, p.h, 6, {}, again[i]};
        if (p.store == Picture::kPacked) {
            im.fmt = 14;
            packed(p, im.data);
            auto two = [](int n) { return n >= 8 && !(n & (n - 1)); };
            for (Picture q = p; two(p.w) && two(p.h) && q.w > 8 && q.h > 8; im.smaller++) q = halved(q), packed(q, im.data);
            images.push_back(std::move(im));
            continue;
        }
        if (p.store == Picture::kHalf) {
            im.fmt = 5;
            for (int y = 0; y < p.h; y += 4)
                for (int x = 0; x < p.w; x += 4)
                    for (int k = 0; k < 16; k++) {
                        const uint8_t* c = &p.rgba[(size_t(std::min(y + k / 4, p.h - 1)) * p.w + std::min(x + k % 4, p.w - 1)) * 4];
                        const uint32_t a = (c[3] * 7 + 127) / 255;
                        const uint32_t v = a == 7 ? 0x8000 | c[0] >> 3 << 10 | c[1] >> 3 << 5 | c[2] >> 3 : a << 12 | c[0] >> 4 << 8 | c[1] >> 4 << 4 | c[2] >> 4;
                        im.data.push_back(uint8_t(v >> 8)), im.data.push_back(uint8_t(v));
                    }
            images.push_back(std::move(im));
            continue;
        }
        im.data.reserve(size_t((p.w + 3) / 4) * ((p.h + 3) / 4) * 64);
        for (int y = 0; y < p.h; y += 4)
            for (int x = 0; x < p.w; x += 4) {
                const uint8_t* px[16];
                for (int k = 0; k < 16; k++) px[k] = &p.rgba[(size_t(std::min(y + k / 4, p.h - 1)) * p.w + std::min(x + k % 4, p.w - 1)) * 4];
                for (int k = 0; k < 16; k++) im.data.push_back(px[k][3]), im.data.push_back(px[k][0]);
                for (int k = 0; k < 16; k++) im.data.push_back(px[k][1]), im.data.push_back(px[k][2]);
            }
        images.push_back(std::move(im));
    }
    Out t;
    const uint32_t count = uint32_t(images.size());
    for (int i = 0; i < 4; i++) t.u32(0);
    t.u32(count), t.u32(0);
    const uint32_t tpl = (0x20 + 0x80 * count + 31) & ~31u;
    t.u32(tpl), t.u32(0);
    for (uint32_t i = 0; i < count; i++) {
        t.f(0), t.f(0), t.f(1), t.f(1), t.u32(images[i].name), t.u32(0), t.u32(0), t.u32(i);
        // (what the PlayStation 2 would have been told, as in the game's own files: nothing here reads the address)
        static const uint32_t regs[] = {0, 0, 0, 0x42, 4, 0x69DA4A, 0, 8, 0x80000000, 0x01300000, 0, 0x16, 6, 0xA5320000, 0, 6};
        for (uint32_t v : regs) t.u32(v);
        static const float turned[] = {-0.4998f, -0.4998f, 1, 1, 0.5f, 0.5f, 0, 0};
        for (float v : turned) t.f(v);
    }
    t.align(32);
    const size_t base = t.at();
    t.u32(0x0020AF30), t.u32(count), t.u32(12);
    for (uint32_t i = 0; i < count; i++) t.u32(uint32_t(12 + 8 * count + 36 * i)), t.u32(0);
    std::vector<size_t> dataAt;
    for (const Image& im : images) {
        t.u16(im.h), t.u16(im.w), t.u32(im.fmt);
        dataAt.push_back(t.at());
        t.u32(0);
        const uint32_t wrap = im.repeats ? 1 : 0;
        t.u32(wrap), t.u32(wrap), t.u32(im.smaller ? 5 : 1), t.u32(1), t.f(0), t.u32(uint32_t(im.smaller) << 8);
    }
    for (size_t i = 0; i < images.size(); i++) {
        t.align(32);
        t.put32(dataAt[i], uint32_t(t.at() - base));
        t.b.insert(t.b.end(), images[i].data.begin(), images[i].data.end());
    }
    t.align(32);
    out.tri = std::move(t.b);
    return true;
}

}  // namespace

bool writeGameFiles(const Body& body, const std::string& name, GameFiles& out, std::string& err) { return write(body, name, false, out, err); }
size_t gameDrawBytes(const Body& body) {
    GameFiles g;
    std::string err;
    write(body, "", true, g, err);
    return g.drawBytes;
}

}  // namespace cast
