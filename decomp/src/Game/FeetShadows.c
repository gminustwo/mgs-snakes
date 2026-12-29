#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Object.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/FeetShadows.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Runtime/String.h"

/* Shadows of a body's two feet, drawn as four-cornered pictures that lie away from the light. */

#define PI 3.1415927f
#define ABS(x) ((x) >= 0.0f ? (x) : -(x))

enum { kFeet = 2, kSpots = 4, kCorners = 4 };
enum { kLeftFoot = 15, kLeftToes = 16, kRightFoot = 19, kRightToes = 20 };      /* parts of a body; which side is a guess */

/* One for a frame: whoever wants a shadow adds it. */
typedef struct ShadowSpot {
    u8 mIsUsed;                     /* 0x00 */
    Vec4 mPlace;                    /* 0x04 */
    f32 mTurn;                      /* 0x14  radians */
    u8 mAlpha;                      /* 0x18 */
    Vec4 mCorners[kCorners];        /* 0x1C  w isn't set */
} ShadowSpot;
CHECK_SIZEOF(ShadowSpot, 0x5C);

typedef struct FeetShadows {
    Actor mActor;                   /* 0x000 */
    Phases mPhases;                 /* 0x030  0: off, 1: on */
    Body* mBody;                    /* 0x044 */
    f32 mHeight;                    /* 0x048  the ground's */
    f32 mNear;                      /* 0x04C  widths */
    f32 mFar;                       /* 0x050 */
    f32 mLength;                    /* 0x054 */
    f32 mReach;                     /* 0x058 */
    u8 r, g, b, a;                  /* 0x05C */
    Texture* mTexture;              /* 0x060 */
    Prim* mPrim;                    /* 0x064 */
    ShadowSpot mSpots[kSpots];      /* 0x068 */
} FeetShadows;
CHECK_SIZEOF(FeetShadows, 0x1D8);

static u8 FeetShadowsRun(FeetShadows* self);
static void FeetShadowsBegin(void* data);
static u8 FeetShadowsFrame(void* data);
static void FeetShadowsDraw(FeetShadows* self);
static u8 FeetShadowsAdd(FeetShadows* self, Vec4* place, f32 turn, u8 alpha);

static PhaseFuncs sPhases[2] = {{NULL, NULL}, {FeetShadowsBegin, FeetShadowsFrame}};

static void FeetShadowsUpdate(FeetShadows* self) {
    if (!FeetShadowsRun(self)) {
        ActorEnd(self);
    }
}

static void FeetShadowsEnd(FeetShadows* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static u8 FeetShadowsRun(FeetShadows* self) {
    PhasesRun(&self->mPhases);
    FeetShadowsDraw(self);
    return 1;
}

static void FeetShadowsShow(FeetShadows* self) {
    self->mPrim->mFlags &= ~0x3000;
    PhasesBegin(&self->mPhases, 1);
}

static void FeetShadowsHide(FeetShadows* self) {
    self->mPrim->mFlags |= 0x3000;
    PhasesBegin(&self->mPhases, 0);
}

static void FeetShadowsSet(FeetShadows* self, s32 height, s32 near, s32 far, s32 length, s32 reach) {
    self->mHeight = height;
    self->mNear = near;
    self->mFar = far;
    self->mLength = length;
    self->mReach = reach;
}

static u8 FeetShadowsMakePrim(FeetShadows* self) {
    PrimVertex* vertex;
    s32 i;

    self->mPrim = PrimNew(0xB0002, kSpots, kCorners, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    self->mTexture = TextureFind(0x133522);
    self->mPrim->mPriority = 0;
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = BlendMode(0);
    vertex = self->mPrim->mVertices[0];
    memset(self->mPrim->mPoints[0], 0, kSpots * kCorners * sizeof(Vec4));
    memset(self->mPrim->mPoints[1], 0, kSpots * kCorners * sizeof(Vec4));
    for (i = 0; i < kSpots * kCorners; i++) {
        vertex->u = 0;
        vertex->v = 0;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex++;
    }
    self->mPrim->mFlags |= 0x3000;
    return 1;
}

static void FeetShadowsBegin(void* data) {
}

static u8 FeetShadowsFrame(void* data) {
    FeetShadows* self = data;
    Vec4 feet[kFeet];
    Vec4 place;
    Vec way;
    Object* object;
    f32 yaw;
    s32 i;

    object = self->mBody->mObject;
    feet[0].x = (object->mParts[kLeftFoot].mMatrix.mRow[3].x + object->mParts[kLeftToes].mMatrix.mRow[3].x) / 2.0f;
    feet[0].y = (object->mParts[kLeftFoot].mMatrix.mRow[3].y + object->mParts[kLeftToes].mMatrix.mRow[3].y) / 2.0f;
    feet[0].z = (object->mParts[kLeftFoot].mMatrix.mRow[3].z + object->mParts[kLeftToes].mMatrix.mRow[3].z) / 2.0f;
    feet[1].x = (object->mParts[kRightFoot].mMatrix.mRow[3].x + object->mParts[kRightToes].mMatrix.mRow[3].x) / 2.0f;
    feet[1].y = (object->mParts[kRightFoot].mMatrix.mRow[3].y + object->mParts[kRightToes].mMatrix.mRow[3].y) / 2.0f;
    feet[1].z = (object->mParts[kRightFoot].mMatrix.mRow[3].z + object->mParts[kRightToes].mMatrix.mRow[3].z) / 2.0f;
    LightGetBallDirection(&way);
    yaw = Atan2F(way.x, way.z);
    for (i = 0; i < kFeet; i++) {
        f32 above;
        u8 alpha;

        above = feet[i].y - self->mHeight;
        above = ABS(above);
        if (above < self->mReach) {
            alpha = 255.0f * (self->mReach - above) / self->mReach;
        } else {
            alpha = 0;
        }
        place.x = feet[i].x;
        place.y = self->mHeight;
        place.z = feet[i].z;
        FeetShadowsAdd(self, &place, yaw, alpha);
    }
    return 1;
}

static void FeetShadowsClear(FeetShadows* self) {
    ShadowSpot* spot;
    s32 i;

    spot = self->mSpots;
    for (i = 0; i < kSpots; i++) {
        spot->mIsUsed = 0;
        spot->mPlace = lbl_7F493220;
        spot->mTurn = 0.0f;
        spot->mAlpha = 255;
        spot++;
    }
}

/* 0: there are too many */
static u8 FeetShadowsAdd(FeetShadows* self, Vec4* place, f32 turn, u8 alpha) {
    ShadowSpot* spot;
    s32 i;
    f32 near, far;

    spot = self->mSpots;
    for (i = 0; i < kSpots; i++) {
        if (!spot->mIsUsed) {
            spot->mIsUsed = 1;
            spot->mPlace = *place;
            spot->mTurn = turn;
            spot->mAlpha = alpha;
            near = 0.5f * self->mNear;
            far = 0.5f * self->mFar;
            spot->mCorners[0].x = -near;
            spot->mCorners[0].y = 0.0f;
            spot->mCorners[0].z = 0.5f * -near;
            spot->mCorners[1].x = near;
            spot->mCorners[1].y = 0.0f;
            spot->mCorners[1].z = 0.5f * -near;
            spot->mCorners[2].x = -far;
            spot->mCorners[2].y = 0.0f;
            spot->mCorners[2].z = self->mLength;
            spot->mCorners[3].x = far;
            spot->mCorners[3].y = 0.0f;
            spot->mCorners[3].z = self->mLength;
            return 1;
        }
        spot++;
    }
    return 0;
}

static void FeetShadowsDraw(FeetShadows* self) {
    ShadowSpot* spot;
    Vec4* point;
    PrimVertex* vertex;
    s32 i, k;

    FrameTime();
    self->mPrim->mBuffer ^= 1;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    spot = self->mSpots;
    for (i = 0; i < kSpots; i++) {
        if (spot->mIsUsed) {
            Angles turn;
            s32 alpha;

            turn.x = 0;
            turn.y = 4096.0f * spot->mTurn / (2.0f * PI);
            turn.z = 0;
            TransformMake(&spot->mPlace, &turn);
            TransformPoints(spot->mCorners, point, kCorners);
            point += kCorners;
            alpha = self->a * spot->mAlpha / 255;
            vertex[0].u = 0;
            vertex[0].v = 0;
            vertex[0].q = 0x1000;
            vertex[0].mFlags = 0x8FFF;
            vertex[0].r = self->r;
            vertex[0].g = self->g;
            vertex[0].b = self->b;
            vertex[0].a = alpha;
            vertex[1].u = 4096;
            vertex[1].v = 0;
            vertex[1].q = 0x1000;
            vertex[1].mFlags = 0x8FFF;
            vertex[1].r = self->r;
            vertex[1].g = self->g;
            vertex[1].b = self->b;
            vertex[1].a = alpha;
            vertex[2].u = 0;
            vertex[2].v = 4096;
            vertex[2].q = 0x1000;
            vertex[2].mFlags = 0xFFF;
            vertex[2].r = self->r;
            vertex[2].g = self->g;
            vertex[2].b = self->b;
            vertex[2].a = 0;
            vertex[3].u = 4096;
            vertex[3].v = 4096;
            vertex[3].q = 0x1000;
            vertex[3].mFlags = 0xFFF;
            vertex[3].r = self->r;
            vertex[3].g = self->g;
            vertex[3].b = self->b;
            vertex[3].a = 0;
            vertex += kCorners;
            spot->mIsUsed = 0;
        } else {
            for (k = 0; k < kCorners; k++) {
                *point = lbl_7F493220;
                point++;
                vertex->u = 0;
                vertex->v = 0;
                vertex->q = 0x1000;
                vertex->mFlags = 0xFFF;
                vertex->r = 0;
                vertex->g = 0;
                vertex->b = 0;
                vertex->a = 0;
                vertex++;
            }
        }
        spot++;
    }
}

static s32 FeetShadowsInit(FeetShadows* self, Body* body, u32 color, f32 height, f32 near, f32 far, f32 length, f32 reach) {
    self->mBody = body;
    self->mHeight = height;
    self->mNear = near;
    self->mFar = far;
    self->mLength = length;
    self->mReach = reach;
    self->r = color;
    self->g = color >> 8;
    self->b = color >> 16;
    self->a = color >> 24;
    self->mTexture = NULL;
    self->mPrim = NULL;
    PhasesInit(&self->mPhases, self, sPhases, 2);
    if (!FeetShadowsMakePrim(self)) {
        return -1;
    }
    FeetShadowsClear(self);
    return 0;
}

static s32 FeetShadowsMessage(FeetShadows* self, s32 message, s32 value) {
    s32* values = (s32*)value;

    switch (message) {
    case 0:
        FeetShadowsShow(self);
        break;
    case 1:
        FeetShadowsHide(self);
        break;
    case 2:
        FeetShadowsSet(self, values[1], values[2], values[3], values[4], values[5]);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewFeetShadows(Body* body, s32 color, f32 height, f32 near, f32 far, f32 length, f32 reach) {
    FeetShadows* self = ActorNew(6, kActorNoLowMemory, sizeof(FeetShadows), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FeetShadowsUpdate, (ActorFunc)FeetShadowsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FeetShadowsInit(self, body, color, height, near, far, length, reach) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)FeetShadowsMessage);
    }
    return self;
}
