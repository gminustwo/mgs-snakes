#include "Game/SceneThings.h"
#include "Game/FeatherStream.h"
#include "Game/PuffSpray.h"
#include "Game/SceneWaves.h"
#include "Game/ShotFlash.h"

/* Functions of the cutscenes' table: each makes one thing. The first parameter isn't used by any. */

void* fn_7F1BACC0(s32 r3, const SceneValue* values) {
    return fn_7F1BAC10();
}

void* fn_7F1BACE0(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 color, rgb;
    s32 rg2, rgb2;

    SCENE_TURN(at, values);
    color = values[4].i[0] | values[4].i[1] << 8;
    rgb = color | values[4].i[2] << 16;
    color = rgb | values[4].i[3] << 24;
    rg2 = values[5].i[0] | values[5].i[1] << 8;
    rgb2 = rg2 | values[5].i[2] << 16;
    return NewShotFlash(&at, values[3].f[0], color, rgb2 | values[5].i[3] << 24);
}

void* fn_7F1BAD9C(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewPuffSpray(&at, rgb | values[4].i[3] << 24, values[3].f[0], values[5].f[0]);
}

void* fn_7F1BAE34(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewSceneGlitter(&at, rgb | values[3].i[3] << 24, values[4].i[0]);
}

void* fn_7F1BAEC8(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewScenePrints(&at, rgb | values[3].i[3] << 25, values[4].i[0]);
}

void* fn_7F1BAF80(s32 r3, const SceneValue* values) {
    return NewSceneWaves();
}

void* fn_7F1BAFA0(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewFeatherStream(&at, values[3].i[0], values[3].i[1], values[3].f[2]);
}
