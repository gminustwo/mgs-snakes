#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/SceneMissile.h"
#include "Game/SceneThings.h"
#include "Game/StreakMath.h"
#include "Runtime/String.h"

/* Specks that stay behind something that flies in a cutscene, spread along the way it went in a frame. They turn, grow, spread and fade.
 * Its message 0 makes the missile's flame as well (Game/SceneMissile.h), and the messages after it steer that one. */

enum { kSpecks = 256 };

/* SceneGlitter.mPhase */
enum { kAppears = 0, kFades = 1, kIsFaded = 2, kIsGone = 3 };

typedef struct SceneGlitter {
    Actor mActor;                   /* 0x0000 */
    s8 mMakesNew;                   /* 0x0030 */
    const Matrix* mFrom;            /* 0x0034  where it was at the start */
    f32 mColor[4];                  /* 0x0038  a, b, g, r: 0 to 255 */
    u8 x48_[4];
    s8 mIsUsed[kSpecks];            /* 0x004C */
    s8 mPhase[kSpecks];             /* 0x014C */
    u8 r, g, b;                     /* 0x024C */
    s16 mTurn[kSpecks];             /* 0x0250 */
    s16 mSpin[kSpecks];             /* 0x0450 */
    f32 mTime;                      /* 0x0650  since the last new ones */
    f32 mStep;                      /* 0x0654  this frame's length */
    f32 mRate;                      /* 0x0658 */
    f32 mSize[kSpecks];             /* 0x065C */
    f32 mAlpha[kSpecks];            /* 0x0A5C */
    f32 mFade[kSpecks];             /* 0x0E5C */
    Vec4 mSpeed[kSpecks];           /* 0x125C */
    Matrix mAt;                     /* 0x225C */
    Matrix mBefore;                 /* 0x229C  when the last new ones were made */
    Prim* mPrim;                    /* 0x22DC */
    s32 mOrders;                    /* 0x22E0  for the missile's flame */
    Vec4 mMove;                     /* 0x22E4  only used within a loop */
    u8 x22f4_[0x40];
} SceneGlitter;
CHECK_OFFSETOF(SceneGlitter, mSpeed, 0x125C);
CHECK_OFFSETOF(SceneGlitter, mMove, 0x22E4);
CHECK_SIZEOF(SceneGlitter, 0x2334);

/* One for every 25 mm it flew. */
static void SceneGlitterAdd(SceneGlitter* self) {
    s8* isUsed;
    s32 i, count, made;
    Vec4* at;
    Vec4* before;
    Vec4* way;
    Vec4* speed;
    f32 step, part;

    at = &self->mAt.mRow[3];
    before = &self->mBefore.mRow[3];
    way = &self->mAt.mRow[2];
    isUsed = self->mIsUsed;
    count = (s32)VecApart(at, before) / 25.0f;
    if (count == 0) {
        count = 1;
    }
    made = 0;
    step = 1.0f / count;
    part = 0.0f;
    for (i = 0; i < kSpecks; i++, isUsed++) {
        if (!*isUsed) {
            Vec4* point = self->mPrim->mPoints[0];
            Vec4* point2 = self->mPrim->mPoints[1];
            PrimSprite* sprite = self->mPrim->mVertices[0];
            PrimSprite* sprite2 = self->mPrim->mVertices[1];

            point += i;
            point2 += i;
            sprite += i;
            sprite2 += i;
            speed = &self->mSpeed[i];
            self->mPhase[i] = kAppears;
            *isUsed = 1;
            VecMix(point, before, at, part);
            point->w = 1.0f;
            *point2 = *point;
            self->mAlpha[i] = 0.0f;
            self->mSize[i] = RandomWhole(50, 200);
            sprite2->r = sprite->r = self->r;
            sprite2->g = sprite->g = self->g;
            sprite2->b = sprite->b = self->b;
            sprite2->a = sprite->a = 0;
            sprite2->mWidth = sprite->mWidth = 0;
            sprite2->mHeight = sprite->mHeight = 0;
            VecsScatter(speed, way, 450, 1, RandomTimes(0, 500, 0.1f));
            speed->w = 0.0f;
            part += step;
            if (++made >= count) {
                break;
            }
        }
    }
}

static void SceneGlitterUpdate(SceneGlitter* self) {
    s8* isUsed;
    f32* alpha;
    s8* phase;
    s16* turn;
    s32 i;
    Vec4* speed;
    Vec4* point;
    PrimSprite* sprite;
    PrimSprite* old;
    s32 buffer;
    f32 grow, appear;

    self->mStep = lbl_7F47E5D0 * self->mRate;
    self->mPrim->mBuffer ^= 1;
    self->mPrim->mHidden &= ~(3 * kPrimHidden);
    buffer = self->mPrim->mBuffer;
    if (self->mMakesNew && self->mTime >= 1.0f) {
        SceneGlitterAdd(self);
    }
    appear = 4.0f * self->mStep;
    grow = 7.0f * self->mStep;
    isUsed = self->mIsUsed;
    for (i = 0; i < kSpecks; i++, isUsed++) {
        if (*isUsed) {
            point = self->mPrim->mPoints[buffer];
            sprite = self->mPrim->mVertices[buffer];
            old = self->mPrim->mVertices[1 - buffer];
            point += i;
            sprite += i;
            old += i;
            speed = &self->mSpeed[i];
            phase = &self->mPhase[i];
            alpha = &self->mAlpha[i];
            turn = &self->mTurn[i];
            PSVECScale(speed, &self->mMove, self->mStep);
            PSVEC4Add(point, &self->mMove, point);
            if (self->mTime >= 1.0f) {
                PSVECScale(speed, speed, 0.9985f);
            }
            point->w = 1.0f;
            if (*phase == kFades) {
                *alpha -= self->mFade[i] * self->mStep;
                if (*alpha < 0.0f) {
                    *alpha = 0.0f;
                    *phase = kIsFaded;
                }
                sprite->a = *alpha;
            } else if (*phase == kIsFaded) {
                sprite->a = 0;
                *phase = kIsGone;
            } else if (*phase == kIsGone) {
                sprite->a = 0;
                *isUsed = 0;
            } else {
                *alpha += appear;
                if (*alpha > 16.0f) {
                    *alpha = 16.0f;
                    *phase = kFades;
                }
                sprite->a = *alpha;
            }
            sprite->r = 0.999f * old->r;
            sprite->g = 0.999f * old->g;
            sprite->b = 0.999f * old->b;
            *turn += (s32)(self->mSpin[i] * self->mStep);
            if (*turn > 0x1000) {
                *turn -= 0x1000;
            } else if (*turn < 0) {
                *turn += 0x1000;
            }
            self->mSize[i] += grow;
            sprite->mWidth = self->mSize[i] * fn_7F22F6C4(*turn);
            sprite->mHeight = self->mSize[i] * fn_7F22F6C4(*turn + 0x400);
        }
    }
    if (self->mTime >= 1.0f) {
        PSMTX44Copy(&self->mAt, &self->mBefore);
        self->mTime = 0.0f;
    }
    self->mTime += self->mStep;
}

static void SceneGlitterEnd(SceneGlitter* self) {
    PrimDelete(self->mPrim);
}

static s32 SceneGlitterMessage(SceneGlitter* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mMakesNew = 0;
        PSMTX44Copy(&self->mAt, &self->mBefore);
        self->mTime = 1.0f;
        self->mOrders = 0;
        NewSceneMissile(&self->mAt, &self->mOrders);
        break;
    case 1:
        self->mMakesNew = 0;
        PSMTX44Copy(&self->mAt, &self->mBefore);
        self->mTime = 1.0f;
        self->mOrders |= kMissileLights;
        break;
    case 2:
        self->mMakesNew = 1;
        PSMTX44Copy(&self->mAt, &self->mBefore);
        self->mTime = 1.0f;
        self->mOrders |= kMissileLights;
        break;
    case 3:
        self->mMakesNew = 0;
        self->mOrders |= kMissileEnds;
        break;
    case 4:
        self->mOrders |= kMissileLeaves;
        break;
    case 0x8000:
        PSMTX44Copy((Matrix*)value, &self->mAt);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 SceneGlitterInit(SceneGlitter* self, const Matrix* at, s32 color, s32 speed) {
    s32 i, low, high;
    Texture* texture;
    Prim* prim;
    Vec4* point;
    PrimSprite* sprite;

    if (at == NULL) {
        return -1;
    }
    self->mFrom = at;
    PSMTX44Copy(at, &self->mAt);
    PSMTX44Copy(at, &self->mBefore);
    ColorToFloats(self->mColor, color, 2);
    self->r = self->mColor[3];
    self->g = self->mColor[2];
    self->b = self->mColor[1];
    if (speed > 0) {
        low = 100.0f * (16.0f / speed);
        high = low * 2;
    } else {
        low = 16;
        high = 32;
    }
    texture = TextureFind(0x4695E3);
    prim = self->mPrim = PrimNew(0xE0005, 8, kSpecks / 8, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    self->mRate = 1.0f;
    self->mStep = lbl_7F47E5D0 * self->mRate;
    self->mTime = 0.0f;
    self->mMakesNew = 0;
    for (i = 0; i < kSpecks; i++) {
        self->mPhase[i] = kAppears;
        self->mIsUsed[i] = 0;
        *point++ = lbl_7F493220;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = self->r;
        sprite->g = self->g;
        sprite->b = self->b;
        self->mAlpha[i] = 0.0f;
        sprite->a = 0;
        self->mFade[i] = RandomTimes(low, high, 0.01f);
        self->mSpin[i] = 4096.0f * RandomTimes(-200, 200, 0.01f) / 360.0f;
        self->mTurn[i] = RandomWhole(0, 0x1000);
        self->mSize[i] = RandomWhole(50, 200);
        sprite->mWidth = self->mSize[i] * fn_7F22F6C4(self->mTurn[i]);
        sprite->mHeight = self->mSize[i] * fn_7F22F6C4(self->mTurn[i] + 0x400);
        sprite++;
        VecsScatter(&self->mSpeed[i], &self->mAt.mRow[2], 450, 1, RandomTimes(0, 500, 0.1f));
        self->mSpeed[i].w = 0.0f;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kSpecks * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kSpecks * sizeof(PrimSprite));
    self->mPrim->mHidden |= 3 * kPrimHidden;
    self->mOrders = 0;
    ActorSetMessage(self, (ActorMessageFunc)SceneGlitterMessage);
    return 1;
}

void* NewSceneGlitter(const Matrix* at, s32 color, s32 speed) {
    SceneGlitter* self = ActorNew(9, kActorNoLowMemory, sizeof(SceneGlitter), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneGlitterUpdate, (ActorFunc)SceneGlitterEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneGlitterInit(self, at, color, speed) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
