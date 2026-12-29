#include "Game/SceneThings.h"
#include "Game/BodyLenses.h"
#include "Game/SceneParts.h"
#include "Game/CaterpillarTrack.h"
#include "Game/SceneGust.h"
#include "Game/ScreenCopy.h"

/* Functions of the cutscenes' table (Game/SceneThings.h). */


void* SceneView(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 name = values[0].i[0];

    SCENE_TURN(at, values);
    fn_7F114B40(&at, &at, (const Vec4*)&values[1]);
    return NewSceneView(name, &at, values[3].i[0], values[3].i[1], values[3].i[2], values[3].i[3]);
}

void* fn_7F1B98F0(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewScreenCopy(&at);
}

/* These two take alphas of up to 128. */
void* fn_7F1B9958(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewCaterpillarTrack(&at, values[3].i[0], rgb | values[4].i[3] << 25, values[5].f[0], values[5].f[1]);
}

void* fn_7F1B99F4(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 color, rgb;
    s32 rg2, rgb2;

    SCENE_TURN(at, values);
    color = values[3].i[0] | values[3].i[1] << 8;
    rgb = color | values[3].i[2] << 16;
    color = rgb | values[3].i[3] << 25;
    rg2 = values[4].i[0] | values[4].i[1] << 8;
    rgb2 = rg2 | values[4].i[2] << 16;
    return NewSceneGust(&at, color, rgb2 | values[4].i[3] << 25, values[5].i[0], values[5].f[1],
                       values[5].f[2]);
}

void* fn_7F1B9AB8(s32 r3, const SceneValue* values) {
    return NewBodyLenses(fn_7F199494(fn_7F19943C(values[0].i[0])));
}
