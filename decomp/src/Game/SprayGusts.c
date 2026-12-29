#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/EffectTools.h"
#include "Game/Effects.h"
#include "Game/SmokePlume.h"
#include "Game/SnowStorm.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A script's command: water that the wind tears along in front of the camera (a guess, from its picture, "splash05_alp"). Each gust is some
   squares that grow for 8 to 11 frames. Message 0 hides it, 1 shows it again. */

enum { kSquares = 5, kCorners = 4, kPoints = kSquares * kCorners };              /* of a gust */

typedef struct Gust {
    s32 mTime;                      /* 0x00  frames left */
    s32 mFrames;                    /* 0x04 */
    Vec4 mSpeeds[kPoints];          /* 0x08 */
} Gust;
CHECK_SIZEOF(Gust, 0x148);

typedef struct SprayGusts {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30  for messages */
    s32 mScript;                    /* 0x34 */
    Prim* mPrim;                    /* 0x38 */
    Vec4 mNearest;                  /* 0x3C  the corners of the space it fills, from its middle */
    Vec4 mFarthest;                 /* 0x4C */
    Vec4 mMin;                      /* 0x5C  the same in the world, */
    Vec4 mMax;                      /* 0x6C */
    Vec4 mSize;                     /* 0x7C  and how large it is */
    Angles mWay;                    /* 0x8C  where the gusts fly */
    Angles mWind;                   /* 0x94  follows lbl_7F47ED38 slowly */
    s32 mIsOn;                      /* 0x9C */
    s32 mCount;                     /* 0xA0 */
    Gust mGusts[1];                 /* 0xA4  mCount */
} SprayGusts;
CHECK_SIZEOF(SprayGusts, 0xA4 + 0x148);

extern s32 lbl_8057EFA0;            /* 1: it is hidden, too */
extern f32 lbl_7F47F138;            /* the part of the gusts that is shown, 0 to 1 */

#define corners ((Vec4*)gScratchpad)

/* A gust from the number "shown" on isn't seen: all its points are where the camera is. */
static void GustStart(SprayGusts* self, s32 which, s32 shown, s32 buffer) {
    PrimVertex* vertices;
    Vec4 place;                     /* in the second loop w is never set: a mistake that nobody sees */
    Vec4* speeds;
    s32 first, i;
    Vec4* points;

    self->mGusts[which].mFrames = self->mGusts[which].mTime = (Random() & 3) + 8;
    first = which * kPoints;
    speeds = self->mGusts[which].mSpeeds;
    points = self->mPrim->mPoints[buffer];
    points += first;
    vertices = self->mPrim->mVertices[buffer];
    vertices += first;
    if (which >= shown) {
        place = gChannels[0].mCamera.mRow[3];
        for (i = 0; i < kSquares; i++) {
            points[0] = place;
            points[1] = place;
            points[2] = place;
            points[3] = place;
            points += kCorners;
            vertices[0].a = 0;
            vertices[1].a = 0;
            vertices[2].a = 0;
            vertices[3].a = 0;
            vertices += kCorners;
        }
    } else {
        for (i = 0; i < kSquares; i++) {
            f32 size, half;
            Angles angles;

            vertices[0].a = 0x30;
            vertices[1].a = 0x30;
            vertices[2].a = 0x30;
            vertices[3].a = 0x30;
            vertices += kCorners;
            place.x = self->mSize.x * Random01() + self->mMin.x;
            place.y = self->mSize.y * Random01() + self->mMin.y;
            place.z = self->mSize.z * Random01() + self->mMin.z;
            points[0] = place;
            points[1] = place;
            points[2] = place;
            points[3] = place;
            points += kCorners;
            size = -300.0f * (1.0f + Random01());
            half = 0.55f * size;
            corners[0].x = 0.0f;
            corners[0].y = 0.0f;
            corners[0].z = size;
            corners[1].x = size;
            corners[1].y = 0.0f;
            corners[1].z = half;
            corners[2].x = -size;
            corners[2].y = 0.0f;
            corners[2].z = half;
            corners[3].x = 0.0f;
            corners[3].y = 0.0f;
            corners[3].z = 0.1f * size;
            angles.x = self->mWay.x + (Random() & 0x7F) + 0x40;
            angles.y = self->mWay.y + (Random() & 0x3FF) - 0x200;
            angles.z = Random() & 0xFFF;
            TransformMake(&lbl_7F493220, &angles);
            TransformDirections(corners, speeds, kCorners);
            speeds += kCorners;
        }
    }
}

#undef corners

#define CORNER_MOVE(n)          \
    points[n].x += speeds[n].x; \
    points[n].y += speeds[n].y; \
    points[n].z += speeds[n].z

static void GustMove(SprayGusts* self, s32 which, s32 shown, s32 buffer) {
    s32 i;
    Vec4* points;
    Vec4* speeds;
    PrimVertex* vertices;
    Vec4* last;
    s32 first = which * kPoints;
    u8 alpha;

    self->mGusts[which].mTime--;
    if (which >= shown) {
        PrimVertex* start = self->mPrim->mVertices[buffer];

        start += first;
        vertices = start;
        for (i = 0; i < kSquares; i++) {
            vertices[0].a = 0;
            vertices[1].a = 0;
            vertices[2].a = 0;
            vertices[3].a = 0;
            vertices += kCorners;
        }
        return;
    }
    alpha = self->mGusts[which].mTime * 0x30 / self->mGusts[which].mFrames;
    speeds = self->mGusts[which].mSpeeds;
    last = self->mPrim->mPoints[1 - buffer];
    last += first;
    vertices = self->mPrim->mVertices[buffer];
    vertices += first;
    points = self->mPrim->mPoints[buffer];
    points += first;
    memcpy(points, last, kPoints * sizeof(Vec4));
    for (i = 0; i < kSquares; i++) {
        vertices[0].a = alpha;
        vertices[1].a = alpha;
        vertices[2].a = alpha;
        vertices[3].a = alpha;
        vertices += kCorners;
        CORNER_MOVE(0);
        CORNER_MOVE(1);
        CORNER_MOVE(2);
        CORNER_MOVE(3);
        speeds += kCorners;
        points += kCorners;
    }
}

static void SprayGustsUpdate(SprayGusts* self) {
    Vec4 way;
    Vec4 middle;
    Message* message;
    s32 count = MessagesFor(self->mName, &message);
    s32 i, shown, buffer;
    Gust* gust;

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsOn = 0;
            break;
        case 1:
            self->mIsOn = 1;
            break;
        }
        message--;
    }
    if (!self->mIsOn) {
        self->mPrim->mFlags |= 0x3000;
        return;
    }
    shown = (f32)self->mCount * lbl_7F47F138;
    if (lbl_8057F440 == 1 || lbl_8057EFA0 == 1 || (SnakeStatus(0x4000, 0) && SnakeStatus(1, 0))) {
        self->mPrim->mFlags |= 0x3000;
        return;
    }
    self->mPrim->mFlags &= ~0x3000;
    middle.x = 0.0f;
    middle.y = 0.0f;
    middle.z = -3000.0f;
    TransformSet(&gChannels[0].mCamera);
    TransformPoints(&middle, &middle, 1);
    PSVEC4Add(&middle, &self->mNearest, &self->mMin);
    PSVEC4Add(&middle, &self->mFarthest, &self->mMax);
    way.x = 0.0f;
    way.z = 0.0f;
    way.y = 4096.0f;
    fn_7F1C6D5C(&self->mWind, &lbl_7F47ED38, 0.993f);
    TransformMake(&lbl_7F493220, &self->mWind);
    TransformPoints(&way, &way, 1);
    way.y = -50.0f;
    fn_7F1C6BF4(&lbl_7F493220, &way, &self->mWay);
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    gust = self->mGusts;
    for (i = 0; i < self->mCount; i++) {
        if (gust->mTime == 0) {
            GustStart(self, i, shown, buffer);
        } else {
            GustMove(self, i, shown, buffer);
        }
        gust++;
    }
}

static void SprayGustsEnd(SprayGusts* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

#define SET(n, field, value) vertices2[n].field = vertices[n].field = value     /* in both buffers */

#define CORNER(n, tu, tv, flags) \
    SET(n, u, tu);               \
    SET(n, v, tv);               \
    SET(n, q, 0x1000);           \
    SET(n, mFlags, flags);       \
    SET(n, r, 0x40);             \
    SET(n, g, 0x40);             \
    SET(n, b, 0x40);             \
    SET(n, a, 0x30)

static s32 SprayGustsMakePrim(SprayGusts* self, Prim* prim, Texture* texture) {
    PrimVertex* vertices; PrimVertex* vertices2;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    vertices = prim->mVertices[0];
    vertices2 = prim->mVertices[1];
    for (i = 0; i < self->mCount; i++) {
        for (k = 0; k < kSquares; k++) {
            CORNER(0, 0, 0, 0x8FFF);
            CORNER(1, 0x1000, 0, 0x8FFF);
            CORNER(2, 0, 0x1000, 0xFFF);
            CORNER(3, 0x1000, 0x1000, 0xFFF);
            vertices += kCorners;
            vertices2 += kCorners;
        }
    }
    return 1;
}

static s32 SprayGustsInit(SprayGusts* self) {
    Texture* texture;
    Prim* prim;
    s32 i;

    self->mNearest.x = -2000.0f;
    self->mNearest.y = -2000.0f;
    self->mNearest.z = -2000.0f;
    self->mFarthest.x = 2000.0f;
    self->mFarthest.y = 2000.0f;
    self->mFarthest.z = 2000.0f;
    self->mSize.x = 4000.0f;
    self->mSize.y = 4000.0f;
    self->mSize.z = 4000.0f;
    texture = TextureFind(0x65FFA1);                        /* "splash05_alp" (found by its hash) */
    prim = self->mPrim = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended | 0x10000, self->mCount, kPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    SprayGustsMakePrim(self, prim, texture);
    for (i = 0; i < self->mCount; i++) {
        GustStart(self, i, self->mCount, 0);
        GustStart(self, i, self->mCount, 1);
    }
    self->mPrim->mFlags &= ~0x3000;
    return 0;
}

void* NewSprayGusts(s32 name, s32 script) {
    SprayGusts* self;
    s32 count = GameStatus(0x10000000) ? 8 : 4;

    self = ActorNew(9, kActorNoLowMemory, sizeof(SprayGusts) - sizeof(Gust) + count * sizeof(Gust), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SprayGustsUpdate, (ActorFunc)SprayGustsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mIsOn = 1;
        self->mName = name;
        self->mScript = script;
        self->mCount = count;
        if (SprayGustsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
