#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BackBlast.h"
#include "Game/LaunchSmoke.h"
#include "Game/MissileSmoke.h"
#include "Game/SceneMissile.h"
#include "Game/SceneSpurt.h"
#include "Game/SparkSplash.h"
#include "Game/TailSmoke.h"

/* A copy of what Game/StingerMissile.c shows, for a missile that a cutscene moves. */

enum { kFalls = 0, kIsLit = 1 };    /* SceneMissile.mState */

#define DOTS 32

typedef struct SceneMissile {
    Actor mActor;                   /* 0x00 */
    s32 x30_;
    s32 mFlags;                     /* 0x34  1: it ends */
    s32 mState;                     /* 0x38 */
    s32 mAge;                       /* 0x3C */
    s32 mStateAge;                  /* 0x40 */
    s32 mLitAge;                    /* 0x44  -1: not lit yet */
    f32 x48_;
    Prim* mPrim;                    /* 0x4C  the light of its flame */
    f32 mStrength;                  /* 0x50  of that light */
    u8 x54_[4];
    Matrix mTail;                   /* 0x58  its y goes along the missile */
    Matrix mTurned;                 /* 0x98  the same place, turned the other way */
    u8 mSmoke;                      /* 0xD8  MissileSmoke's: 2: none yet, 0: it smokes, 1: it ends */
    Matrix* mAt;                    /* 0xDC */
    Vec4 mBefore;                   /* 0xE0  where it was a frame ago */
    Vec4 mStep;                     /* 0xF0  the way it flies, 50 long */
    s32* mOrders;                   /* 0x100 */
} SceneMissile;
CHECK_SIZEOF(SceneMissile, 0x104);

static Vec4 sFirstDots[DOTS];       /* its flame while it lights up: longer */
static Vec4 sDots[DOTS];
static Vec4 sLamp = {0.0f, 0.0f, 0.0f, 0.0f};

static void SceneMissileUpdate(SceneMissile* self) {
    Matrix lamp;
    Vec4 before, here, way, v;
    Angles up, down;
    Matrix* at = self->mAt;
    s32 alpha;
    PrimSprite* sprite;
    s32 buffer, i;

    up.x = 0x400;
    up.y = 0;
    up.z = 0;
    down.x = 0;
    down.y = 0;
    down.z = 0x400;
    here = at->mRow[3];
    before = self->mBefore;
    PSVEC4Subtract(&here, &before, &way);
    PSVEC4Subtract(&here, &before, &self->mStep);
    self->mStep.w = 0.0f;
    VecNormalize(&self->mStep, &self->mStep);
    PSVECScale(&self->mStep, &self->mStep, 50.0f);
    self->mBefore = at->mRow[3];
    if (*self->mOrders & kMissileEnds) {
        self->mFlags |= 1;
    }
    if (self->mFlags & 1) {
        ActorEnd(self);
        return;
    }
    TransformSet(self->mAt);
    TransformTurnYXZ(&up);
    TransformGet2(&self->mTail);
    TransformSet(self->mAt);
    TransformTurnYXZ(&down);
    TransformGet2(&self->mTurned);
    switch (self->mState) {
    case kFalls:
        self->mPrim->mHidden |= 3 * kPrimHidden;
        self->mLitAge = -1;
        if (self->mStateAge > 15) {
            self->mStateAge = 0;
            if (*self->mOrders & kMissileLights) {
                self->mState = kIsLit;
            }
            self->mSmoke = 0;
            NewSparkSplash(&self->mTail, 50.0f);
            NewSparkSplash(&self->mTail, 150.0f);
        }
        break;
    case kIsLit:
        self->mLitAge++;
        if (self->mStateAge == 15) {
            ActorLink(self, NewTailSmoke(&self->mTail, &lbl_7F493220, 60, 128.0f));
        }
        if (self->mStateAge == 20) {
            v.z = v.x = 0.0f;
            v.y = 1.0f;
            TransformSet(&self->mTail);
            TransformDirections(&v, &v, 1);
            NewLaunchSmoke(&self->mTail.mRow[3], &v);
        }
        break;
    }
    self->mPrim->mHidden &= ~(3 * kPrimHidden);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    TransformSet(&self->mTail);
    sprite = self->mPrim->mVertices[buffer];
    if (self->mLitAge != -1) {
        f32 strength;

        self->mStrength -= 2.0f;
        self->mStrength = self->mStrength > 0.0f ? self->mStrength : 0.0f;
        strength = self->mStrength;
        alpha = 0.5f * (strength * Random01() + strength);
        if (self->mLitAge < 32) {
            TransformPoints(sFirstDots, self->mPrim->mPoints[buffer], DOTS);
            TransformSet(&self->mTail);
            TransformMove(&sLamp);
            TransformGet2(&lamp);
            LightAddPoint(&lamp.mRow[3], 800.0f, 1600.0f, 0xFFC440, 0x300);
        } else {
            TransformPoints(sDots, self->mPrim->mPoints[buffer], DOTS);
        }
        for (i = 0; i < DOTS; i++) {
            sprite->mWidth = (DOTS - i) * 16;
            if (self->mLitAge < 32) {
                sprite->mWidth *= (32 - self->mLitAge) / 4;
            }
            sprite->mWidth += 300;
            sprite->mHeight = sprite->mWidth;
            sprite->a = alpha * (DOTS - i) / 32 + 16;
            sprite++;
        }
    } else {
        TransformPoints(sDots, self->mPrim->mPoints[buffer], DOTS);
        for (i = 0; i < DOTS; i++) {
            sprite->mWidth = sprite->mHeight = 0;
            sprite->a = 0;
            sprite++;
        }
    }
    if (self->mAge == 0) {
        v.z = v.x = 0.0f;
        v.y = 1.0f;
        TransformSet(&self->mTail);
        TransformDirections(&v, &v, 1);
        NewLaunchSmoke(&self->mTail.mRow[3], &v);
    }
    if (*self->mOrders & kMissileLeaves) {
        v.z = v.x = 0.0f;
        v.y = -1.0f;
        TransformSet(&self->mTail);
        TransformDirections(&v, &v, 1);
        NewBackBlast(&self->mTail.mRow[3], &v);
        NewSceneSpurt(&self->mTurned.mRow[3], &down, &self->mStep);
        *self->mOrders = (s32)((u32)*self->mOrders | ~(s64)kMissileLeaves);      /* the game's mistake: &= was meant. It leaves again in every frame, and ends in the next */
    }
    self->mAge++;
    self->mStateAge++;
}

static void SceneMissileEnd(SceneMissile* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
    self->mSmoke = 1;
}

static void SceneMissileMakePrim(SceneMissile* self, Prim* prim, Texture* texture, s32 count, s32 points) {
    PrimSprite* sprite;
    s32 buffer, i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mPriority = 0;
    for (buffer = 0; buffer < 2; buffer++) {
        sprite = prim->mVertices[buffer];
        for (i = 0; i < count; i++) {
            for (k = 0; k < points; k++) {
                sprite->u0 = 0;
                sprite->v0 = 0;
                sprite->u1 = 0x1000;
                sprite->v1 = 0x1000;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                sprite->r = 8;
                sprite->g = 0x18;
                sprite->b = 0x20;
                sprite->a = 0;
                sprite++;
            }
        }
    }
    MemClear(prim->mPoints[0], 0x200);
    MemClear(prim->mPoints[1], 0x200);
}

static s32 SceneMissileInit(SceneMissile* self, Matrix* from, s32* orders) {
    f32 at[4];                      /* not used, as what was left of StingerMissileInit */
    Vec4 place;
    Texture* texture;
    Prim* prim;
    s32 i;

    self->mAt = from;
    self->mOrders = orders;
    self->mBefore = self->mAt->mRow[3];
    self->mStep = lbl_7F493220;
    MatrixGetPlace(from, &place);
    *(Vec4*)at = place;
    at[1] = place.y;
    self->x30_ = 0;
    self->mAge = 0;
    self->mStateAge = 0;
    self->mState = kFalls;
    self->x48_ = 0.0f;
    texture = TextureFind(0xBA1EC);
    prim = self->mPrim = PrimNew(0xA0004, 1, DOTS, 0);
    if (prim == NULL) {
        return -1;
    }
    SceneMissileMakePrim(self, prim, texture, 1, DOTS);
    for (i = 0; i < DOTS; i++) {
        sDots[i].x = 0.0f;
        sDots[i].y = -300.0f + 800.0f / 31.0f * (DOTS - i);
        sDots[i].z = 0.0f;
        sFirstDots[i].x = 0.0f;
        sFirstDots[i].y = -300.0f + 2.0f * (800.0f / 31.0f * (DOTS - i));
        sFirstDots[i].z = 0.0f;
    }
    self->mStrength = 96.0f;
    self->mLitAge = -1;
    self->mSmoke = 2;
    {
        Vec4 speed;
        Vec4 color;
        Vec4 spread = {75.0f, 100.0f, 75.0f, 0.0f};

        speed.x = 0.0f;
        speed.y = 100.0f;
        speed.z = 460.0f;
        speed.w = 1.0f;
        color.x = 16.0f;
        color.y = 16.0f;
        color.z = 32.0f;
        color.w = 0.0f;
        ActorLink(self, fn_7F25ECA4(60, &self->mTail, &lbl_7F493220, &speed, &color, &spread, &self->mSmoke, 256.0f, 64.0f, 2.5f));
    }
    return 0;
}

void* NewSceneMissile(Matrix* at, s32* orders) {
    SceneMissile* self = ActorNew(8, 0x2000, sizeof(SceneMissile), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneMissileUpdate, (ActorFunc)SceneMissileEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneMissileInit(self, at, orders) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
