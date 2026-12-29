#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Runtime/String.h"

/* Blood from a wound: five streams of 32 drops that come out one a frame, fall and fade. Close to the camera some of it meets the glass. */

enum { kStreams = 5, kDrops = 32 };

typedef struct BloodStream {
    Prim* mPrim;                    /* 0x000 */
    Vec4 mSpeeds[kDrops];           /* 0x004 */
    u8 x204_[0x80];                 /* 0x204  not used */
} BloodStream;
CHECK_SIZEOF(BloodStream, 0x284);

typedef struct BloodStreams {
    Actor mActor;                   /* 0x00 */
    u8 x30_[4];
    s32 mMap;                       /* 0x34  for the drops on the glass (fn_7F1E2AD8) */
    const Matrix* mPart;            /* 0x38 */
    Vec4 mAt;                       /* 0x3C  the wound and its direction as the part sees them */
    Vec4 mWay;                      /* 0x4C */
    s32 mTime;                      /* 0x5C */
    BloodStream mStreams[kStreams]; /* 0x60 */
} BloodStreams;
CHECK_SIZEOF(BloodStreams, 0xCF4);

static void BloodStreamsSetPrim(BloodStreams* self, Prim* prim, Texture* texture) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kDrops; i++) {
        point->x = 0.0f;
        point->y = 0.0f;
        point->z = 0.0f;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->mHeight = sprite->mWidth = 50.0f + 30.0f * Random01();
        sprite->r = 16;
        sprite->g = 0;
        sprite->b = 0;
        sprite->a = 0;
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kDrops * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kDrops * sizeof(PrimSprite));
}

static void BloodStreamsMove(BloodStreams* self, Vec4* points, PrimSprite* sprites, Vec4* speeds) {
    s32 i;

    for (i = 0; i < kDrops; i++) {
        s32 alpha;

        PSVEC4Add(points, speeds, points);
        speeds->y += kGravity;
        alpha = sprites->a - 4;
        if (alpha < 0) {
            alpha = 0;
        }
        sprites->a = alpha;
        sprites++;
        points++;
        speeds++;
    }
}

static void BloodStreamsUpdate(BloodStreams* self) {
    Vec4 way, at, direction;
    Angles turn;
    s32 i, buffer;
    BloodStream* stream;
    PrimSprite* sprite;

    buffer = 1 - self->mStreams[0].mPrim->mBuffer;
    way.x = 0.0f;
    way.y = 0.0f;
    if (self->mTime < kDrops) {
        TransformSet((Matrix*)self->mPart);
        TransformPoints(&self->mAt, &at, 1);
        TransformDirections(&self->mWay, &direction, 1);
        fn_7F1C6BF4(&lbl_7F493220, &direction, &turn);
        stream = self->mStreams;
        for (i = 0; i < kStreams; i++) {
            way.z = 8.0f + 80.0f * Random01() * self->mTime / 32.0f;
            TransformMake(&at, &turn);
            TransformPoints(&way, &stream->mPrim->mPoints[1 - buffer][self->mTime], 1);
            TransformDirections(&way, &stream->mSpeeds[self->mTime], 1);
            sprite = stream->mPrim->mVertices[1 - buffer];
            sprite += self->mTime;
            sprite->a = 0x80;
            stream++;
        }
        if ((Random() >> 8 & 0xF) == 0 && SnakeStatus(3, 0) && fn_7F1C68BC(&at, &gChannels[0].mCamera.mRow[3]) < 1500.0f) {
            way.x = 2.0f * Random01() - 1.0f;
            way.y = 2.0f * Random01() - 1.0f;
            fn_7F1E2AD8(&way, self->mMap);
        }
    }
    stream = self->mStreams;
    for (i = 0; i < kStreams; i++) {
        Prim* prim = stream->mPrim;

        PrimUseTexture(prim, gTextureSet);
        prim->mBuffer ^= 1;
        memcpy(prim->mPoints[buffer], prim->mPoints[1 - buffer], kDrops * sizeof(Vec4));
        memcpy(prim->mVertices[buffer], prim->mVertices[1 - buffer], kDrops * sizeof(PrimSprite));
        BloodStreamsMove(self, prim->mPoints[buffer], prim->mVertices[buffer], stream->mSpeeds);
        stream++;
    }
    if (self->mTime >= 2 * kDrops) {
        ActorEnd(self);
    }
    self->mTime++;
}

static void BloodStreamsEnd(BloodStreams* self) {
    s32 i;

    for (i = 0; i < kStreams; i++) {
        self->mStreams[i].mPrim = fn_7F1C6BB4(self->mStreams[i].mPrim);
    }
}

static s32 BloodStreamsInit(BloodStreams* self, const Matrix* part, Vec4* at, const Vec4* way, s32 map) {
    Matrix inverse;
    Texture* textures[kStreams];
    s32 i;

    self->mMap = map;
    self->mTime = 0;
    self->mPart = part;
    MatrixInvertTo(&inverse, part);
    TransformSet(&inverse);
    TransformPoints(at, &self->mAt, 1);
    TransformDirections((Vec4*)way, &self->mWay, 1);
    textures[0] = TextureFind(0xA76C93);
    textures[1] = TextureFind(0xB76C93);
    textures[2] = TextureFind(0xC76C93);
    textures[3] = TextureFind(0xD76C93);
    textures[4] = TextureFind(0xE76C93);
    for (i = 0; i < kStreams; i++) {
        Prim* prim = self->mStreams[i].mPrim = PrimNew(kPrimSprites | kPrimTextured | kPrimFog | kPrimBlended, 1, kDrops, 0);

        if (prim == NULL) {
            return -1;
        }
        BloodStreamsSetPrim(self, prim, textures[i]);
    }
    SoundPlayAt(0x1C7, at, 0);
    return 0;
}

void* fn_7F20AD2C(const Matrix* part, Vec4* at, const Vec4* way, s32 map) {
    BloodStreams* self;

    if (gState->mFlags & 8) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(BloodStreams), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodStreamsUpdate, (ActorFunc)BloodStreamsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BloodStreamsInit(self, part, at, way, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
