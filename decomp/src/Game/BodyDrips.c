#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Scratchpad.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/RisingBubbles.h"
#include "Game/Ripples.h"
#include "Game/Situation.h"
#include "Game/SnakeActor.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/WaterSplash.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Drops where a figure's skin goes through the water's surface: a simple model with the same parts says where its skin is. Each point that
   was on the other side in the last frame throws up to four drops; what falls back makes ripples, and under water it leaves bubbles. */

enum {
    kParts = 21,
    kDrops = 128,                   /* one part's worth of them: one frame's. As many frames as the figure has parts are kept */
    kPoints = 0x400,                /* of a part, at most */
    kPartHead = 12, kPartFoot = 16  /* guesses */
};

/* The model, resource 'c' */
typedef struct DripPart {
    s32 mPointCount;                /* 0x00 */
    u8 x04_[4];
    Vec4* mPoints;                  /* 0x08 */
    u8 x0c_[4];
    s32 mNormalCount;               /* 0x10 */
    u8 x14_[4];
    Vec4* mNormals;                 /* 0x18  256 is 1, until it is used */
    u8 x1c_[0x1C];
} DripPart;
CHECK_SIZEOF(DripPart, 0x38);

typedef struct DripModel {
    u8 x00_[0x10];
    DripPart mParts[1];             /* 0x10 */
} DripModel;

/* Who it is for: the control and the body behind it, as in Game/SnakeActor.h. */
typedef struct DripOwner {
    Control mControl;               /* 0x000 */
    u8 xe0_[0xB0];
    Body mBody;                     /* 0x190 */
} DripOwner;
CHECK_OFFSETOF(DripOwner, mBody, 0x190);

typedef struct BodyDrips {
    Actor mActor;                   /* 0x0000 */
    s32 mHides;                     /* 0x0030  1: these figures' drops aren't seen while a status is on */
    s32 mName;                      /* 0x0034 */
    s32 mScript;                    /* 0x0038 */
    DripOwner* mOwner;              /* 0x003C */
    Object* mObject;                /* 0x0040 */
    u8 x44_[0x18];
    Vec4 mSteps[kParts][kDrops];    /* 0x005C  w 0: this drop is gone */
    Prim* mPrim;                    /* 0xA85C */
    s32 mFrame;                     /* 0xA860 */
    s32 mNext;                      /* 0xA864  whose drops go next */
    u32 mOwnerName;                 /* 0xA868 */
    s32 mCount;                     /* 0xA86C  parts */
    s32 mPointCounts[kParts];       /* 0xA870 */
    Matrix mBefore[kParts];         /* 0xA8C4 */
    Matrix* mMatrices[kParts];      /* 0xAE04 */
    Vec4* mPoints[kParts];          /* 0xAE58 */
    Vec4* mNormals[kParts];         /* 0xAEAC */
    f32 mRadius[kParts];            /* 0xAF00 */
    s32 mAlive[kParts];             /* 0xAF54  2: has drops. Counts down when it has none, so that both buffers get to know */
} BodyDrips;
CHECK_OFFSETOF(BodyDrips, mPrim, 0xA85C);
CHECK_OFFSETOF(BodyDrips, mAlive, 0xAF54);
CHECK_SIZEOF(BodyDrips, 0xAFA8);

static s32 sSoundWait;              /* 8057EF50 */

/* A drop from a point that moved from "from" to "at" through the surface. 0: it moved too little. */
static s32 DripStart(Vec4* at, Vec4* from, Vec4* normal, Vec4* place, Vec4* step) {
    Vec4 way;
    f32 most, part, rest;

    PSVEC4Subtract(at, from, &way);
    way.y = way.y > 0.0f ? way.y : -way.y;
    most = AbsF(way.x) > way.y ? AbsF(way.x) : way.y;
    most = AbsF(way.z) > most ? AbsF(way.z) : most;
    if (most < 5.0f) {
        return 0;
    }
    place->x = at->x + 40.0f * RandomBothWays();
    place->y = lbl_80556DEC;
    place->z = at->z + 40.0f * RandomBothWays();
    part = 0.3f + 0.2f * Random01();
    rest = (0.5f - part) * most;
    step->x = way.x * part + normal->x * rest;
    step->y = 5.0f + way.y * Random01();
    step->z = way.z * part + normal->z * rest;
    step->w = 1.0f;
    if (most > 80.0f) {
        step->y *= 0.5f;
    }
    return 1;
}

static void BodyDripsUpdate(BodyDrips* self) {
    s32 i;
    Vec4* newStep;
    Vec4 way;
    Vec4* newPoint;
    s32 k;
    s32 row;
    Matrix* matrix;
    s32 next;
    Vec4* at;
    s32 j;
    s32 pointsLeft;
    s32 count;
    Vec4* point;
    Vec4* points;
    Vec4* step;
    s32 left;
    Vec4* before;
    f32 footY;
    PrimSprite* sprite;
    Prim* prim;
    f32* radius;
    Vec4* normal;
    Vec foot;
    Vec head;
    Vec4* from;
    s32* pointCount;
    Vec4** partPoints;
    s32 buffer;
    Vec4** normals;
    f32 headY;
    Matrix** now;
    s32* alive;
    Matrix* last;

    self->mFrame++;
    prim = self->mPrim;
    if (sSoundWait > 0) {
        sSoundWait--;
    }
    if (self->mObject == NULL) {
        ActorEnd(self);
        prim->mHidden |= 0x3000;
        return;
    }
    self->mOwner = (DripOwner*)ControlFind(self->mOwnerName);
    if (self->mOwner == NULL) {
        ActorEnd(self);
        prim->mHidden |= 0x3000;
        return;
    }
    prim->mHidden &= ~0x3000;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    points = prim->mPoints[buffer];
    before = prim->mPoints[1 - buffer];
    sprite = prim->mVertices[buffer];
    step = self->mSteps[0];
    alive = self->mAlive;
    for (i = 0; i < self->mCount; i++) {
        if (*alive > 0) {
            memcpy(points, before, sizeof(Vec4) * kDrops);
            point = points;
            count = 0;
            for (k = 0; k < kDrops; k++) {
                if (0.0f != step->w) {
                    count++;
                    point->x += step->x;
                    point->y += step->y;
                    point->z += step->z;
                    if (point->y < lbl_80556DEC) {
                        step->w = 0.0f;
                        point->y = lbl_80556DEC;
                        if (step->y < -20.0f && (count & 3) == 2) {
                            RippleAdd(point);
                        }
                    } else {
                        step->w = 1.0f;
                        step->y += kGravity;
                        sprite->mWidth = sprite->mHeight = ((u32)Random() >> 8) % 6 + 4;
                    }
                } else {
                    sprite->mWidth = sprite->mHeight = 0;
                }
                point++;
                step++;
                sprite++;
            }
            if (count == 0) {
                (*alive)--;
            } else {
                *alive = 2;
            }
        } else {
            step += kDrops;
            sprite += kDrops;
        }
        points += kDrops;
        before += kDrops;
        alive++;
    }

    next = self->mNext;
    alive = self->mAlive;
    newPoint = prim->mPoints[buffer];
    newStep = self->mSteps[0];
    alive += next;
    newPoint += next * kDrops;
    newStep += next * kDrops;
    left = kDrops;
    self->mNext++;
    if (self->mNext >= self->mCount) {
        self->mNext = 0;
    }
    radius = self->mRadius;
    pointCount = self->mPointCounts;
    now = self->mMatrices;
    last = self->mBefore;
    partPoints = self->mPoints;
    normals = self->mNormals;
    for (row = self->mCount; --row >= 0; radius++, pointCount++, now++, last++, partPoints++, normals++) {
        matrix = *now;

        if (last->mRow[3].y + *radius > lbl_80556DEC && matrix->mRow[3].y - *radius < lbl_80556DEC
            || last->mRow[3].y - *radius < lbl_80556DEC && matrix->mRow[3].y + *radius > lbl_80556DEC) {
            memcpy(gScratchpad, *partPoints, *pointCount * sizeof(Vec4));
            TransformSet(last);
            TransformPoints((Vec4*)gScratchpad, (Vec4*)&gScratchpad[0x2000], *pointCount);
            TransformSet(*now);
            TransformPoints((Vec4*)gScratchpad, (Vec4*)gScratchpad, *pointCount);
            normal = *normals;
            at = (Vec4*)gScratchpad;
            pointsLeft = *pointCount;
            from = (Vec4*)&gScratchpad[0x2000];
            for (; --pointsLeft >= 0; at++, from++, normal++) {
                if (at->y <= lbl_80556DEC && from->y > lbl_80556DEC || at->y > lbl_80556DEC && from->y <= lbl_80556DEC) {
                    if (left >= 4) {
                        left -= 4;
                        for (j = 0; j < 4; j++) {
                            if (DripStart(at, from, normal, newPoint, newStep)) {
                                if (j == 0) {
                                    MatrixPlaceCopy(&lbl_80580B64->mBody.mObject->mParts[kPartFoot].mMatrix, (Vec4*)&foot);
                                    MatrixPlaceCopy(&lbl_80580B64->mBody.mObject->mParts[kPartHead].mMatrix, (Vec4*)&head);
                                    footY = foot.y;
                                    headY = head.y;
                                    if (footY <= lbl_80556DEC && headY >= lbl_80556DEC) {
                                        if (sSoundWait == 0) {
                                            SoundPlayAt(0x5A8, &gSnakePosition, 1);
                                            sSoundWait = 12;
                                        }
                                        if (GameStatus(0x10000000)) {
                                            PSVEC4Scale(newStep, &way, 0.5f);
                                            SplashDropAt(newPoint, &way);
                                        }
                                        if (at->y <= lbl_80556DEC && (pointsLeft + self->mFrame) % 16 == 0) {
                                            PSVEC4Subtract(at, from, &way);
                                            if (VecLength(&way) > 50.0f) {
                                                NewRisingBubbles(at, &way, 64, 0, NULL);
                                            }
                                        }
                                    }
                                }
                                if (footY <= lbl_80556DEC && headY >= lbl_80556DEC) {
                                    *alive = 2;
                                }
                                newPoint++;
                                newStep++;
                            }
                        }
                    }
                }
            }
        }
        *last = **now;
    }
    if (self->mHides == 1 && SnakeStatus(3, 0)) {
        prim->mHidden |= 0x3000;
    }
}

static void BodyDripsEnd(BodyDrips* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void BodyDripsMakePrim(BodyDrips* self, Prim* prim, Texture* texture) {
    PrimSprite* sprites0;
    PrimSprite* sprites1;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    sprites0 = prim->mVertices[0];
    sprites1 = prim->mVertices[1];
    for (i = 0; i < self->mCount * 4; i++) {
        for (k = 0; k < kDrops / 4; k++) {
            sprites0->u0 = 0;
            sprites1->u0 = 0;
            sprites0->v0 = 0;
            sprites1->v0 = 0;
            sprites0->u1 = 0x1000;
            sprites1->u1 = 0x1000;
            sprites0->v1 = 0x1000;
            sprites1->v1 = 0x1000;
            sprites0->mWidth = 0;
            sprites1->mWidth = 0;
            sprites0->mHeight = 0;
            sprites1->mHeight = 0;
            sprites0->r = 0x40;
            sprites1->r = 0x40;
            sprites0->g = 0x40;
            sprites1->g = 0x40;
            sprites0->b = 0x40;
            sprites1->b = 0x40;
            sprites0->a = 0x40;
            sprites1->a = 0x40;
            sprites0++;
            sprites1++;
        }
    }
    MemClear(prim->mPoints[0], self->mCount * (sizeof(Vec4) * kDrops));
    MemClear(prim->mPoints[1], self->mCount * (sizeof(Vec4) * kDrops));
}

static s32 BodyDripsInit(BodyDrips* self) {
    DripModel* model;
    Prim* prim;
    Texture* texture;
    Body* body;
    s32 i, k;

    if (ScriptFind('n') != NULL) {
        self->mOwnerName = ScriptNextNumber();
        self->mOwner = (DripOwner*)ControlFind(self->mOwnerName);
        if (self->mOwner != NULL) {
            body = &self->mOwner->mBody;
            if (body == NULL) {
                return -1;
            }
            self->mObject = body->mObject;
        } else {
            return -1;
        }
    } else {
        return -1;
    }
    if (self->mOwnerName == 0x9B1527 || self->mOwnerName == 0x28DCE6 || self->mOwnerName == 0xF6D542) {
        self->mHides = 1;
    } else {
        self->mHides = 0;
    }
    if (ScriptFind('c') != NULL) {
        model = ResourceGet(ResourceId(ScriptNextNumber(), 'c'));
    } else {
        return -1;
    }
    self->mFrame = 0;
    self->mNext = 0;
    self->mCount = self->mObject->mPartCount < kParts ? self->mObject->mPartCount : kParts;
    prim = self->mPrim = PrimNew(0xA0004, self->mCount * 4, kDrops / 4, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x36D73B);
    BodyDripsMakePrim(self, prim, texture);
    self->mPrim->mHidden |= 0x3000;
    for (i = self->mCount; --i >= 0;) {
        Vec4* normal;
        Vec4* point;
        f32 radius;

        self->mPointCounts[i] = model->mParts[i].mPointCount;
        if (self->mPointCounts[i] > kPoints) {
            self->mPointCounts[i] = kPoints;
        }
        self->mPoints[i] = model->mParts[i].mPoints;
        self->mNormals[i] = model->mParts[i].mNormals;
        normal = self->mNormals[i];
        for (k = 0; k < model->mParts[i].mNormalCount; k++) {
            normal->x *= 1.0f / 256.0f;
            normal->y *= 1.0f / 256.0f;
            normal->z *= 1.0f / 256.0f;
            normal++;
        }
        self->mMatrices[i] = &self->mObject->mParts[i].mMatrix;
        memcpy(gScratchpad, self->mPoints[i], self->mPointCounts[i] * sizeof(Vec4));
        k = self->mPointCounts[i];
        point = (Vec4*)gScratchpad;
        radius = 0.0f;
        for (; --k >= 0; point++) {
            point->x = AbsF(point->x);
            point->y = AbsF(point->y);
            point->z = AbsF(point->z);
            point->w = point->x > point->y ? point->x : point->y;
            point->w = point->w > point->z ? point->w : point->z;
            radius = radius > point->w ? radius : point->w;
        }
        self->mRadius[i] = radius;
    }
    for (i = 0; i < kParts; i++) {
        self->mAlive[i] = 0;
    }
    return 0;
}

void* NewBodyDrips(s32 name, s32 script) {
    BodyDrips* self = ActorNew(8, kActorNoLowMemory, sizeof(BodyDrips), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BodyDripsUpdate, (ActorFunc)BodyDripsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mScript = script;
        if (BodyDripsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
