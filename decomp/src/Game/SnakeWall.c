#include "Engine/NameHash.h"
#include "Engine/Ease.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Game/MerylAlly.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"
#include "Game/SnakeSwim.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* Snake leans on a wall while he swims and goes along it. Parts of one long source file with what is before and after them. */

enum {                              /* places in SnakeActor.mMotions, by where they are used here */
    kMotionLeans = 17,
    kMotionToSide3 = 19,
    kMotionToSide2 = 20
};

enum { kBoxCorner = 0x47BFE3 };     /* a box of the map (a guess: where he may not let go of the wall) */

void fn_7F2A4A50(SnakeActor* self, s32 time) {
    s32 box;
    s32 walls;

    SnakeSharedSet(0x180000000000LL);
    box = SnakeInMapBox(self, kBoxCorner);
    if (box) {
        fn_7F2947A4(self);
    }
    if (time == 0) {
        SnakeSetMotionFile(self, NameHash("snake"));
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionToSide2], 0, 6);
        SnakeSetMotionFile(self, NameHash("sna_swim"));
        self->mActName = 0x697227;
    }
    fn_7F2BED80();
    if (!box) {
        fn_7F2969B0(self);
    }
    fn_7F294660(self);
    fn_7F294740(self);
    lbl_80580B08[0] = (lbl_80580B64->mLeanYaw - 0x400) & 0xFFF;
    if (SnakeSharedHas(1)) {
        self->xb50_ = self->mPad->mButtons & kPadDirections;
        SnakeBeginAct(self, fn_7F2A4F34);
    } else {
        switch (lbl_80580B64->x3fc_) {
        case -1:
            if (!box && ++self->xa70_ >= 4) {
                if (fn_7F2BBB3C()) {
                    SnakeLeanReset(self);
                    SnakeBeginAct(self, SnakeStandAct);
                } else {
                    self->xb50_ = self->mPad->mButtons & kPadDirections;
                    SnakeBeginAct(self, fn_7F2A4F34);
                }
            }
            break;
        case 0:
            self->xb50_ = self->mPad->mButtons & kPadDirections;
            SnakeBeginAct(self, fn_7F2A4F34);
            break;
        case 2:
            SnakeBeginAct(self, fn_7F2A4CC4);
            break;
        case 1:
            break;
        }
    }
    walls = fn_7F2972BC(self, &self->mControl.mRotation, 440.0f, 440.0f, 750.0f);
    if (walls & 1) {
        SnakeOwnSet(0x2040000);
        PSVEC4Add(&self->mControl.mStep, &self->mSidePushes[1], &self->mControl.mStep);
        fn_7F296FF4(self, &self->mSidePushes[1]);
    }
}

void fn_7F2A4CC4(SnakeActor* self, s32 time) {
    s32 box;
    s32 walls;

    SnakeSharedSet(0x180000000000LL);
    box = SnakeInMapBox(self, kBoxCorner);
    if (box) {
        fn_7F2947A4(self);
    }
    if (time == 0) {
        SnakeSetMotionFile(self, NameHash("snake"));
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionToSide3], 0, 6);
        SnakeSetMotionFile(self, NameHash("sna_swim"));
        self->mActName = 0x9047E1;
    }
    fn_7F2BED80();
    if (!box) {
        fn_7F2969B0(self);
    }
    fn_7F294660(self);
    fn_7F294740(self);
    lbl_80580B08[0] = (lbl_80580B64->mLeanYaw + 0x400) & 0xFFF;
    if (SnakeSharedHas(1)) {
        self->xb50_ = self->mPad->mButtons & kPadDirections;
        SnakeBeginAct(self, fn_7F2A4F34);
    } else {
        switch (lbl_80580B64->x3fc_) {
        case -1:
            if (!box && ++self->xa70_ >= 4) {
                if (fn_7F2BBB3C()) {
                    SnakeLeanReset(self);
                    SnakeBeginAct(self, SnakeStandAct);
                } else {
                    self->xb50_ = self->mPad->mButtons & kPadDirections;
                    SnakeBeginAct(self, fn_7F2A4F34);
                }
            }
            break;
        case 0:
            self->xb50_ = self->mPad->mButtons & kPadDirections;
            SnakeBeginAct(self, fn_7F2A4F34);
            break;
        case 3:
            SnakeBeginAct(self, fn_7F2A4A50);
            break;
        }
    }
    walls = fn_7F2972BC(self, &self->mControl.mRotation, 440.0f, 440.0f, 750.0f);
    if (walls & 2) {
        SnakeOwnSet(0x2040000);
        PSVEC4Add(&self->mControl.mStep, &self->mSidePushes[0], &self->mControl.mStep);
        fn_7F296FF4(self, &self->mSidePushes[0]);
    }
}

void fn_7F2A4F34(SnakeActor* self, s32 time) {
    s32 box;
    s32 walls;

    SnakeSharedSet(0x100000000000LL);
    box = SnakeInMapBox(self, kBoxCorner);
    if (box) {
        fn_7F2947A4(self);
    }
    if (time == 0) {
        SnakeSetPose(self, 0);
        fn_7F294528(self);
        SnakeSetMotionFile(self, NameHash("snake"));
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionLeans], 0, 6);
        SnakeSetMotionFile(self, NameHash("sna_swim"));
        lbl_80580B08[0] = self->mControl.mTurn.y;
        self->mActName = 0xA5D059;
    }
    fn_7F2BED80();
    if (!box) {
        fn_7F2969B0(self);
    }
    if (!box && SnakeSharedHas(0x400000000000LL)) {
        SnakeLeanReset(self);
        SnakeBeginAct(self, SnakeStandAct);
        return;
    }
    if (SnakeSharedHas(1)) {
        if (box) {
            fn_7F294740(self);
            SnakeOwnSet(0x2008);
            fn_7F2994D4(self);
        } else if (self->xb50_ != (self->mPad->mButtons & kPadDirections)) {
            SnakeLeanReset(self);
            SnakeBeginAct(self, SnakeStandAct);
            return;
        }
    } else {
        fn_7F294660(self);
        fn_7F294740(self);
        if (!box && !SnakeSharedHas(0x40000000000LL)) {
            fn_7F296054(self);
        }
        switch (lbl_80580B64->x3fc_) {
        case -1:
            if (!box && ++self->xa70_ >= 4 && fn_7F2BBB3C()) {
                SnakeLeanReset(self);
                SnakeBeginAct(self, SnakeStandAct);
            }
            break;
        case 3:
            if (fn_7F295CC8(self, 1, 450.0f, 650.0f)) {
                SnakeBeginAct(self, fn_7F2A4A50);
            }
            break;
        case 2:
            if (fn_7F295CC8(self, 0, 450.0f, 650.0f)) {
                SnakeBeginAct(self, fn_7F2A4CC4);
            }
            break;
        case 1:
            break;
        }
    }
    walls = fn_7F2972BC(self, &self->mControl.mRotation, 440.0f, 440.0f, 750.0f);
    if (walls & 1) {
        SnakeOwnSet(0x2040000);
        EaseFAllBy4(&self->mControl.mStep, &self->mSidePushes[1], 3);
    } else if (walls & 2) {
        SnakeOwnSet(0x2040000);
        EaseFAllBy4(&self->mControl.mStep, &self->mSidePushes[0], 3);
    }
}

s32 fn_7F2A528C(ControlZones* control) {
    u32* name = control->mNames;
    s32 box;
    s32 count = control->mCount;

    while (--count >= 0) {
        box = *name & 0xFFFFFF;
        if (box == 0x839ECC) {
            return 0;
        }
        if (box == 0x3B4657 || box == 0x763CDE) {
            return 1;
        }
        if (box == 0x97CB18) {
            return 2;
        }
        name++;
    }
    return -1;
}

/* A bit of his status that a script sets and clears; SnakeStandAct doesn't let him relax while it is set. */
static void WatchfulSet(s32 is) {
    if (is) {
        fn_7F07AA5C(0, 0x8000000001000000LL);
    } else {
        SnakeStatusClear(0, 0x8000000001000000LL);
    }
}

void WatchfulCommand(void) {
    if (ScriptFind('o') != NULL) {
        char* at = ScriptMore();

        WatchfulSet(at != NULL ? ScriptValue(at) : 0);
    }
}
