#include "Game/CloudBlast.h"
#include "Game/DustRings.h"
#include "Game/FlatSquare.h"
#include "Game/GlassObject.h"
#include "Game/HeatTrail.h"
#include "Game/PuffTrails.h"
#include "Game/SceneFx.h"
#include "Game/ScenePanel.h"
#include "Game/ScenePuffs.h"
#include "Game/SceneThings.h"
#include "Game/ShadePuffs.h"
#include "Game/TwinEffect.h"

/* Functions of the cutscenes' table (Game/SceneThings.h): most of the effects' files aren't written yet. */

void* fn_7F21B4A8(s32 name, Vec4* place);

void* fn_7F1B1CD0(s32 r3, const SceneValue* values) {
    Matrix at;
    Vec4 color;

    SCENE_TURN(at, values);
    Vec4FromInts(&color, values[3].i);
    return NewDriftPanel(&at, &color, values[4].i[0], values[4].i[1], values[4].i[2], values[4].f[3],
                         values[5].f[0], values[5].f[1], values[5].f[2], values[5].i[3]);
}

void* fn_7F1B1E04(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewDustTrail(&at, values[3].i);
}

void* fn_7F1B1E70(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewSceneStreaks(&at, rgb | values[3].i[3] << 24);
}

void* fn_7F1B1F00(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewHeatTrail(&at, rgb | values[3].i[3] << 24);
}

void* fn_7F1B1F90(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewFirePuffTrail(&at);
}

void* fn_7F1B1FF8(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSmokePuffTrail(&at);
}

void* fn_7F1B2060(s32 r3, const SceneValue* values) {
    return fn_7F21B4A8(values[0].i[0], (Vec4*)&values[1]);
}

void* fn_7F1B2088(s32 r3, const SceneValue* values) {
    return fn_7F2D03A0(fn_7F1994CC(fn_7F19943C(values[0].i[0])), values[1].i[0]);
}

void* fn_7F1B20C4(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewTwinEffect(&at, values[3].i[0], rgb | values[4].i[3] << 24);
}

void* fn_7F1B2158(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewShadeBeam(&at, values[3].i[0], rgb | values[4].i[3] << 24);
}

void* fn_7F1B21EC(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewFlatRings(&at, values[3].i[0], rgb | values[4].i[3] << 24);
}

void* fn_7F1B2280(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewShadePuffs(&at, values[3].i[0], rgb | values[4].i[3] << 24);
}

void* fn_7F1B2314(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneCloudBlast(&at);
}

void* fn_7F1B237C(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneFlatSquare(&at);
}

void* fn_7F1B23E4(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneJet(&at, values[3].i[0]);
}

/* Grains that fly from a part of somebody. */
void* SceneGrainsStart(s32 r3, const SceneValue* values) {
    return NewSceneGrains(fn_7F199504(fn_7F19943C(values[0].i[0]), values[0].i[1]));
}

void* SceneGunSlingStart(s32 r3, const SceneValue* values) {
    void* body = fn_7F19943C(values[0].i[0]);
    void* gun;

    body = fn_7F199494(body);
    gun = fn_7F19943C(values[1].i[0]);
    return NewSceneGunSling(body, fn_7F199494(gun));
}

void* fn_7F1B24DC(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewSceneCharge(&at, rgb | values[3].i[3] << 24);
}
