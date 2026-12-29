#include "Engine/Math.h"
#include "Game/HudFlags.h"
#include "Game/SnakeOrder.h"
#include "Game/Target.h"

/* A script makes Snake stand, crouch or lie down (order 10), and turn. */

static s32 sFlags;                  /* 805806D8  0x200: sets a bit of his status */
static s32 sYawAfter;               /* 805806DC  -1: any */
static s32 sYaw;                    /* 805806E0  he has it at once, -1: any */
static s32 sPose;                   /* 805806E4  SnakeActor.xf40_: 0, 1 or 2 */
static SnakeOrder sOrder;           /* 805806E8 */

static void SnakePoseAct(SnakeActor* self, s32 time) {
    s32 pose;
    SnakeMotions* motions = lbl_805808DC;

    if (time == 0) {
        if (sYaw != -1) {
            self->mControl.mTurn.y = self->mControl.mRotation.y = sYaw;
        }
        if (SnakeWeaponFlags(self) & 0x40) {
            fn_7F29E100(self);
        }
        if (SnakeItemFlags(self) & 0xC) {
            fn_7F29E120(self);
        }
        SnakeSetMotionFile(self, self->xf80_);
    }
    SnakeOwnSet(0x342);
    if (sFlags & 0x200) {
        SnakeSharedSet(0x40000000);
    }
    pose = self->xf40_;
    switch (sPose) {
        case 0:
            if (self->xa70_ == 0) {
                if (pose == 0 || pose == 1) {
                    goto done;
                }
                SnakeSetMotion(self, motions->mMotions[54], 0, 6);
                self->xa70_ = 1;
            } else if (self->mBody.mMotion->mLayers->mFlags & 4) {
                goto done;
            }
            break;
        case 1:
            if (self->xa70_ == 0) {
                if (pose == 0 || pose == 1) {
                    goto done;
                }
                SnakeSetMotion(self, motions->mMotions[54], 0, 6);
                self->xa70_ = 1;
            } else if (self->mBody.mMotion->mLayers->mFlags & 4) {
                goto done;
            }
            break;
        case 2:
            if (self->xa70_ == 0) {
                if (pose != 0 && pose != 1) {
                    goto done;
                }
                SnakeSetMotion(self, motions->mMotions[53], 0, 6);
                self->xa70_ = 1;
            } else if (self->mBody.mMotion->mLayers->mFlags & 4) {
                goto done;
            }
            break;
    }
    SnakeTellScript(self, 2, time, 0);
    return;

done:
    SnakeEndUnhurt(self);
    if (sYawAfter != -1) {
        self->mControl.mTurn.y = sYawAfter;
    }
    fn_7F29108C(self, 0x100, -1);
    HudFlagsClear(3);
    SnakeBeginAct(self, lbl_7F485D9C[sPose]);
    SnakeTellScript(self, 2, 1, 1);
}

static s32 SnakePoseOrder(SnakeActor* self, Message* message, s32 count) {
    message->mWordCount = count;
    if (SnakeOwnHas(0x40) && !SnakeOwnHas(0x80)) {
        return 0;
    }
    if (SnakeSharedHas(0x8000)) {
        SnakeSharedClear(0x2000);
        return -1;
    }
    message->mWordCount = 0;
    sPose = message->mWords[1];
    sYaw = message->mWords[2];
    sYawAfter = message->mWords[3];
    sFlags = message->mWords[4];
    SnakeLeanReset(self);
    SnakeSetUnhurt(self, 0);
    SnakeEyesOff(self);
    SnakeLetGo(self);
    fn_7F29E160();
    TargetForget(&self->mTarget);
    SnakeOwnClear(0x80);
    SnakeSharedClear(0x600);
    SnakeOwnSet(0x340);
    SnakeSharedSet(0x2000);
    HudFlagsSet(3);
    SnakeBeginUpperAct(self, NULL);
    SnakeBeginAct(self, SnakePoseAct);
    return 1;
}

s32 SnakePoseCommand(void) {
    SnakeOrderAdd(&sOrder, 10, SnakePoseOrder, NULL);
    return 0;
}

/* From the compiler's math.h: this copy serves the whole module. */
f32 fabsf(f32 x) {
    return (f32)fn_7F030A40(x);
}
