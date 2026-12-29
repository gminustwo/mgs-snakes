#include "Game/PairEffects.h"
#include "Game/SceneThings.h"
#include "Game/SceneParts.h"

/* Functions of the cutscenes' table (Game/SceneThings.h). */

void* SceneTail(s32 r3, const SceneValue* values) {
    s32 name = values[0].i[0];

    return NewSceneTail(name, fn_7F199494(fn_7F19943C(values[1].i[0])), values[2].i[0]);
}

void* SceneHair(s32 r3, const SceneValue* values) {
    s32 name = values[0].i[0];

    return NewSceneHair(name, fn_7F199494(fn_7F19943C(values[1].i[0])), values[2].i[0]);
}

void* fn_7F1B9100(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneBolt(&at, (const Vec4*)&values[3]);
}

void* fn_7F1B916C(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneDust(&at);
}
