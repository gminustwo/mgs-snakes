#include "Game/SceneFx.h"
#include "Game/SceneImpact.h"
#include "Game/ScenePuffs.h"
#include "Game/SceneThings.h"
#include "Game/SmokeRows.h"
#include "Game/SparkSource.h"
#include "Game/SpikeFlash.h"

/* Functions of the cutscenes' table (Game/SceneThings.h): effects whose files aren't written yet. */


void* fn_7F1B2A38(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneSpikes(&at);
}

void* fn_7F1B2AA0(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneImpact(&at);
}

void* fn_7F1B2B08(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewSceneTrail(&at, values[3].i[0], rgb | values[4].i[3] << 24);
}

void* fn_7F1B2B9C(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewSceneCone(&at, values[3].i[0], rgb | values[4].i[3] << 24);
}

void* fn_7F1B2C30(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewSmokeRows(&at, rgb | values[3].i[3] << 25);
}

void* fn_7F1B2CC0(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg2, second, rgb1, rgb2, first;

    SCENE_TURN(at, values);
    first = values[4].i[0] | values[4].i[1] << 8;
    rgb1 = first | values[4].i[2] << 16;
    first = rgb1 | values[4].i[3] << 25;
    rg2 = values[6].i[0] | values[6].i[1] << 8;
    rgb2 = rg2 | values[6].i[2] << 16;
    second = rgb2 | values[6].i[3] << 25;
    return NewSparkSource(&at, values[3].i[0], values[3].i[1], values[3].i[2], first, values[5].i[0], second);
}

void* fn_7F1B2D88(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneSpikesSmall(&at);
}

/* Somebody becomes transparent. */
void* SceneBodyFadeStart(s32 r3, const SceneValue* values) {
    return NewSceneBodyFade(fn_7F199494(fn_7F19943C(values[0].i[0])));
}

void* fn_7F1B2E1C(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewSceneFountain(&at, rgb | values[3].i[3] << 24);
}

void* fn_7F1B2EAC(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneStarter(&at);
}
