#include "Game/FadingLight.h"
#include "Game/GlowTail.h"
#include "Game/SceneThings.h"

/* More functions of the cutscenes' table. */

void* fn_7F1BB7F0(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];

    return fn_7F1B9358(which, fn_7F199494(fn_7F19943C(values[1].i[0])), values[2].i[0], values[2].i[1]);
}

void* fn_7F1BB844(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewChargeBeam(&at, rgb | values[3].i[3] << 24);
}

void* fn_7F1BB8D4(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewBeamTarget(&at, values[3].i[0]);
}

/* The matrix isn't used. */
void* fn_7F1BB940(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    return NewFadingLight((const Vec4*)values[1].f, rg | values[4].i[2] << 16, values[3].f[0], values[3].f[1]);
}

void* fn_7F1BB9CC(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewArcSparks(&at, rgb | values[4].i[3] << 24, values[3].f[0], values[3].f[1], values[3].f[2], values[3].f[3], values[5].f[0]);
}

void* fn_7F1BBA70(s32 r3, const SceneValue* values) {
    return fn_7F250D68(values[0].i[0]);
}

void* fn_7F1BBA94(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewGlowTail(&at, rgb | values[3].i[3] << 24, values[4].f[0], values[4].f[1]);
}

void* fn_7F1BBB2C(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneRibbon(&at);
}
