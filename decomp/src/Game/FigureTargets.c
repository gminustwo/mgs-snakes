#include "Game/FigureTargets.h"

/* A figure's targets: the boxes for its parts. The functions behind this one (7F0B1F08 to 7F0B2258) belong to the same file. */

static Vec4 sTouchSize = {500.0f, 725.0f, 500.0f, 0.0f};

/* isNarrow: smaller boxes for two of the parts. The first target is the figure as a whole, the others are its parts. */
void fn_7F0B1A5C(FigureTargetsSetup* setup, s32 isNarrow) {
    Vec4 size, offset, whole, most;
    Target* target;
    s32 i;
    Target* touch;

    if (setup->mSize != NULL) {
        most = *setup->mSize;
    } else {
        most = sTouchSize;
    }
    touch = setup->mTouch;
    whole = most;
    if (touch != NULL) {
        size = whole;
        size.x -= 100.0f;
        size.y -= 100.0f;
        size.z -= 100.0f;
        TargetInit(touch, 0x2000080, 1, setup->mTouchSide, &size, &lbl_7F493220);
        TargetSetKind(touch, 0);
        TargetSetFunc(touch, setup->mTouchFunc, setup->mData);
        TargetAdd(touch);
    }
    for (i = 0; i < kFigureTargets; i++) {
        target = &setup->mTargets[i];
        switch (i) {
        case 0:
            size = whole;
            offset = lbl_7F493220;
            break;
        case 1:
            if (isNarrow) {
                size.z = size.x = 130.0f;
                size.y = 210.0f;
            } else {
                size.z = size.x = 190.0f;
                size.y = 280.0f;
            }
            offset = lbl_7F493220;
            break;
        case 2:
            size.x = size.z = 96.0f;
            size.y = 130.0f;
            offset.x = offset.z = 0.0f;
            offset.y = 30.0f;
            break;
        case 3:
            size.x = 50.0f;
            size.z = 165.0f;
            size.y = 65.0f;
            offset.x = 100.0f;
            offset.z = 0.0f;
            offset.y = 100.0f;
            break;
        case 4:
            size.x = 100.0f;
            size.z = 150.0f;
            size.y = 65.0f;
            offset.x = offset.z = 0.0f;
            offset.y = -150.0f;
            break;
        case 5:
        case 6:
        case 7:
        case 8:
            if (isNarrow) {
                size.x = size.z = 55.0f;
                size.y = 140.0f;
            } else {
                size.x = size.z = 75.0f;
                size.y = 150.0f;
            }
            offset.x = offset.z = 0.0f;
            offset.y = -130.0f;
            break;
        case 9:
        case 11:
            size.x = 85.0f;
            size.z = 120.0f;
            size.y = 200.0f;
            offset.x = offset.z = -10.0f;
            offset.y = -200.0f;
            break;
        case 10:
        case 12:
            size.x = 85.0f;
            size.z = 120.0f;
            size.y = 250.0f;
            offset.x = offset.z = -20.0f;
            offset.y = -250.0f;
            break;
        }
        TargetInit(target, i == 0 ? 0x2004010 : 0x2004011, setup->mControl->mMap, setup->mSide, &size, &offset);
        TargetSetKind(target, 0);
        TargetSetDamage(target, setup->mDamage, 1, setup->mLife, setup->mStamina, 0, &lbl_7F493220);
        TargetSetFunc(target, setup->mFunc, setup->mData);
        if (i == 0) {
            if (setup->x20_ != NULL) {
                TargetSetTouch(target, (TargetTouch*)setup->x20_, (s32)setup->mControl, (s32)setup->mBody);
            }
            TargetAdd(target);
        } else {
            TargetAddParts(setup->mTargets, target, 1, 0);
        }
    }
}
