#include "Game/BodyFlames.h"
#include "Game/Bubbles.h"
#include "Game/DemoEffect.h"
#include "Game/FeetShadows.h"
#include "Game/GearSet.h"
#include "Game/RollingModel.h"
#include "Game/SceneBullet.h"
#include "Game/SceneThings.h"
#include "Game/ScreenPanel.h"
#include "Game/Wisps.h"

/* More functions of the cutscenes' table; the first ones make what stands in the files before this one. */

void* fn_7F1BE4D0(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneGun(&at);
}

void* fn_7F1BE538(s32 r3, const SceneValue* values) {
    return NewBubbles(values[0].i[0] - values[0].i[1]);
}

void* fn_7F1BE564(s32 r3, const SceneValue* values) {
    return NewWornGear(fn_7F199494(fn_7F19943C(values[0].i[0])), values[1].i[0]);
}

void* fn_7F1BE5A0(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewScreenPanel(&at, rgb | values[3].i[3] << 24, values[4].i[0], values[4].i[1], values[4].i[2], values[4].i[3]);
}

void* fn_7F1BE640(s32 r3, const SceneValue* values) {
    s32 rg, rgb;

    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewFeetShadows(fn_7F199494(fn_7F19943C(values[0].i[0])), rgb | values[3].i[3] << 24, values[1].f[0], values[1].f[1], values[1].f[2],
                       values[1].f[3], values[2].f[0]);
}

void* fn_7F1BE6B4(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewRollingModel(&at, values[3].i[0], rgb | values[4].i[3] << 24, values[3].f[1]);
}

void* fn_7F1BE74C(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneFlame(&at);
}

void* fn_7F1BE7B4(s32 r3, const SceneValue* values) {
    return NewBodyFlames(fn_7F199494(fn_7F19943C(values[0].i[0])), values[1].f[0], values[1].f[1]);
}

void* fn_7F1BE7F4(s32 r3, const SceneValue* values) {
    return NewDemoEffect(values[0].i[0]);
}

void* fn_7F1BE818(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];

    return NewSceneBodyDouble(which, fn_7F199494(fn_7F19943C(values[1].i[0])), values[2].i[0]);
}

void* fn_7F1BE860(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewWisps(&at, values[3].f[0], values[3].f[1], values[3].i[2]);
}
