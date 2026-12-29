#include "Engine/Vector.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Route.h"
#include "Game/SnakeOrder.h"
#include "Sdk/MTX.h"

/* A script lets Snake walk somewhere by himself (order 12): x, y, z, how he goes, where he looks in the end, flags and a script to call when
 * he is there. */

enum {                              /* sHow */
    kHowAsNow = -1,
    kHowWalk = 0,
    kHowRun = 1,
    kHowRun2 = 2,                   /* the script's 2 becomes 1 */
    kHowCrawl = 3,
    kHowCrawl4 = 4,
    kHowBox = 5,                    /* in a cardboard box (a guess) */
    kHowCrawlBack = 6
};

enum {                              /* sFlags */
    kWalkControl1 = 1,              /* these three go into Control.mFlags */
    kWalkControl10 = 4,
    kWalkKeeps10 = 8,
    kWalkStatus = 0x200,
    kWalkAtOnce = 0x400,            /* no way from the motion before */
    kWalkStraight = 0x10000,        /* no route */
    kWalkNotesPlace = 0x20000
};

#define kNear 100.0f                /* he is there */
#define kLyingHeight 300.0f
#define kClose 750.0f               /* here he may take a while at most */


static s32 sHowMotions[] = {3, 4, 5, 14, 16, 55, 15};       /* by sHow, in lbl_805808DC */

static s32 sIsBackwards;            /* 80580640 */
static RoutePoint sPoint;           /* 80580644 */
static Route sRoute;                /* 80580658 */
static s32 sHasRoute;               /* 80580678 */
static s32 sScript;                 /* 8058067C */
static s32 sFlags;                  /* 80580680 */
static s32 sYaw;                    /* 80580684  -1: any */
static s32 sTime;                   /* 80580688  5 for each frame close to it */
static s32 sHow;                    /* 8058068C */
static Vec4 sGoal;                  /* 80580690 */
static SnakeOrder sOrder;           /* 805806A0 */

static s32 SnakeWalkIsThere(SnakeActor* self) {
    Vec4 way;

    if (sHasRoute == 1) {
        if (RouteUpdate(&sRoute, &sPoint, 100)) {
            return 1;
        }
    } else {
        if (AbsF(sGoal.x - self->mControl.mPosition.x) < kNear && AbsF(sGoal.z - self->mControl.mPosition.z) < kNear) {
            return 1;
        }
        PSVEC4Subtract(&sGoal, &self->mControl.mPosition, &way);
        sRoute.mDirection = VecYaw(&way);
    }
    if (sTime > 600) {
        return 1;
    }
    return 0;
}

static void SnakeWalkAct(SnakeActor* self, s32 time) {
    s32 isDone = 0;
    SnakeMotions* motions = lbl_805808DC;
    s32 motion;
    s32 zone;
    Vec4 way;

    if (time == 0) {
        SnakeSetMotionFile(self, self->xf80_);
        sIsBackwards = 0;
        if ((sFlags & kWalkStraight) || !fn_7F103E28(0, &sGoal, &zone, 0)) {
            sHasRoute = 0;
            PSVEC4Subtract(&sGoal, &self->mControl.mPosition, &way);
            sRoute.mDirection = VecYaw(&way);
        } else {
            sHasRoute = 1;
            RouteInit(&sRoute, &self->mControl);
            RoutePointSet(&sPoint, &sGoal, 0);
        }
        if (sFlags & kWalkControl1) {
            self->mControl.mFlags |= 1;
        }
        if (sFlags & kWalkControl10) {
            self->mControl.mFlags |= 0x10;
        }
        if (sHow == kHowAsNow) {
            if (SnakeItemFlags(self) & 8) {
                sHow = kHowBox;
            } else if (self->xf40_ == 2) {
                if (self->mLowMotion == motions->mMotions[15]) {
                    sHow = kHowCrawlBack;
                    sIsBackwards = 1;
                } else if (self->mLowMotion == motions->mMotions[16]) {
                    sHow = kHowCrawl4;
                } else {
                    sHow = kHowCrawl;
                }
            } else if (self->mLowMotion == motions->mMotions[3] || self->mLowMotion == motions->mMotions[8]) {
                sHow = kHowWalk;
            } else if (self->mLowMotion == motions->mMotions[4] || self->mLowMotion == motions->mMotions[9]
                       || self->mLowMotion == motions->mMotions[10]) {
                sHow = kHowRun;
            } else if (self->mLowMotion == motions->mMotions[5]) {
                sHow = kHowRun;
            } else {
                sHow = kHowRun;
            }
        } else if (SnakeItemFlags(self) & 8) {
            sHow = kHowBox;
        }
        if (SnakeWeaponFlags(self) & 0x40) {
            fn_7F29E100(self);
        }
        if (sHow != kHowBox) {
            if (SnakeItemFlags(self) & 0xC) {
                fn_7F29E120(self);
            }
            motion = motions->mMotions[sHowMotions[sHow]];
        } else if (!(SnakeItemFlags(self) & 8)) {
            if (SnakeItemFlags(self) & 0xC) {
                fn_7F29E120(self);
            }
            motion = motions->mMotions[sHowMotions[0]];
        } else {
            motion = motions->mMore[55];
        }
        if (sFlags & kWalkAtOnce) {
            SnakeOwnSet(0x10000040000LL);
            SnakeSetMotion(self, motion, 0, 0);
        } else {
            SnakeSetMotion(self, motion, 0, 6);
        }
        sTime = 0;
    }
    if (sHow == kHowBox) {
        SnakeSharedSet(0x4000);
    }
    SnakeOwnSet(0x342);
    if (sFlags & kWalkStatus) {
        SnakeSharedSet(0x40000000);
    }
    if (sHow <= kHowRun2 || sHow == kHowBox) {
        if (self->xf48_ & 0x8000) {
            if (sHow == kHowWalk) {
                SnakeSetMotion(self, motions->mMotions[8], 0, 6);
            } else if (fn_7F29E238(self)) {
                SnakeSetMotion(self, motions->mMotions[9], 0, 6);
            } else {
                SnakeSetMotion(self, motions->mMotions[10], 0, 6);
            }
            if (sHow == kHowBox) {
                SnakeSharedSet(0x40000);
            }
        } else if (sHow == kHowBox) {
            SnakeSetMotion(self, motions->mMore[55], 0, 6);
        } else {
            SnakeSetMotion(self, motions->mMotions[sHowMotions[sHow]], 0, 6);
        }
    }
    if (sHow == kHowCrawl || sHow == kHowCrawl4 || sHow == kHowCrawlBack) {
        if (fn_7F29E140(self)) {
            SnakeForcedEyesOn(self);
        } else {
            SnakeForcedEyesOff(self);
            fn_7F296D54(self, kLyingHeight);
        }
    }
    if (SnakeWalkIsThere(self)) {
        isDone = 1;
        sGoal.y = self->mControl.mPosition.y;
        ControlSetPosition(&self->mControl, &sGoal);
        if (sYaw != -1) {
            self->mControl.mTurn.y = sYaw;
        }
        SnakeOwnSet(0x10);
        SnakeEndUnhurt(self);
        fn_7F29108C(self, 0x100, -1);
        HudFlagsClear(3);
        if (sHow < kHowCrawl) {
            SnakeBeginAct(self, lbl_7F485D9C[0]);
        } else if (sHow < kHowBox) {
            if (fn_7F29E140(self)) {
                SnakeBeginAct(self, lbl_7F485D9C[3]);
            } else {
                SnakeBeginAct(self, lbl_7F485D9C[2]);
            }
        } else {
            SnakeBeginAct(self, lbl_7F485DAC[0]);
        }
        self->mControl.mFlags &= ~3;
        if (!(sFlags & kWalkKeeps10)) {
            self->mControl.mFlags &= ~0x10;
        }
        if (sFlags & kWalkNotesPlace) {
            lbl_80580B24 = self->mControl.mPosition;
        }
        if (sScript > 0) {
            GameScriptCallInPlay(sScript, NULL);
            sScript = 0;
        }
    } else if (AbsF(sGoal.x - self->mControl.mPosition.x) > kClose || AbsF(sGoal.z - self->mControl.mPosition.z) > kClose) {
        if (sHasRoute) {
            self->mControl.mTurn.y = sRoute.mDirection;
            if (sIsBackwards) {
                self->mControl.mTurn.y += 0x800;
            }
        } else {
            self->mControl.mTurn.y = self->mControl.mRotation.y = sRoute.mDirection;
            if (sIsBackwards) {
                self->mControl.mTurn.y += 0x800;
                self->mControl.mRotation.y += 0x800;
            }
        }
    } else {
        self->mControl.mTurn.y = self->mControl.mRotation.y = sRoute.mDirection;
        if (sIsBackwards) {
            self->mControl.mTurn.y += 0x800;
            self->mControl.mRotation.y += 0x800;
        }
        sTime += 5;
    }
    SnakeTellScript(self, 1, time, isDone);
}

static s32 SnakeWalkOrder(SnakeActor* self, Message* message, s32 count) {
    message->mWordCount = count;
    if (SnakeOwnHas(0x40) && !SnakeOwnHas(0x80)) {
        return 0;
    }
    if (SnakeSharedHas(0x8000)) {
        SnakeSharedClear(0x2000);
        return -1;
    }
    sGoal.x = message->mWords[1];
    sGoal.y = message->mWords[2];
    sGoal.z = message->mWords[3];
    sHow = message->mWords[4];
    if (sHow == kHowRun2) {
        sHow = kHowRun;
    }
    sYaw = message->mWords[5];
    sFlags = message->mWords[6];
    sScript = MessageWordOr(message, 7, 0);
    SnakeLeanReset(self);
    SnakeSetUnhurt(self, 0);
    SnakeEyesOff(self);
    SnakeLetGo(self);
    SnakeOwnClear(0x80);
    SnakeSharedClear(0x600);
    SnakeOwnSet(0x340);
    SnakeSharedSet(0x2000);
    HudFlagsSet(3);
    SnakeBeginUpperAct(self, NULL);
    SnakeBeginAct(self, SnakeWalkAct);
    message->mWordCount = 0;
    return 1;
}

s32 SnakeWalkCommand(void) {
    SnakeOrderAdd(&sOrder, 12, SnakeWalkOrder, NULL);
    return 0;
}
