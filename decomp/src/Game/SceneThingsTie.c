#include "Game/GlowDrops.h"
#include "Game/SceneThings.h"
#include "Game/PipeSteam.h"
#include "Game/SceneParts.h"

/* Functions of the cutscenes' table (Game/SceneThings.h). */

void* SceneTie(s32 r3, const SceneValue* values) {
    s32 name = values[0].i[0];

    return NewSceneTie(name, fn_7F199494(fn_7F19943C(values[1].i[0])), values[2].i[0]);
}

void* fn_7F1B899C(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewGlowDrops(&at, rgb | values[3].i[3] << 24, values[4].f[0], values[4].f[1]);
}

void* fn_7F1B8A34(s32 r3, const SceneValue* values) {
    Matrix at;
    Vec4 last;

    SCENE_TURN(at, values);
    fn_7F114B40(&at, &at, (const Vec4*)&values[1]);
    Vec4FromInts(&last, values[4].i);
    return NewPipeSteamColored(&at, (Vec4*)&values[3], &last, 0);
}
