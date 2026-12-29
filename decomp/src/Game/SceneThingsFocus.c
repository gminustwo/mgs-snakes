#include "Game/CastShadows.h"
#include "Game/SceneThings.h"
#include "Game/SceneFx.h"
#include "Game/ShadowGround.h"

/* Functions of the cutscenes' table (Game/SceneThings.h). */

/* Somebody's optical camouflage. */
void* SceneStealthStart(s32 r3, const SceneValue* values) {
    return NewSceneStealth(fn_7F1994CC(fn_7F19943C(values[0].i[0])));
}

void* fn_7F1B54FC(s32 r3, const SceneValue* values) {
    return NewSceneCastShadows(values[0].i[0], values[0].f[1], values[0].i[2]);
}

void* fn_7F1B5528(s32 r3, const SceneValue* values) {
    return NewSceneShadowGround(values[0].i[0], (Vec4*)&values[1], values[2].i[0], values[2].i[1]);
}
