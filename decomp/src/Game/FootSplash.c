#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/GrowingRings.h"
#include "Game/SoundPlace.h"
#include "Game/Splash.h"
#include "Game/StageReset.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Somebody walks through water: a splash ("splash08_alp") where one of two parts of each leg comes down, and rings on the water. */

enum { kParts = 4, kPieces = 16, kFrames = 16 };

typedef struct Splash {
    Prim* mPrim;                    /* 0x000 */
    ObjectPart* mPart;              /* 0x004 */
    s32 mIsDown;                    /* 0x008 */
    s32 mTime;                      /* 0x00C  frames that are left */
    Vec4 mPoints[kPieces][4];       /* 0x010 */
    Vec4 mSteps[kPieces][4];        /* 0x410  a frame's */
} Splash;
CHECK_SIZEOF(Splash, 0x810);

typedef struct FootSplash {
    Actor mActor;                   /* 0x0000 */
    u8 x30_[4];
    s32* mIsShown;                  /* 0x0034  or NULL: always */
    Splash mSplashes[kParts];       /* 0x0038 */
    Body* mBody;                    /* 0x2078 */
    Control* mControl;              /* 0x207C  with its BoxWatch: a ControlZones */
    f32 mHeights[kParts];           /* 0x2080  where the parts were */
    f32 mX[kParts];                 /* 0x2090 */
    f32 mZ[kParts];                 /* 0x20A0 */
} FootSplash;
CHECK_SIZEOF(FootSplash, 0x20B0);

extern s32 lbl_8057F420;            /* frames until the next rings */


#define kAbove 70.0f                /* a foot so high above the ground is on it */

/* In which kind of zone it is, -1: none. 0: water. */
static s32 FootSplashGround(Control* control) {
    ControlZones* zones = (ControlZones*)control;
    s32 count = zones->mCount;
    u32* name = zones->mNames;

    if (gSnakeStatus & 0x10000000000000LL) {
        return -1;
    }
    while (--count >= 0) {
        if ((*name & 0xFFFFFF) == 0x839ECC) {
            return 0;
        }
        if ((*name & 0xFFFFFF) == 0x3B4657) {
            return 1;
        }
        if ((*name & 0xFFFFFF) == 0x97CB18) {
            return 2;
        }
        name++;
    }
    return -1;
}

/* Starts a splash at the lowest part that has come down. */
static void FootSplashStart(FootSplash* self) {
    f32 heights[kParts];
    Vec4 corners[4];
    Angles angles;
    Vec4 at;
    s32 i, down, frames;
    f32 lowest;
    Matrix* matrix;
    s32 k;
    Vec4 (*point)[4];
    Vec4 (*step)[4];

    lowest = 0.0f;
    down = -1;
    for (i = 0; i < kParts; i++) {
        heights[i] = self->mSplashes[i].mPart->mMatrix.mRow[3].y - self->mControl->mGround - kAbove;
        if (heights[i] > 0.0f) {
            self->mSplashes[i].mIsDown = 0;
        }
        if (!self->mSplashes[i].mIsDown && lowest > heights[i]) {
            self->mSplashes[i].mIsDown = 1;
            lowest = heights[i];
            down = i;
            if (self->mSplashes[0].mPart != NULL && self->mSplashes[0].mPart != NULL && self->mControl != NULL) {
                if (FootSplashGround(self->mControl) == 0) {
                    at.x = self->mSplashes[0].mPart->mMatrix.mRow[3].x;
                    at.y = self->mSplashes[0].mPart->mMatrix.mRow[3].y;
                    at.z = self->mSplashes[0].mPart->mMatrix.mRow[3].z;
                    SoundPlayAt(0x875, &at, 0);
                }
            }
        }
    }
    if (down != -1) {
        self->mSplashes[down].mIsDown = 1;
        self->mSplashes[down].mTime = kFrames;
        point = self->mSplashes[down].mPoints;
        step = self->mSplashes[down].mSteps;
        matrix = &self->mSplashes[down].mPart->mMatrix;
        angles.x = self->mControl->mRotation.x;
        angles.z = self->mControl->mRotation.z;
        frames = GameStatus(0x10000000) ? 30 : 60;
        for (k = 0; k < kPieces; k++) {
            f32 width, height;

            (*point)[0] = matrix->mRow[3];
            (*point)[1] = matrix->mRow[3];
            (*point)[2] = matrix->mRow[3];
            (*point)[3] = matrix->mRow[3];
            point++;
            width = frames * (0.1f + Random01());
            height = frames * (0.3f + Random01());
            corners[0].x = 0.0f;
            corners[0].y = height;
            corners[0].z = width;
            corners[1].x = frames * (0.25f * Random01() + 0.2f);
            corners[1].y = 0.5f * height;
            corners[1].z = 0.5f * width;
            corners[2].x = -frames * (0.25f * Random01() + 0.2f);
            corners[2].y = 0.5f * height;
            corners[2].z = 0.5f * width;
            corners[3].x = 0.0f;
            corners[3].y = 0.0625f * height;
            corners[3].z = 0.0625f * width;
            angles.y = self->mControl->mRotation.y + (k - 8) * 128;
            TransformMake(&lbl_7F493220, &angles);
            TransformDirections(corners, *step, 4);
            step++;
        }
    }
}

static void FootSplashMove(FootSplash* self) {
    s32 i, buffer, k;
    Vec4* point;
    Vec4* step;
    PrimVertex* vertex;
    u8 alpha;

    for (i = 0; i < kParts; i++) {
        self->mSplashes[i].mPrim->mBuffer ^= 1;
        buffer = self->mSplashes[i].mPrim->mBuffer;
        if (self->mSplashes[i].mTime > 0) {
            point = self->mSplashes[i].mPoints[0];
            self->mSplashes[i].mPrim->mFlags &= ~0x3000;
            step = self->mSplashes[i].mSteps[0];
            alpha = self->mSplashes[i].mTime * 128 / kFrames;
            vertex = self->mSplashes[i].mPrim->mVertices[buffer];
            for (k = 0; k < kPieces; k++) {
                vertex[0].a = alpha;
                vertex[1].a = alpha;
                vertex[2].a = alpha;
                vertex[3].a = alpha;
                vertex += 4;
                PSVEC4Add(&point[0], &step[0], &point[0]);
                step[0].y += kGravity;
                PSVEC4Add(&point[1], &step[1], &point[1]);
                step[1].y += kGravity;
                PSVEC4Add(&point[2], &step[2], &point[2]);
                step[2].y += kGravity;
                PSVEC4Add(&point[3], &step[3], &point[3]);
                step[3].y += kGravity;
                point += 4;
                step += 4;
            }
            self->mSplashes[i].mTime--;
            memcpy(self->mSplashes[i].mPrim->mPoints[buffer], self->mSplashes[i].mPoints, kPieces * 4 * sizeof(Vec4));
        } else {
            self->mSplashes[i].mPrim->mFlags |= 0x3000;
        }
    }
}

static void FootSplashUpdate(FootSplash* self) {
    f32 heights[kParts];
    s32 i, isShown;

    if (self->mControl == NULL || self->mBody == NULL) {
        ActorEnd(self);
        return;
    }
    if (self->mIsShown == NULL) {
        isShown = 1;
    } else if (*self->mIsShown == 0) {
        isShown = 0;
    } else {
        isShown = 1;
    }
    if (lbl_8057F420 > 0) {
        lbl_8057F420--;
    }
    FootSplashMove(self);
    if (((self->mControl->mFound & 2) || !isShown || FootSplashGround(self->mControl) == -1) && !GameStatus(0x10000000)) {
        lbl_80575D5C = 0;
        for (i = 0; i < kParts; i++) {
            self->mSplashes[i].mPrim->mFlags |= 0x3000;
        }
        return;
    }
    for (i = 0; i < kParts; i++) {
        heights[i] = self->mSplashes[i].mPart->mMatrix.mRow[3].y - self->mControl->mGround - kAbove;
        if (self->mHeights[i] - self->mSplashes[i].mPart->mMatrix.mRow[3].y > 0.0
            && ((s32)(self->mX[i] - self->mSplashes[i].mPart->mMatrix.mRow[3].x) != 0.0
                || (s32)(self->mZ[i] - self->mSplashes[i].mPart->mMatrix.mRow[3].z) != 0.0)
            && heights[i] <= 0.0f && !fn_7F03C214(self->mControl, 0x3B5E90) && FootSplashGround(self->mControl) == 0 && lbl_8057F420 == 0) {
            NewGrowingRings(&self->mSplashes[i].mPart->mMatrix, 16, 0.0f, 0x40B0B0B0, 100.0f, 400.0f, 1, 1, 0, 2);
            lbl_8057F420 = 25;
        }
        self->mHeights[i] = self->mSplashes[i].mPart->mMatrix.mRow[3].y;
        self->mX[i] = self->mSplashes[i].mPart->mMatrix.mRow[3].x;
        self->mZ[i] = self->mSplashes[i].mPart->mMatrix.mRow[3].z;
    }
    lbl_80575D5C = 1;
    if (self->mControl->mOnGround & 1) {
        FootSplashStart(self);
    }
}

static void FootSplashEnd(FootSplash* self) {
    s32 i;

    for (i = 0; i < kParts; i++) {
        self->mSplashes[i].mPrim = fn_7F1C6BB4(self->mSplashes[i].mPrim);
    }
}

#define VERTEX(vertex, uu, vv, flags) \
    vertex.u = uu;                    \
    vertex.v = vv;                    \
    vertex.q = 0x1000;                \
    vertex.mFlags = flags;            \
    vertex.r = 0xFF;                  \
    vertex.g = 0xFF;                  \
    vertex.b = 0xFF;                  \
    vertex.a = 0x80

static s32 FootSplashMakePrim(FootSplash* self, Prim* prim, Texture* texture) {
    Vec4* point;
    PrimVertex* vertex;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (i = 0; i < kPieces; i++) {
        point[0] = lbl_7F493220;
        point[1] = lbl_7F493220;
        point[2] = lbl_7F493220;
        point[3] = lbl_7F493220;
        point += 4;
        VERTEX(vertex[0], 0, 0, 0x8FFF);
        VERTEX(vertex[1], 0x1000, 0, 0x8FFF);
        VERTEX(vertex[2], 0, 0x1000, 0xFFF);
        VERTEX(vertex[3], 0x1000, 0x1000, 0xFFF);
        vertex += 4;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPieces * 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPieces * 4 * sizeof(PrimVertex));
    return 1;
}

static s32 sParts[kParts] = {6, 10, 16, 20};

#define MAKE_SPLASH(i)                                                                                              \
    prim = self->mSplashes[i].mPrim = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended | 0x10000, 1, kPieces * 4, 0); \
    if (prim == NULL) {                                                                                             \
        return -1;                                                                                                  \
    }                                                                                                               \
    FootSplashMakePrim(self, prim, texture);                                                                        \
    self->mSplashes[i].mIsDown = 0;                                                                                 \
    self->mSplashes[i].mPart = &body->mObject->mParts[sParts[i]]

static s32 FootSplashInit(FootSplash* self, Body* body, Control* control) {
    Texture* texture;
    Prim* prim;
    s32 i;

    if (control == NULL || body == NULL) {
        ActorEnd(self);
        return -1;
    }
    self->mControl = control;
    self->mBody = body;
    texture = TextureFind(NameHash("splash08_alp"));
    MAKE_SPLASH(0);
    MAKE_SPLASH(1);
    MAKE_SPLASH(2);
    MAKE_SPLASH(3);
    for (i = 0; i < kParts; i++) {
        self->mX[i] = 1.0f;
        self->mHeights[i] = 1.0f;
        self->mZ[i] = 1.0f;
    }
    if (!GameStatus(0x10000000) && (control->mName == 0x9B1527 || control->mName == 0x28DCE6)) {
        void* actor = NewLimbSplash(body->mObject, -1, 200.0f);

        if (actor != NULL) {
            ActorLink(self, actor);
        }
    }
    return 0;
}

void* fn_7F1F6378(Body* body, Control* control) {
    FootSplash* self = ActorNew(6, kActorNoLowMemory, sizeof(FootSplash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FootSplashUpdate, (ActorFunc)FootSplashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mIsShown = NULL;
        if (FootSplashInit(self, body, control) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* The same for somebody who isn't always seen. */
void* fn_7F1F642C(Body* body, Control* control, s32* isShown) {
    FootSplash* self = ActorNew(6, kActorNoLowMemory, sizeof(FootSplash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FootSplashUpdate, (ActorFunc)FootSplashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mIsShown = isShown;
        if (FootSplashInit(self, body, control) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
