#include "Engine/Ease.h"
#include "Engine/Math.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Jeep.h"

/* What both jeeps do on the road: their wheels turn, and they lie as the road does. */

#ifdef __MWERKS__
#define ABS(x) __abs(x)
#else
#define ABS(x) __builtin_abs(x)
#endif

static s32 sWidth = 500;

static s32 sWheelSpeed;             /* 805592A8  nobody sets it: for tests (a guess) */

s32 JeepHitsRoad(Control* control, Vec4* place, s32* speed, Angles* step) {
    s16 at[4];

    FloatsToShorts((f32*)&control->mPosition, at);
    at[1] += sWidth / 2;
    return 0;
}

void JeepRollWheels(Angles* wheels, s32 speed, Angles* rotation, Angles* before) {
    s32 turn;
    s32 way;

    if (sWheelSpeed != 0) {
        speed = sWheelSpeed;
    }
    turn = speed * 4096 / 1178;     /* mm around a wheel */
    wheels[1].x += turn;
    wheels[2].x += turn;
    wheels[3].x += turn;
    wheels[4].x += turn;
    way = rotation->y - before->y;
    if (speed < 0) {
        way = -way;
    }
    way *= 4;
    wheels[3].y = EaseAngleBy4(wheels[3].y, way);
    wheels[4].y = EaseAngleBy4(wheels[4].y, way);
    *before = *rotation;
}

s32 JeepOnRoad(Control* control, Angles* rotation, Angles* step, Angles* before) {
    Vec4 way;
    s16 back[4];
    s16 front[4];
    Angles wheel = {0, 0, 562, 0};
    Angles angles;
    s16 ahead[4];
    s32 z = control->mPosition.z;
    s32 roll;

    angles = gNoAngles;
    angles.y = rotation->y;
    TransformMake(&lbl_7F493220, &angles);
    way.x = wheel.x / 4096.0f;
    way.y = wheel.y / 4096.0f;
    way.z = wheel.z / 4096.0f;
    TransformDirections(&way, &way, 1);
    wheel.x = 4096.0f * way.x;
    wheel.y = 4096.0f * way.y;
    wheel.z = 4096.0f * way.z;
    fn_7F093820(z, back);
    fn_7F093820(z + wheel.z, front);
    control->mPosition.y = back[1];
    ShortsSubtract(back, front, back);
    fn_7F093820(z + 0x400, ahead);
    rotation->x = -YawOf((s32)(ahead[1] - control->mPosition.y), 0x400);
    roll = -step->x * before->z + step->z * before->x;
    *before = *step;
    rotation->z -= roll >> 9;
    rotation->z = EaseStep(rotation->z, 0, (200 - ABS(rotation->z)) / 32 + 1);
    if (rotation->z < -140) {
        rotation->z = -140;
    }
    if (rotation->z > 140) {
        rotation->z = 140;
    }
    return control->mPosition.y;
}
