#include "Game/SceneThings.h"
#include "Game/Effects.h"
#include "Game/FireWall.h"
#include "Game/Headlight.h"
#include "Game/Monitor.h"
#include "Game/SceneActors.h"
#include "Game/SceneFx.h"
#include "Game/ScenePuffSource.h"

/* Functions of the cutscenes' table (Game/SceneThings.h): five effects whose files aren't written yet, NewSceneFocus, and what belongs to the
   monitor of the surveillance cameras. */

void* fn_7F21AB3C(s32 name, Matrix* matrix, s32 r5, s32 r6);

void* fn_7F1B5C20(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewFireWall(&at);
}

void* fn_7F1B5C88(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewScenePuffSource(&at, values[3].i[0], rgb | values[4].i[3] << 24);
}

void* fn_7F1B5D1C(s32 r3, const SceneValue* values) {
    return NewSceneFocus();
}

void* fn_7F1B5D3C(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewHeadlight(&at, values[3].i[0], rgb | values[4].i[3] << 24, values[5].i[0]);
}

void* fn_7F1B5DD4(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneRings(&at, values[3].f[0]);
}

void* fn_7F1B5E40(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 name = values[0].i[0];

    SCENE_TURN(at, values);
    fn_7F114B40(&at, &at, (const Vec4*)&values[1]);
    return fn_7F21AB3C(name, &at, values[3].i[0], 0);
}

void* SceneMonitorCamera(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    fn_7F114B40(&at, &at, (const Vec4*)&values[1]);
    return NewMonitorCamera(&at, values[3].f[0], values[3].f[1], values[3].i[2], values[3].f[3], (const Vec4*)&values[4],
                       (const Vec4*)&values[5], (const Vec4*)&values[6], (const Vec4*)&values[7]);
}

void* SceneMonitor(s32 r3, const SceneValue* values) {
    return NewMonitor(values[0].i[0]);
}

void* SceneMonitorLines(s32 r3, const SceneValue* values) {
    return NewMonitorLines(values[0].i[0], values[0].i[1]);
}

void* SceneGrayBars(s32 r3, const SceneValue* values) {
    return NewGrayBars(values[0].i[0], values[0].i[1]);
}

void* SceneVtrDisplay(s32 r3, const SceneValue* values) {
    return NewViewVTRDisplay(values[0].i[0]);
}

void* fn_7F1B5FF8(s32 r3, const SceneValue* values) {
    return fn_7F2C742C(fn_7F199494(fn_7F19943C(values[0].i[0])), values[1].i[0]);
}
