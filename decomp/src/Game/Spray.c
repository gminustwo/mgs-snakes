#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Control.h"
#include "Game/SmokePlume.h"
#include "Game/SoundPlace.h"
#include "Game/Spray.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Drops that splash up around a place that sinks, and smoke that rises there and drifts with the wind. Once it could also be a jet that
   hurts Snake and has walls around it; nothing sets those fields any more. */

enum { kDrops = 160, kSmokes = 192, kDropSounds = 8 };

enum { kSprayOn = 0, kSprayHidden = 1, kSprayOver = 2 };        /* mState */

typedef struct SprayDrop {
    Vec4 mVelocity;                 /* 0x00 */
    f32 mSize;                      /* 0x10 */
    f32 mAngle;                     /* 0x14 */
    f32 mTurn;                      /* 0x18  a frame */
} SprayDrop;
CHECK_SIZEOF(SprayDrop, 0x1C);

typedef struct Spray {
    Actor mActor;                   /* 0x0000 */
    s32 mName;                      /* 0x0030  for messages, 0: none */
    s32 x34_;
    Prim* mDropPrim;                /* 0x0038 */
    SprayDrop mDrops[kDrops];            /* 0x003C */
    s32 x11bc_;
    Vec4 mPlace;                    /* 0x11C0 */
    f32 mWidth;                     /* 0x11D0  of the drops' ring */
    f32 mSmokeWidth;                /* 0x11D4 */
    f32 x11d8_;
    f32 mSpeed;                     /* 0x11DC  of the drops */
    Vec4 mWind;                     /* 0x11E0 */
    s32 mIsFalling;                 /* 0x11F0  1: the drops don't gain height, and no walls (a guess); always */
    s32 x11f4_, x11f8_;             /* 0x11F4 */
    s32 mTime;                      /* 0x11FC  frames */
    Prim* mSmokePrim;               /* 0x1200 */
    Vec4 mSmokeSteps[kSmokes];      /* 0x1204 */
    s32 mNextSmoke;                 /* 0x1E04 */
    s32 x1e08_;                     /* 0x1E08  5 */
    s32 mState;                     /* 0x1E0C  kSprayOn ... */
    s32 mHasWalls;                  /* 0x1E10 */
    s32 x1e14_[2];
    void* mWalls[4];                /* 0x1E1C */
    s32 mHurtTime;                  /* 0x1E2C  frames that it still hurts Snake */
    u8 x1e30_[0x1C0];
    s32 mSound;                     /* 0x1FF0  one of sSounds, -1: none */
    s32 mSoundTime;                 /* 0x1FF4  frames until it is heard again */
    s32 mDropTime;                  /* 0x1FF8  frames, 0 for both: forever */
    s32 mSmokeTime;                 /* 0x1FFC */
    s32 mDropFade;                  /* 0x2000 */
    s32 mSmokeFade;                 /* 0x2004 */
    s32 x2008_[2];
} Spray;
CHECK_SIZEOF(Spray, 0x2010);
CHECK_OFFSETOF(Spray, mPlace, 0x11C0);
CHECK_OFFSETOF(Spray, mSmokeSteps, 0x1204);
CHECK_OFFSETOF(Spray, mWalls, 0x1E1C);
CHECK_OFFSETOF(Spray, mSound, 0x1FF0);

#define kPi 3.1415937f
#define kHalfPi 1.5707964f

static s32 sIsHurting;              /* 80573030 */

static s32 sSounds[kDropSounds] = {0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8};

static void SprayReadMessages(Spray* self) {
    Message* message;
    s32 i, count;

    if (self->mName != 0) {
        count = MessagesFor(self->mName, &message);
        for (i = 0; i < count; i++) {
            switch (message->mWords[0]) {
            case 0:
                self->mState = kSprayOn;
                break;
            case 1:
                self->mState = kSprayHidden;
                break;
            case 2:
                self->mState = kSprayOver;
                break;
            }
            message++;
        }
    }
}

static void SprayReadHurtMessages(Spray* self) {
    Message* message;
    s32 i, count;

    count = MessagesFor(0xD9D9A0, &message);
    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 0:
            self->mHurtTime = 0;
            sIsHurting = 0;
            break;
        }
        message++;
    }
}

static void SprayMoveDrops(Spray* self) {
    s32 i, buffer;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    PrimSprite* spriteBefore;
    SprayDrop* drop;
    s32 isFourth;
    f32 share, height;

    i = 0;
    drop = self->mDrops;
    self->mDropPrim->mBuffer ^= 1;
    buffer = self->mDropPrim->mBuffer;
    point = self->mDropPrim->mPoints[buffer];
    before = self->mDropPrim->mPoints[1 - buffer];
    sprite = self->mDropPrim->mVertices[buffer];
    spriteBefore = self->mDropPrim->mVertices[1 - buffer];
    isFourth = self->mTime % 4 == 0;
    for (; i < kDrops; i++) {
        if (spriteBefore->a > 20) {
            PSVEC4Add(before, &drop->mVelocity, point);
            drop->mVelocity.x = 12.5f * RandomBothWays();
            drop->mVelocity.z = 12.5f * RandomBothWays();
            height = SinFolded(kHalfPi + drop->mAngle);
            sprite->mWidth = drop->mSize * height;
            sprite->mHeight = drop->mSize * height;
            drop->mAngle += drop->mTurn;
            if (drop->mAngle > kPi) {
                drop->mAngle -= 2.0f * kPi;
            } else if (drop->mAngle < -kPi) {
                drop->mAngle += 2.0f * kPi;
            }
            if (sprite->a > 15) {
                drop->mSize *= 0.985f;
                if (self->mIsFalling != 1) {
                    drop->mVelocity.y += 0.5f;
                }
                if (isFourth) {
                    sprite->a = spriteBefore->a - 1;
                } else {
                    sprite->a = spriteBefore->a;
                }
            } else {
                drop->mSize *= 0.8f;
                if (self->mIsFalling != 1) {
                    drop->mVelocity.y += 0.5f;
                }
                sprite->a = spriteBefore->a - 1;
            }
        } else if (self->mIsFalling != 1 || self->mSound < 0) {
            *point = self->mPlace;
            point->x += self->mWidth * RandomBothWays();
            point->z += self->mWidth * RandomBothWays();
            share = 0.5f * RandomBothWays() + 0.5f;
            drop->mSize = 1.4f * (self->mWidth * (0.5f + share));
            drop->mAngle = kPi / 2.0f;
            drop->mVelocity.x = 5.0f / 6.0f * self->mSpeed * RandomBothWays();
            drop->mVelocity.y = 2.0f / 3.0f * self->mSpeed + self->mSpeed * (1.0f - share);
            drop->mVelocity.z = 5.0f / 6.0f * self->mSpeed * RandomBothWays();
            PSVEC4Scale(&drop->mVelocity, &drop->mVelocity, 0.5f);
            height = SinFolded(kHalfPi + drop->mAngle);
            sprite->mWidth = drop->mSize * height;
            sprite->mHeight = drop->mSize * height;
            sprite->a = (Random() & 0x1F) + 20;
        } else if (sprite->a != 0) {
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->a = 0;
        }
        point++;
        before++;
        sprite++;
        spriteBefore++;
        drop++;
    }
    self->mPlace.y -= 2000 / self->mDropTime;
}

static void SprayMoveSmoke(Spray* self) {
    s32 buffer;
    Vec4* newPoint;
    PrimSprite* newSprite;
    Vec4* newStep;
    s32 i;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    PrimSprite* spriteBefore;
    Vec4* step;
    Vec4 wind, drift;

    step = self->mSmokeSteps;
    self->mSmokePrim->mBuffer ^= 1;
    buffer = self->mSmokePrim->mBuffer;
    point = self->mSmokePrim->mPoints[buffer];
    before = self->mSmokePrim->mPoints[1 - buffer];
    sprite = self->mSmokePrim->mVertices[buffer];
    spriteBefore = self->mSmokePrim->mVertices[1 - buffer];
    PSVEC4Scale(&lbl_7F47ED28, &wind, 20.0f / lbl_7F47ED40);
    wind.y = 0.0f;
    self->mWind.x = 0.98f * self->mWind.x + 0.02f * wind.x;
    self->mWind.y = 0.98f * self->mWind.y + 0.02f * wind.y;
    self->mWind.z = 0.98f * self->mWind.z + 0.02f * wind.z;
    for (i = 0; i < kSmokes; i++) {
        if (spriteBefore->a != 0) {
            PSVEC4Add(before, step, point);
            point->x += 0.5f * step->y * RandomBothWays();
            point->z += 0.5f * step->y * RandomBothWays();
            PSVEC4Scale(&self->mWind, &drift, 0.2f * RandomBothWays() + 1.0f);
            PSVEC4Add(point, &drift, point);
            step->x *= 0.99f;
            step->z *= 0.99f;
            sprite->a = spriteBefore->a - 1;
        } else {
            sprite->a = 0;
        }
        point++;
        before++;
        step++;
        sprite++;
        spriteBefore++;
    }
    if (self->mTime % 2 == 0) {
        newPoint = &self->mSmokePrim->mPoints[buffer][self->mNextSmoke];
        newSprite = &((PrimSprite*)self->mSmokePrim->mVertices[buffer])[self->mNextSmoke];
        newStep = &self->mSmokeSteps[self->mNextSmoke];
        *newPoint = self->mPlace;
        newPoint->x += self->mSmokeWidth * RandomBothWays();
        newPoint->z += self->mSmokeWidth * RandomBothWays();
        newPoint->y += 750.0f * RandomBothWays() + 750.0f;
        newStep->y = 12.5f * RandomBothWays() + 50.0f;
        newStep->x += 0.2f * newStep->y * RandomBothWays();
        newStep->z += 0.2f * newStep->y * RandomBothWays();
        newSprite->a = (Random() & 0xF) + 0x20;
    }
    if (++self->mNextSmoke >= kSmokes) {
        self->mNextSmoke = 0;
    }
    self->mPlace.y -= 3000 / self->mSmokeTime;
}

static void SprayPlaySound(Spray* self) {
    if (self->mSoundTime <= 0) {
        SoundPlayAt(sSounds[self->mSound], &self->mPlace, 0);
        self->mSoundTime = (u32)Random() % 10 + 6;
    } else {
        self->mSoundTime--;
    }
}

static void SprayFadeSmoke(Spray* self) {
    PrimSprite* sprite = self->mSmokePrim->mVertices[self->mSmokePrim->mBuffer];
    s32 i;
    s32 alpha;

    for (i = 0; i < kSmokes; i++) {
        alpha = sprite->a;
        if (alpha > 20) {
            alpha = 10;
        }
        if (--alpha < 0) {
            alpha = 0;
        }
        sprite->a = alpha;
        sprite++;
    }
}

static void SprayFadeDrops(Spray* self) {
    PrimSprite* sprite = self->mDropPrim->mVertices[self->mDropPrim->mBuffer];
    s32 i;
    s32 alpha;

    for (i = 0; i < kDrops; i++) {
        alpha = sprite->a;
        if (alpha > 20) {
            alpha = 10;
        }
        if (--alpha < 0) {
            alpha = 0;
        }
        sprite->a = alpha;
        sprite++;
    }
}

static void SprayUpdate(Spray* self) {
    Vec4 way;
    Vec4 seen;

    SprayReadMessages(self);
    if (self->mSound >= 0) {
        PSVEC4Subtract(&gSnakePosition, &self->mPlace, &way);
        if (PSVECDotProduct(&way, &way) < 3000.0f * 3000.0f) {
            SprayPlaySound(self);
        }
    }
    if (self->mHurtTime > 0) {
        if ((gState->mFrames & 0xF) == 0) {
            lbl_8058093C = -1;
        }
        if (--self->mHurtTime == 0) {
            sIsHurting = 0;
        } else {
            SprayReadHurtMessages(self);
        }
    }
    if (self->mState == kSprayHidden) {
        self->mDropPrim->mHidden |= 0x3000;
        self->mSmokePrim->mHidden |= 0x3000;
        return;
    }
    /* where the camera sees it: nobody looks at the results any more */
    TransformSet(&gChannels[kChannelMain].mWorldToScreen);
    TransformPoints(&self->mPlace, &seen, 1);
    AbsF(seen.x / seen.w);
    AbsF(seen.y / seen.w);
    PSVEC4Subtract(&gChannels[kChannelMain].mCamera.mRow[3], &self->mPlace, &way);
    self->mDropPrim->mHidden &= ~0x3000;
    self->mSmokePrim->mHidden &= ~0x3000;
    if (self->mDropTime == 0 && self->mSmokeTime == 0) {
        SprayMoveDrops(self);
        SprayMoveSmoke(self);
    } else {
        if (self->mTime < self->mDropTime) {
            SprayMoveDrops(self);
        } else if (self->mTime < self->mDropTime + self->mDropFade) {
            SprayFadeDrops(self);
        } else {
            self->mDropPrim->mHidden |= 0x3000;
        }
        if (self->mTime > 80 && self->mTime < self->mSmokeTime) {
            if (self->mTime == self->mDropTime) {
                self->mPlace.y += 2000.0f;
            }
            SprayMoveSmoke(self);
        } else if (self->mTime < self->mSmokeTime + self->mSmokeFade) {
            SprayFadeSmoke(self);
        } else {
            self->mSmokePrim->mHidden |= 0x3000;
        }
        if (self->mTime > self->mSmokeTime + self->mSmokeFade) {
            self->mState = kSprayOver;
        }
    }
    self->mTime++;
    if (self->mState == kSprayOver) {
        ActorEnd(self);
    }
}

static void SprayEnd(Spray* self) {
    s32 i;

    self->mDropPrim = fn_7F1C6BB4(self->mDropPrim);
    self->mSmokePrim = fn_7F1C6BB4(self->mSmokePrim);
    if (self->mHurtTime > 0 && sIsHurting == 1) {
        sIsHurting = 0;
    }
    if (self->mHasWalls && self->mIsFalling != 1) {
        for (i = 0; i < 4; i++) {
            fn_7F10C3F0(self->mWalls[i]);
        }
    }
}

static s32 SprayMakeDrops(Spray* self) {
    PrimSprite* sprite;
    s32 i;
    Prim* prim;
    Vec4* point;
    Texture* texture;
    SprayDrop* drop;

    prim = self->mDropPrim = PrimNew(0xA0005, 8, 20, 0);
    texture = TextureFind(NameHash("blood_2bw_msk"));
    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    drop = self->mDrops;
    for (i = 0; i < kDrops; i++) {
        *point = lbl_7F493220;
        switch (Random() & 3) {
        case 0:
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            break;
        case 1:
            sprite->u0 = 0x1000;
            sprite->v0 = 0x1000;
            sprite->u1 = 0;
            sprite->v1 = 0;
            break;
        case 2:
            sprite->u0 = 0;
            sprite->v0 = 0x1000;
            sprite->u1 = 0x1000;
            sprite->v1 = 0;
            break;
        case 3:
            sprite->u0 = 0x1000;
            sprite->v0 = 0;
            sprite->u1 = 0;
            sprite->v1 = 0x1000;
            break;
        }
        sprite->r = 250;
        sprite->g = 250;
        sprite->b = (u32)Random() % 20 + 230;
        sprite->a = (Random() & 0x1F) + 0x20;
        drop->mSize = 0.0f;
        drop->mAngle = 0.0f;
        drop->mTurn = kPi / 40.0f * RandomBothWays();
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        drop->mVelocity = lbl_7F493220;
        drop->mVelocity.x = 100.0f * RandomBothWays();
        drop->mVelocity.y = 150.0f * RandomBothWays() + 200.0f;
        drop->mVelocity.z = 100.0f * RandomBothWays();
        point++;
        sprite++;
        drop++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kDrops * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kDrops * sizeof(PrimSprite));
    prim->mHidden |= 0xE000;
    return 1;
}

static s32 SprayMakeSmoke(Spray* self) {
    Prim* prim;
    Texture* texture;
    s32 i;
    Vec4* point;
    PrimSprite* sprite;
    Vec4* step;

    prim = self->mSmokePrim = PrimNew(0xA0004, 6, 32, 0);
    texture = TextureFind(NameHash("bombpowder7_msk"));
    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    step = self->mSmokeSteps;
    for (i = 0; i < kSmokes; i++) {
        *point = lbl_7F493220;
        switch (i % 4) {
        case 0:
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            break;
        case 1:
            sprite->u0 = 0x1000;
            sprite->v0 = 0x1000;
            sprite->u1 = 0;
            sprite->v1 = 0;
            break;
        case 2:
            sprite->u0 = 0;
            sprite->v0 = 0x1000;
            sprite->u1 = 0x1000;
            sprite->v1 = 0;
            break;
        case 3:
            sprite->u0 = 0x1000;
            sprite->v0 = 0;
            sprite->u1 = 0;
            sprite->v1 = 0x1000;
            break;
        }
        sprite->r = 0x40;
        sprite->g = 0x40;
        sprite->b = 0x40;
        sprite->a = 0;
        sprite->mWidth = self->mWidth;
        sprite->mHeight = self->mWidth;
        *step = lbl_7F493220;
        point++;
        sprite++;
        step++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kSmokes * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kSmokes * sizeof(PrimSprite));
    prim->mHidden |= 0xE000;
    return 1;
}

static s32 SprayInit(Spray* self, Vec4* place, s32 frames, s32 smokeFrames) {
    self->mPlace = *place;
    self->mPlace.w = 1.0f;
    self->x11f4_ = 0;
    self->x11f8_ = 0;
    self->mState = kSprayOn;
    self->mHasWalls = 0;
    self->mWidth = 1700.0f;
    self->mSmokeWidth = 500.0f;
    self->mSpeed = 30.0f;
    self->x1e08_ = 5;
    self->mNextSmoke = 0;
    self->mTime = 0;
    self->mDropTime = frames;
    self->mSmokeTime = frames + smokeFrames;
    self->mDropFade = 120;
    self->mSmokeFade = 120;
    self->mIsFalling = 1;
    self->mHurtTime = 0;
    self->mSound = -1;
    self->mSoundTime = 0;
    self->mWind = lbl_7F493220;
    SprayMakeDrops(self);
    SprayMakeSmoke(self);
    return 0;
}

void* NewSpray(Vec4* place, s32 frames, s32 smokeFrames) {
    Spray* self = ActorNew(9, kActorNoLowMemory, sizeof(Spray), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SprayUpdate, (ActorFunc)SprayEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SprayInit(self, place, frames, smokeFrames) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
