#include "Game/WaterBubbles.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Game/Camera.h"
#include "Game/Effects.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Small bubbles (or dust) in the water around the camera: they rise and tremble in a box in front of it, and what leaves the box comes
 * back somewhere else in it. Nothing is seen from above the water (lbl_80556DEC). Made by a script or for a scene. */

enum { kGroup = 256, kNoise = 0x200, kRows = 8 };

#define kBox 1600.0f                    /* how long its sides are */
#define gNoise ((f32*)&gScratchpad[0x2000])

typedef struct WaterBubbles {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mScript;                    /* 0x34  not used here */
    s32 mGroups;                    /* 0x38  of 256 */
    s32 mFrames;                    /* 0x3C  from the scene; not used here */
    s32 mIsOff;                     /* 0x40 */
    u32 mColor;                     /* 0x44  red is the highest byte */
    Vec4 mHigh;                     /* 0x48  the box, from its middle */
    Vec4 mLow;                      /* 0x58 */
    Prim* mPrim;                    /* 0x68 */
    s32 mIsOfScene;                 /* 0x6C  always seen, gets no messages */
    f32 mRise;                      /* 0x70  mm a frame, for each mm of its size, */
    f32 mTremble;                   /* 0x74  and to the sides */
    f32 mMostSize;                  /* 0x78 */
    f32 mSize;                      /* 0x7C  the smallest, */
    f32 mSizeRange;                 /* 0x80  and how much can be added */
} WaterBubbles;
CHECK_SIZEOF(WaterBubbles, 0x84);

static void WaterBubblesReadMessages(WaterBubbles* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsOff = 1;
            break;
        case 1:
            self->mIsOff = 0;
            break;
        }
        message--;
    }
}

static void WaterBubblesUpdate(WaterBubbles* self) {
    Prim* prim = self->mPrim;
    Camera* camera;
    s32 n;
    Vec4* point;
    s32 k;
    f32* next;
    s32 i, j;
    Vec4* at;
    Vec4* from;
    f32* noise;
    Vec4 high, low, place, middle;
    Vec4* to;
    Vec4 eye, target, way;

    if (!self->mIsOfScene) {
        WaterBubblesReadMessages(self);
    }
    place = gChannels[kChannelMain].mCamera.mRow[3];
    if (!self->mIsOfScene) {
        if (self->mIsOff || place.y > 2000.0f + lbl_80556DEC) {
            prim->mFlags |= 0x3000;
            return;
        }
        prim->mFlags &= ~0x3000;
    }
    camera = ViewGet(0);
    target = camera->mTarget;
    eye = camera->mEye;
    PSVEC4Subtract(&target, &eye, &way);
    VecNormalize(&way, &way);
    PSVEC4Scale(&way, &middle, 1000.0f);
    PSVEC4Add(&middle, &eye, &middle);
    PSVEC4Add(&middle, &self->mHigh, &high);
    PSVEC4Add(&middle, &self->mLow, &low);
    if (high.y > lbl_80556DEC - (self->mSize + self->mSizeRange)) {
        high.y = lbl_80556DEC;
        low.y = lbl_80556DEC - kBox;
    }
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    from = prim->mPoints[1 - prim->mBuffer];
    to = prim->mPoints[prim->mBuffer];
    if (self->mTremble != 1.0f) {
        fn_7F1C77B0(gNoise, kNoise);
        for (k = 0; k < self->mGroups; k++) {
            point = to;
            noise = gNoise;
            for (i = 0; i < kGroup; i++) {
                if (BoxHolds(point, &high, &low)) {
                    point->x = self->mTremble * (point->w * noise[0]) + from->x;
                    point->y = point->w * self->mRise + from->y;
                    point->z = self->mTremble * (point->w * noise[1]) + from->z;
                    noise += 2;
                } else {
                    point->x = kBox * Random01() + low.x;
                    point->y = kBox * Random01() + low.y;
                    point->z = kBox * Random01() + low.z;
                }
                point++;
                from++;
            }
            to += kGroup;
        }
    } else {
        fn_7F1C77B0(gNoise, kNoise);
        for (n = 0; n < self->mGroups; n++) {
            at = to;
            next = gNoise;
            for (j = 0; j < kGroup; j++) {
                if (BoxHolds(at, &high, &low)) {
                    at->x += at->w * next[0];
                    at->y += at->w * self->mRise;
                    at->z += at->w * next[1];
                    next += 2;
                } else {
                    at->x = kBox * Random01() + low.x;
                    at->y = kBox * Random01() + low.y;
                    at->z = kBox * Random01() + low.z;
                }
                at++;
            }
            to += kGroup;
        }
    }
}

static void WaterBubblesEnd(WaterBubbles* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 WaterBubblesMake(WaterBubbles* self, Prim* prim, Texture* texture) {
    s32 alpha;
    Vec4* point;
    Vec4* points0;
    Vec4* points1;
    PrimSprite* sprite;
    PrimSprite* sprites0;
    PrimSprite* sprites1;
    s32 k;
    s32 i;
    s32 r;
    s32 g;
    s32 b;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    alpha = GameStatus(0x10000000) ? 0x20 : 0x20;        /* the same either way */
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    sprites0 = prim->mVertices[0];
    sprites1 = prim->mVertices[1];
    r = self->mColor >> 24;
    g = self->mColor >> 16 & 0xFF;
    b = self->mColor >> 8 & 0xFF;
    for (k = 0; k < self->mGroups; k++) {
        point = points0;
        sprite = sprites0;
        for (i = 0; i < kGroup; i++) {
            f32 part = Random01();
            s32 size;

            part = part * (part * part);
            point->w = part * self->mSizeRange + self->mSize;
            if (point->w > self->mMostSize) {
                point->w = self->mMostSize;
            }
            size = point->w;
            sprite->mWidth = size;
            sprite->mHeight = size;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = r;
            sprite->g = g;
            sprite->b = b;
            sprite->a = alpha;
            point++;
            sprite++;
        }
        memcpy(points1, points0, kGroup * sizeof(Vec4));
        memcpy(sprites1, sprites0, kGroup * sizeof(PrimSprite));
        points0 += kGroup;
        points1 += kGroup;
        sprites0 += kGroup;
        sprites1 += kGroup;
    }
    return 1;
}

static s32 WaterBubblesInit(WaterBubbles* self) {
    Prim* prim;
    Texture* texture;

    self->mHigh.z = self->mHigh.y = self->mHigh.x = kBox / 2.0f;
    self->mLow.z = self->mLow.y = self->mLow.x = -kBox / 2.0f;
    if (ScriptFind('i') != NULL) {
        self->mIsOff = ScriptNextNumber();
    } else {
        self->mIsOff = 0;
    }
    if (ScriptFind('c') != NULL) {
        self->mColor = ScriptNextNumber() << 24;
        self->mColor |= ScriptNextNumber() << 16;
        self->mColor |= ScriptNextNumber() << 8;
        self->mColor |= 0x20;
    } else {
        self->mColor = 0x60668020;
    }
    if (ScriptFind('s') != NULL) {
        self->mRise = ScriptNextNumber();
        self->mRise /= 1000.0f;
        self->mTremble = ScriptNextNumber();
        self->mTremble /= 1000.0f;
        self->mMostSize = ScriptNextNumber();
        self->mMostSize /= 1000.0f;
        self->mSize = ScriptNextNumber();
        self->mSizeRange = ScriptNextNumber();
    } else {
        self->mRise = -kGravity / 4.0f;
        self->mTremble = 1.0f;
        self->mMostSize = 1.0f;
        self->mSize = 5.0f;
        self->mSizeRange = 20.0f;
    }
    texture = TextureFind(0x36D73B);
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, self->mGroups * kRows, kGroup / kRows, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    if (!WaterBubblesMake(self, prim, texture)) {
        return -1;
    }
    prim->mAlpha = 0x48;
    return 0;
}

void* NewWaterBubbles(s32 name, s32 script) {
    WaterBubbles* self;
    s32 groups;

    if (ScriptFind('n') != NULL) {
        groups = ScriptNextNumber();
    } else {
        groups = 2;
    }
    self = ActorNew(9, kActorNoLowMemory, sizeof(WaterBubbles), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterBubblesUpdate, (ActorFunc)WaterBubblesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        fn_7F1C77B0(gNoise, 0);
        self->mName = name;
        self->mScript = script;
        self->mGroups = groups;
        self->mIsOfScene = 0;
        if (WaterBubblesInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static s32 WaterBubblesMessage(WaterBubbles* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mIsOff = 0;
        break;
    case 1:
        self->mIsOff = 1;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 WaterBubblesInitOfScene(WaterBubbles* self) {
    Prim* prim;
    Texture* texture;

    self->mHigh.z = self->mHigh.y = self->mHigh.x = kBox / 2.0f;
    self->mLow.z = self->mLow.y = self->mLow.x = -kBox / 2.0f;
    self->mIsOff = 0;
    self->mColor = 0x60668020;      /* the caller's color is lost: the game's mistake */
    self->mTremble = 1.0f;
    self->mMostSize = 1.0f;
    self->mSize = 5.0f;
    self->mSizeRange = 20.0f;
    self->mRise = -kGravity / 4.0f;
    texture = TextureFind(0x36D73B);
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, self->mGroups * kRows, kGroup / kRows, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    if (!WaterBubblesMake(self, prim, texture)) {
        return -1;
    }
    prim->mAlpha = 0x48;
    return 0;
}

void* fn_7F1D6768(s32 frames, u32 color, s32 groups) {
    WaterBubbles* self = ActorNew(9, kActorNoLowMemory, sizeof(WaterBubbles), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterBubblesUpdate, (ActorFunc)WaterBubblesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        fn_7F1C77B0(gNoise, 0);
        self->mGroups = groups;
        self->mFrames = frames;
        self->mColor = color;
        self->mIsOfScene = 1;
        if (WaterBubblesInitOfScene(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)WaterBubblesMessage);
    }
    return self;
}
