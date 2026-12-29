#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Math.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/ClaymoreBlast.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Target.h"
#include "Game/WallBounce.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The splinters of a Claymore: each draws a strip of its last places behind it, which turns to dots as it fades. All of them share one prim. In the
   first frame a box before the Claymore hurts whoever is in it. */

enum { kSplinterPoints = 32 };      /* the prim's for each splinter */

typedef struct Splinter {
    Vec4 mPlace;                    /* 0x00 */
    u8 x10_[8];
    Vec4 mStep;                     /* 0x18 */
    f32 mAlpha;                     /* 0x28  0: it is gone */
    u8 x2c_[8];
    s32 mFirst;                     /* 0x34  its points in the prim: a ring from here */
    s32 mNext;                      /* 0x38  the one to be written now */
    s32 mEnd;                       /* 0x3C  to here */
    u8 x40_[4];
} Splinter;
CHECK_SIZEOF(Splinter, 0x44);

typedef struct ClaymoreSplinters {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Texture* mTexture;              /* 0x034 */
    u8 x38_[4];
    Matrix mMatrix;                 /* 0x03C */
    Vec4 mAt;                       /* 0x07C  in the matrix */
    Vec4 mWay;                      /* 0x08C */
    u8 x9c_[4];
    Target mTarget;                 /* 0x0A0 */
    TargetDamage mDamage;           /* 0x160 */
    u8 x180_[0x10];
    Vec4 mSize;                     /* 0x190  the target's */
    Vec4 mMiddle;                   /* 0x1A0  and where it is in the matrix */
    s32 x1b0_;                      /* 0x1B0 */
    s32 mAlpha;                     /* 0x1B4 */
    s32 mCount;                     /* 0x1B8 */
    s32 mTime;                      /* 0x1BC */
    s32 x1c0_;                      /* 0x1C0 */
    s32 mTargetTime;                /* 0x1C4  the target is there until this is below 0 */
    u64 mKind;                      /* 0x1C8 */
    Splinter* mSplinters;           /* 0x1D0 */
    void (*mUpdate)(struct ClaymoreSplinters* self);        /* 0x1D4 */
    u8 x1d8_[8];
} ClaymoreSplinters;
CHECK_SIZEOF(ClaymoreSplinters, 0x1E0);

static Vec4 sBehind = {-1800.0f, 0.0f, 800.0f, 1.0f};
static Vec4 sFloorBounce = {1.0f, -0.5f, 1.0f, 1.0f};
static Vec4 sWallBounce = {0.5f, 0.4f, 0.5f, 1.0f};

/* Whoever stands behind a wall isn't hurt. */
static void ClaymoreHits(Target* attack, Target* target, void* data) {
    Vec4 middle;

    TargetMiddle(&middle, target);
    if (fn_7F10B744(MapsGrounds(attack->mMap), &attack->mPosition, &middle, 0x8F, 0x40, 0x40) && target->mName != 0xD92D1B) {
        TargetForgetKind(attack, target);
    }
}

#define SET_BOX(length)                                                                     \
    self->mSize.x = length;                                                                 \
    self->mSize.y = 600.0f;                                                                 \
    self->mSize.z = 800.0f;                                                                 \
    self->mMiddle.x = self->mSize.x > 0.0f ? -self->mSize.x - 300.0f : self->mSize.x - 300.0f;  \
    self->mMiddle.y = 0.0f;                                                                 \
    self->mMiddle.z = 800.0f

/* The box reaches as far as the first wall. */
static void ClaymoreMakeTarget(ClaymoreSplinters* self, s32 force, f32 size) {
    Matrix far;
    Vec4 v;
    Vec4 wall;
    Target* target = &self->mTarget;
    TargetDamage* damage = &self->mDamage;

    v.x = -1000.0f;
    v.y = 0.0f;
    v.z = 0.0f;
    TransformSet(&self->mMatrix);
    TransformMove(&sBehind);
    TransformMove(&v);
    TransformGet2(&far);
    switch (fn_7F10B744(MapsGrounds(gCurrentMap), &self->mMatrix.mRow[3], &far.mRow[3], 0xF, 0x2004, 0)) {
    case 1:
        fn_7F10B7C4(&wall);
        PSVEC4Subtract(&wall, &self->mMatrix.mRow[3], &v);
        PSVEC4Scale(&v, &v, 0.5f);
        v.x = AbsF(v.x);
        v.y = AbsF(v.y);
        v.z = AbsF(v.z);
        self->mSize.x = SqrtAbs(PSVECDotProduct(&v, &v));
        SET_BOX(self->mSize.x < 1.0f ? 1.0f : self->mSize.x);
        break;
    default:
        SET_BOX(1000.0f);
        break;
    }
    TargetInit(target, kTargetAttacks | kTargetTurned | 1, gTextureSet, 3, &self->mSize, &lbl_7F493220);
    TargetSetKind(target, self->mKind | 0x100);
    PSVEC4Scale(&self->mSplinters->mStep, &v, 1.0f / 32.0f);
    TargetSetDamage(target, damage, 0, 0xFF, 0, force, &v);
    TargetAdd(target);
    TargetSetFunc(target, ClaymoreHits, self);
    self->mTargetTime = 0;
}

/* The points lie by turns on both sides of the picture, which has four parts of a tenth of 2.5 each. */
static void SplinterSetPicture(ClaymoreSplinters* self, PrimVertex* vertices1, PrimVertex* vertices2, s32 n, s32 index) {
    f32 u, v;
    s32 part;

    u = n % 2;
    u = 4096.0f * u;
    vertices1[n].u = u;
    vertices2[n].u = u;
    v = ((f32)n - (f32)self->mSplinters[index].mFirst) / ((f32)self->mSplinters[index].mEnd - (f32)self->mSplinters[index].mFirst);
    part = 10.0f * v;
    part %= 4;
    v = 4096.0f * (2.5f * part / 10.0f);
    vertices1[n].v = v;
    vertices2[n].v = v;
}

static void SplinterFade(ClaymoreSplinters* self, s32 index) {
    s32 buffer;
    PrimVertex* vertices1;
    PrimVertex* vertices2;
    f32 all, alpha, now;
    s32 gone, i, n;

    buffer = self->mPrim->mBuffer;
    vertices1 = self->mPrim->mVertices[buffer];
    vertices2 = self->mPrim->mVertices[1 - buffer];
    self->mSplinters[index].mAlpha -= self->mSplinters[index].mAlpha / 10.0f;
    now = self->mSplinters[index].mAlpha;
    if (now < 2.0f) {
        now = 0.0f;
        self->mSplinters[index].mAlpha = now;
    }
    alpha = now;
    all = now;
    gone = 0;
    n = self->mSplinters[index].mNext;
    for (i = 0; i < self->mSplinters[index].mEnd - self->mSplinters[index].mFirst; i++) {
        vertices1[n].a = alpha;
        vertices2[n].a = alpha;
        n = n + 1 >= self->mSplinters[index].mEnd ? self->mSplinters[index].mFirst : n + 1;
        if (gone == 0) {
            alpha *= 0.5f;
        }
        if (gone > 1) {
            alpha = all;
            gone = 0;
        }
        if (i % 3 == 0) {
            alpha = 0.0f;
        }
        if (alpha <= 0.0f) {
            gone++;
        }
    }
}

static void SplintersMove(ClaymoreSplinters* self) {
    Matrix at;
    s32 buffer;
    Vec4 moved;
    Vec4 pull;
    Angles turn;
    Vec4* points1;
    Vec4* points2;
    PrimVertex* vertices1;
    PrimVertex* vertices2;
    s32 gone, i;
    s32 n;

    self->mPrim->mFlags &= ~0x3000;
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    points1 = self->mPrim->mPoints[buffer];
    points2 = self->mPrim->mPoints[1 - buffer];
    vertices1 = self->mPrim->mVertices[buffer];
    vertices2 = self->mPrim->mVertices[1 - buffer];
    gone = 0;
    for (i = 0; i < self->mCount; i++) {
        if (self->mSplinters[i].mAlpha <= 0.0f) {
            gone++;
            continue;
        }
        pull = lbl_7F493220;
        pull.z = kGravity;
        TransformSet(&self->mMatrix);
        TransformDirections(&pull, &pull, 1);
        PSVEC4Add(&self->mSplinters[i].mStep, &pull, &self->mSplinters[i].mStep);
        n = self->mSplinters[i].mNext;
        if (n >= self->mSplinters[i].mEnd) {
            turn.x = 0;
            turn.y = (n % 2 == 0 ? -1 : 1) * 64;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&self->mSplinters[i].mStep, &moved, 1);
            n = self->mSplinters[i].mFirst;
            points1[n] = points1[self->mSplinters[i].mEnd - 3];
            points1[n + 1] = points1[self->mSplinters[i].mEnd - 2];
            points1[n + 2] = self->mSplinters[i].mPlace;
            points2[n] = points1[self->mSplinters[i].mEnd - 3];
            points2[n + 1] = points1[self->mSplinters[i].mEnd - 2];
            points2[n + 2] = self->mSplinters[i].mPlace;
            vertices1[n].mFlags = 0x8FFF;
            vertices1[n + 1].mFlags = 0x8FFF;
            vertices1[n + 2].mFlags = 0xFFF;
            vertices1[n + 3].mFlags = 0x8FFF;
            vertices1[n + 4].mFlags = 0x8FFF;
            vertices2[n].mFlags = 0x8FFF;
            vertices2[n + 1].mFlags = 0x8FFF;
            vertices2[n + 2].mFlags = 0xFFF;
            vertices2[n + 3].mFlags = 0x8FFF;
            vertices2[n + 4].mFlags = 0x8FFF;
            SplinterSetPicture(self, vertices1, vertices2, n, i);
            SplinterSetPicture(self, vertices1, vertices2, n + 1, i);
            SplinterSetPicture(self, vertices1, vertices2, n + 2, i);
            self->mSplinters[i].mNext = self->mSplinters[i].mFirst + 3;
        } else {
            turn.x = 0;
            turn.y = (n % 2 == 0 ? -1 : 1) * 64;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&self->mSplinters[i].mStep, &moved, 1);
            points1[n] = self->mSplinters[i].mPlace;
            points2[n] = self->mSplinters[i].mPlace;
            SplinterSetPicture(self, vertices1, vertices2, n, i);
            if (n > self->mSplinters[i].mFirst + 1) {
                vertices1[n].mFlags = 0xFFF;
                vertices2[n].mFlags = 0xFFF;
                if (n < self->mSplinters[i].mEnd) {
                    vertices1[n + 1].mFlags = 0x8FFF;
                    vertices1[n + 2].mFlags = 0x8FFF;
                    vertices1[n + 3].mFlags = 0x8FFF;
                    vertices2[n + 1].mFlags = 0x8FFF;
                    vertices2[n + 2].mFlags = 0x8FFF;
                    vertices2[n + 3].mFlags = 0x8FFF;
                }
            }
            self->mSplinters[i].mNext++;
        }
        WallBounce(&self->mSplinters[i].mPlace, &self->mSplinters[i].mPlace, &moved, MapsGrounds(gCurrentMap), 0.2f, 64.0f,
                   &sFloorBounce, &sWallBounce);
        SplinterFade(self, i);
        self->mSplinters[i].mStep = moved;
    }
    if (self->mTargetTime >= 0) {
        TransformSet(&self->mMatrix);
        TransformMove(&self->mMiddle);
        TransformGet2(&at);
        TargetSetMatrix(&self->mTarget, &at, gAllMaps);
        TargetAdd(&self->mTarget);
        self->mTargetTime--;
    }
    self->mTime++;
    if (gone >= self->mCount) {
        ActorEnd(self);
    }
}

static void ClaymoreSplintersUpdate(ClaymoreSplinters* self) {
    self->mUpdate(self);
}

static void ClaymoreSplintersEnd(ClaymoreSplinters* self) {
    if (self->mSplinters != NULL) {
        MemoryFreeLater(self->mSplinters);
    }
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    TargetEnd(&self->mTarget);
}

enum { kChunk = 256 };              /* points or vertices at a time */

static s32 SplintersMake(ClaymoreSplinters* self, Prim* prim, Texture* texture) {
    s32 next;
    s32 k;
    Vec4 way;
    s32 chunks, count, size, i, points;
    Angles turn;
    Matrix at;

    PrimUseTexture(self->mPrim, gTextureSet);
    TransformSet(&self->mMatrix);
    TransformMove(&self->mAt);
    TransformGet2(&at);
    count = self->mCount;
    self->mTime = 0;
    self->x1c0_ = 0;
    size = count * sizeof(Splinter);
    self->mSplinters = GV_AllocMemory(size);
    if (self->mSplinters == NULL) {
        return -1;
    }
    MemClear(self->mSplinters, size);
    for (i = 0; i < count; i++) {
        turn.z = 256.0f * RandomBothWays();
        turn.y = 256.0f * Random01();
        turn.x = 0;
        TransformMake(&lbl_7F493220, &turn);
        TransformDirections(&self->mWay, &way, 1);
        TransformSet(&self->mMatrix);
        TransformDirections(&way, &self->mSplinters[i].mStep, 1);
        PSVEC4Scale(&self->mWay, &self->mWay, 0.9f);
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    next = 0;
    prim->mPriority = 1000;
    TransformSet(&self->mMatrix);
    TransformMove(&self->mAt);
    TransformGet2(&self->mMatrix);
    for (i = 0; i < count; i++) {
        Splinter* splinter;
        s32 length;

        self->mSplinters[i].mPlace = self->mMatrix.mRow[3];
        self->mSplinters[i].mPlace.x += 100.0f * RandomBothWays();
        self->mSplinters[i].mPlace.y += 100.0f * RandomBothWays();
        self->mSplinters[i].mPlace.z += 100.0f * RandomBothWays();
        self->mSplinters[i].mFirst = next;
        self->mSplinters[i].mNext = self->mSplinters[i].mFirst;
        splinter = &self->mSplinters[i];
        length = (u32)Random() % 12 + 16;
        splinter->mEnd = splinter->mFirst + length;
        next = self->mSplinters[i].mEnd + 4;
        self->mSplinters[i].mAlpha = 16.0f + self->mAlpha;
    }
    points = self->mCount * kSplinterPoints;
    chunks = (u32)points / kChunk;
    {
        s32 many, made;
        s32 chunk;
        Vec4* point = prim->mPoints[0];
        s32 n;
        Vec4* from;
        Vec4* to;

        many = chunks != 0 ? chunks : 1;
        to = prim->mPoints[1];
        from = prim->mPoints[0];
        n = 0;
        for (chunk = 0; chunk < many; chunk++) {
            for (k = 0; k < kChunk; k++) {
                *point = lbl_7F493220;
                if (n < points - 1) {
                    n++;
                } else {
                    point++;
                    n++;
                    break;
                }
                point++;
            }
            made = (u8)(n - 1) + 1;
            memcpy(to, from, made * sizeof(Vec4));
            from += made;
            to += made;
            n = 0;
        }
    }
    {
        PrimVertex* from;
        s32 chunk;
        PrimVertex* vertex = prim->mVertices[0];
        PrimVertex* to;
        s32 n, many, made;

        many = chunks != 0 ? chunks : 1;
        from = prim->mVertices[0];
        to = prim->mVertices[1];
        n = 0;
        for (chunk = 0; chunk < many; chunk++) {
            for (k = 0; k < kChunk; k++) {
                vertex->r = 0x80;
                vertex->g = 0x80;
                vertex->b = 0x80;
                vertex->a = 0x80;
                vertex->u = 0;
                vertex->v = 0;
                vertex->q = 0x1000;
                vertex->mFlags = 0x8FFF;
                if (n < points - 1) {
                    n++;
                } else {
                    vertex++;
                    n++;
                    break;
                }
                vertex++;
            }
            made = (u8)(n - 1) + 1;
            memcpy(to, from, made * sizeof(PrimVertex));
            from += made;
            to += made;
            n = 0;
        }
    }
    ClaymoreMakeTarget(self, 20, 500.0f);
    return 1;
}

static s32 ClaymoreSplintersInit(ClaymoreSplinters* self) {
    Prim* prim;
    Texture* texture;

    texture = self->mTexture = TextureFind(0xCA773D);
    prim = self->mPrim = PrimNew(0x4B0002, self->mCount, kSplinterPoints, 0);
    if (prim == NULL) {
        self->mSplinters = NULL;
        return -1;
    }
    if (SplintersMake(self, prim, texture) < 0) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    return 0;
}

void* fn_7F258B70(s32 count, Matrix* from, Vec4* at, Vec4* way, s32 r7, f32 alpha, u64 kind) {
    ClaymoreSplinters* self;

    if (count <= 0) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(ClaymoreSplinters), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ClaymoreSplintersUpdate, (ActorFunc)ClaymoreSplintersEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *from;
        self->mAt = *at;
        self->mWay = *way;
        self->mCount = count;
        self->x1b0_ = r7;
        self->mAlpha = alpha;
        self->mKind = kind;
        self->mUpdate = SplintersMove;
        if (ClaymoreSplintersInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
