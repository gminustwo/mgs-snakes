#include "Game/LensSnow.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/LampPlaces.h"
#include "Game/Rappel.h"
#include "Game/Status.h"
#include "Game/WaterDrops.h"
#include "Game/WhiteFlash.h"
#include "Game/Wind.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Snow on the camera's glass. */

enum { kTextures = 3, kMostFlakes = 30 };

#define DEPTH 51.0f                 /* they hang so far in front of the eye */
#define EDGE 1.1f                   /* 1 is the picture's */

typedef struct LensSnow {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 mScript;                    /* 0x034 */
    Prim* mPrims[kTextures];        /* 0x038 */
    s32 mTimes[kMostFlakes];        /* 0x044  frames until it has melted */
    s32 mSizes[kMostFlakes];        /* 0x0BC */
    f32 mX[kMostFlakes];            /* 0x134  -1 to 1 */
    f32 mY[kMostFlakes];            /* 0x1AC */
    f32 mScaleX, mScaleY;           /* 0x224 */
    f32 mCosines[8];                /* 0x22C  of the eighths of a half circle, times -1; not used, like the sines */
    f32 mSines[8];                  /* 0x24C */
    u8 x26c_[8];
    s32 mWait;                      /* 0x274  frames until one comes that is there for a frame only */
    s32 x278_;                      /* 0x278  0 */
    u8 x27c_[8];
    s32 mIsHidden;                  /* 0x284 */
    s32 mIsFull;                    /* 0x288  1: it doesn't matter where the camera looks */
    s32 x28c_;                      /* 0x28C  not used */
    s32 mIsAnywhere;                /* 0x290  1: also under a roof */
    s32 mPrimCount;                 /* 0x294 */
    s32 mCount;                     /* 0x298  flakes of each */
} LensSnow;
CHECK_SIZEOF(LensSnow, 0x29C);

static Angles sAngles = {0, 0, 0};  /* 7F47F130  of the way the snow falls */
static f32 sPart = 1.0f;            /* 7F47F138  of the flakes that are used */

static void LensSnowReadMessages(LensSnow* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsHidden = 1;
            break;
        case 1:
            self->mIsHidden = 0;
            break;
        case 2:
            self->mIsFull = 1;
            break;
        case 3:
            self->mIsFull = 0;
            break;
        case 4:
            self->x28c_ = 1;
            break;
        case 5:
            self->x28c_ = 0;
            break;
        case 6:
            self->x28c_ = 0;
            break;
        case 7:
            self->x28c_ = 1;
            break;
        case 8:
            self->mIsAnywhere = 1;
            break;
        }
        message--;
    }
}

static f32 VectorsDot(const Vec4* a, const Vec4* b) {
    return PSVECDotProduct(b, a);
}

static void LensSnowUpdate(LensSnow* self) {
    s32 random;
    f32 slope;
    f32* x;
    s32 i, n;
    Camera* view;
    s32 k;
    f32 much;
    f32* y;
    s32* time;
    s32 most, buffer;
    s32* size;
    PrimSprite* sprite;
    s32 isGone;
    Vec4* point;
    f32 zoom;
    s32 shown, rest;
    Prim* prim;
    s32 chance;
    Angles angles = {0, 0, 0};
    Vec4 look = {0.0f, 0.0f, 0.0f, 0.0f};
    Vec4 way = {0.0f, 0.0f, 0.0f, 0.0f};

    LensSnowReadMessages(self);
    zoom = gChannels[0].mZoom > 4.0f ? 4.0f : gChannels[0].mZoom;
    self->mScaleX = DEPTH / zoom;
    self->mScaleY = DEPTH / (1.1666666f * gChannels[0].mWidth / gChannels[0].mHeight) / zoom;
    if (gState->x15b0_ == 0x19) {
        isGone = fn_7F0B3544() ? 0 : 1;
    } else {
        isGone = (SnakeStatus(0x4000, 0) && SnakeStatus(1, 0) || !SnakeStatus(3, 0)) ? 1 : 0;
    }
    if (!GameStatus(0x10000000) && (isGone || !self->mIsAnywhere && gSnakeControl->mFound & 2) || lbl_80575D60 || self->mIsHidden) {
        time = self->mTimes;
        for (i = 0; i < self->mPrimCount; i++) {
            prim = self->mPrims[i];
            prim->mBuffer ^= 1;
            prim->mFlags |= kPrimHidden | kPrimHidden << 1;
            for (k = 0; k < self->mCount; k++) {
                *time++ = 0;
            }
        }
        return;
    }
    for (i = 0; i < self->mPrimCount; i++) {
        prim = self->mPrims[i];
        prim->mBuffer ^= 1;
        prim->mFlags &= ~kPrimHidden;
        PrimUseTexture(prim, gTextureSet);
    }
    look = gChannels[0].mCamera.mRow[3];
    self->x278_ = 0;
    look.x = 0.0f;
    look.y = 0.0f;
    look.z = 1.0f;
    TransformSet(&gChannels[0].mCamera);
    TransformDirections(&look, &look, 1);
    angles.x = sAngles.x;
    angles.y = sAngles.y;
    angles.z = 0;
    way.x = 0.0f;
    way.y = 0.0f;
    way.z = -1.0f;
    TransformMake(&lbl_7F493220, &angles);
    TransformDirections(&way, &way, 1);
    if (self->mIsFull) {
        much = 1.0f;
    } else {
        much = VectorsDot(&look, &way);
    }
    look.x *= much;
    look.y *= much;
    look.z *= much;
    /* how it moves over the glass; nothing uses it */
    way.x = look.x - way.x;
    way.y = look.y - way.y;
    way.z = look.z - way.z;
    TransformSet(&gChannels[0].mView);
    TransformDirections(&way, &way, 1);
    Random();
    self->mWait--;
    shown = self->mCount * sPart;
    rest = self->mCount - shown;
    x = self->mX;
    y = self->mY;
    time = self->mTimes;
    for (i = 0; i < self->mPrimCount; i++) {
        buffer = 1 - self->mPrims[i]->mBuffer;
        prim = self->mPrims[i];
        point = prim->mPoints[buffer];
        for (k = 0; k < self->mCount; k++) {
            if (*time > 0) {
                if (*x < -EDGE || *y < -EDGE || *x > EDGE || *y > EDGE) {
                    *time = -1;
                } else {
                    (*time)--;
                    if (*time <= 0) {
                        WaterDropAdd(256.0f * *x + 256.0f, 224.0f * (-1.0f * *y) + 224.0f, 256, 1.5f, 1.5f);
                    }
                }
            } else {
                random = (u32)Random() >> 8;
                if (much > 0.0f) {
                    view = ViewGet(0);
                    slope = view->mTarget.y - view->mEye.y;
                    if (lbl_80575904 == 1) {
                        chance = random % 16;
                    } else if (lbl_80575904 == 0) {
                        chance = random % 64;
                    }
                    if (slope < -128.0f) {
                        most = -(128.0f + (slope < -640.0f ? -640.0f : slope));
                        chance = random % (most < 16 ? 16 : most);
                    }
                    if (chance == 0) {
                        point->w = 1.0f;
                        *time = 90.0f * (0.5f + 0.5f * Random01());
                        *x = EDGE * RandomBothWays();
                        *y = EDGE * RandomBothWays();
                    } else if (self->mWait < 0) {
                        point->w = 2.0f;
                        self->mWait = Random() >> 8 & 0xFF;
                        *x = RandomBothWays();
                        *y = -Random01();
                    } else {
                        point->w = 0.0f;
                    }
                } else {
                    point->w = 0.0f;
                }
            }
            point->x = *x * self->mScaleX;
            point->y = *y * self->mScaleY;
            point->z = -DEPTH;
            point++;
            x++;
            y++;
            time++;
        }
        /* The game's mistakes: always the first copy of the points, and only its first point; the times and sizes of the first texture's
           flakes. The next texture's flakes then go on with the times from here, not with their own. */
        point = prim->mPoints[0];
        time = self->mTimes;
        size = self->mSizes;
        sprite = prim->mVertices[buffer];
        for (n = 0; n < shown; n++) {
            if (point->w != 0.0f) {
                sprite->a = *time * 64 / 90;
                sprite->mWidth = sprite->mHeight = *size;
            } else if (Random() >> 8 & 0xFFF) {
                sprite->a = 0;
                sprite->mWidth = sprite->mHeight = *size;
            } else if (much > 0.5f) {
                sprite->a = 0x40;
                sprite->mWidth = sprite->mHeight = *size;
            }
            size++;
            time++;
            sprite++;
        }
        for (n = rest; n > 0; n--) {
            sprite->a = 0;
            sprite->mWidth = sprite->mHeight = 0;
            sprite++;
        }
    }
}

static void LensSnowEnd(LensSnow* self) {
    s32 i;

    for (i = 0; i < self->mPrimCount; i++) {
        fn_7F1C6BB4(self->mPrims[i]);
    }
    lbl_8057F448 = NULL;
}

static s32 LensSnowSetPrim(LensSnow* self, Prim* prim, Texture* texture) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < self->mCount; i++) {
        point->x = 0.0f;
        point->y = 0.0f;
        point->z = -DEPTH;
        point++;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        sprite->r = 0x40;
        sprite->g = 0x40;
        sprite->b = 0x40;
        sprite->a = 0x40;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], self->mCount * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], self->mCount * sizeof(PrimSprite));
    return 1;
}

static s32 LensSnowInit(LensSnow* self) {
    Texture* textures[kTextures];
    s32 i, k;
    s32* size;
    s32* time;
    Prim* prim;
    f32 angle;

    self->mPrimCount = ScriptNumber('p', kTextures);
    self->mCount = ScriptNumber('v', kMostFlakes / kTextures);
    self->mWait = 0;
    self->mIsFull = 0;
    textures[0] = TextureFind(0xBA791B);
    textures[1] = TextureFind(0xBA791C);
    textures[2] = TextureFind(0xBA791E);
    time = self->mTimes;
    size = self->mSizes;
    for (i = 0; i < self->mPrimCount; i++) {
        prim = self->mPrims[i] = PrimNew(kPrimSprites | kPrimInView | kPrimTextured | kPrimBlended, 1, self->mCount, 0);
        if (prim == NULL) {
            return -1;
        }
        LensSnowSetPrim(self, prim, textures[i]);
        prim->mFlags |= 0xE000;
        prim->mPriority = 0;
        for (k = 0; k < self->mCount; k++) {
            *size++ = 1.0f + 3.0f * Random01();
            *time++ = 0;
        }
    }
    for (i = 0; i < 8; i++) {
        angle = 0.3926991f * i;
        self->mCosines[i] = -cosf(angle);
        self->mSines[i] = sinf(angle);
    }
    self->x28c_ = 1;
    if (ScriptFind('l') != NULL) {
        if (ScriptNextNumber() != 0) {
            self->x28c_ = 0;
        }
    }
    if (ScriptFind('i') != NULL) {
        self->mIsHidden = ScriptNextNumber();
    } else {
        self->mIsHidden = 0;
    }
    self->mIsAnywhere = 0;
    return 0;
}

void* NewLensSnow(s32 name, s32 script) {
    LensSnow* self;

    /* Game/LampPlaces.c takes it for an actor of its own */
    if (lbl_8057F448 != NULL) {
        ActorEnd(lbl_8057F448);
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(LensSnow), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LensSnowUpdate, (ActorFunc)LensSnowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mScript = script;
        if (LensSnowInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    lbl_8057F448 = (LampPlaces*)self;
    return self;
}
