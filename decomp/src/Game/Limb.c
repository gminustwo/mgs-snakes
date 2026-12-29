#include "Engine/Memory.h"
#include "Game/Limb.h"

/* Making a limb (Game/Limb.h) and setting its joints. */

Limb* fn_7F10F260(s32 x00, s32 count, Object* object) {
    Limb* limb;
    LimbJoint* joint;
    s32 size;
    s32 i;

    size = (count + 1) * sizeof(LimbJoint) + 0x60;
    limb = GV_AllocMemory(size);
    if (limb == NULL) {
        return NULL;
    }
    MemClear(limb, size);
    limb->x00_ = x00;
    limb->mCount = count;
    limb->mTries = 1;
    limb->mObject = object;
    joint = limb->mJoints;
    for (i = 0; i <= count; i++, joint++) {
        joint->mTurn = lbl_7F493220;
        joint->mStiffness = 1.0f;
        joint->mOffset.w = 1.0f;
    }
    return limb;
}

void fn_7F10F328(Limb* limb) {
    GV_FreeMemory(limb);
}

void fn_7F10F348(Limb* limb, s32 joint, s32 part) {
    LimbJoint* at;

    if (limb == NULL) {
        return;
    }
    at = &limb->mJoints[joint];
    at->mOffset = limb->mObject->mParts[part].x120_;
    at->mOffset.w = 1.0f;
    at->mPart = part;
}

void fn_7F10F39C(Limb* limb, s32 joint, f32 max, f32 min) {
    LimbJoint* at;

    if (limb == NULL) {
        return;
    }
    at = &limb->mJoints[joint];
    at->mMax.x = max;
    at->mMin.x = min;
}

void fn_7F10F3BC(Limb* limb, s32 joint, f32 max, f32 min) {
    LimbJoint* at;

    if (limb == NULL) {
        return;
    }
    at = &limb->mJoints[joint];
    at->mMax.y = max;
    at->mMin.y = min;
}

void fn_7F10F3DC(Limb* limb, s32 joint, f32 max, f32 min) {
    LimbJoint* at;

    if (limb == NULL) {
        return;
    }
    at = &limb->mJoints[joint];
    at->mMax.z = max;
    at->mMin.z = min;
}
