#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/GlowDrops.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Runtime/String.h"

/* Drops of something bright: each one grows where it hangs, falls, and bursts into sprites on the floor. Its owner says when another one
   comes (message 0). */

#define ABS(x) ((x) >= 0.0f ? (x) : -(x))

enum { kDrops = 32, kSplashes = 8 };

enum { kDropNone = 0, kDropGrows = 1, kDropFalls = 2, kDropBursts = 3 };

typedef struct GlowDrop {
    s32 mState;                     /* 0x00  kDropNone .. */
    Vec4 mAt;                       /* 0x04 */
    Vec4 mSpeed;                    /* 0x14 */
    Vec4 mSize;                     /* 0x24 */
    f32 mTime;                      /* 0x34  in this state */
} GlowDrop;
CHECK_SIZEOF(GlowDrop, 0x38);

typedef struct GlowDrops {
    Actor mActor;                   /* 0x000 */
    Matrix mPlace;                  /* 0x030 */
    u8 x70_[0x40];                  /* 0x070  not used */
    u8 r, g, b, a;                  /* 0x0B0 */
    f32 mSize;                      /* 0x0B4 */
    f32 mFloor;                     /* 0x0B8 */
    Texture* mTexture;              /* 0x0BC */
    Prim* mPrim;                    /* 0x0C0 */
    GlowDrop mDrops[kDrops];        /* 0x0C4 */
    void* mSplash;                  /* 0x7C4  a SpriteCloud */
} GlowDrops;
CHECK_SIZEOF(GlowDrops, 0x7C8);

static u8 DropsRun(GlowDrops* self);
static u8 DropStart(GlowDrops* self, Vec4* at);
static void DropsFrame(GlowDrops* self);

static void DropsUpdate(GlowDrops* self) {
    if (!DropsRun(self)) {
        ActorEnd(self);
    }
}

static void DropsEnd(GlowDrops* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mSplash != NULL) {
        SpriteCloudFree(self->mSplash);
    }
}

static u8 DropsRun(GlowDrops* self) {
    DropsFrame(self);
    return 1;
}

static void DropsAdd(GlowDrops* self) {
    DropStart(self, &self->mPlace.mRow[3]);
}

static void DropsClear(GlowDrops* self) {
    s32 i;

    for (i = 0; i < kDrops; i++) {
        self->mDrops[i].mState = kDropNone;
    }
    SpriteCloudClear(self->mSplash);
}

static void DropsPlaced(GlowDrops* self) {
}

static void DropsReset(GlowDrops* self) {
    GlowDrop* drop = self->mDrops;
    s32 i;

    for (i = 0; i < kDrops; i++) {
        drop->mState = kDropNone;
        drop->mAt = lbl_7F493220;
        drop->mSpeed = lbl_7F493220;
        drop->mSize = lbl_7F493220;
        drop->mTime = 0.0f;
        drop++;
    }
}

static u8 DropStart(GlowDrops* self, Vec4* at) {
    GlowDrop* drop = self->mDrops;
    s32 i;

    for (i = 0; i < kDrops; i++) {
        if (drop->mState == kDropNone) {
            drop->mState = kDropGrows;
            drop->mAt = *at;
            drop->mSpeed = lbl_7F493220;
            drop->mSize = lbl_7F493220;
            drop->mTime = 0.0f;
            return 1;
        }
        drop++;
    }
    return 0;
}

static void DropsFrame(GlowDrops* self) {
    GlowDrop* drop;
    Vec4* point;
    PrimSprite* sprite;
    s32 count, number, i, k, left;
    u8 isTimed;
    f32 time, fall, pull, lift, length;
    Vec4 middle;
    Vec4 at;
    Vec4 size;
    Vec4 speed;
    Vec4 faster;
    Vec4 way;
    Angles turn;

    time = FrameTime();
    self->mPrim->mBuffer ^= 1;
    lift = 0.0f;                    /* stays what the last growing drop left: the game's mistake */
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    middle = lbl_7F493220;
    count = 0;
    fall = -1.0f * time;
    pull = -0.5f * (time * time);
    drop = self->mDrops;
    for (i = 0; i < kDrops; i++) {
        isTimed = 1;
        switch (drop->mState) {
        case kDropNone:
            break;
        case kDropGrows:
            if (ABS(drop->mTime) < 0.0001f) {
                drop->mSpeed = lbl_7F493220;
            }
            drop->mSize.y = drop->mSize.x = 4.0f * drop->mTime / 20.0f * self->mSize;
            lift = 0.5f * -drop->mSize.y;
            if (drop->mTime >= 19.0f) {
                drop->mState = kDropFalls;
                isTimed = 0;
                drop->mAt.y += lift;
                drop->mTime = 0.0f;
            }
            break;
        case kDropFalls:
            drop->mSpeed.y += fall;
            if (drop->mAt.y <= self->mFloor) {
                drop->mState = kDropBursts;
                isTimed = 0;
                drop->mAt.y = self->mFloor;
                drop->mTime = 0.0f;
            }
            break;
        case kDropBursts:
            if (ABS(drop->mTime) < 0.0001f) {
                drop->mSpeed = lbl_7F493220;
            }
            for (k = 0; k < kSplashes; k++) {
                at = drop->mAt;
                size.y = size.x = self->mSize * (20.0f + 10.0f * Random01());
                number = SpriteCloudAdd(self->mSplash, &at, &size, self->a * 48 / 255);
                if (number >= 0) {
                    Random01();
                    length = time * (self->mSize * (4.0f + Random01()));
                    way.x = 0.0f;
                    way.y = 0.0f;
                    way.z = 1.0f;
                    turn.x = (Random() & 0x3FF) + 0xA00;
                    turn.y = Random() & 0xFFF;
                    turn.z = 0;
                    TransformMake(&lbl_7F493220, &turn);
                    TransformPoints(&way, &way, 1);
                    speed.x = way.x * length;
                    speed.y = way.y * length;
                    speed.z = way.z * length;
                    SpriteCloudSetSpeed(self->mSplash, number, &speed);
                    faster.x = 0.0f;
                    faster.y = pull;
                    faster.z = 0.0f;
                    SpriteCloudSetPull(self->mSplash, number, &faster);
                    SpriteCloudSetColor(self->mSplash, number, self->r, self->g, self->b);
                }
            }
            if (ABS(drop->mTime) < 0.0001f) {
                drop->mState = kDropNone;
                isTimed = 0;
            }
            break;
        }
        if (drop->mState != kDropNone) {
            drop->mAt.x += drop->mSpeed.x;
            drop->mAt.y += drop->mSpeed.y;
            drop->mAt.z += drop->mSpeed.z;
            *point = drop->mAt;
            point->y += lift;
            middle.x += point->x;
            middle.y += point->y;
            middle.z += point->z;
            point++;
            sprite->mWidth = drop->mSize.x;
            sprite->mHeight = drop->mSize.y;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 4096;
            sprite->v1 = 4096;
            sprite->r = self->r;
            sprite->g = self->g;
            sprite->b = self->b;
            sprite->a = self->a;
            sprite++;
            count++;
            if (isTimed) {
                drop->mTime += time;
            }
        }
        drop++;
    }
    left = kDrops - count;
    middle.x /= (f32)count;
    middle.y /= (f32)count;
    middle.z /= (f32)count;
    memset(sprite, 0, left * sizeof(PrimSprite));
    for (i = 0; i < left; i++) {
        *point = middle;
        point++;
    }
}

static CloudSetup sSetup = {13, 48, 2};

static s32 DropsInit(GlowDrops* self, Matrix* place, u32 color, f32 size, f32 floor) {
    self->mPlace = *place;
    color = ColorBrightened(color);
    self->r = color;
    self->g = color >> 8;
    self->b = color >> 16;
    self->a = (s32)(color >> 24) * 255 / 128;
    self->mSize = size;
    self->mFloor = floor;
    self->mTexture = NULL;
    self->mPrim = NULL;
    self->mSplash = NULL;
    self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, 1, kDrops, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    self->mTexture = TextureFind(0x83D5C4);
    self->mPrim->mPriority = 0;
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = BlendMode(2);
    memset(self->mPrim->mPoints[0], 0, kDrops * sizeof(Vec4));
    memset(self->mPrim->mPoints[1], 0, kDrops * sizeof(Vec4));
    memset(self->mPrim->mVertices[0], 0, kDrops * sizeof(PrimSprite));
    memset(self->mPrim->mVertices[1], 0, kDrops * sizeof(PrimSprite));
    self->mPrim->mFlags |= 0xE000;
    self->mSplash = NewSpriteCloud(sSetup.mKind, sSetup.mCount, sSetup.mBlend);
    if (self->mSplash == NULL) {
        return -1;
    }
    SpriteCloudRun(self->mSplash, 1);
    SpriteCloudShow(self->mSplash, 1);
    DropsPlaced(self);
    DropsReset(self);
    return 0;
}

static s32 DropsMessage(GlowDrops* self, s32 message, s32 value) {
    switch (message) {
    case kDropsAdd:
        DropsAdd(self);
        break;
    case kDropsClear:
        DropsClear(self);
        break;
    case kDropsPlace:
        self->mPlace = *(Matrix*)value;
        DropsPlaced(self);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewGlowDrops(Matrix* place, u32 color, f32 size, f32 floor) {
    GlowDrops* self;

    if (!EffectsAreFull()) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(GlowDrops), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DropsUpdate, (ActorFunc)DropsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DropsInit(self, place, color, size, floor) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)DropsMessage);
    }
    return self;
}
