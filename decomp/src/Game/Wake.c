#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Scene.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Game/Wake.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

enum {
    kTrail = 32,
    kPieceWaves = 16,
    kWaveCorners = 4,
    kPieceCorners = kPieceWaves * kWaveCorners,
    kPortions = 4,                  /* the prims are gone through in four portions of mPieces pieces */
    kMaxPieces = 4                  /* what mSteps has room for */
};

typedef struct Wake {
    Actor mActor;                   /* 0x00 */
    s32 mNumber;                    /* 0x30  how many there were before it */
    f32 mAbove;                     /* 0x34  waves are made when it is at most this much above the water */
    f32 mBelow;                     /* 0x38  or below it */
    f32 mSpread;                    /* 0x3C  how far the waves' two ends go in a frame, a part of the way of what makes them */
    f32 mInnerSpread;               /* 0x40 */
    s32 mControlName;               /* 0x44  it follows this one, or 0 */
    s32 mFrame;                     /* 0x48 */
    s32 mNext;                      /* 0x4C  the corner where the next wave begins */
    s32 mName;                      /* 0x50 */
    s32 mSpeed;                     /* 0x54 */
    s32 mMaxSpeed;                  /* 0x58 */
    s32 mPieces;                    /* 0x5C */
    s32 mFadeMask;                  /* 0x60  a wave fades in the frames that have none of these bits */
    s32 mIsScene;                   /* 0x64  a scene moves it; nobody sets it here */
    u8 x68_[8];
    union {
        ScenePlace mPlace;
        SceneListed mListed;
    } mScene;                       /* 0x70 */
    Control* mControl;              /* 0x90 */
    Vec4 mOffset;                   /* 0x94  from the control */
    Vec4 mPlace;                    /* 0xA4  without a control */
    Vec4 mTrail[kTrail];            /* 0xB4  where it was, the newest first */
    Vec4 mSteps[kPortions * kMaxPieces * kPieceCorners];    /* 0x2B4  what the corners move in a frame */
    Prim* mPrim;                    /* 0x42B4 */
    Prim* mDarker;                  /* 0x42B8  the same, a little beside it (see Game/Ripples.c) */
    s32 x42bc_;
} Wake;
CHECK_OFFSETOF(Wake, mControl, 0x90);
CHECK_OFFSETOF(Wake, mPrim, 0x42B4);
CHECK_SIZEOF(Wake, 0x42C0);

s32 gWakeEverywhere;
s32 gWakeCount;
Vec4 gWakePlace;

static void WakeAdd(Wake* self, Vec4* at, Vec4* way, s32 buffer, f32 speed) {
    Vec4 step;
    Vec4 across;
    Vec4 side;
    Vec4 left;
    Vec4 right;
    Vec4 place = *at;
    Prim* prim;
    Prim* darker;
    Vec4* points;
    Vec4* darkerPoints;
    Vec4* steps;
    PrimVertex* vertices;
    PrimVertex* darkerVertices;
    f32 random;
    s32 next;
    s32 alpha;

    if (place.y < lbl_80556DEC - self->mBelow || place.y > lbl_80556DEC + self->mAbove || ((gFrames & 1) && gWakeCount != 0)) {
        if (gWakeEverywhere != 0 && self->mNumber == gFrames % gWakeCount) {
            place = gWakePlace;
            step = *way;
        } else {
            return;
        }
    } else if (place.y < lbl_80556DEC) {
        PSVEC4Scale(way, &step, (lbl_80556DEC - place.y) / self->mBelow);
    } else {
        PSVEC4Scale(way, &step, (place.y - lbl_80556DEC) / self->mAbove);
    }
    if (speed > (f32)self->mMaxSpeed) {
        speed = self->mMaxSpeed;
    }
    prim = self->mPrim;
    darker = self->mDarker;
    random = RandomBothWays();
    across.x = step.x - random * step.z;
    across.y = 0.0f;
    across.z = step.z + random * step.x;
    across.w = 1.0f;
    VecNormalize(&across, &across);
    PSVEC4Scale(&across, &across, 0.75f * speed);
    side.x = 0.5f * -across.z;
    side.y = 0.0f;
    side.z = 0.5f * across.x;
    left.x = across.x + side.x;
    left.y = 0.0f;
    left.z = across.z + side.z;
    right.x = across.x - side.x;
    right.y = 0.0f;
    right.z = across.z - side.z;
    PSVEC4Scale(&side, &side, 0.25f);
    points = prim->mPoints[buffer];
    darkerPoints = darker->mPoints[buffer];
    vertices = prim->mVertices[buffer];
    darkerVertices = darker->mVertices[buffer];
    steps = self->mSteps;
    next = self->mNext * kWaveCorners;
    self->mNext++;
    self->mNext = self->mNext < self->mPieces * kPieceCorners ? self->mNext : 0;
    steps += next;
    points += next;
    darkerPoints += next;
    vertices += next;
    darkerVertices += next;
    PSVEC4Scale(&left, &steps[0], self->mInnerSpread);
    PSVEC4Scale(&left, &steps[1], self->mSpread);
    PSVEC4Scale(&right, &steps[2], self->mInnerSpread);
    PSVEC4Scale(&right, &steps[3], self->mSpread);
    alpha = 32.0f * (0.5f + 0.5f * speed / (f32)self->mMaxSpeed);
    vertices[0].a = alpha;
    vertices[1].a = alpha;
    vertices[2].a = alpha;
    vertices[3].a = alpha;
    darkerVertices[0].a = alpha;
    darkerVertices[1].a = alpha;
    darkerVertices[2].a = alpha;
    darkerVertices[3].a = alpha;
    across.x = place.x;
    across.y = lbl_80556DEC;
    across.z = place.z;
    PSVEC4Add(&across, &side, points);
    PSVEC4Add(points, &left, points);
    *darkerPoints++ = *points++;
    PSVEC4Add(&across, &side, points);
    PSVEC4Add(points, &left, points);
    *darkerPoints++ = *points++;
    PSVEC4Subtract(&across, &side, points);
    PSVEC4Add(points, &right, points);
    *darkerPoints++ = *points++;
    PSVEC4Subtract(&across, &side, points);
    PSVEC4Add(points, &right, points);
    *darkerPoints++ = *points++;
}

#define MOVE(n)                                     \
    point[n].x = from[n].x + step[n].x;             \
    point[n].y = lbl_80556DEC;                      \
    point[n].z = from[n].z + step[n].z;             \
    PSVEC4Add(&point[n], &way, &darkerPoint[n])

static void WakeUpdate(Wake* self) {
    s32 j;
    Vec4* newer;
    Vec4* older;
    Prim* prim;
    Prim* darker;
    Vec4* point;
    Vec4* darkerPoint;
    Vec4* step;
    Vec4* points;
    Vec4* darkerPoints;
    Vec4* from;
    PrimVertex* vertex;
    PrimVertex* vertices;
    PrimVertex* fromVertices;
    PrimVertex* darkerVertices;     /* nobody reads it, but the code comes out the same only with it */
    s32 i;
    s32 k;
    s32 frame;
    s32 buffer;
    Matrix matrix;
    Vec4 way;

    prim = self->mPrim;
    darker = self->mDarker;
    if (self->mIsScene) {
        fn_7F198534(&self->mScene.mPlace, &matrix);
    } else if (self->mControlName != 0) {
        self->mControl = ControlFind(self->mControlName);
        if (self->mControl == NULL) {
            ActorEnd(self);
            return;
        }
    }
    PrimUseTexture(prim, gTextureSet);
    PrimUseTexture(darker, gTextureSet);
    prim->mHidden &= ~0x3000;
    darker->mHidden &= ~0x3000;
    prim->mBuffer ^= 1;
    darker->mBuffer ^= 1;
    buffer = prim->mBuffer;
    frame = self->mFrame;
    points = prim->mPoints[buffer];
    darkerPoints = darker->mPoints[buffer];
    from = prim->mPoints[1 - buffer];
    vertices = prim->mVertices[buffer];
    darkerVertices = darker->mVertices[buffer];
    fromVertices = prim->mVertices[1 - buffer];
    step = self->mSteps;
    for (i = 0; i < kPortions; i++) {
        point = points;
        darkerPoint = darkerPoints;
        vertex = vertices;
        for (k = 0; k < self->mPieces * kPieceWaves; k++) {
            if (fromVertices->a != 0) {
                s32 fade = (frame & self->mFadeMask) == 0;

                vertex[0].a = fromVertices[0].a;
                vertex[0].a -= fade;
                vertex[1].a = fromVertices[1].a;
                vertex[1].a -= fade;
                vertex[2].a = fromVertices[2].a;
                vertex[2].a -= fade;
                vertex[3].a = fromVertices[3].a;
                vertex[3].a -= fade;
                fromVertices += kWaveCorners;
                vertex += kWaveCorners;
                PSVEC4Scale(step, &way, 2.0f);
                MOVE(0);
                MOVE(1);
                MOVE(2);
                MOVE(3);
                darkerPoint += kWaveCorners;
                point += kWaveCorners;
                from += kWaveCorners;
                step += kWaveCorners;
            } else {
                point[3] = point[2] = point[1] = point[0] = from[0];
                darkerPoint[3] = darkerPoint[2] = darkerPoint[1] = darkerPoint[0] = point[0] = from[0];
                point += kWaveCorners;
                darkerPoint += kWaveCorners;
                from += kWaveCorners;
                vertex += kWaveCorners;
                step += kWaveCorners;
                fromVertices += kWaveCorners;
            }
            frame++;
        }
        points += self->mPieces * kPieceCorners;
        darkerPoints += self->mPieces * kPieceCorners;
        vertices += self->mPieces * kPieceCorners;
        darkerVertices += self->mPieces * kPieceCorners;
    }
    memcpy(darker->mVertices[buffer], prim->mVertices[buffer], self->mPieces * (kPortions * kPieceCorners * sizeof(PrimVertex)));
    if (self->mIsScene) {
        self->mTrail[0] = matrix.mRow[3];
    } else if (self->mControlName != 0) {
        PSVEC4Add(&self->mControl->mPosition, &self->mOffset, &self->mTrail[0]);
    } else {
        self->mTrail[0] = self->mPlace;
    }
    self->mFrame++;
    if (SnakeStatus(0x1000, 0) && SnakeStatus(1, 0)) {
        return;
    }
    newer = &self->mTrail[kTrail - 2];
    older = &self->mTrail[kTrail - 1];
    for (j = 0; j < kTrail - 1; j++) {
        PSVEC4Subtract(newer, older, &way);
        *older = *newer;
        if (j % 12 == 0) {
            f32 speed;
            f32 angle;
            f32 size;

            speed = (0.3f + 0.7f * (j / 32.0f)) * (6.0f * VecLength(&way));
            if (speed < 10.0f) {
                angle = 2.0f * 3.1415937f * Random01();

                way.x = sinf(angle);
                way.y = 0.0f;
                way.z = cosf(angle);
                WakeAdd(self, newer, &way, buffer, 0.75f * self->mSpeed + 0.25f * (self->mSpeed * Random01()));
            } else {
                if ((Random() >> 8) & 1) {
                    angle = 2.0f * 3.1415937f * Random01();
                    size = 0.5f * (way.x > way.z ? way.x : way.z);
                    way.x = size * sinf(angle);
                    way.y = 0.0f;
                    way.z = size * cosf(angle);
                }
                WakeAdd(self, newer, &way, buffer, self->mSpeed + speed);
            }
        }
        newer--;
        older--;
    }
}

static void WakeEnd(Wake* self) {
    if (self->mIsScene && self->mName != 0) {
        fn_7F199914(&self->mScene.mListed);
    }
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    self->mDarker = fn_7F1C6BB4(self->mDarker);
    gWakeEverywhere = 0;
    if (--gWakeCount < 0) {
        gWakeCount = 0;
    }
}

#define VERTEX(n, tu, tv, flags)  \
    vertices[n].u = tu;           \
    vertices[n].v = tv;           \
    vertices[n].q = 0x1000;       \
    vertices[n].mFlags = flags;   \
    vertices[n].r = 0x60;         \
    vertices[n].g = 0x60;         \
    vertices[n].b = 0x60;         \
    vertices[n].a = 0

static void WakeMakePrim(Wake* self, Prim* prim, Texture* texture, s32 isDarker) {
    Vec4* points0;
    Vec4* points1;
    PrimVertex* vertices0;
    PrimVertex* vertices1;
    s32 i;

    PrimSetTexture(prim, texture);
    if (isDarker) {
        prim->mPriority = -3000;
        prim->mAlpha = 0x42;
    } else {
        prim->mPriority = 3000;
        prim->mAlpha = 0x48;
    }
    prim->mBuffer = 0;
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    vertices0 = prim->mVertices[0];
    vertices1 = prim->mVertices[1];
    for (i = 0; i < kPortions; i++) {
        Vec4* points = points0;
        PrimVertex* vertices = vertices0;
        s32 k;

        for (k = 0; k < self->mPieces * kPieceWaves; k++) {
            points[0] = lbl_7F493220;
            points[1] = lbl_7F493220;
            points[2] = lbl_7F493220;
            points[3] = lbl_7F493220;
            points += kWaveCorners;
            VERTEX(0, 0, 0, 0x8FFF);
            VERTEX(1, 0x1000, 0, 0x8FFF);
            VERTEX(2, 0, 0x1000, 0xFFF);
            VERTEX(3, 0x1000, 0x1000, 0xFFF);
            vertices += kWaveCorners;
        }
        memcpy(vertices1, vertices0, self->mPieces * (kPieceCorners * sizeof(PrimVertex)));
        memcpy(points1, points0, self->mPieces * (kPieceCorners * sizeof(Vec4)));
        points0 += self->mPieces * kPieceCorners;
        points1 += self->mPieces * kPieceCorners;
        vertices0 += self->mPieces * kPieceCorners;
        vertices1 += self->mPieces * kPieceCorners;
    }
}

static s32 WakeInit(Wake* self) {
    Texture* texture = TextureFind(0xC4C645);
    Prim* prim;

    prim = self->mPrim = PrimNew(0xB0002, self->mPieces * kPortions, kPieceCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    WakeMakePrim(self, prim, texture, 0);
    prim = self->mDarker = PrimNew(0xB0002, self->mPieces * kPortions, kPieceCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    WakeMakePrim(self, prim, texture, 1);
    self->mFrame = 0;
    self->mNext = 0;
    return 0;
}

static s32 WakeInitScript(Wake* self) {
    char* at;

    if (!self->mIsScene) {
        if (ScriptFind('n') != NULL) {
            self->mControlName = ScriptNextNumber();
            self->mControl = ControlFind(self->mControlName);
            if (self->mControl == NULL) {
                return -1;
            }
        } else {
            return -1;
        }
    }
    at = ScriptFind('o');
    if (at != NULL && ScriptVector(at, &self->mOffset) != 0) {
        self->mOffset.x = 0.0f;
        self->mOffset.y = 0.0f;
        self->mOffset.z = 0.0f;
        self->mOffset.w = 0.0f;
    }
    self->mSpeed = ScriptNumber('s', 200);
    self->mMaxSpeed = ScriptNumber('m', 700);
    self->mPieces = ScriptNumber('p', 4);
    self->mFadeMask = ScriptNumber('f', 1);
    self->mSpread = ScriptNumber('t', 1000) / 10000.0f;
    self->mInnerSpread = ScriptNumber('d', 600) / 10000.0f;
    return WakeInit(self);
}

void* NewWake(const Vec4* at, s32 speed, s32 maxSpeed, s32 pieces, s32 mask, s32 spread, s32 innerSpread) {
    Wake* self = ActorNew(6, kActorNoLowMemory, sizeof(Wake), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WakeUpdate, (ActorFunc)WakeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = 0;
        self->mIsScene = 0;
        self->mControlName = 0;
        self->mControl = NULL;
        self->mPlace = *at;
        self->mSpeed = speed;
        self->mMaxSpeed = maxSpeed;
        self->mPieces = pieces;
        self->mFadeMask = mask;
        self->mSpread = spread / 10000.0f;
        self->mInnerSpread = innerSpread / 10000.0f;
        self->mAbove = 500.0f;
        self->mBelow = 600.0f;
        self->mNumber = gWakeCount;
        gWakeCount++;
        if (WakeInit(self) < 0) {
            ActorEnd(self);
            self = NULL;
        }
    }
    return self;
}

void* NewWakeScript(s32 name) {
    Wake* self = ActorNew(6, kActorNoLowMemory, sizeof(Wake), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WakeUpdate, (ActorFunc)WakeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mIsScene = 0;
        self->mAbove = 500.0f;
        self->mBelow = 600.0f;
        self->mNumber = gWakeCount;
        gWakeCount++;
        if (WakeInitScript(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
