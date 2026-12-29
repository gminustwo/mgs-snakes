#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Game/LeakEffects.h"
#include "Game/Map.h"
#include "Game/SoundPlace.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The jet out of a hole in something that leaks: a strip whose middle line flies in a bow to the ground, where it splashes. */

#define PI 3.1415937f

enum { kLinks = 32, kBunches = 24, kInBunch = 6, kSprays = kBunches * kInBunch, kAlpha = 32 };

enum {                              /* mFlags */
    kStarts = 1,                    /* its first point still looks for the ground */
    kFoundGround = 2,
    kAllLanded = 4
};

typedef struct LeakStream {
    Actor mActor;                   /* 0x0000 */
    Prim* mPrim;                    /* 0x0030  the strip */
    Prim* mSprays;                  /* 0x0034  drops around it */
    s32 mMaps;                      /* 0x0038 */
    s32 mName;                      /* 0x003C */
    s32 mLife;                      /* 0x0040  frames */
    s32 mFlags;                     /* 0x0044 */
    f32 mYaw;                       /* 0x0048 */
    f32 mGround;                    /* 0x004C  how high it is */
    Vec4 mStart;                    /* 0x0050 */
    Vec4 mVelocity;                 /* 0x0060  at the start */
    Vec4 mEnd;                      /* 0x0070  where it meets the ground */
    Vec4 mVelocities[kLinks];       /* 0x0080 */
    Vec4 mPoints[kLinks];           /* 0x0280 */
    s32 mLanded;                    /* 0x0480  how many of them */
    s32 mTime;                      /* 0x0484 */
    u8 x488_[8];
    Vec4 mSprayVelocities[kSprays]; /* 0x0490 */
    f32 mSprayAngles[kSprays];      /* 0x0D90 */
    s32 mFlies[kLinks];             /* 0x0FD0 */
    s16 mSprayIsNew[kSprays];       /* 0x1050  1: its other copy of the point isn't set yet */
    s32 mGrounds;                   /* 0x1170 */
} LeakStream;
CHECK_SIZEOF(LeakStream, 0x1174);

/* One edge of the strip, turned so that the eye sees it broad: 32 to one side. */
static void LeakStreamEdge(Vec4* to, Vec4* at, s32 side) {
    Vec4 edge;
    Vec4 way;
    f32 width = 32.0f * side;
    f32 angle;
    f32 x;

    way = gChannels[0].mCamera.mRow[3];
    PSVECSubtract(at, &way, &way);
    x = AbsF(way.x);
    angle = -atanf(AbsF(way.z) / x);
    angle = PI / 2.0f + angle;
    edge.x = width * cosf(angle);
    edge.y = 0.0f;
    edge.z = width * -sinf(angle);
    PSVECAdd(&edge, at, &edge);
    *to = edge;
}

static void LeakStreamInitLinks(LeakStream* self, Vec4* points, Vec4* last, Vec4* velocities) {
    s32 i;
    Vec4* at = self->mPoints;

    for (i = 0; i < kLinks; i++) {
        self->mFlies[i] = 1;
        *points++ = self->mStart;
        *at++ = self->mStart;
        *last++ = self->mStart;
        *velocities++ = self->mVelocity;
    }
}

static void LeakStreamMove(LeakStream* self) {
    ControlWall floors[2];
    Vec4 at;
    s32 kinds[2];
    f32 heights[2];
    s32 i;
    s32 side = 1;
    s32* flies;
    Vec4* edge;
    Vec4* velocity;
    s32 buffer;
    Vec4* point;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    PSVECAdd(&self->mPoints[0], &self->mVelocities[0], &at);
    if (self->mFlags & kStarts) {
        if (fn_7F106A30(self->mGrounds, &at, 1, 0x10) & 1) {
            fn_7F106DDC(floors, kinds);
            fn_7F106FC0(heights);
            self->mFlags |= kFoundGround;
            if (heights[1] == self->mGround) {
                at.y = self->mGround;
                fn_7F22B694(&at);
            }
            self->mGround = heights[0];
        } else if (!(self->mFlags & kFoundGround)) {
            self->mPrim->mFlags |= 0x3000;
            ActorEnd(self);
            return;
        } else {
            self->mFlags &= ~kStarts;
            at.y = self->mGround;
            fn_7F22B694(&at);
            self->mEnd = at;
        }
    }
    point = self->mPoints;
    velocity = self->mVelocities;
    flies = self->mFlies;
    edge = self->mPrim->mPoints[buffer];
    for (i = 0; i < kLinks; i++) {
        if ((*flies & 1) && i < self->mTime / 4) {
            PSVECAdd(point, velocity, point);
            velocity->y += -2.0f;
            if (point->y < self->mGround) {
                point->y = self->mGround;
                *flies &= ~1;
                if (++self->mLanded >= kLinks) {
                    self->mLife = self->mTime;
                    self->mFlags |= kAllLanded;
                }
            }
        }
        LeakStreamEdge(edge, point, side);
        point++;
        flies++;
        side *= -1;
        edge++;
        velocity++;
    }
}

/* The drops start from points that somebody has put in the scratchpad. */
static void LeakStreamMoveSprays(LeakStream* self) {
    s32 i, k;
    Vec4* point;
    Vec4* last;
    Vec4* velocity;
    Vec4* start;
    PrimSprite* sprite;
    f32 angle;
    f32* spin;
    s16* isNew;
    f32 speed;

    self->mSprays->mBuffer ^= 1;
    velocity = self->mSprayVelocities;
    spin = self->mSprayAngles;
    isNew = self->mSprayIsNew;
    start = (Vec4*)&gScratchpad[0x20];
    point = self->mSprays->mPoints[self->mSprays->mBuffer];
    last = self->mSprays->mPoints[1 - self->mSprays->mBuffer];
    sprite = self->mSprays->mVertices[self->mSprays->mBuffer];
    for (i = 0; i < kBunches; i++) {
        for (k = 0; k < kInBunch; k++) {
            if (sprite->a != 0) {
                PSVECAdd(last, velocity, point);
                velocity->y += -1.0f;
                sprite->a -= 2;
                *spin += 0.089f;
                sprite->mWidth = 8.0f * (kAlpha - sprite->a) * cosf(*spin);
                sprite->mHeight = 8.0f * (kAlpha - sprite->a) * sinf(*spin);
            }
            if (sprite->a == 0) {
                if (*isNew & 1) {
                    sprite->a = kAlpha;
                    *isNew &= ~1;
                    sprite->mWidth = 0;
                    sprite->mHeight = 0;
                    *point = *start;
                } else if ((Random() & 0xF) == 0 && !(self->mFlags & kAllLanded)) {
                    *point = *start;
                    angle = PI * (2.0f * Random01());
                    speed = 1.0f + 4.0f * Random01();
                    velocity->x = speed * cosf(angle);
                    velocity->y = 0.0f;
                    velocity->z = speed * sinf(angle);
                    sprite->a = kAlpha;
                    *isNew |= 1;
                    sprite->mWidth = 0;
                    sprite->mHeight = 0;
                }
            }
            spin++;
            point++;
            last++;
            sprite++;
            velocity++;
            isNew++;
        }
        start++;
    }
}

static void LeakStreamUpdate(LeakStream* self) {
    LeakStreamMove(self);
    if (self->mTime > 16) {
        LeakStreamMoveSprays(self);
    }
    if (++self->mTime > self->mLife + 8) {
        self->mPrim->mFlags |= 0x3000;
        self->mSprays->mFlags |= 0x3000;
        ActorEnd(self);
    }
}

static void LeakStreamEnd(LeakStream* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
    if (self->mSprays != NULL) {
        PrimDelete(self->mSprays);
    }
}

static void LeakStreamMake(LeakStream* self, Texture** textures, Vec4* push) {
    Vec4* point;
    f32 angle;
    s32 i;
    Vec4* spray;
    f32 length;
    Vec4 way;
    s32 k, n;
    PrimVertex* vertex;
    PrimSprite* sprite;
    s16* isNew;

    point = self->mPrim->mPoints[0];
    vertex = self->mPrim->mVertices[0];
    way = *push;
    way.y = 0.0f;
    length = sqrtf(PSVECDotProduct(&way, &way));
    way.x = -(8.0f * way.x) / length;
    way.z = -(8.0f * way.z) / length;
    self->mYaw = atanf(push->z / push->x);
    self->mVelocity = way;
    PSVEC4Add(&self->mStart, &self->mVelocity, &self->mStart);
    self->mLanded = 0;
    self->mTime = 0;
    LeakStreamInitLinks(self, point, point, self->mVelocities);
    for (i = 0; i < kLinks; i++) {
        vertex->u = (s32)(4096.0f * (1.0f / 15.0f * (i / 2)));
        vertex->v = i % 2 << 12;
        vertex->q = 0x1000;
        if (i <= 1) {
            vertex->mFlags = 0x8FFF;
        } else {
            vertex->mFlags = 0xFFF;
        }
        vertex->a = 0x80;
        vertex->r = 0x80;
        vertex->g = 0x80;
        vertex->b = 0x80;
        vertex++;
    }
    memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], kLinks * sizeof(Vec4));
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], kLinks * sizeof(PrimVertex));
    spray = self->mSprays->mPoints[0];
    sprite = self->mSprays->mVertices[0];
    isNew = self->mSprayIsNew;
    for (n = 0; n < kBunches; n++) {
        for (k = 0; k < kInBunch; k++) {
            *spray = self->mStart;
            *isNew = 0;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 4096;
            sprite->v1 = 4096;
            sprite->r = 0x80;
            sprite->g = 0x80;
            sprite->b = 0x80;
            sprite->a = 0;
            angle = 2.0f * PI * Random01();
            self->mSprayAngles[n * kInBunch + k] = angle;
            sprite->mWidth = 64.0f * cosf(angle);
            sprite->mHeight = 64.0f * sinf(angle);
            sprite++;
            spray++;
            isNew++;
        }
    }
    memcpy(self->mSprays->mPoints[1], self->mSprays->mPoints[0], kSprays * sizeof(Vec4));
    memcpy(self->mSprays->mVertices[1], self->mSprays->mVertices[0], kSprays * sizeof(PrimSprite));
}

static s32 LeakStreamInit(LeakStream* self, s32 maps, s32 name, Vec4* at, Vec4* push) {
    Texture* textures[2] = {NULL, NULL};
    Prim* prim;

    textures[0] = TextureFind(0xA8909E);
    if (textures[0] == NULL) {
        return -1;
    }
    prim = self->mPrim = PrimNew(0xB0002, 1, kLinks, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, textures[0]);
    prim->mAlpha = 0x44;
    PrimUseTexture(prim, maps);
    prim->mFlags |= 0xE000;
    textures[1] = TextureFind(0xB8909E);
    if (textures[1] == NULL) {
        return -1;
    }
    prim = self->mSprays = PrimNew(0xA0005, kBunches, kInBunch, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, textures[1]);
    prim->mAlpha = 0x44;
    prim->mFlags |= 0xE000;
    self->mLife = 0xFFFFFF;
    self->mMaps = maps;
    self->mName = name;
    self->mFlags = kStarts;
    self->mStart.x = at->x;
    self->mStart.y = at->y;
    self->mStart.z = at->z;
    self->mGround = 0.0f;
    self->mEnd = lbl_7F493220;
    PrimUseTexture(prim, maps);
    self->mGrounds = MapsGrounds(maps);
    LeakStreamMake(self, textures, push);
    SoundPlayAt(0x21D, at, 1);
    return 0;
}

void* fn_7F22C4B0(s32 maps, s32 name, Vec4* at, TargetDamage* damage) {
    LeakStream* self = ActorNew(6, kActorNoLowMemory, sizeof(LeakStream), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LeakStreamUpdate, (ActorFunc)LeakStreamEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LeakStreamInit(self, maps, name, at, &damage->x00_) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
