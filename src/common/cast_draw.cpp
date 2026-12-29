// A character's picture for the menu, drawn by the processor: the same on every platform, whatever the graphics driver,
// and the game's own drawing has no part in it. Twice as fine each way as asked for, then averaged.
#include "cast_model.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace cast {

namespace {
struct Point {
    float x, y, z, u, v, light, rim;
};
// a little brighter in the darks: these pictures are made for dark places
struct Brighter {
    float v[256];
    Brighter() {
        for (int i = 0; i < 256; i++) v[i] = 255 * std::pow(i / 255.f, 0.74f);
    }
};
const Brighter kBrighter;
// between the four pixels around
inline void sample(const Picture& p, bool repeats, float u, float v, float out[4]) {
    if (repeats) u -= std::floor(u), v -= std::floor(v);
    const float x = std::clamp(u * p.w - 0.5f, 0.f, float(p.w - 1)), y = std::clamp(v * p.h - 0.5f, 0.f, float(p.h - 1));
    const int x0 = int(x), y0 = int(y), x1 = std::min(x0 + 1, p.w - 1), y1 = std::min(y0 + 1, p.h - 1);
    const float ax = x - x0, ay = y - y0;
    const uint8_t *a = &p.rgba[(size_t(y0) * p.w + x0) * 4], *b = &p.rgba[(size_t(y0) * p.w + x1) * 4], *c = &p.rgba[(size_t(y1) * p.w + x0) * 4],
                  *d = &p.rgba[(size_t(y1) * p.w + x1) * 4];
    const float wa = (1 - ax) * (1 - ay), wb = ax * (1 - ay), wc = (1 - ax) * ay, wd = ax * ay;
    out[3] = a[3] * wa + b[3] * wb + c[3] * wc + d[3] * wd;
    for (int k = 0; k < 3; k++) out[k] = kBrighter.v[a[k]] * wa + kBrighter.v[b[k]] * wb + kBrighter.v[c[k]] * wc + kBrighter.v[d[k]] * wd;
}
}  // namespace

void draw(const Body& body, const View& view, std::vector<uint32_t>& pixels) {
    pixels.assign(size_t(std::max(view.w, 0)) * std::max(view.h, 0), 0);
    if (view.w < 8 || view.h < 8 || body.meshes.empty()) return;
    const int W = view.w * 2, H = view.h * 2;
    static thread_local std::vector<float> depth;
    static thread_local std::vector<uint32_t> color;
    depth.assign(size_t(W) * H, -1e9f), color.assign(size_t(W) * H, 0);

    // the body's height and its reach around its axis: the picture does not breathe as it turns
    float lo = 1e9f, hi = -1e9f, reach = 1;
    for (const Mesh& m : body.meshes)
        for (const Vertex& v : m.verts) {
            lo = std::min(lo, v.pos[1]), hi = std::max(hi, v.pos[1]);
            reach = std::max(reach, v.pos[0] * v.pos[0] + v.pos[2] * v.pos[2]);
        }
    reach = std::sqrt(reach);
    const float tall = std::max(hi - lo, 1.f), away = tall * 3.2f;
    const float scale = std::min((H - 24) / tall, (W - 16) / (2 * std::min(reach, tall * 0.33f))) * 0.94f * view.zoom;
    const float cs = std::cos(view.yaw), sn = std::sin(view.yaw), midY = (lo + hi) / 2 + view.centerY * tall;
    // the light: from the front, high and to the left; a cool one at the edges
    const float L[3] = {-0.42f, 0.55f, 0.72f};

    std::vector<Point> pts;
    for (int pass = 0; pass < 2; pass++)
        for (const Mesh& m : body.meshes) {
            if ((m.alpha == Mesh::kOpaque) != (pass == 0)) continue;
            const Picture* tex = m.picture >= 0 && m.picture < int(body.pictures.size()) ? &body.pictures[m.picture] : nullptr;
            const bool repeats = m.repeats();
            pts.clear();
            for (const Vertex& v : m.verts) {
                const float x = v.pos[0] * cs + v.pos[2] * sn, z = v.pos[2] * cs - v.pos[0] * sn, y = v.pos[1] - midY;
                const float p = scale * away / (away - z);
                float n[3] = {v.nrm[0] * cs + v.nrm[2] * sn, v.nrm[1], v.nrm[2] * cs - v.nrm[0] * sn};
                const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                if (len > 0)
                    for (float& c : n) c /= len;
                if (n[2] < -0.05f && m.twoSided)
                    for (float& c : n) c = -c;
                const float d = std::max(0.f, n[0] * L[0] + n[1] * L[1] + n[2] * L[2]);
                const float rim = std::pow(std::clamp(1.f - std::fabs(n[2]), 0.f, 1.f), 3.f) * (0.35f + 0.65f * std::max(0.f, n[0] * 0.7f + n[1] * 0.5f));
                pts.push_back({W / 2 + x * p, H / 2 - y * p, z, v.uv[0], v.uv[1], 0.85f + 1.05f * d, rim});
            }
            for (const auto& s : m.strips)
                for (size_t i = 2; i < s.size(); i++) {
                    const Point &a = pts[s[i - 2]], &b = pts[s[i - 1]], &c = pts[s[i]];
                    const float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
                    // (the back of what has only a front is not seen, in the game too)
                    if (std::fabs(area) < 1e-4f || (!m.twoSided && (area > 0) != ((i & 1) != 0))) continue;
                    const int x0 = std::max(0, int(std::floor(std::min({a.x, b.x, c.x})))), x1 = std::min(W - 1, int(std::ceil(std::max({a.x, b.x, c.x}))));
                    const int y0 = std::max(0, int(std::floor(std::min({a.y, b.y, c.y})))), y1 = std::min(H - 1, int(std::ceil(std::max({a.y, b.y, c.y}))));
                    const float inv = 1 / area;
                    const float dbx = (c.y - a.y) * inv, dcx = -(b.y - a.y) * inv;
                    for (int y = y0; y <= y1; y++) {
                        const float py = y + 0.5f;
                        float wb = ((x0 - 0.5f - a.x) * (c.y - a.y) - (c.x - a.x) * (py - a.y)) * inv;
                        float wc = ((b.x - a.x) * (py - a.y) - (x0 - 0.5f - a.x) * (b.y - a.y)) * inv;
                        for (int x = x0; x <= x1; x++) {
                            wb += dbx, wc += dcx;
                            const float wa = 1 - wb - wc;
                            if (wa < -1e-5f || wb < -1e-5f || wc < -1e-5f) continue;
                            const float z = wa * a.z + wb * b.z + wc * c.z;
                            const size_t at = size_t(y) * W + x;
                            if (z <= depth[at]) continue;
                            float t[4] = {150, 150, 150, 255};
                            if (tex) sample(*tex, repeats, wa * a.u + wb * b.u + wc * c.u, wa * a.v + wb * b.v + wc * c.v, t);
                            if (t[3] < 110) continue;
                            const float l = wa * a.light + wb * b.light + wc * c.light, r = (wa * a.rim + wb * b.rim + wc * c.rim) * 70;
                            const float add[3] = {r * 0.55f, r, r * 0.75f};
                            uint32_t q = 0xFF000000u;
                            for (int k = 0; k < 3; k++) {
                                const float v = t[k] * l + add[k];  // (faces stay below white: the brightest quarter pressed together)
                                q |= uint32_t(std::clamp(v < 150 ? v : 150 + 95 * (1 - std::exp((150 - v) / 130)), 0.f, 255.f)) << (8 * k);
                            }
                            depth[at] = z, color[at] = q;
                        }
                    }
                }
        }
    for (int y = 0; y < view.h; y++)
        for (int x = 0; x < view.w; x++) {
            const size_t at = size_t(y) * 2 * W + x * 2;
            const uint32_t q[4] = {color[at], color[at + 1], color[at + W], color[at + W + 1]};
            uint32_t n = 0, sum[3] = {};
            for (uint32_t v : q)
                if (v) {
                    n++;
                    for (int k = 0; k < 3; k++) sum[k] += (v >> (8 * k)) & 255;
                }
            if (n) pixels[size_t(y) * view.w + x] = (sum[0] / n) | (sum[1] / n) << 8 | (sum[2] / n) << 16 | (n * 255 / 4) << 24;
        }
}

}  // namespace cast
