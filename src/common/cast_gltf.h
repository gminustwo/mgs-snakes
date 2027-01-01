// A character out of an ordinary model file, for mods: glTF binary (.glb, what Blender and nearly everything else writes)
// or VRM (.vrm), with a skeleton and its pictures inside. Its skeleton is told by the names of its bones, whichever program's
// they are (Mixamo's, Blender's, Unreal's, Valve's, VRM's own list), fitted to the 21 bones the game's people have, and the
// body is made to stand as theirs does: arms down, legs straight, hands half closed, as tall in the legs as Snake.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "cast_model.h"

namespace cast {

struct GltfHow {  // what a mod may say about it (mod.ini, [character] and [bones])
    float scale = 1;       // times the size that gives it Snake's legs
    float turn = 0;        // degrees, if it does not look ahead
    bool openHands = false;
    std::vector<std::pair<std::string, std::string>> bones;  // (the game's: hips, arm_left ..., the name in the file)
};

// note: what was done with it, for the log
bool readGltf(const Bytes& file, const GltfHow& how, Body& out, std::string& note, std::string& err);

}  // namespace cast
