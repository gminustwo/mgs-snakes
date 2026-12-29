#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/GunFume.h"
#include "Runtime/String.h"

/* A wisp of smoke: four flat pieces that grow in the direction of a matrix, each turned about it, and slow down as they rise.
   Game/Splash.c does nearly the same. */

enum { kPieces = 4 };

typedef struct GunFume {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    const Matrix* mAt;              /* 0x034  only looked at in the beginning */
    s32 mTime;                      /* 0x038  frames left */
    Vec4 mPoints[kPieces][4];       /* 0x03C */
    Vec4 mSpeeds[kPieces][4];       /* 0x13C */
} GunFume;
CHECK_SIZEOF(GunFume, 0x23C);

static void GunFumeStart(GunFume* self) {
    Vec4 way;
    f32 length;
    const Matrix* at;
    s32 i;
    f32 width;
    Vec4 ways[4];
    Vec4* point;
    Vec4* speed;
    Angles angles;

    way.x = 0.0f;
    way.y = 0.0f;
    way.z = 1.0f;
    TransformSet((Matrix*)self->mAt);
    TransformDirections(&way, &way, 1);
    fn_7F1C6BF4(&lbl_7F493220, &way, &angles);
    at = self->mAt;
    point = self->mPoints[0];
    speed = self->mSpeeds[0];
    for (i = 0; i < kPieces; i++) {
        point[0] = at->mRow[3];
        point[1] = at->mRow[3];
        point[2] = at->mRow[3];
        point[3] = at->mRow[3];
        point += 4;
        length = 80.0f * (0.9f * Random01() + 0.1f);
        width = 10.0f * Random01();
        ways[0].x = 0.0f;
        ways[0].y = width;
        ways[0].z = length;
        ways[1].x = 10.0f;
        ways[1].y = 0.5f * width;
        ways[1].z = 0.75f * length;
        ways[2].x = -10.0f;
        ways[2].y = 0.5f * width;
        ways[2].z = 0.75f * length;
        ways[3].x = 0.0f;
        ways[3].y = 0.0625f * width;
        ways[3].z = 0.5f * length;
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
    speed[n].y += -0.5f

static void GunFumeMove(GunFume* self) {
    s32 buffer;
    u8 alpha;
    PrimVertex* vertex;
    Vec4* point;
    Vec4* speed;
    s32 i;

    self->mPrim->mBuffer ^= 1;
    alpha = self->mTime * 64 / 16;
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

static void GunFumeUpdate(GunFume* self) {
    if (self->mTime > 0) {
        GunFumeMove(self);
        self->mTime--;
    } else {
        ActorEnd(self);
    }
}

static void GunFumeEnd(GunFume* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

#define CORNER(n, uu, vv, flags) \
    vertex[n].u = uu;            \
    vertex[n].v = vv;            \
    vertex[n].q = 0x1000;        \
    vertex[n].mFlags = flags;    \
    vertex[n].r = 24;            \
    vertex[n].g = 24;            \
    vertex[n].b = 24;            \
    vertex[n].a = 64

static s32 GunFumeMakePrim(GunFume* self, Prim* prim, Texture* texture) {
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

static s32 GunFumeInit(GunFume* self, const Matrix* at, s32 kind) {
    Texture* texture;
    Prim* prim;

    if (at == NULL) {
        return -1;
    }
    self->mAt = at;
    switch (kind) {
    case kGunFumeLong:
        self->mTime = 16;
        break;
    case kGunFumeShort:
        self->mTime = 8;
        break;
    }
    texture = TextureFind(0x45FFA1);
    prim = self->mPrim = PrimNew(kPrimStrip | kPrimBlended | kPrimTextured | 0x10000, 1, kPieces * 4, 0);
    if (prim == NULL) {
        return -1;
    }
    GunFumeMakePrim(self, prim, texture);
    GunFumeStart(self);
    self->mPrim->mFlags &= ~0x3000;
    return 0;
}

void* NewGunFume(const Matrix* at, s32 kind) {
    GunFume* self = ActorNew(6, kActorNoLowMemory, sizeof(GunFume), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GunFumeUpdate, (ActorFunc)GunFumeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GunFumeInit(self, at, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
