#include "Engine/Actor.h"
#include "Game/FigureTargets.h"

/* What is done with a figure's targets once they are there. In the original the same file as FigureTargets.c (a guess). */

void fn_7F0B1F08(Target* target, s32 flags) {
    target->mFlags |= flags;
}

void TargetClearFlagsCopy(Target* target, s32 flags) {
    target->mFlags &= ~flags;
}

void fn_7F0B1F28(Target* targets, Target* touch, Body* body, Control* control) {
    if (touch != NULL) {
        TargetSetMatrix(touch, &body->mObject->mParts[0].mMatrix, gCurrentMap);
    }
    TargetSetMatrix(&targets[0], &body->mObject->mParts[0].mMatrix, gCurrentMap);
    TargetSetMatrix(&targets[1], &body->mObject->mParts[2].mMatrix, gCurrentMap);
    TargetSetMatrix(&targets[2], &body->mObject->mParts[12].mMatrix, gCurrentMap);
    TargetSetMatrix(&targets[3], &body->mObject->mParts[2].mMatrix, gCurrentMap);
    TargetSetMatrix(&targets[4], &body->mObject->mParts[0].mMatrix, gCurrentMap);
    TargetSetMatrix(&targets[5], &body->mObject->mParts[4].mMatrix, gCurrentMap);
    TargetSetMatrix(&targets[6], &body->mObject->mParts[5].mMatrix, gCurrentMap);
    TargetSetMatrix(&targets[7], &body->mObject->mParts[8].mMatrix, gCurrentMap);
    TargetSetMatrix(&targets[8], &body->mObject->mParts[9].mMatrix, gCurrentMap);
    TargetSetMatrix(&targets[9], &body->mObject->mParts[13].mMatrix, gCurrentMap);
    TargetSetMatrix(&targets[10], &body->mObject->mParts[14].mMatrix, gCurrentMap);
    TargetSetMatrix(&targets[11], &body->mObject->mParts[17].mMatrix, gCurrentMap);
    TargetSetMatrix(&targets[12], &body->mObject->mParts[18].mMatrix, gCurrentMap);
}

void fn_7F0B20E4(Target* targets) {
    TargetEnd(&targets[0]);
    TargetEnd(&targets[1]);
    TargetEnd(&targets[2]);
    TargetEnd(&targets[3]);
    TargetEnd(&targets[4]);
    TargetEnd(&targets[5]);
    TargetEnd(&targets[6]);
    TargetEnd(&targets[7]);
    TargetEnd(&targets[8]);
    TargetEnd(&targets[9]);
    TargetEnd(&targets[10]);
    TargetEnd(&targets[11]);
    TargetEnd(&targets[12]);
}

s32 fn_7F0B2170(s32 target) {
    switch (target) {
    case 0:
        return 0;
    case 1:
        return 2;
    case 2:
        return 12;
    case 3:
        return 2;
    case 4:
        return 0;
    case 5:
        return 4;
    case 6:
        return 5;
    case 7:
        return 8;
    case 8:
        return 9;
    case 9:
        return 13;
    case 10:
        return 14;
    case 11:
        return 17;
    case 12:
        return 18;
    }
    return -1;
}

/* A TargetFunc: the one who was touched remembers where the other one is. */
void fn_7F0B2200(Target* attack, Target* target, void* data) {
    if ((target->mHit & 0x80) && (attack->mFlags & 0x80)) {
        target->x80_ = attack->mPosition;
    }
}

void fn_7F0B2258(AimTarget* aim, Target* targets, s32 part, Body* body, Control* control, s32* map, s32 flags) {
    AimTargetSet(aim, &body->mObject->mParts[part].mMatrix, body, map, control, flags);
    AimTargetSetTarget(aim, targets);
    AimTargetAdd(aim);
}
