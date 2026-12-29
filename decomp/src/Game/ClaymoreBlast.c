#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/Object.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/BlastPuffs.h"
#include "Game/Body.h"
#include "Game/ClaymoreBlast.h"
#include "Game/Control.h"
#include "Game/PadVibration.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* A Claymore goes off: splinters, smoke, fire, and the pad shakes, the more the nearer Snake is. */

enum { kClaymoreCloseBy = 2 };      /* flags: another one goes off with it */

enum { kShakes = 6 };               /* bytes of a table for NewPadVibration that are filled here */

typedef struct ClaymoreBlast {
    Actor mActor;                   /* 0x00 */
    Matrix* mFrom;                  /* 0x30 */
    Vec4 mAt;                       /* 0x34 */
    Vec4 mWay;                      /* 0x44 */
    s32 x54_;                       /* 0x54 */
    s32 mSize;                      /* 0x58  not used */
    s32 mCount;                     /* 0x5C  not used */
    s32 mShakes;                    /* 0x60  1, 2: that motor has yet to be started */
    u8 x64_[0xC];
    void (*mUpdate)(struct ClaymoreBlast* self);    /* 0x70 */
} ClaymoreBlast;
CHECK_SIZEOF(ClaymoreBlast, 0x74);

static s32 sLastBlast;              /* 80580010  gFrames then */
static u8 sShake1[8];               /* 80580014 */
static u8 sShake2[8];               /* 8058001C */

/* how strong and for how many frames, by turns */
static s8 kShake2[8] = {4, 10, 2, 10, 1, 10, 0, 0};
static s8 kShake1[8] = {4, 6, 0, 0, 0, 0, 0, 0};
static Vec4 sSpread = {100.0f, 200.0f, 200.0f, 0.0f};
static Vec4 sBefore = {-800.0f, 0.0f, 0.0f, 0.0f};

static void ClaymoreBlastShake(ClaymoreBlast* self) {
    if (!GameStatus(0x10000000)) {
        if (self->mShakes & 1) {
            NewPadVibration(sShake1, 0x201);
            self->mShakes &= ~1;
        }
        if (self->mShakes & 2) {
            NewPadVibration(sShake2, 0x202);
            self->mShakes &= ~2;
        }
    }
    if (!(self->mShakes & 2) && !(self->mShakes & 1)) {
        ActorEnd(self);
    }
}

static void ClaymoreBlastUpdate(ClaymoreBlast* self) {
    self->mUpdate(self);
}

static void ClaymoreBlastEnd(ClaymoreBlast* self) {
}

static s32 ClaymoreBlastInit(ClaymoreBlast* self, s32 r4, u64 kind, s32 flags) {
    Matrix from;
    Vec4 way;
    Vec4 away;
    Angles turn;
    f32 alpha, part;
    f32 distance;
    s32 i;

    from = *self->mFrom;
    alpha = 56.0f + 32.0f * Random01();
    turn.z = 0;
    turn.y = 0x880;
    turn.x = 0;
    TransformMake(&lbl_7F493220, &turn);
    TransformDirections(&self->mWay, &way, 1);
    flags &= kClaymoreCloseBy;
    if (fn_7F258B70(flags ? 4 : 24, self->mFrom, &self->mAt, &way, self->x54_, alpha, kind) == NULL) {
        fn_7F275ECC("clay Bomb");
        return -1;
    }
    if (!flags) {
        if (fn_7F26DDB0(5, &from, &sBefore, &way, 6, 1000.0f, &sSpread, 12.0f, 20) == NULL) {
            fn_7F275ECC("clay normal");
            return -1;
        }
        if (fn_7F26DDD4(5, &from, &sBefore, &way, 6, 1000.0f, &sSpread, 20.0f, 10) == NULL) {
            fn_7F275ECC("clay gray");
            return -1;
        }
        if (fn_7F26DDF8(4, &from, &sBefore, &way, 6, 200.0f, &sSpread, 164.0f, 10) == NULL) {
            fn_7F275ECC("clay fire");
            return -1;
        }
        if (fn_7F26DE1C(4, &from, &sBefore, &way, 6, 300.0f, &sSpread, 104.0f, 10) == NULL) {
            fn_7F275ECC("clay fire2");
            return -1;
        }
    }
    PSVEC4Subtract(&SnakeActorPtr->mObject->mParts[0].mMatrix.mRow[3], &from.mRow[3], &away);
    distance = SqrtAbs(PSVECDotProduct(&away, &away));
    if (distance <= 2000.0f) {
        part = 1.0f;
    } else if (distance <= 5000.0f) {
        part = 0.6f;
    } else {
        part = 0.3f;
    }
    for (i = 0; i < kShakes; i++) {
        if (i & 1) {
            sShake2[i] = kShake2[i] * part;
            sShake1[i] = kShake1[i] * part;
        } else {
            sShake2[i] = kShake2[i];
            sShake1[i] = kShake1[i];
        }
    }
    self->mShakes = 3;
    return 0;
}

static void* NewClaymoreBlast(s32 count, Matrix* from, Vec4* at, Vec4* way, f32 size, s32 r7, u64 kind, s32 flags) {
    ClaymoreBlast* self = ActorNew(6, kActorNoLowMemory, sizeof(ClaymoreBlast), 0);
    s32 more;

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ClaymoreBlastUpdate, (ActorFunc)ClaymoreBlastEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mFrom = from;
        self->mAt = *at;
        self->mWay = *way;
        self->mCount = count;
        self->x54_ = r7;
        self->mSize = size;
        self->mUpdate = ClaymoreBlastShake;
        more = 1;
        if (gFrames - sLastBlast <= 1) {
            more = 6;
        }
        sLastBlast = gFrames;
        if (ClaymoreBlastInit(self, more, kind, flags) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F2598DC(s32 count, Matrix* from, Vec4* at, Vec4* way, f32 size, s32 r7, s32 flags) {
    return NewClaymoreBlast(count, from, at, way, size, r7, 0, flags);
}

void* fn_7F259908(s32 count, Matrix* from, Vec4* at, Vec4* way, f32 size, s32 r7, u64 kind) {
    return NewClaymoreBlast(count, from, at, way, size, r7, kind, 0);
}
