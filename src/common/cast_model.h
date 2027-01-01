#pragma once
// Characters as the port handles them between games: a body of 21 bones (Metal Gear Solid 2, 3 and The Twin Snakes share
// the skeleton: the same bones in the same order), its triangles and its pictures. Read from the files of any of the three
// (cast_model.cpp: The Twin Snakes' own; cast_mgs2.cpp), written as The Twin Snakes' model and texture files, and drawn
// for the menu (cast_draw.cpp).
#include <cstdint>
#include <string>
#include <vector>

namespace cast {

using Bytes = std::vector<uint8_t>;

constexpr int kBones = 21;
constexpr int kHead = 12;

struct Picture {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;  // 4 bytes a pixel, rows from the top
    // how the game gets it: every bit; in 4 bits a pixel, each either there or clear (and in smaller and smaller copies for
    // the distance, if it is a power of two each way); in 16, with 8 steps from there to clear
    enum Store { kFull, kPacked, kHalf } store = kFull;
};

struct Vertex {
    float pos[3] = {};  // millimeters, as the body stands with every bone unturned
    float nrm[3] = {};
    float uv[2] = {};
    uint8_t weight[4] = {128, 0, 0, 0};  // together 128
    uint8_t bone[4] = {0, 0xFF, 0xFF, 0xFF};
};

struct Mesh {
    int bone = 0;      // the part it belongs to
    int picture = -1;  // Body::pictures
    enum Alpha { kOpaque, kCutout, kBlended } alpha = kOpaque;
    bool twoSided = false;
    std::vector<Vertex> verts;
    std::vector<std::vector<uint16_t>> strips;  // triangle strips; the front is where the normals point
    bool repeats() const;  // its picture, over and over: texture coordinates past its edges
};

struct Bone {
    int parent = -1;
    float off[3] = {};  // from the parent
    float org[3] = {};  // in the body
};

struct Body {
    std::vector<Bone> bones;
    std::vector<Mesh> meshes;
    std::vector<Picture> pictures;
    size_t triangles() const;
};

// The hash both games name their files with (24 bits)
uint32_t nameHash(const char* name);

// The Twin Snakes' model file and its texture archive (big-endian, offsets not pointers yet), as a body; false: err
bool readGameFiles(const Bytes& model, const Bytes& tri, Body& out, std::string& err);
// Its hair, pouches and the like onto that body: the bones of the body its first bones hang on, in their order
bool addGameFiles(const Bytes& model, const Bytes& tri, const std::vector<int>& roots, Body& out, std::string& err);

// A body as those two files. name: what the port calls it; its ids are made of it (modelId: 'k' files, triId: 't' files)
struct GameFiles {
    uint32_t modelId = 0, triId = 0;
    Bytes model, tri;
    size_t drawBytes = 0;  // what the game's own lists for drawing it come to, about
};
uint32_t modelIdOf(const std::string& name);  // the modelId a body of that name gets
bool writeGameFiles(const Body& body, const std::string& name, GameFiles& out, std::string& err);
// GameFiles::drawBytes alone, 0 if it has too many points for the file; the game has room for kMostDrawBytes
constexpr size_t kMostDrawBytes = 0x32000;
size_t gameDrawBytes(const Body& body);

// The body drawn into w x h pixels of RGBA (nothing where it is not), turned by yaw (radians)
struct View {
    int w = 0, h = 0;
    float yaw = 0;
    float zoom = 1;    // 1: all of it fits
    float centerY = 0; // up (+) or down, in parts of its height
};
void draw(const Body& body, const View& view, std::vector<uint32_t>& pixels);

}  // namespace cast
