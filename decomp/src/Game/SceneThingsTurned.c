#include "Game/ExhaustJet.h"
#include "Game/RibbonTrail.h"
#include "Game/Aurora.h"
#include "Game/FlowStrip.h"
#include "Game/PairEffects.h"
#include "Game/SceneThings.h"

/* Functions of the cutscenes' table (Game/SceneThings.h). */

void* fn_7F1B8578(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewExhaustJet(&at);
}

void* fn_7F1B85E0(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewRibbonTrail(&at, rgb | values[3].i[3] << 24, values[4].f[0], values[4].i[1]);
}

void* fn_7F1B8678(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewFlowStrip(&at, values[3].f[0], values[3].f[1], values[3].i[2]);
}

void* fn_7F1B86EC(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewShockTrail(&at, (const Vec4*)&values[3], values[4].f[0], values[4].f[1]);
}

void* fn_7F1B8760(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewAurora(&at, values[3].i[0], rgb | values[4].i[3] << 24);
}
