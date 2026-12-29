#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Rex.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* Rex's ray while it is on: every frame it goes from Rex to the first wall in its way. Another actor draws it (mShown) and is told where
   both ends are; this one hurts what is at its end. */

typedef struct RexRay {
    ActorListEnd mActor;            /* 0x0000  as much as an actor that has no owner needs */
    s32 mMap;                       /* 0x0020 */
    u8 x24_[0x2C];
    Target mTarget;                 /* 0x0050  the ray's end */
    TargetDamage mDamage;           /* 0x0110 */
    u8 x130_[0x80];
    Matrix* mFrom;                  /* 0x01B0  where it comes out, belongs to Rex */
    Vec4 mStart;                    /* 0x01B4 */
    Vec4 mEnd;                      /* 0x01C4 */
    s32 mTime;                      /* 0x01D4  frames to go; it goes away a little later */
    u8 x1d8_[8];
    Target mTarget2;                /* 0x01E0  never on a list */
    s32 x2a0_;
    s32 x2a4_;                      /* 0x02A4  up to 128 while it is on: how bright (a guess) */
    u8 x2a8_[0x150];
    s32 x3f8_;                      /* 0x03F8  0 to 7 */
    u8 x3fc_[0xD74];
    s32 x1170_;                     /* 0x1170 */
    void* mShown;                   /* 0x1174 */
    s32 mMessage[2];                /* 0x1178  the second is x1170_ again: how wide (a guess) */
    s32 mSound;                     /* 0x1180 */
    s32 mTimeMost;                  /* 0x1184  mTime at first */
    u8 x1188_[8];
} RexRay;
CHECK_OFFSETOF(RexRay, mFrom, 0x1B0);
CHECK_OFFSETOF(RexRay, mTarget2, 0x1E0);
CHECK_OFFSETOF(RexRay, mShown, 0x1174);
CHECK_SIZEOF(RexRay, 0x1190);

extern s32 lbl_80561900;            /* nothing else in the module names it, so 0 */

/* mShown's messages */
enum {
    kRayShow = 0,
    kRayHide = 1,
    kRayNext = 2,                   /* the next place is the other end's (a guess) */
    kRayPlace = 0x8000              /* a matrix */
};

static Vec4 sAhead = {0.0f, 0.0f, 20000.0f, 1.0f};
static Vec4 sSize = {300.0f, 1500.0f, 300.0f, 1.0f};

static void RexRayUpdate(RexRay* self) {
    Map* map;
    Matrix from;
    Matrix turned;
    Matrix message;
    Vec4 at, end, step, next, last, to;
    s32 steps;
    f32 length;
    f32 gone;
    s32 x, z;

    MapSetCurrent(self->mMap);
    map = MapOfBits(self->mMap);
    if (self->mTime == lbl_80561900) {
        fn_80051688(self->mSound, 7, 0, 0);
    }
    if (self->mTime >= 0) {
        f32 range = 30000.0f;

        from = *self->mFrom;
        self->mStart.x = from.mRow[3].x;
        self->mStart.y = from.mRow[3].y;
        self->mStart.z = from.mRow[3].z;
        PSMTX44Copy(&from, &turned);
        turned.mRow[3] = lbl_7F493220;
        TransformSet(&turned);
        at = self->mStart;
        step.x = 0.0f;
        step.y = 0.0f;
        step.z = range;
        step.w = 0.0f;
        TransformPoints(&step, &to, 1);
        to.x = 2.0f * to.x + at.x;
        to.y = 2.0f * to.y + at.y;
        to.z = 2.0f * to.z + at.z;
        to.w = 1.0f;
        length = fn_7F06E1EC(&at, &to, &end, (s32)range);
        steps = 1.0f + length / 20000.0f;
        TransformDirections(&sAhead, &step, 1);
        gone = 0.0f;
        while (steps > 0) {
            gone += 20000.0f;
            if (gone > length) {
                next = end;
            } else {
                PSVEC4Add(&at, &step, &next);
            }
            if (fn_7F10B744(map->mGround, &at, &next, 0xF, 0x80, 0)) {
                fn_7F10B7C4(&next);
                steps = 1;
            }
            steps--;
            last = next;
            at = next;
        }
        self->mEnd = next;
        TransformSet(&from);
        message = kIdentity;
        ActorSend(self->mShown, kRayPlace, (s32)&from);
        ActorSend(self->mShown, kRayNext, 0);
        message.mRow[3] = self->mEnd;
        ActorSend(self->mShown, kRayPlace, (s32)&message);
        TargetSetPlace(&self->mTarget, &last, gCurrentMap);
        if (self->mTime == self->mTimeMost) {
            self->mSound = SoundStartAt(0x6E3, &self->mStart, 1, 0x29, 0);
        }
    }
    self->x3f8_ = (self->x3f8_ + 7) & 7;
    if (self->mTime > 0 && self->mTime < self->mTimeMost) {
        self->x2a4_ = EaseStep(self->x2a4_, 128, 20);
        ActorSend(self->mShown, kRayShow, (s32)self->mMessage);
        TargetAdd(&self->mTarget);
    } else {
        self->x2a4_ = EaseBy2(self->x2a4_, 0);
        ActorSend(self->mShown, kRayHide, 0);
    }
    x = gSnakePosition.x - self->mEnd.x;
    z = gSnakePosition.z - self->mEnd.z;
    if (AbsF(x) < 5000.0f && AbsF(z) < 5000.0f) {
        lbl_80558E94 = 45;
    }
    self->mTarget2.mPosition = self->mEnd;
    if (--self->mTime < -8) {
        ActorEnd(self);
    }
}

static void RexRayEnd(RexRay* self) {
    ActorSend(self->mShown, kRayHide, 0);
    fn_80050B54(self->mSound, 3);
}

static void RexRayHits(Target* attack, Target* target, void* data) {
}

static s32 RexRayInitTargets(RexRay* self, s32 force, s32 side) {
    Target* target = &self->mTarget;

    TargetInit(target, 0x1000021, self->mMap, side, &sSize, &lbl_7F493220);
    TargetSetDamage(target, &self->mDamage, 0, 0, 0, force, &lbl_7F493220);
    TargetSetKind(target, 0x23000203E0ULL);
    TargetSetFunc(&self->mTarget, RexRayHits, self);
    TargetSetPlace(target, &self->mEnd, gCurrentMap);
    TargetAdd(target);
    TargetInit(&self->mTarget2, 4, self->mMap, 1, &sSize, &lbl_7F493220);
    return 0;
}

static s32 RexRayInit(void* shown, RexRay* self, Matrix* from, s32 side, s32 force) {
    RexRayInitTargets(self, force, side);
    self->mFrom = from;
    self->mMap = gCurrentMap;
    self->x1170_ = 250;
    self->mShown = shown;
    self->mMessage[1] = self->x1170_;
    return 0;
}

/* shown: the actor that draws it, from NewRayGlow */
void* fn_7F0CC314(void* shown, Matrix* from, s32 side, s32 force, s32 frames) {
    RexRay* self = ActorNew(6, 0x2000, sizeof(RexRay), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RexRayUpdate, (ActorFunc)RexRayEnd);
        if (RexRayInit(shown, self, from, side, force) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mTime = frames;
        self->mTimeMost = frames;
    }
    return self;
}
