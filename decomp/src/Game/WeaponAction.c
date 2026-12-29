#include "Game/WeaponAction.h"
#include "Engine/Object.h"
#include "Game/Body.h"
#include "Game/WeaponUse.h"

/* What a weapon does while it is in use: a counter by its kind, a function for every frame. */

s32 WeaponActionInit(WeaponAction* action, Body* body, Body* model, s32 part, s32 weapon, s32 name) {
    s32 flags, kind, has;

    action->mModel = model;
    if (body == NULL || model == NULL) {
        return -1;
    }
    if (model->mObject == NULL) {
        return -1;
    }
    switch (weapon) {
    case 2: action->mKind = 1; break;
    case 0x2F: action->mKind = 2; break;
    case 0x3F: action->mKind = 3; break;
    case 3: action->mKind = 5; break;
    case 1: action->mKind = 4; break;
    case 0x32:
    case 0x33: action->mKind = 6; break;
    case 0x80: action->mKind = 7; break;
    case 0x81: action->mKind = 8; break;
    case 5: action->mKind = 10; break;
    case 0x82: action->mKind = 11; break;
    case 0x83: action->mKind = 12; break;
    case 4:
    default: action->mKind = 0; break;
    }
    kind = action->mKind;
    has = 0;
    if (kind < 13 && kind > 0) {
        has = 1;
    }
    flags = 0x12;
    if (has) {
        flags = 0x22;
    }
    fn_7F04272C(body, name, flags);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042B74(body, model, part);
    action->mCounter = 0;
    action->mObject = body->mObject;
    action->x18_ = 1;
    action->mFlags = 0;
    return 0;
}

void WeaponActionUpdate(WeaponAction* action) {
    WeaponKind* kind;

    if (action->mKind == 0) {
        return;
    }
    if (action->mFlags & 1) {
        action->mFlags &= ~1;
        action->mCounter = gWeaponKinds[action->mKind].mCount;
        switch (action->mKind) {
        case 1:
        case 5:
            if (lbl_80580938 == 0) {
                action->mWait = 30;
            }
            break;
        case 4:
            if (lbl_80580938 == 0) {
                action->mWait = 36;
            }
            break;
        case 6:
            action->x1c_ = 1;
            action->x24_ = 0;
            break;
        case 7:
        case 8:
        case 10:
            action->mWait = 0;
            break;
        case 0:
        case 2:
        case 3:
        case 9:
        default:
            action->x18_ &= ~1;
            break;
        }
    }
    kind = &gWeaponKinds[action->mKind];
    if (kind->mUpdate != NULL && !(action->mFlags & 0x800)) {
        kind->mUpdate(action);
    }
    if (action->mModel != NULL && action->mObject != NULL) {
        ObjectUseTextures(action->mObject, action->mModel->mTextureSet);
    }
    if (action->mKind != 12 && action->mCounter > 0) {
        if (action->mWait != 0) {
            if (action->mCounter == kind->mStop) {
                if (lbl_80580938 > 0) {
                    action->mWait--;
                }
            } else {
                action->mCounter--;
            }
        } else {
            action->mCounter--;
        }
    }
}
