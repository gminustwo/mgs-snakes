#include "Game/Cases.h"
#include "Game/PieceSmoke.h"

/* Throwing the empty cases, a function for each kind: slower than the gun says, less so upwards, and turning at random. Those with smoke
 * give the trail the turning speed in place of the angles, and don't look whether there was room for a case: the game's mistakes. */

s32 ThrowCase0(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;

    velocity.x = 0.7f * way->x;
    velocity.y = 0.9f * way->y;
    velocity.z = 0.7f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x7F) - 0x40;
    spin.y = (Random() & 0x7F) - 0x40;
    spin.z = (Random() & 0x7F) - 0x40;
    CaseNew(0, at, &velocity, turn, &spin, 20);
    return 0;
}

s32 ThrowCase2(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;

    velocity.x = 0.7f * way->x;
    velocity.y = 0.9f * way->y;
    velocity.z = 0.7f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x7F) - 0x40;
    spin.y = (Random() & 0x7F) - 0x40;
    spin.z = (Random() & 0x7F) - 0x40;
    CaseNew(2, at, &velocity, turn, &spin, 20);
    return 0;
}

s32 ThrowCase13(Vec4* at, Vec4* way, Angles* turn) {
    Vec4 velocity;
    Angles spin;

    velocity.x = 0.7f * way->x;
    velocity.y = 0.9f * way->y;
    velocity.z = 0.7f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x7F) - 0x40;
    spin.y = (Random() & 0x7F) - 0x40;
    spin.z = (Random() & 0x7F) - 0x40;
    CaseNew(13, at, &velocity, turn, &spin, 20);
    return 0;
}

s32 ThrowCase3(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;

    velocity.x = 0.7f * way->x;
    velocity.y = 0.9f * way->y;
    velocity.z = 0.7f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x7F) - 0x40;
    spin.y = (Random() & 0x7F) - 0x40;
    spin.z = (Random() & 0x7F) - 0x40;
    CaseNew(3, at, &velocity, turn, &spin, 20);
    return 0;
}

s32 ThrowCase7(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;

    velocity.x = 0.9f * way->x;
    velocity.y = 1.2f * way->y;
    velocity.z = 0.9f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x7F) - 0x40;
    spin.y = (Random() & 0x7F) - 0x40;
    spin.z = (Random() & 0x7F) - 0x40;
    CaseNew(7, at, &velocity, turn, &spin, 20);
    return 0;
}

s32 ThrowCase9(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;
    GXColor color;
    Case* thrown;

    velocity.x = 0.9f * way->x;
    velocity.y = 1.2f * way->y;
    velocity.z = 0.9f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x7F) - 0x40;
    spin.y = (Random() & 0x7F) - 0x40;
    spin.z = (Random() & 0x7F) - 0x40;
    thrown = CaseNew(9, at, &velocity, turn, &spin, (u32)Random() % 20);
    color.r = 0x4A;
    color.g = 0x4A;
    color.b = 0x4A;
    NewPieceSmoke(&thrown->mAt, &thrown->mSpin, &lbl_7F493220, &thrown->mFlags, color, 120.0f);
    return 0;
}

s32 ThrowCase4(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;

    velocity.x = 0.7f * way->x;
    velocity.y = 0.9f * way->y;
    velocity.z = 0.7f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x7F) - 0x40;
    spin.y = (Random() & 0x7F) - 0x40;
    spin.z = (Random() & 0x7F) - 0x40;
    CaseNew(4, at, &velocity, turn, &spin, 20);
    return 0;
}

s32 ThrowCase8(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;

    velocity.x = 0.7f * way->x;
    velocity.y = 0.9f * way->y;
    velocity.z = 0.7f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x7F) - 0x40;
    spin.y = (Random() & 0x7F) - 0x40;
    spin.z = (Random() & 0x7F) - 0x40;
    CaseNew(8, at, &velocity, turn, &spin, 20);
    return 0;
}

s32 ThrowCase5(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;

    velocity.x = 0.7f * way->x;
    velocity.y = 0.9f * way->y;
    velocity.z = 0.7f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x3FF) - 0x200;
    spin.y = (Random() & 0x1FF) - 0x100;
    spin.z = (Random() & 0x3FF) - 0x200;
    CaseNew(5, at, &velocity, turn, &spin, 20);
    return 0;
}

s32 ThrowCase10(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;

    velocity.x = 0.7f * way->x;
    velocity.y = 0.9f * way->y;
    velocity.z = 0.7f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x3FF) - 0x200;
    spin.y = (Random() & 0x1FF) - 0x100;
    spin.z = (Random() & 0x3FF) - 0x200;
    CaseNew(10, at, &velocity, turn, &spin, 20);
    return 0;
}

s32 ThrowCase6(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;

    velocity.x = 0.7f * way->x;
    velocity.y = 0.9f * way->y;
    velocity.z = 0.7f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x3FF) - 0x200;
    spin.y = (Random() & 0x1FF) - 0x100;
    spin.z = (Random() & 0x3FF) - 0x200;
    CaseNew(6, at, &velocity, turn, &spin, 20);
    return 0;
}

s32 ThrowCase12(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;
    GXColor color;
    Case* thrown;

    velocity.x = 0.7f * way->x;
    velocity.y = 0.9f * way->y;
    velocity.z = 0.7f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x7F) - 0x40;
    spin.y = (Random() & 0x7F) - 0x40;
    spin.z = (Random() & 0x7F) - 0x40;
    thrown = CaseNew(12, at, &velocity, turn, &spin, 20);
    color.r = 0x4A;
    color.g = 0x4A;
    color.b = 0x4A;
    NewPieceSmoke(&thrown->mAt, &thrown->mSpin, &lbl_7F493220, &thrown->mFlags, color, 80.0f);
    return 0;
}

s32 ThrowCase11(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;

    velocity.x = 0.7f * way->x;
    velocity.y = 0.9f * way->y;
    velocity.z = 0.7f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x3FF) - 0x200;
    spin.y = (Random() & 0x1FF) - 0x100;
    spin.z = (Random() & 0x3FF) - 0x200;
    CaseNew(11, at, &velocity, turn, &spin, 20);
    return 0;
}

s32 ThrowCase14(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by) {
    Vec4 velocity;
    Angles spin;
    GXColor color;
    Case* thrown;

    velocity.x = 0.7f * way->x;
    velocity.y = 0.9f * way->y;
    velocity.z = 0.7f * way->z;
    velocity.w = 0.0f;
    spin.x = (Random() & 0x7F) - 0x40;
    spin.y = (Random() & 0x7F) - 0x40;
    spin.z = (Random() & 0x7F) - 0x40;
    thrown = CaseNew(14, at, &velocity, turn, &spin, 20);
    color.r = 0x4A;
    color.g = 0x4A;
    color.b = 0x4A;
    NewPieceSmoke(&thrown->mAt, &thrown->mSpin, &lbl_7F493220, &thrown->mFlags, color, 80.0f);
    return 0;
}
