#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Texture.h"
#include "Game/Camera.h"
#include "Game/Particles.h"
#include "Game/RibbonTrail.h"
#include "Runtime/String.h"

/* A ribbon through the last places of something. It lies across the camera's view, gets darker towards its end and fades there. */

#define WRAP(i, count) ((i) >= 0 ? (i) % (count) : (count) + (i) % (count))

enum { kPiecePoints = 64 };

typedef struct RibbonTrail {
    Actor mActor;                   /* 0x00 */
    Matrix mPlace;                  /* 0x30 */
    s32 mFilled;                    /* 0x70  places so far */
    s32 mNewest;                    /* 0x74 */
    u8 r, g, b, a;                  /* 0x78 */
    f32 mWidth;                     /* 0x7C */
    s32 mCount;                     /* 0x80  places there is room for */
    s32 mMost;                      /* 0x84  the same */
    s32 mPoints;                    /* 0x88  two for each */
    s32 mPieces;                    /* 0x8C */
    Texture* mTexture;              /* 0x90 */
    Prim* mPrim;                    /* 0x94 */
    Vec4* mPlaces;                  /* 0x98  behind the struct */
    Phases mPhases;                 /* 0x9C */
    s32 mPlacesSize;                /* 0xB0  bytes */
} RibbonTrail;
CHECK_SIZEOF(RibbonTrail, 0xB4);

static u8 RibbonRun(RibbonTrail* self);

static void RibbonUpdate(RibbonTrail* self) {
    if (!RibbonRun(self)) {
        ActorEnd(self);
    }
}

static void RibbonEnd(RibbonTrail* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static u8 RibbonRun(RibbonTrail* self) {
    PhasesRun(&self->mPhases);
    return 1;
}

static void RibbonBegin(RibbonTrail* self) {
    self->mPrim->mFlags &= ~0x3000;
    PhasesBegin(&self->mPhases, 1);
}

static void RibbonStop(RibbonTrail* self) {
    self->mPrim->mFlags |= 0x3000;
    PhasesBegin(&self->mPhases, 0);
}

static void RibbonReset(RibbonTrail* self) {
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        self->mPlaces[i] = lbl_7F493220;
    }
    self->mFilled = 0;
    self->mNewest = 0;
}

static u8 RibbonFrame(RibbonTrail* self) {
    Vec4* point;
    PrimVertex* vertex;
    f32 x, y, z;                    /* from the middle to one edge */
    Camera* view;
    s32 count;
    f32 half;
    Vec4 at;
    s32 left, r, g, b, a;
    f32 otherX, v, otherY, otherZ;  /* and to the other one */
    s32 i;
    Vec4* place;
    f32 part;
    Vec4 middle, look, along, side;

    self->mNewest = WRAP(self->mNewest + 1, self->mCount);
    if (self->mFilled < self->mMost) {
        self->mFilled++;
    }
    half = 0.5f * self->mWidth;
    view = ViewGet(0);
    look.x = view->mTarget.x - view->mEye.x;
    look.y = view->mTarget.y - view->mEye.y;
    look.z = view->mTarget.z - view->mEye.z;
    VecNormalize(&look, &look);
    at = self->mPlace.mRow[3];
    along = self->mPlace.mRow[2];
    VecNormalize(&along, &along);
    fn_7F1156FC(&side, &look, &along);
    x = side.x * half;
    y = side.y * half;
    z = side.z * half;
    otherX = -side.x * half;
    otherY = -side.y * half;
    otherZ = -side.z * half;
    self->mPlaces[self->mNewest] = at;
    count = 0;
    self->mPrim->mBuffer ^= 1;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    r = self->r;
    g = self->g;
    b = self->b;
    a = self->a;
    middle = lbl_7F493220;
    for (i = 0; i < self->mFilled; i++) {
        place = &self->mPlaces[WRAP(self->mNewest - i, self->mCount)];
        if (i == 0) {
            v = 0.0f;
        } else if (i == self->mFilled - 1) {
            v = 1.0f;
        } else {
            v = 0.5f;
        }
        part = (f32)i / (f32)(self->mFilled - 1);
        point->x = place->x + x;
        point->y = place->y + y;
        point->z = place->z + z;
        middle.x += point->x;
        middle.y += point->y;
        middle.z += point->z;
        point++;
        vertex->u = 0;
        vertex->v = 4096.0f * v;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = r + (s32)(part * (r / 2 - r));
        vertex->g = g + (s32)(part * (g / 2 - g));
        vertex->b = b + (s32)(part * (b / 2 - b));
        vertex->a = a + (s32)(part * -a);
        vertex++;
        count++;
        point->x = place->x + otherX;
        point->y = place->y + otherY;
        point->z = place->z + otherZ;
        middle.x += point->x;
        middle.y += point->y;
        middle.z += point->z;
        point++;
        vertex->u = 4096;
        vertex->v = 4096.0f * v;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = r + (s32)(part * (r / 2 - r));
        vertex->g = g + (s32)(part * (g / 2 - g));
        vertex->b = b + (s32)(part * (b / 2 - b));
        vertex->a = a + (s32)(part * -a);
        vertex++;
        count++;
    }
    left = self->mPieces * kPiecePoints - count;
    if (count > 0) {
        middle.x /= (f32)count;
        middle.y /= (f32)count;
        middle.z /= (f32)count;
    }
    for (i = 0; i < left; i++) {
        *point = middle;
        point++;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex++;
    }
    return 1;
}

static PhaseFuncs sPhases[2] = {
    {NULL, NULL},
    {(void*)RibbonReset, (void*)RibbonFrame},
};

static s32 RibbonInit(RibbonTrail* self, const Matrix* place, u32 color, f32 width, s32 count, s32 placesSize) {
    PrimVertex* vertex;
    s32 all, i;

    self->mPlace = *place;
    self->mFilled = 0;
    self->mNewest = 0;
    self->r = color;
    self->g = color >> 8 & 0xFF;
    self->b = color >> 16 & 0xFF;
    self->a = (s32)(color >> 24 & 0xFF) * 255 / 128;
    self->mWidth = width;
    self->mCount = count;
    self->mMost = self->mCount;
    self->mPoints = self->mCount * 2;
    self->mPieces = 0;
    self->mTexture = NULL;
    self->mPrim = NULL;
    self->mPlaces = NULL;
    self->mPlacesSize = placesSize;
    PhasesInit(&self->mPhases, self, sPhases, 2);
    self->mPlaces = (Vec4*)(self + 1);
    self->mPieces = (u32)(self->mPoints + kPiecePoints - 1) / kPiecePoints;
    self->mPrim = PrimNew(kPrimBroken | kPrimBlended | kPrimTextured | kPrimStrip, self->mPieces, kPiecePoints, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    self->mTexture = TextureFind(0x133522);
    self->mPrim->mPriority = 0;
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = BlendMode(1);
    vertex = (PrimVertex*)(gScratchpad + 0x2000);
    all = self->mPieces * kPiecePoints;
    memset(self->mPrim->mPoints[0], 0, all * sizeof(Vec4));
    memset(self->mPrim->mPoints[1], 0, all * sizeof(Vec4));
    for (i = 0; i < all; i++) {                             /* nobody reads these */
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
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], all * sizeof(PrimVertex));
    self->mPrim->mFlags |= 0xE000;
    self->mPrim->mFlags |= 0x3000;
    return 0;
}

static s32 RibbonMessage(RibbonTrail* self, s32 message, s32 value) {
    switch (message) {
    case kRibbonShow:
        RibbonBegin(self);
        break;
    case kRibbonHide:
        RibbonStop(self);
        break;
    case kRibbonPlace:
        self->mPlace = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewRibbonTrail(const Matrix* place, u32 color, f32 width, s32 count) {
    RibbonTrail* self;
    s32 placesSize = count * sizeof(Vec4);

    self = ActorNew(6, kActorNoLowMemory, placesSize + sizeof(RibbonTrail), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RibbonUpdate, (ActorFunc)RibbonEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RibbonInit(self, place, color, width, count, placesSize) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)RibbonMessage);
    }
    return self;
}
