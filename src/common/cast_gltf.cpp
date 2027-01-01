// Characters out of .glb and .vrm files (cast_gltf.h). Written from the glTF 2.0 and VRM specifications.
//
// The steps: the file's nodes, skins and materials; which of its bones are the game's 21 (by name; what lies between and
// beyond them goes along with the one before); the whole turned so that it looks to +z with its left at +x, and its limbs
// moved, with its own weights, into the pose the game's bodies are made in (every bone "unturned": the game's motions turn
// each bone from there); its size; then the triangles, fewer of them if the game could not draw so many, and the pictures, in
// sizes the console's memory layout has room for.
#include "cast_gltf.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <thread>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "../../extern/meshoptimizer/meshoptimizer.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 8192
#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "../../extern/stb/stb_image.h"
#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace cast {
namespace {
using json = nlohmann::json;

struct Bad {  // (thrown inside this file only)
    std::string why;
};

struct V3 {
    double x = 0, y = 0, z = 0;
};
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double length(V3 a) { return std::sqrt(dot(a, a)); }
V3 unit(V3 a, V3 otherwise = {0, 1, 0}) {
    const double l = length(a);
    return l > 1e-9 ? a * (1 / l) : otherwise;
}

struct M4 {  // columns, as glTF's
    double m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
};
M4 operator*(const M4& a, const M4& b) {
    M4 o;
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++) {
            double s = 0;
            for (int k = 0; k < 4; k++) s += a.m[k * 4 + r] * b.m[c * 4 + k];
            o.m[c * 4 + r] = s;
        }
    return o;
}
V3 at(const M4& a) { return {a.m[12], a.m[13], a.m[14]}; }
V3 turnBy(const M4& a, V3 v) {
    return {a.m[0] * v.x + a.m[4] * v.y + a.m[8] * v.z, a.m[1] * v.x + a.m[5] * v.y + a.m[9] * v.z, a.m[2] * v.x + a.m[6] * v.y + a.m[10] * v.z};
}
V3 moveBy(const M4& a, V3 v) { return turnBy(a, v) + at(a); }
M4 placed(V3 p) {
    M4 o;
    o.m[12] = p.x, o.m[13] = p.y, o.m[14] = p.z;
    return o;
}
M4 around(V3 axis, double angle) {
    const V3 u = unit(axis);
    const double c = std::cos(angle), s = std::sin(angle), t = 1 - c;
    M4 o;
    o.m[0] = t * u.x * u.x + c, o.m[1] = t * u.x * u.y + s * u.z, o.m[2] = t * u.x * u.z - s * u.y;
    o.m[4] = t * u.x * u.y - s * u.z, o.m[5] = t * u.y * u.y + c, o.m[6] = t * u.y * u.z + s * u.x;
    o.m[8] = t * u.x * u.z + s * u.y, o.m[9] = t * u.y * u.z - s * u.x, o.m[10] = t * u.z * u.z + c;
    return o;
}
// the shortest turn from one direction to another
M4 fromTo(V3 a, V3 b) {
    a = unit(a), b = unit(b);
    const V3 axis = cross(a, b);
    const double s = length(axis), c = dot(a, b);
    if (s < 1e-9) return c > 0 ? M4() : around(std::fabs(a.y) < 0.9 ? V3{0, 1, 0} : V3{0, 0, 1}, 3.14159265358979);
    return around(axis, std::atan2(s, c));
}
double determinant(const M4& a) { return dot(cross({a.m[0], a.m[1], a.m[2]}, {a.m[4], a.m[5], a.m[6]}), {a.m[8], a.m[9], a.m[10]}); }

// ---- the file ----
double num(const json& j, const char* key, double otherwise) {
    const auto it = j.find(key);
    return it != j.end() && it->is_number() ? it->get<double>() : otherwise;
}
int index(const json& j, const char* key) {
    const auto it = j.find(key);
    return it != j.end() && it->is_number_integer() ? int(std::clamp<int64_t>(it->get<int64_t>(), -1, 1 << 30)) : -1;
}
std::string text(const json& j, const char* key) {
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}
const json kNothing = json::object();
const json& part(const json& j, const char* key) {
    const auto it = j.is_object() ? j.find(key) : j.end();
    return j.is_object() && it != j.end() ? *it : kNothing;
}
const json& item(const json& root, const char* list, int i) {
    const json& l = part(root, list);
    if (!l.is_array() || i < 0 || size_t(i) >= l.size() || !l[size_t(i)].is_object()) throw Bad{"the file is damaged"};
    return l[size_t(i)];
}

struct Node {
    std::string name;
    int parent = -1;
    M4 own, all;  // (from its parent, in the scene)
    std::vector<int> children;
    bool joint = false;
};
struct Skin {
    std::vector<int> joints;
    std::vector<M4> unbind;
};

struct File {
    const uint8_t* bin = nullptr;
    size_t binSize = 0;
    json root;
    std::vector<Node> nodes;
    std::vector<Skin> skins;

    const uint8_t* view(int i, size_t from, size_t size, size_t& stride) const {
        const json& v = item(root, "bufferViews", i);
        const double off = num(v, "byteOffset", 0), len = num(v, "byteLength", 0);
        if (index(v, "buffer") != 0 || off < 0 || len < 0 || off + len > double(binSize)) throw Bad{"its data is not inside the file: export it as glTF Binary (.glb)"};
        if (double(from) + double(size) > len) throw Bad{"the file is damaged"};
        stride = size_t(std::clamp(num(v, "byteStride", 0), 0., 1024.));
        return bin + size_t(off) + from;
    }
    // an accessor's numbers, `wide` of them for each (0 where it has fewer); normalized ones from 0 (or -1) to 1
    std::vector<float> numbers(int i, int wide, size_t* count = nullptr) const {
        const json& a = item(root, "accessors", i);
        const int type = index(a, "componentType");
        const std::string shape = text(a, "type");
        const int has = shape == "SCALAR" ? 1 : shape == "VEC2" ? 2 : shape == "VEC3" ? 3 : shape == "VEC4" ? 4 : shape == "MAT4" ? 16 : 0;
        const size_t size = type == 5120 || type == 5121 ? 1 : type == 5122 || type == 5123 ? 2 : type == 5125 || type == 5126 ? 4 : 0;
        const double n = num(a, "count", 0);
        if (!has || !size || n < 0 || n > 4e6) throw Bad{"the file is damaged"};
        if (a.contains("sparse")) throw Bad{"it has data stored in a way that is not read here (sparse accessors)"};
        const size_t c = size_t(n);
        if (count) *count = c;
        std::vector<float> out(c * size_t(wide), 0.f);
        const int v = index(a, "bufferView");
        if (v < 0 || !c) return out;
        const bool whole = part(a, "normalized").is_boolean() && part(a, "normalized").get<bool>();
        const size_t from = size_t(std::max(num(a, "byteOffset", 0), 0.)), each = size * size_t(has);
        size_t stride = 0;
        view(v, 0, 0, stride);
        if (!stride) stride = each;
        const uint8_t* p = view(v, from, (c - 1) * stride + each, stride);
        if (!stride) stride = each;
        for (size_t k = 0; k < c; k++, p += stride)
            for (int q = 0; q < std::min(has, wide); q++) {
                const uint8_t* s = p + size * size_t(q);
                double x = 0;
                switch (type) {
                case 5120: x = int8_t(*s); if (whole) x = std::max(x / 127, -1.); break;
                case 5121: x = *s; if (whole) x /= 255; break;
                case 5122: { int16_t t; memcpy(&t, s, 2); x = t; if (whole) x = std::max(x / 32767, -1.); break; }
                case 5123: { uint16_t t; memcpy(&t, s, 2); x = t; if (whole) x /= 65535; break; }
                case 5125: { uint32_t t; memcpy(&t, s, 4); x = t; break; }
                default: { float t; memcpy(&t, s, 4); x = std::isfinite(t) ? t : 0; break; }
                }
                out[k * size_t(wide) + size_t(q)] = float(x);
            }
        return out;
    }
    std::vector<uint32_t> indices(int i) const {
        const json& a = item(root, "accessors", i);
        const int type = index(a, "componentType");
        const size_t size = type == 5121 ? 1 : type == 5123 ? 2 : type == 5125 ? 4 : 0;
        const double n = num(a, "count", 0);
        if (!size || n < 0 || n > 1.2e7 || index(a, "bufferView") < 0) throw Bad{"the file is damaged"};
        std::vector<uint32_t> out(size_t(n), 0);
        size_t stride = 0;
        const uint8_t* p = view(index(a, "bufferView"), size_t(std::max(num(a, "byteOffset", 0), 0.)), out.size() * size, stride);
        for (size_t k = 0; k < out.size(); k++) memcpy(&out[k], p + k * size, size);
        return out;
    }
};

void open(const Bytes& b, File& f) {
    auto u32 = [&](size_t o) { uint32_t v; return memcpy(&v, &b[o], 4), v; };
    if (b.size() < 28 || memcmp(b.data(), "glTF", 4)) throw Bad{"it is not a glTF Binary file (.glb)"};
    if (u32(4) != 2) throw Bad{"it is glTF " + std::to_string(u32(4)) + ", not 2.0"};
    bool seen = false;
    for (size_t at = 12; at + 8 <= b.size();) {
        const size_t size = u32(at), kind = u32(at + 4);
        if (size > b.size() - at - 8) throw Bad{"the file is damaged"};
        if (kind == 0x4E4F534A && !seen) {
            f.root = json::parse(b.begin() + ptrdiff_t(at + 8), b.begin() + ptrdiff_t(at + 8 + size), nullptr, false);
            seen = true;
        } else if (kind == 0x004E4942 && !f.bin) {
            f.bin = b.data() + at + 8, f.binSize = size;
        }
        at += 8 + ((size + 3) & ~size_t(3));
    }
    if (!f.root.is_object()) throw Bad{"the file is damaged"};
    if (const json& need = part(f.root, "extensionsRequired"); need.is_array())
        for (const json& e : need)
            if (e.is_string())
                for (const char* packed : {"KHR_draco_mesh_compression", "EXT_meshopt_compression", "KHR_texture_basisu", "EXT_texture_webp"})
                    if (e.get<std::string>() == packed) throw Bad{"it is compressed (" + e.get<std::string>() + "): export it without compression, its pictures as PNG or JPEG"};

    const json& nodes = part(f.root, "nodes");
    if (!nodes.is_array() || nodes.size() > 20000) throw Bad{"the file is damaged"};
    f.nodes.resize(nodes.size());
    auto list = [](const json& j, const char* key, size_t n, double* to) {
        const json& l = part(j, key);
        if (!l.is_array() || l.size() != n) return false;
        for (size_t i = 0; i < n; i++) to[i] = l[i].is_number() ? l[i].get<double>() : 0;
        return true;
    };
    for (size_t i = 0; i < f.nodes.size(); i++) {
        const json& j = item(f.root, "nodes", int(i));
        Node& n = f.nodes[i];
        n.name = text(j, "name");
        if (!list(j, "matrix", 16, n.own.m)) {
            double t[3] = {}, q[4] = {0, 0, 0, 1}, s[3] = {1, 1, 1};
            list(j, "translation", 3, t), list(j, "rotation", 4, q), list(j, "scale", 3, s);
            const double x = q[0], y = q[1], z = q[2], w = q[3];
            const double r[9] = {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w), 2 * (x * y - z * w), 1 - 2 * (x * x + z * z),
                                 2 * (y * z + x * w),     2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)};
            for (int c = 0; c < 3; c++)
                for (int k = 0; k < 3; k++) n.own.m[c * 4 + k] = r[c * 3 + k] * s[c];
            for (int k = 0; k < 3; k++) n.own.m[12 + k] = t[k];
        }
        if (const json& c = part(j, "children"); c.is_array())
            for (const json& k : c)
                if (k.is_number_integer() && k.get<int64_t>() >= 0 && size_t(k.get<int64_t>()) < f.nodes.size()) n.children.push_back(k.get<int>());
    }
    for (size_t i = 0; i < f.nodes.size(); i++)
        for (int c : f.nodes[i].children)
            if (size_t(c) != i && f.nodes[size_t(c)].parent < 0) f.nodes[size_t(c)].parent = int(i);
    for (size_t i = 0; i < f.nodes.size(); i++) {
        M4 m = f.nodes[i].own;
        size_t steps = 0;
        for (int p = f.nodes[i].parent; p >= 0; p = f.nodes[size_t(p)].parent) {
            if (++steps > 1000) throw Bad{"the file is damaged"};
            m = f.nodes[size_t(p)].own * m;
        }
        f.nodes[i].all = m;
    }
    if (const json& skins = part(f.root, "skins"); skins.is_array())
        for (size_t i = 0; i < skins.size() && i < 1000; i++) {
            Skin s;
            const json& joints = part(skins[i], "joints");
            if (!joints.is_array()) throw Bad{"the file is damaged"};
            for (const json& k : joints) {
                if (!k.is_number_integer() || k.get<int64_t>() < 0 || size_t(k.get<int64_t>()) >= f.nodes.size()) throw Bad{"the file is damaged"};
                s.joints.push_back(k.get<int>());
                f.nodes[size_t(s.joints.back())].joint = true;
            }
            s.unbind.resize(s.joints.size());
            if (const int a = index(skins[i], "inverseBindMatrices"); a >= 0) {
                const std::vector<float> v = f.numbers(a, 16);
                for (size_t k = 0; k < s.unbind.size() && (k + 1) * 16 <= v.size(); k++) std::copy_n(&v[k * 16], 16, s.unbind[k].m);
            }
            f.skins.push_back(std::move(s));
        }
    if (f.skins.empty()) throw Bad{"it has no skeleton: the model has to be rigged to one"};
}

// ---- which bone is which ----
enum Part { kHips, kSpine, kChest, kShoulderR, kArmR, kForearmR, kHandR, kShoulderL, kArmL, kForearmL, kHandL, kNeckBone, kHeadBone,
            kThighR, kShinR, kFootR, kToesR, kThighL, kShinL, kFootL, kToesL };
constexpr const char* kPartNames[kBones] = {"hips", "spine", "chest", "shoulder_right", "arm_right", "forearm_right", "hand_right",
                                            "shoulder_left", "arm_left", "forearm_left", "hand_left", "neck", "head",
                                            "thigh_right", "shin_right", "foot_right", "toes_right", "thigh_left", "shin_left", "foot_left", "toes_left"};
// (the 21 of the game's people: the first arm and leg are the right ones, at -x)
constexpr int kParents[kBones] = {-1, 0, 1, 2, 3, 4, 5, 2, 7, 8, 9, 2, 11, 0, 13, 14, 15, 0, 17, 18, 19};

struct Name {
    std::string word;  // the words of it that say which part it is, together
    int side = 0;      // -1 right, 1 left
    bool helper = false;
};
Name understood(const std::string& name) {
    Name out;
    std::vector<std::string> words;
    std::string w;
    auto done = [&] {
        if (!w.empty()) words.push_back(w);
        w.clear();
    };
    const size_t from = name.find_last_of(":|");
    const std::string s = from == std::string::npos ? name : name.substr(from + 1);
    for (size_t i = 0; i < s.size(); i++) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (!isalnum(c)) {
            done();
            continue;
        }
        const bool up = isupper(c), before = !w.empty(), digit = isdigit(c);
        if (before) {
            const auto b = static_cast<unsigned char>(s[i - 1]);
            const bool nextLow = i + 1 < s.size() && islower(static_cast<unsigned char>(s[i + 1]));
            if ((up && (islower(b) || (isupper(b) && nextLow))) || digit != bool(isdigit(b))) done();
        }
        w += char(tolower(c));
    }
    done();
    for (std::string& x : words) {
        for (const char* p : {"mixamorig", "bip", "biped", "valve", "valvebiped", "def", "org", "cc", "base", "bone", "joint", "jnt", "skeleton", "armature", "j", "c", "bn", "b", "sk"})
            if (x == p) x.clear();
        for (const char* p : {"twist", "roll", "aim", "sec", "adj", "ik", "pole", "ctrl", "control", "target", "end", "nub", "helper", "socket", "attach"})
            if (x == p) out.helper = true;
        if (x == "l" || x == "left" || x == "lft") out.side = 1, x.clear();
        else if (x == "r" || x == "right" || x == "rgt") out.side = -1, x.clear();
        else if (x.size() > 5 && !x.compare(0, 4, "left")) out.side = 1, x.erase(0, 4);
        else if (x.size() > 6 && !x.compare(0, 5, "right")) out.side = -1, x.erase(0, 5);
        // (numbers: the first of several is the one)
        if (!x.empty() && isdigit(static_cast<unsigned char>(x[0]))) {
            if (atoi(x.c_str()) <= 1) x.clear();
        }
        out.word += x;
    }
    return out;
}
bool among(const std::string& s, std::initializer_list<const char*> of) {
    return std::any_of(of.begin(), of.end(), [&](const char* p) { return s == p; });
}

struct Bones {
    std::array<int, kBones> node;  // -1: it has none of its own
    std::vector<int> as;           // for every node, the part it goes along with
    std::vector<int> beside;       // a part whose bone it does not hang on, but moves with (-1: none)
    std::array<std::vector<int>, 2> fingers;  // the hands' first finger bones, without the thumb: right, left
};

Bones find(const File& f, const GltfHow& how) {
    const std::vector<Node>& nodes = f.nodes;
    Bones out;
    out.node.fill(-1);
    std::vector<Name> names;
    std::vector<int> depth(nodes.size(), 0);
    for (size_t i = 0; i < nodes.size(); i++) {
        names.push_back(understood(nodes[i].name));
        for (int p = nodes[i].parent; p >= 0; p = nodes[size_t(p)].parent) depth[i]++;
    }
    auto above = [&](int a, int b) {  // a is b or above it
        for (; b >= 0; b = nodes[size_t(b)].parent)
            if (a == b) return true;
        return false;
    };
    auto common = [&](int a, int b) {
        for (; a >= 0; a = nodes[size_t(a)].parent)
            if (above(a, b)) return a;
        return -1;
    };
    // (from just below `top` down to just above `to`, without helpers)
    auto between = [&](int top, int to) {
        std::vector<int> v;
        for (int p = to < 0 ? -1 : nodes[size_t(to)].parent; p >= 0 && p != top; p = nodes[size_t(p)].parent)
            if (!names[size_t(p)].helper) v.push_back(p);
        std::reverse(v.begin(), v.end());
        return v;
    };
    std::string all;
    for (const Node& n : nodes)
        if (n.joint && all.size() < 900) all += (all.empty() ? "" : ", ") + n.name;

    std::array<bool, kBones> given{};
    // what the mod says
    for (const auto& [to, name] : how.bones) {
        int p = -1;
        for (int i = 0; i < kBones; i++)
            if (to == kPartNames[i]) p = i;
        if (p < 0) throw Bad{"mod.ini, [bones]: there is no " + to};
        for (size_t i = 0; i < nodes.size(); i++)
            if (nodes[i].name == name && (out.node[size_t(p)] < 0 || nodes[i].joint)) out.node[size_t(p)] = int(i);
        if (out.node[size_t(p)] < 0) throw Bad{"mod.ini, [bones]: the model has no bone " + name + " (it has: " + all + ")"};
        given[size_t(p)] = true;
    }
    // what a VRM file says
    const json& ext = part(f.root, "extensions");
    auto vrm = [&](const std::string& bone, int node) {
        static const std::pair<const char*, int> kVrm[] = {
            {"hips", kHips}, {"spine", kSpine}, {"chest", kChest}, {"neck", kNeckBone}, {"head", kHeadBone},
            {"rightShoulder", kShoulderR}, {"rightUpperArm", kArmR}, {"rightLowerArm", kForearmR}, {"rightHand", kHandR},
            {"leftShoulder", kShoulderL}, {"leftUpperArm", kArmL}, {"leftLowerArm", kForearmL}, {"leftHand", kHandL},
            {"rightUpperLeg", kThighR}, {"rightLowerLeg", kShinR}, {"rightFoot", kFootR}, {"rightToes", kToesR},
            {"leftUpperLeg", kThighL}, {"leftLowerLeg", kShinL}, {"leftFoot", kFootL}, {"leftToes", kToesL}};
        for (const auto& [n, p] : kVrm)
            if (bone == n && !given[size_t(p)] && node >= 0 && size_t(node) < nodes.size()) out.node[size_t(p)] = node, given[size_t(p)] = true;
    };
    if (const json& h = part(part(part(ext, "VRMC_vrm"), "humanoid"), "humanBones"); h.is_object())
        for (const auto& [bone, v] : h.items())
            if (v.is_object()) vrm(bone, index(v, "node"));
    if (const json& h = part(part(part(ext, "VRM"), "humanoid"), "humanBones"); h.is_array())
        for (const json& v : h)
            if (v.is_object()) vrm(text(v, "bone"), index(v, "node"));

    // the ends of the limbs and the head by name: of several, the one nearest to the root
    auto named = [&](int p, int side, std::initializer_list<const char*> words) {
        if (out.node[size_t(p)] >= 0) return;
        int best = -1;
        for (const char* word : words) {
            for (size_t i = 0; i < nodes.size(); i++)
                if (nodes[i].joint && !names[i].helper && names[i].side == side && names[i].word == word && (best < 0 || depth[i] < depth[size_t(best)])) best = int(i);
            if (best >= 0) break;
        }
        out.node[size_t(p)] = best;
    };
    named(kHandR, -1, {"hand", "wrist", "palm"}), named(kHandL, 1, {"hand", "wrist", "palm"});
    named(kFootR, -1, {"foot", "ankle", "feet"}), named(kFootL, 1, {"foot", "ankle", "feet"});
    named(kHeadBone, 0, {"head"});
    for (int p : {kHandR, kHandL, kFootR, kFootL, kHeadBone})
        if (out.node[size_t(p)] < 0) throw Bad{std::string("its skeleton has no bone that is the ") + kPartNames[p] + " by its name: say which in mod.ini, [bones] (it has: " + all + ")"};

    const int chest = common(out.node[kHandR], out.node[kHandL]), hips = out.node[kHips] >= 0 ? out.node[kHips] : common(out.node[kFootR], out.node[kFootL]);
    if (chest < 0 || hips < 0) throw Bad{"its arms or its legs do not hang together in one skeleton"};
    auto pick = [&](const std::vector<int>& chain, size_t to, std::initializer_list<const char*> words) {
        for (size_t i = 0; i < std::min(to, chain.size()); i++)
            if (among(names[size_t(chain[i])].word, words)) return int(i);
        return -1;
    };
    for (int side = 0; side < 2; side++) {
        const int shoulder = side ? kShoulderL : kShoulderR, thigh = side ? kThighL : kThighR;
        {
            const std::vector<int> c = between(chest, out.node[size_t(shoulder + 3)]);
            auto place = [&](int p) { return int(std::find(c.begin(), c.end(), out.node[size_t(p)]) - c.begin()); };
            int fore = out.node[size_t(shoulder + 2)] >= 0 ? place(shoulder + 2) : pick(c, c.size(), {"forearm", "lowerarm", "lowarm", "loarm", "elbow", "armlower", "lowerarm1"});
            if (fore < 0) fore = int(c.size()) - 1;
            int arm = out.node[size_t(shoulder + 1)] >= 0 ? place(shoulder + 1) : pick(c, size_t(std::max(fore, 0)), {"upperarm", "uparm", "arm", "armupper"});
            if (arm < 0) arm = fore - 1;
            if (arm < 0 || fore < 1 || size_t(fore) >= c.size()) throw Bad{std::string("its ") + (side ? "left" : "right") + " arm has no two bones: say which in mod.ini, [bones] (it has: " + all + ")"};
            if (out.node[size_t(shoulder)] < 0 && arm > 0) {
                const int s = pick(c, size_t(arm), {"shoulder", "clavicle", "collar", "collarbone"});
                out.node[size_t(shoulder)] = c[size_t(s >= 0 ? s : arm - 1)];
            }
            out.node[size_t(shoulder + 1)] = c[size_t(arm)], out.node[size_t(shoulder + 2)] = c[size_t(fore)];
        }
        {
            const std::vector<int> c = between(hips, out.node[size_t(thigh + 2)]);
            auto place = [&](int p) { return int(std::find(c.begin(), c.end(), out.node[size_t(p)]) - c.begin()); };
            int shin = out.node[size_t(thigh + 1)] >= 0 ? place(thigh + 1) : pick(c, c.size(), {"shin", "calf", "lowerleg", "lowleg", "loleg", "knee", "leglower"});
            if (shin < 0 && (shin = pick(c, c.size(), {"leg"})) == 0) shin = -1;
            if (shin < 0) shin = int(c.size()) - 1;
            int up = out.node[size_t(thigh)] >= 0 ? place(thigh) : pick(c, size_t(std::max(shin, 0)), {"thigh", "upleg", "upperleg", "legupper", "hip", "leg"});
            if (up < 0) up = shin - 1;
            if (up < 0 || shin < 1 || size_t(shin) >= c.size()) throw Bad{std::string("its ") + (side ? "left" : "right") + " leg has no two bones: say which in mod.ini, [bones] (it has: " + all + ")"};
            out.node[size_t(thigh)] = c[size_t(up)], out.node[size_t(thigh + 1)] = c[size_t(shin)];
            if (out.node[size_t(thigh + 3)] < 0)
                for (size_t i = 0; i < nodes.size(); i++)
                    if (!names[i].helper && among(names[i].word, {"toe", "toes", "ball", "toebase", "foretoe"}) && above(out.node[size_t(thigh + 2)], int(i))) {
                        out.node[size_t(thigh + 3)] = int(i);
                        break;
                    }
        }
        for (size_t i = 0; i < nodes.size(); i++) {  // the first bone of each finger
            auto finger = [&](int n) {
                static const char* const kFingers[] = {"index", "middle", "ring", "pinky", "little"};
                return std::any_of(std::begin(kFingers), std::end(kFingers), [&](const char* x) { return names[size_t(n)].word.find(x) != std::string::npos; });
            };
            const int hand = out.node[size_t(shoulder + 3)];
            if (finger(int(i)) && !names[i].helper && above(hand, int(i)) && !finger(nodes[i].parent)) out.fingers[size_t(side)].push_back(int(i));
        }
    }
    out.node[kHips] = hips;
    // the back, from the hips to where the arms begin
    std::vector<int> back;
    for (int p = chest; p >= 0 && p != hips; p = nodes[size_t(p)].parent) back.push_back(p);
    std::reverse(back.begin(), back.end());
    if (!above(hips, chest)) back.clear();
    const double h0 = length(at(nodes[size_t(hips)].all) - at(nodes[size_t(out.node[kHeadBone])].all));
    if (out.node[kChest] < 0 && !back.empty()) {
        // (the game's people bend above the waist, about a third of the way from the hips to the head)
        size_t best = back.size() > 1 ? 1 : 0;
        for (size_t i = best; i < back.size(); i++) {
            auto off = [&](size_t k) { return std::fabs(length(at(nodes[size_t(back[k])].all) - at(nodes[size_t(hips)].all)) - 0.31 * h0); };
            if (off(i) < off(best)) best = i;
        }
        out.node[kChest] = back[best];
    }
    if (out.node[kSpine] < 0)
        for (int b : back)
            if (b != out.node[kChest] && above(b, out.node[kChest])) {
                out.node[kSpine] = b;
                break;
            }
    if (out.node[kNeckBone] < 0) {
        const std::vector<int> c = between(chest, out.node[kHeadBone]);
        const int n = pick(c, c.size(), {"neck", "necklower"});
        if (!c.empty()) out.node[kNeckBone] = c[size_t(std::max(n, 0))];
    }
    for (int i = 0; i < kBones; i++)
        for (int k = 0; k < i; k++)
            if (out.node[size_t(i)] >= 0 && out.node[size_t(i)] == out.node[size_t(k)]) throw Bad{std::string("the bone ") + nodes[size_t(out.node[size_t(i)])].name + " is both " + kPartNames[k] + " and " + kPartNames[i]};

    // Helpers that hang beside the bone they belong to, which the program that made them keeps turning with it (sleeves
    // and twists): by its name in theirs
    out.beside.assign(nodes.size(), -1);
    for (size_t i = 0; i < nodes.size(); i++) {
        if (!nodes[i].joint || !names[i].side || std::find(out.node.begin(), out.node.end(), int(i)) != out.node.end()) continue;
        static const std::pair<const char*, int> kLimbs[] = {{"upperarm", kArmR}, {"forearm", kForearmR}, {"lowerarm", kForearmR}, {"upperleg", kThighR}, {"thigh", kThighR}, {"upleg", kThighR},
                                                            {"lowerleg", kShinR}, {"shin", kShinR}, {"calf", kShinR}, {"hand", kHandR}, {"foot", kFootR}};
        for (const auto& [word, right] : kLimbs)
            if (names[i].word.find(word) != std::string::npos) {
                const int p = names[i].side < 0 ? right : right + 4, n = out.node[size_t(p)];
                if (!above(n, int(i)) && !above(int(i), n)) out.beside[i] = p;
                break;
            }
    }

    out.as.assign(nodes.size(), 0);
    for (size_t i = 0; i < nodes.size(); i++)
        for (int p = int(i); p >= 0; p = nodes[size_t(p)].parent) {
            if (out.beside[size_t(p)] >= 0) {
                out.as[i] = out.beside[size_t(p)];
                break;
            }
            const auto it = std::find(out.node.begin(), out.node.end(), p);
            if (it == out.node.end()) continue;
            out.as[i] = int(it - out.node.begin());
            break;
        }
    return out;
}

// ---- the pictures ----
float toLight(float s) { return s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f); }
float toScreen(float l) { return l <= 0.0031308f ? l * 12.92f : 1.055f * std::pow(l, 1 / 2.4f) - 0.055f; }

// To w x h: what each pixel covers, averaged (also upwards, where that is the nearest pixel)
Picture sized(const Picture& p, int w, int h) {
    if (p.w == w && p.h == h) return p;
    Picture o;
    o.w = w, o.h = h, o.rgba.resize(size_t(w) * size_t(h) * 4);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const int x0 = int(int64_t(x) * p.w / w), x1 = std::max(x0 + 1, int(int64_t(x + 1) * p.w / w)), y0 = int(int64_t(y) * p.h / h), y1 = std::max(y0 + 1, int(int64_t(y + 1) * p.h / h));
            uint64_t c[4] = {}, weight = 0;
            for (int b = y0; b < y1; b++)
                for (int a = x0; a < x1; a++) {
                    const uint8_t* s = &p.rgba[(size_t(b) * size_t(p.w) + size_t(a)) * 4];
                    for (int k = 0; k < 3; k++) c[k] += s[k] * uint64_t(s[3] + 1);  // (what is clear has no say in the color)
                    c[3] += s[3], weight += uint64_t(s[3] + 1);
                }
            uint8_t* d = &o.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
            for (int k = 0; k < 3; k++) d[k] = uint8_t(c[k] / weight);
            d[3] = uint8_t(c[3] / (uint64_t(x1 - x0) * uint64_t(y1 - y0)));
        }
    return o;
}

struct Material {
    Picture picture;
    Mesh::Alpha alpha = Mesh::kOpaque;
    bool twoSided = false, hidden = false;
    int coords = 0;  // which texture coordinates
    float scale[2] = {1, 1}, offset[2] = {0, 0};
};

Material material(const File& f, int i, std::string& note) {
    Material m;
    float color[4] = {1, 1, 1, 1};
    int texture = -1;
    std::string mode = "OPAQUE";
    double cutoff = 0.5;
    if (i >= 0) {
        const json& j = item(f.root, "materials", i);
        const json &pbr = part(j, "pbrMetallicRoughness"), &old = part(part(j, "extensions"), "KHR_materials_pbrSpecularGlossiness");
        const bool spec = !pbr.contains("baseColorTexture") && old.contains("diffuseTexture");
        const json &base = part(spec ? old : pbr, spec ? "diffuseTexture" : "baseColorTexture"), &factor = part(spec ? old : pbr, spec ? "diffuseFactor" : "baseColorFactor");
        for (size_t k = 0; k < 4 && factor.is_array() && k < factor.size(); k++)
            if (factor[k].is_number()) color[k] = std::clamp(factor[k].get<float>(), 0.f, 1.f);
        texture = index(base, "index"), m.coords = std::max(index(base, "texCoord"), 0);
        if (const json& t = part(part(base, "extensions"), "KHR_texture_transform"); t.is_object())
            for (size_t k = 0; k < 2; k++) {
                const json &s = part(t, "scale"), &o = part(t, "offset");
                if (s.is_array() && s.size() > k && s[k].is_number()) m.scale[k] = s[k].get<float>();
                if (o.is_array() && o.size() > k && o[k].is_number()) m.offset[k] = o[k].get<float>();
            }
        if (!text(j, "alphaMode").empty()) mode = text(j, "alphaMode");
        cutoff = num(j, "alphaCutoff", 0.5);
        m.twoSided = part(j, "doubleSided").is_boolean() && part(j, "doubleSided").get<bool>();
    }
    if (texture >= 0) {
        const json& img = item(f.root, "images", index(item(f.root, "textures", texture), "source"));
        size_t stride;
        const int v = index(img, "bufferView");
        if (v < 0) throw Bad{"its pictures are not inside the file: export it as glTF Binary (.glb)"};
        const size_t size = size_t(std::max(num(item(f.root, "bufferViews", v), "byteLength", 0), 0.));
        const uint8_t* data = f.view(v, 0, size, stride);
        int w = 0, h = 0, n = 0;
        uint8_t* px = size < (1u << 30) ? stbi_load_from_memory(data, int(size), &w, &h, &n, 4) : nullptr;
        if (px && w > 0 && h > 0) {
            m.picture.w = w, m.picture.h = h;
            m.picture.rgba.assign(px, px + size_t(w) * size_t(h) * 4);
        } else {
            note += "; the picture " + text(img, "name") + " cannot be read (PNG and JPEG can)";
        }
        stbi_image_free(px);
    }
    if (m.picture.rgba.empty()) {
        m.picture.w = m.picture.h = 8;
        m.picture.rgba.assign(8 * 8 * 4, 255);
    } else {  // (a power of two each way, no more than 1024; the big ones are halved later where there is no room)
        auto fit = [](int n) {
            int p = 8;
            while (p < 1024 && p * 3 / 2 <= n) p *= 2;
            return p;
        };
        m.picture = sized(m.picture, fit(m.picture.w), fit(m.picture.h));
    }
    uint8_t to[3][256];
    for (int k = 0; k < 3; k++)
        for (int v = 0; v < 256; v++) to[k][v] = uint8_t(std::lround(std::clamp(toScreen(toLight(float(v) / 255) * color[k]), 0.f, 1.f) * 255));
    size_t clear = 0, half = 0;
    const size_t all = m.picture.rgba.size() / 4;
    for (size_t p = 0; p < all; p++) {
        uint8_t* c = &m.picture.rgba[p * 4];
        for (int k = 0; k < 3; k++) c[k] = to[k][c[k]];
        const float a = float(c[3]) * color[3] / 255;
        c[3] = mode == "MASK" ? (a >= float(cutoff) ? 255 : 0) : mode == "BLEND" ? uint8_t(std::lround(a * 255)) : 255;
        clear += c[3] < 24, half += c[3] >= 24 && c[3] < 232;
    }
    m.hidden = clear == all;
    // (see-through only where the picture is: many programs say BLEND of everything)
    m.alpha = half * 50 > all ? Mesh::kBlended : clear || half ? Mesh::kCutout : Mesh::kOpaque;
    if (m.alpha != Mesh::kBlended)
        for (size_t p = 0; p < all; p++) m.picture.rgba[p * 4 + 3] = m.picture.rgba[p * 4 + 3] >= 128 ? 255 : 0;
    m.picture.store = m.alpha == Mesh::kBlended ? Picture::kHalf : Picture::kPacked;
    if (m.alpha == Mesh::kBlended) m.picture = [&] { Picture q = sized(m.picture, std::min(m.picture.w, 512), std::min(m.picture.h, 512)); q.store = Picture::kHalf; return q; }();
    return m;
}

// ---- the triangles ----
struct Piece {  // all of one material
    int material = -1;
    bool twoSided = false;
    float fine = 1;  // how much of the others' error it may have: eyes and faces little
    std::vector<Vertex> verts;
    std::vector<uint32_t> tris;
};

// equal points once
void welded(Piece& p) {
    static_assert(sizeof(Vertex) == 40);
    struct Hash {
        size_t operator()(const Vertex& v) const {
            uint64_t h = 1469598103934665603ull, w[5];
            memcpy(w, &v, sizeof w);
            for (uint64_t x : w) h = (h ^ x) * 1099511628211ull, h ^= h >> 29;
            return size_t(h);
        }
    };
    struct Same {
        bool operator()(const Vertex& a, const Vertex& b) const { return !memcmp(&a, &b, sizeof a); }
    };
    std::unordered_map<Vertex, uint32_t, Hash, Same> known;
    known.reserve(p.verts.size());
    std::vector<uint32_t> to(p.verts.size());
    std::vector<Vertex> kept;
    for (size_t i = 0; i < p.verts.size(); i++) {
        const auto [it, isNew] = known.emplace(p.verts[i], uint32_t(kept.size()));
        if (isNew) kept.push_back(p.verts[i]);
        to[i] = it->second;
    }
    std::vector<uint32_t> t;
    for (size_t i = 0; i + 2 < p.tris.size(); i += 3) {
        const uint32_t a = to[p.tris[i]], b = to[p.tris[i + 1]], c = to[p.tris[i + 2]];
        if (a != b && b != c && a != c) t.insert(t.end(), {a, b, c});
    }
    p.verts = std::move(kept), p.tris = std::move(t);
}

// What is closed all around has no inside to see, whatever its material says (many programs say "double sided" of everything):
// apart from the rest, to be drawn from one side
void closedApart(std::vector<Piece>& pieces) {
    for (size_t i = 0, n = pieces.size(); i < n; i++) {
        if (!pieces[i].twoSided) continue;
        Piece& p = pieces[i];
        // (by place: the points along a seam are several)
        std::map<std::array<float, 3>, uint32_t> known;
        std::vector<uint32_t> spot, up;
        for (const Vertex& v : p.verts) spot.push_back(known.emplace(std::array<float, 3>{v.pos[0], v.pos[1], v.pos[2]}, uint32_t(known.size())).first->second);
        for (uint32_t k = 0; k < known.size(); k++) up.push_back(k);
        auto root = [&](uint32_t k) {
            while (up[k] != k) k = up[k] = up[up[k]];
            return k;
        };
        std::map<std::pair<uint32_t, uint32_t>, int> edges;
        for (size_t t = 0; t < p.tris.size(); t += 3)
            for (size_t c = 0; c < 3; c++) {
                const uint32_t x = spot[p.tris[t + c]], y = spot[p.tris[t + (c + 1) % 3]];
                edges[{std::min(x, y), std::max(x, y)}] += x < y ? 1 : -1;
                up[root(x)] = root(y);
            }
        std::vector<bool> open(up.size());
        for (const auto& [e, turns] : edges)
            if (turns) open[root(e.first)] = true;
        Piece shut{p.material, false, p.fine, p.verts, {}};
        std::vector<uint32_t> kept;
        for (size_t t = 0; t < p.tris.size(); t += 3) {
            auto& to = open[root(spot[p.tris[t]])] ? kept : shut.tris;
            to.insert(to.end(), p.tris.begin() + ptrdiff_t(t), p.tris.begin() + ptrdiff_t(t + 3));
        }
        p.tris = std::move(kept);
        if (!shut.tris.empty()) pieces.push_back(std::move(shut));
    }
    std::erase_if(pieces, [](const Piece& p) { return p.tris.empty(); });
}

// The pieces' triangles with everything left out that moves the surface by less than `mm`
using Lists = std::vector<std::vector<uint32_t>>;
Lists fewer(const std::vector<Piece>& pieces, float mm, unsigned options) {
    Lists out(pieces.size());
    auto one = [&](size_t i) {
        static constexpr float kWeights[3] = {12, 12, 12};  // (a turned normal counts as much as so many millimeters)
        const Piece& p = pieces[i];
        std::vector<uint32_t>& t = out[i];
        t.resize(p.tris.size());
        t.resize(meshopt_simplifyWithAttributes(t.data(), p.tris.data(), p.tris.size(), p.verts[0].pos, p.verts.size(), sizeof(Vertex), p.verts[0].nrm, sizeof(Vertex), kWeights, 3, nullptr, 0, mm * p.fine,
                                                meshopt_SimplifyErrorAbsolute | options, nullptr));
    };
    std::atomic<size_t> next{0};
    std::vector<std::thread> threads;
    auto work = [&] {
        for (size_t i; (i = next++) < pieces.size();) one(i);
    };
    for (unsigned k = 1; k < std::min<unsigned>({4u, std::max(1u, std::thread::hardware_concurrency()), unsigned(pieces.size())}); k++) threads.emplace_back(work);
    work();
    for (std::thread& t : threads) t.join();
    return out;
}
// as the game draws them: what has two sides twice
size_t drawn(const std::vector<Piece>& pieces, const Lists& t) {
    size_t n = 0;
    for (size_t i = 0; i < t.size(); i++) n += t[i].size() / 3 * (pieces[i].twoSided ? 2 : 1);
    return n;
}
// No more than `most` of them. What gives way, in this order: detail; the edges between materials; the backs of what covers;
// small loose parts
Lists reduced(std::vector<Piece>& pieces, size_t most, const std::vector<bool>& covers) {
    struct Way { unsigned options; bool backs; float mm; };
    static constexpr Way kWays[] = {{meshopt_SimplifyLockBorder, true, 4}, {0, true, 7}, {meshopt_SimplifyLockBorder, false, 7}, {0, false, 15}, {meshopt_SimplifyPrune, false, 120}};
    for (const Way& way : kWays) {
        if (!way.backs)
            for (Piece& p : pieces) p.twoSided &= !covers[size_t(p.material)];
        float lo = 0.02f, hi = way.mm;
        Lists best = fewer(pieces, hi, way.options);
        if (drawn(pieces, best) > most && &way != std::end(kWays) - 1) continue;
        for (int i = 0; i < 8; i++) {
            const float mid = std::sqrt(lo * hi);
            Lists t = fewer(pieces, mid, way.options);
            if (drawn(pieces, t) <= most) hi = mid, best = std::move(t);
            else lo = mid;
        }
        return best;
    }
    return {};
}
}  // namespace

bool readGltf(const Bytes& file, const GltfHow& how, Body& out, std::string& note, std::string& err) try {
    out = Body();
    note.clear();
    File f;
    open(file, f);
    const std::vector<Node>& nodes = f.nodes;
    Bones b = find(f, how);

    // ---- which way it looks ----
    auto where = [&](int p) { return at(nodes[size_t(b.node[size_t(p)])].all); };
    auto axis = [](V3 v) -> V3 {  // the nearest one
        const double x = std::fabs(v.x), y = std::fabs(v.y), z = std::fabs(v.z);
        return y >= x && y >= z ? V3{0, v.y < 0 ? -1. : 1., 0} : x >= z ? V3{v.x < 0 ? -1. : 1., 0, 0} : V3{0, 0, v.z < 0 ? -1. : 1.};
    };
    const V3 up = axis(where(kHeadBone) - where(kHips));
    V3 left = (where(kThighL) - where(kThighR)) + (where(kArmL) - where(kArmR));
    left = unit(left - up * dot(left, up), {1, 0, 0});
    V3 ahead = unit(cross(left, up), {0, 0, 1});
    if (const double a = dot(ahead, axis(ahead)); a > 0.985) ahead = axis(ahead), left = cross(up, ahead);  // (not quite even: it is meant to be)
    // toes that point the other way: its left and right are the viewer's
    if (b.node[kToesL] >= 0 && b.node[kToesR] >= 0) {
        const V3 l = where(kToesL) - where(kFootL), r = where(kToesR) - where(kFootR);
        if (dot(l, ahead) < -0.4 * length(l) && dot(r, ahead) < -0.4 * length(r)) {
            auto swapped = [](int p) { return (p >= 3 && p <= 6) || (p >= 13 && p <= 16) ? p + 4 : (p >= 7 && p <= 10) || p >= 17 ? p - 4 : p; };
            std::array<int, kBones> n = b.node;
            for (int i = 0; i < kBones; i++) b.node[size_t(i)] = n[size_t(swapped(i))];
            for (int& a : b.as) a = swapped(a);
            for (int& a : b.beside) a = a < 0 ? a : swapped(a);
            std::swap(b.fingers[0], b.fingers[1]);
            left = left * -1, ahead = ahead * -1;
            note += "; its left and right bones are the other way round";
        }
    }
    M4 face;
    face.m[0] = left.x, face.m[4] = left.y, face.m[8] = left.z;
    face.m[1] = up.x, face.m[5] = up.y, face.m[9] = up.z;
    face.m[2] = ahead.x, face.m[6] = ahead.y, face.m[10] = ahead.z;
    face = around({0, 1, 0}, how.turn * 3.14159265358979 / 180) * face;
    std::vector<M4> rest;
    for (const Node& n : nodes) rest.push_back(face * n.all);

    // ---- into the game's pose ----
    // turn[i]: of everything at node i, from how the model stands; to[i]: where the node goes
    std::vector<M4> turn(nodes.size());
    std::vector<V3> to(nodes.size());
    std::vector<bool> moved(nodes.size());
    std::vector<int> order;
    for (size_t i = 0; i < nodes.size(); i++)
        if (nodes[i].parent < 0) order.push_back(int(i));
    for (size_t i = 0; i < order.size(); i++)
        for (int c : nodes[size_t(order[i])].children)
            if (nodes[size_t(c)].parent == order[i]) order.push_back(c);
    auto p0 = [&](int p) { return at(rest[size_t(b.node[size_t(p)])]); };
    std::vector<std::pair<int, V3>> bends(nodes.size(), {0, {}});  // finger bones: which of the finger's, the axis
    std::array<V3, 2> fingersTo{}, thumbTo{};
    for (int side = 0; side < 2; side++) {
        const auto& first = b.fingers[size_t(side)];
        const V3 hand = p0(side ? kHandL : kHandR), fore = p0(side ? kForearmL : kForearmR);
        V3 mid{}, a = hand, z = hand;
        double far = 0;
        for (int n : first) mid = mid + (at(rest[size_t(n)]) - hand) * (1. / double(first.size()));
        fingersTo[size_t(side)] = first.empty() ? hand - fore : mid;
        for (int n : first)
            for (int k : first)
                if (const double d = length(at(rest[size_t(n)]) - at(rest[size_t(k)])); d > far) far = d, a = at(rest[size_t(n)]), z = at(rest[size_t(k)]);
        if (first.size() < 2) continue;
        // (across the hand, to the thumb's side: where the finger called index is)
        V3 across = unit(a - z);
        for (int n : first)
            if (understood(nodes[size_t(n)].name).word.find("index") != std::string::npos && dot(at(rest[size_t(n)]) - hand - mid, across) < 0) across = across * -1;
        across = unit(across - unit(mid) * dot(across, unit(mid)));
        thumbTo[size_t(side)] = across;
        if (how.openHands) continue;
        for (int n : first) {
            int k = 1;
            for (int c = n; c >= 0 && k <= 3; k++) {
                const V3 along = nodes[size_t(c)].children.empty() ? mid : at(rest[size_t(nodes[size_t(c)].children[0])]) - at(rest[size_t(c)]);
                const V3 palm = cross(along, across) * (side ? 1 : -1);
                bends[size_t(c)] = {k, unit(cross(along, palm), across)};
                c = nodes[size_t(c)].children.empty() ? -1 : nodes[size_t(c)].children[0];
            }
        }
    }
    for (int i : order) {
        const int parent = nodes[size_t(i)].parent;
        const V3 here = at(rest[size_t(i)]);
        M4 t = parent >= 0 ? turn[size_t(parent)] : M4();
        to[size_t(i)] = parent >= 0 ? to[size_t(parent)] + turnBy(t, here - at(rest[size_t(parent)])) : here;
        const int p = int(std::find(b.node.begin(), b.node.end(), i) - b.node.begin());
        auto pointed = [&](V3 now, V3 wanted) { t = fromTo(turnBy(t, now), wanted) * t; };
        const double out_ = p == kForearmL || p == kHandL ? 1 : -1;
        switch (p) {
        case kArmR: case kArmL: pointed(p0(p + 1) - here, {0, -1, 0}); break;
        case kForearmR: case kForearmL: pointed(p0(p + 1) - here, {0.186 * out_, -0.95, 0.25}); break;
        case kHandR: case kHandL: {
            const size_t side = p == kHandL;
            pointed(fingersTo[side], {0, -1, 0});
            if (length(thumbTo[side]) > 0.5) {  // the thumb's side ahead
                const V3 now = turnBy(t, thumbTo[side]);
                const double angle = std::atan2(now.x, now.z);
                if (std::fabs(angle) > 0.2) t = around({0, 1, 0}, -angle) * t;
            }
            break;
        }
        case kThighR: case kThighL: pointed(p0(p + 1) - here, {0, -1, 0.01}); break;
        case kShinR: case kShinL: pointed(p0(p + 1) - here, {0, -1, -0.1}); break;
        case kFootR: case kFootL: {
            t = M4();
            if (b.node[size_t(p + 1)] >= 0) {
                const V3 d = p0(p + 1) - here;
                const double angle = std::atan2(d.x, d.z);
                if (std::fabs(angle) < 1.2) t = around({0, 1, 0}, -angle);
            }
            break;
        }
        case kHips: case kSpine: case kChest: case kShoulderR: case kShoulderL: case kNeckBone: case kHeadBone: t = M4(); break;
        default: break;
        }
        if (const auto& [which, about] = bends[size_t(i)]; which) {
            static const double kBend[] = {0, 0.75, 1.05, 0.6};
            t = t * around(about, kBend[which]);
        }
        turn[size_t(i)] = t;
    }
    for (int i : order) {  // (what goes along with a bone it does not hang on, and all that hangs on it)
        const int parent = nodes[size_t(i)].parent;
        int on = b.beside[size_t(i)] >= 0 ? b.node[size_t(b.beside[size_t(i)])] : parent >= 0 && moved[size_t(parent)] ? parent : -1;
        if (on < 0) continue;
        moved[size_t(i)] = true;
        to[size_t(i)] = to[size_t(on)] + turnBy(turn[size_t(on)], at(rest[size_t(i)]) - at(rest[size_t(on)])), turn[size_t(i)] = turn[size_t(on)];
    }
    std::vector<M4> posed(nodes.size());
    for (size_t i = 0; i < nodes.size(); i++) posed[i] = placed(to[i]) * turn[i] * placed(at(rest[i]) * -1) * rest[i];

    // ---- its points ----
    std::map<int, int> known;  // a material: its place
    std::vector<Material> materials;
    std::vector<Piece> pieces;
    size_t left0 = 0;
    for (size_t i = 0; i < nodes.size(); i++) {
        const json& j = item(f.root, "nodes", int(i));
        const int mesh = index(j, "mesh"), skin = index(j, "skin");
        if (mesh < 0) continue;
        if (skin >= 0 && size_t(skin) >= f.skins.size()) throw Bad{"the file is damaged"};
        // (something without a skeleton of its own goes with the bone it hangs on; what hangs on none is not the body's)
        int hangs = int(i);
        while (hangs >= 0 && !nodes[size_t(hangs)].joint) hangs = nodes[size_t(hangs)].parent;
        if (skin < 0 && hangs < 0) continue;
        const json& prims = part(item(f.root, "meshes", mesh), "primitives");
        if (!prims.is_array()) throw Bad{"the file is damaged"};
        for (const json& prim : prims) {
            if (!prim.is_object() || num(prim, "mode", 4) != 4) continue;
            const json& attr = part(prim, "attributes");
            const int pos = index(attr, "POSITION");
            if (pos < 0) continue;
            const int mat = index(prim, "material");
            if (!known.count(mat)) known[mat] = int(materials.size()), materials.push_back(material(f, mat, note)), pieces.push_back({known[mat], materials.back().twoSided, 1, {}, {}});
            const Material& m = materials[size_t(known[mat])];
            if (m.hidden) continue;
            Piece& piece = pieces[size_t(known[mat])];
            size_t n = 0;
            const std::vector<float> ps = f.numbers(pos, 3, &n);
            auto also = [&](const std::string& name, int wide) {
                size_t k = 0;
                std::vector<float> v;
                if (const int a = index(attr, name.c_str()); a >= 0) v = f.numbers(a, wide, &k);
                if (k != n) v.clear();
                return v;
            };
            std::vector<float> ns = also("NORMAL", 3);
            const std::vector<float> ts = also("TEXCOORD_" + std::to_string(m.coords), 2);
            std::vector<float> js[2], ws[2];
            for (int k = 0; k < 2 && skin >= 0; k++) js[k] = also("JOINTS_" + std::to_string(k), 4), ws[k] = also("WEIGHTS_" + std::to_string(k), 4);
            std::vector<uint32_t> tri;
            if (const int a = index(prim, "indices"); a >= 0) tri = f.indices(a);
            else
                for (uint32_t k = 0; k < n; k++) tri.push_back(k);
            tri.resize(tri.size() / 3 * 3);
            for (uint32_t k : tri)
                if (k >= n) throw Bad{"the file is damaged"};
            if (ns.empty()) {  // (none of its own: from the triangles)
                ns.assign(n * 3, 0.f);
                for (size_t k = 0; k < tri.size(); k += 3) {
                    auto q = [&](size_t v) { return V3{ps[tri[v] * 3], ps[tri[v] * 3 + 1], ps[tri[v] * 3 + 2]}; };
                    const V3 c = cross(q(k + 1) - q(k), q(k + 2) - q(k));
                    for (size_t v = k; v < k + 3; v++) ns[tri[v] * 3] += float(c.x), ns[tri[v] * 3 + 1] += float(c.y), ns[tri[v] * 3 + 2] += float(c.z);
                }
            }
            std::vector<M4> by;
            const Skin* s = skin >= 0 ? &f.skins[size_t(skin)] : nullptr;
            if (s && !js[0].empty() && !ws[0].empty())
                for (size_t k = 0; k < s->joints.size(); k++) by.push_back(posed[size_t(s->joints[k])] * s->unbind[k]);
            const M4 whole = hangs >= 0 ? placed(to[size_t(hangs)]) * turn[size_t(hangs)] * placed(at(rest[size_t(hangs)]) * -1) * rest[i] : rest[i];
            const bool mirrored = determinant(by.empty() ? whole : by[0]) < 0;
            const uint32_t first = uint32_t(piece.verts.size());
            for (size_t v = 0; v < n; v++) {
                const V3 p{ps[v * 3], ps[v * 3 + 1], ps[v * 3 + 2]}, q{ns[v * 3], ns[v * 3 + 1], ns[v * 3 + 2]};
                V3 pp{}, qq{};
                double w[kBones] = {}, all = 0;
                for (int k = 0; k < 8 && !by.empty(); k++) {
                    if (ws[k / 4].empty() || js[k / 4].empty()) break;
                    const double much = ws[k / 4][v * 4 + size_t(k % 4)];
                    const size_t joint = size_t(js[k / 4][v * 4 + size_t(k % 4)]);
                    if (much <= 0 || joint >= by.size()) continue;
                    pp = pp + moveBy(by[joint], p) * much, qq = qq + turnBy(by[joint], q) * much;
                    w[b.as[size_t(s->joints[joint])]] += much, all += much;
                }
                if (all <= 0) {
                    const M4& m0 = by.empty() ? whole : by[0];
                    pp = moveBy(m0, p), qq = turnBy(m0, q), w[by.empty() ? (hangs >= 0 ? b.as[size_t(hangs)] : 0) : b.as[size_t(s->joints[0])]] = all = 1;
                }
                pp = pp * (1 / all), qq = unit(mirrored ? qq * -1 : qq);
                Vertex x;
                x.pos[0] = float(pp.x), x.pos[1] = float(pp.y), x.pos[2] = float(pp.z);
                x.nrm[0] = float(qq.x), x.nrm[1] = float(qq.y), x.nrm[2] = float(qq.z);
                for (size_t k = 0; k < 2 && !ts.empty(); k++) x.uv[k] = ts[v * 2 + k] * m.scale[k] + m.offset[k];
                int kept = 0;
                for (int k = 0; k < 4; k++) {  // the four that move it most, together 128
                    const int q0 = int(std::max_element(w, w + kBones) - w);
                    const int much = int(std::lround(w[q0] * 128 / all));
                    x.bone[k] = much > 0 ? uint8_t(q0) : uint8_t(0xFF), x.weight[k] = uint8_t(std::min(much, 128 - kept)), kept += x.weight[k];
                    w[q0] = 0;
                }
                x.weight[0] = uint8_t(x.weight[0] + 128 - kept);
                piece.verts.push_back(x);
            }
            if (mirrored)
                for (size_t k = 0; k < tri.size(); k += 3) std::swap(tri[k + 1], tri[k + 2]);
            for (uint32_t k : tri) piece.tris.push_back(first + k);
            left0 += tri.size() / 3;
            if (piece.verts.size() > 4000000) throw Bad{"the model has too many points"};
        }
    }
    if (!left0) throw Bad{"there is nothing to draw in it"};

    // ---- its size: as long in the legs as Snake, the soles where his are ----
    double sole = 1e9, hip = (to[size_t(b.node[kThighR])].y + to[size_t(b.node[kThighL])].y) / 2;
    for (const Piece& p : pieces)
        for (const Vertex& v : p.verts)
            if (v.weight[0] >= 64 && (v.bone[0] == kFootR || v.bone[0] == kFootL || v.bone[0] == kToesR || v.bone[0] == kToesL)) sole = std::min(sole, double(v.pos[1]));
    if (sole > 1e8) sole = std::min(to[size_t(b.node[kFootR])].y, to[size_t(b.node[kFootL])].y);
    if (hip - sole < 1e-6) throw Bad{"its legs do not stand below its hips"};
    const double size = 1035 / (hip - sole) * std::clamp(double(how.scale), 0.5, 2.);
    const V3 thighs = (to[size_t(b.node[kThighR])] + to[size_t(b.node[kThighL])]) * 0.5;
    const V3 origin = thighs + V3{0, 63, -40} * (1 / size);
    auto sizeUp = [&](V3 v) { return (v - origin) * size; };
    for (Piece& p : pieces)
        for (Vertex& v : p.verts) {
            const V3 q = sizeUp({v.pos[0], v.pos[1], v.pos[2]});
            v.pos[0] = float(std::round(q.x * 8) / 8), v.pos[1] = float(std::round(q.y * 8) / 8), v.pos[2] = float(std::round(q.z * 8) / 8);
            for (float& c : v.nrm) c = std::round(c * 64) / 64 + 0.f;
        }

    // ---- its bones ----
    std::array<V3, kBones> org{};
    for (int i = 1; i < kBones; i++)
        if (b.node[size_t(i)] >= 0) org[size_t(i)] = sizeUp(to[size_t(b.node[size_t(i)])]);
    auto has = [&](int p) { return b.node[size_t(p)] >= 0; };
    const V3 shoulders = (org[kArmR] + org[kArmL]) * 0.5;
    if (!has(kChest)) org[kChest] = shoulders * 0.45;
    if (!has(kSpine)) org[kSpine] = org[kChest] * 0.25;
    if (!has(kNeckBone)) org[kNeckBone] = shoulders + (org[kHeadBone] - shoulders) * 0.4;
    for (int p : {kShoulderR, kShoulderL})
        if (!has(p)) org[size_t(p)] = shoulders + (org[size_t(p + 1)] - shoulders) * 0.2;
    for (int p : {kToesR, kToesL})
        if (!has(p)) org[size_t(p)] = {org[size_t(p - 1)].x, -1098, org[size_t(p - 1)].z + 98};
    for (int i = 0; i < kBones; i++) {
        Bone x;
        x.parent = kParents[i];
        const V3 o = org[size_t(i)], d = i ? o - org[size_t(kParents[i])] : o;
        x.org[0] = float(o.x), x.org[1] = float(o.y), x.org[2] = float(o.z);
        x.off[0] = float(d.x), x.off[1] = float(d.y), x.off[2] = float(d.z);
        out.bones.push_back(x);
    }

    // ---- as many triangles as the game can draw ----
    for (Piece& p : pieces) {
        // (texture coordinates far out: the same picture nearer)
        float lo[2] = {1e9f, 1e9f};
        for (const Vertex& v : p.verts)
            for (int k = 0; k < 2; k++) lo[k] = std::min(lo[k], v.uv[k]);
        for (Vertex& v : p.verts)
            for (int k = 0; k < 2; k++) v.uv[k] = float(std::round((v.uv[k] - std::floor(lo[k] + 0.001f)) * 4096) / 4096) + 0.f;
        welded(p);
    }
    std::erase_if(pieces, [](const Piece& p) { return p.tris.empty(); });
    if (pieces.empty()) throw Bad{"there is nothing to draw in it"};
    for (Piece& p : pieces) {
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, big = 0;
        size_t head = 0;
        for (const Vertex& v : p.verts) {
            for (int k = 0; k < 3; k++) lo[k] = std::min(lo[k], v.pos[k]), hi[k] = std::max(hi[k], v.pos[k]);
            head += v.bone[0] == kHeadBone;
        }
        for (int k = 0; k < 3; k++) big = std::max(big, hi[k] - lo[k]);
        p.fine = std::clamp(big / 600, 0.04f, 1.f) * (head * 2 > p.verts.size() ? 0.5f : 1.f);
    }
    closedApart(pieces);
    std::vector<bool> covers;
    for (const Material& m : materials) covers.push_back(m.alpha == Mesh::kOpaque);
    size_t before = 0;
    for (const Piece& p : pieces) before += p.tris.size() / 3 * (p.twoSided ? 2 : 1);
    auto build = [&](const Lists* only) {
        out.meshes.clear();
        for (size_t i = 0; i < pieces.size(); i++) {
            const std::vector<uint32_t>& t = only ? (*only)[i] : pieces[i].tris;
            const Material& m = materials[size_t(pieces[i].material)];
            // by the bone that moves most of a triangle, as the game's own bodies are made
            std::array<Mesh, kBones> of;
            std::array<std::unordered_map<uint32_t, uint16_t>, kBones> place;
            auto give = [&](int k) {
                Mesh& x = of[size_t(k)];
                if (!x.strips.empty()) x.bone = k, x.picture = pieces[i].material, x.alpha = m.alpha, x.twoSided = pieces[i].twoSided, out.meshes.push_back(std::move(x));
                x = Mesh(), place[size_t(k)].clear();
            };
            for (size_t q = 0; q + 2 < t.size(); q += 3) {
                int much[kBones] = {};
                for (size_t c = q; c < q + 3; c++)
                    for (int k = 0; k < 4; k++)
                        if (const Vertex& v = pieces[i].verts[t[c]]; v.weight[k] && v.bone[k] < kBones) much[v.bone[k]] += v.weight[k];
                const int bone = int(std::max_element(much, much + kBones) - much);
                Mesh& x = of[size_t(bone)];
                if (x.verts.size() > 65000) give(bone);
                std::vector<uint16_t> strip;
                for (size_t c = q; c < q + 3; c++) {
                    const auto [it, isNew] = place[size_t(bone)].try_emplace(t[c], uint16_t(x.verts.size()));
                    if (isNew) x.verts.push_back(pieces[i].verts[t[c]]);
                    strip.push_back(it->second);
                }
                x.strips.push_back(std::move(strip));
            }
            for (int k = 0; k < kBones; k++) give(k);
        }
    };
    for (Material& m : materials) out.pictures.push_back(std::move(m.picture));
    size_t most = 13500, now = before;
    if (before > most) {
        const auto t = reduced(pieces, now = most, covers);
        build(&t);
    } else {
        build(nullptr);
    }
    for (int i = 0; i < 8; i++) {
        const size_t bytes = gameDrawBytes(out);
        if (bytes && bytes <= kMostDrawBytes) break;
        if (i == 7) throw Bad{"the model is too big for the game, and cannot be made smaller"};
        now = size_t(double(now) * (bytes ? std::min(0.95, 0.97 * double(kMostDrawBytes) / double(bytes)) : 0.5));
        const auto t = reduced(pieces, now, covers);
        build(&t);
    }

    // ---- room for the pictures: the biggest halved until they fit ----
    constexpr size_t kRoom = 2500 * 1024;
    for (;;) {
        size_t sum = 0, big = 0, most1 = 0;
        for (size_t i = 0; i < out.pictures.size(); i++) {
            const Picture& p = out.pictures[i];
            const size_t s = size_t(p.w) * size_t(p.h) * (p.store == Picture::kHalf ? 2 : 1) * 2 / 3;
            sum += s;
            if (s > most1) most1 = s, big = i;
        }
        if (sum <= kRoom) break;
        Picture& p = out.pictures[big];
        const auto store = p.store;
        p = sized(p, std::max(p.w / 2, 8), std::max(p.h / 2, 8));
        p.store = store;
    }

    size_t triangles = 0;
    for (const Mesh& m : out.meshes) triangles += m.strips.size();
    size_t sides = 0;
    for (const Mesh& m : out.meshes) sides += m.strips.size() * (m.twoSided ? 2 : 1);
    std::string s = std::to_string(left0) + " triangles";
    if (sides < before) s += ", made " + std::to_string(triangles) + " (the game cannot draw more)";
    s += ", " + std::to_string(out.pictures.size()) + " materials, bones:";
    for (int i = 0; i < kBones; i++) s += std::string(i ? ", " : " ") + kPartNames[i] + "=" + (has(i) ? nodes[size_t(b.node[size_t(i)])].name : "-");
    note = s + note;
    err.clear();
    return true;
} catch (const Bad& e) {
    err = e.why;
    return false;
} catch (const std::exception& e) {
    err = std::string("the file is damaged (") + e.what() + ")";
    return false;
}

}  // namespace cast
