#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Splash.h"
#include "Runtime/String.h"

/* A small white splash: four flat pieces that grow in one direction, each turned about it, and fall. */

enum { kPieces = 4, kFrames = 16 };

typedef struct Splash {
    Actor mActor;                   /* 0x000 */
    f32 mSize;                      /* 0x030 */
    Prim* mPrim;                    /* 0x034 */
    Vec4 mPlace;                    /* 0x038 */
    Vec mWay;                       /* 0x048  its angles */
    u8 x54_[4];
    s32 mTime;                      /* 0x058  frames left */
    Vec4 mPoints[kPieces][4];       /* 0x05C */
    Vec4 mSpeeds[kPieces][4];       /* 0x15C */
} Splash;
CHECK_SIZEOF(Splash, 0x25C);

static void SplashStart(Splash* self) {
    Vec4* point;
    Vec4* speed;
    s32 i;
    f32 size, side;
    Vec4 ways[4];
    Vec4 place;
    Angles angles;

    angles.x = self->mWay.x;
    angles.y = self->mWay.y;
    size = 0.2f * self->mSize;
    side = 0.25f * size;
    point = self->mPoints[0];
    speed = self->mSpeeds[0];
    for (i = 0; i < kPieces; i++) {
        place = self->mPlace;
        place.x += size * RandomBothWays();
        place.y += size * RandomBothWays();
        place.z += size * RandomBothWays();
        point[0] = place;
        point[1] = place;
        point[2] = place;
        point[3] = place;
        point += 4;
        ways[0].x = 0.0f;
        ways[0].y = 0.0f;
        ways[0].z = size;
        ways[1].x = side;
        ways[1].y = 0.0f;
        ways[1].z = 0.55f * size;
        ways[2].x = -side;
        ways[2].y = 0.0f;
        ways[2].z = 0.55f * size;
        ways[3].x = 0.0f;
        ways[3].y = 0.0f;
        ways[3].z = 0.1f * size;
        angles.z = Random() & 0xFFF;
        TransformMake(&lbl_7F493220, &angles);
        TransformDirections(ways, speed, 4);
        speed += 4;
    }
}

#define MOVE(n)                  \
    point[n].x += speed[n].x;    \
    point[n].y += speed[n].y;    \
    point[n].z += speed[n].z;    \
    speed[n].y += kGravity

static void SplashMove(Splash* self) {
    s32 buffer;
    u8 alpha;
    PrimVertex* vertex;
    Vec4* point;
    Vec4* speed;
    s32 i;

    self->mPrim->mBuffer ^= 1;
    alpha = self->mTime * 90 / kFrames;
    buffer = self->mPrim->mBuffer;
    vertex = self->mPrim->mVertices[buffer];
    point = self->mPoints[0];
    speed = self->mSpeeds[0];
    for (i = 0; i < kPieces; i++) {
        vertex[0].a = alpha;
        vertex[1].a = alpha;
        vertex[2].a = alpha;
        vertex[3].a = alpha;
        vertex += 4;
        MOVE(0);
        MOVE(1);
        MOVE(2);
        MOVE(3);
        point += 4;
        speed += 4;
    }
    memcpy(self->mPrim->mPoints[buffer], self->mPoints, sizeof(self->mPoints));
}

static void SplashUpdate(Splash* self) {
    if (self->mTime > 0) {
        PrimUseTexture(self->mPrim, gTextureSet);
        SplashMove(self);
        self->mTime--;
    } else {
        ActorEnd(self);
    }
}

static void SplashEnd(Splash* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

#define CORNER(n, uu, vv, flags) \
    vertex[n].u = uu;            \
    vertex[n].v = vv;            \
    vertex[n].q = 0x1000;        \
    vertex[n].mFlags = flags;    \
    vertex[n].r = 0xFF;          \
    vertex[n].g = 0xFF;          \
    vertex[n].b = 0xFF;          \
    vertex[n].a = 90

static s32 SplashMakePrim(Splash* self, Prim* prim, Texture* texture) {
    Vec4* point;
    PrimVertex* vertex;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (i = 0; i < kPieces; i++) {
        point[0] = lbl_7F493220;
        point[1] = lbl_7F493220;
        point[2] = lbl_7F493220;
        point[3] = lbl_7F493220;
        point += 4;
        CORNER(0, 0, 0, 0x8FFF);
        CORNER(1, 0x1000, 0, 0x8FFF);
        CORNER(2, 0, 0x1000, 0xFFF);
        CORNER(3, 0x1000, 0x1000, 0xFFF);
        vertex += 4;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPieces * 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPieces * 4 * sizeof(PrimVertex));
    return 1;
}

static s32 SplashInit(Splash* self, Vec4* place, Angles* way, f32 size) {
    Texture* texture;
    Prim* prim;

    self->mTime = kFrames;
    self->mPlace = *place;
    self->mWay.x = way->x;
    self->mWay.y = way->y;
    self->mWay.z = way->z;
    self->mSize = size;
    texture = TextureFind(0x65FFA1);
    prim = self->mPrim = PrimNew(kPrimStrip | kPrimBlended | kPrimTextured | 0x10000, 1, kPieces * 4, 0);
    if (prim == NULL) {
        return -1;
    }
    SplashMakePrim(self, prim, texture);
    SplashStart(self);
    self->mPrim->mFlags &= ~0x3000;
    return 0;
}

void* NewSplash(const Vec4* place, const Angles* way, f32 size) {
    Splash* self = ActorNew(6, kActorNoLowMemory, sizeof(Splash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SplashUpdate, (ActorFunc)SplashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SplashInit(self, (Vec4*)place, (Angles*)way, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
