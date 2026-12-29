#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Game/SleepZs.h"
#include "Runtime/String.h"

enum { kZs = 3 };

struct SleepZs;
typedef void (*SleepZsAct)(struct SleepZs* self, s32 number);

typedef struct SleepZs {
    Actor mActor;                   /* 0x00 */
    u8 x30_[4];
    Prim* mPrim;                    /* 0x34 */
    Matrix* mHead;                  /* 0x38  NULL: ends */
    s32 mTimes[kZs];                /* 0x3C  below 0: it waits */
    SleepZsAct mActs[kZs];          /* 0x48 */
    s32 mIsEnding;                  /* 0x54  1: none starts again */
    s32 mEnded;                     /* 0x58 */
} SleepZs;
CHECK_SIZEOF(SleepZs, 0x5C);

/* The frame's points and sprites, before they are copied to the prim. */
#define POINTS ((Vec4*)gScratchpad)
#define SPRITES ((PrimSprite*)&gScratchpad[0x400])

static u16 ClampByte(s16 x) {
    if (x > 0xFF) {
        x = 0xFF;
    }
    if (x < 0) {
        x = 0;
    }
    return x;
}

static void SleepZsColor(PrimSprite* sprite, s32 time, s16* step) {
    sprite->r = ClampByte(sprite->r + step[0]);
    sprite->g = ClampByte(sprite->g + step[1]);
    sprite->b = ClampByte(sprite->b + step[2]);
}

static void SleepZsPlace(Vec4* to, Vec4* from, s32 time) {
    to->x = from->x + 2.0f * time;
    to->y = from->y + 10.0f * time;
    to->z = from->z;
    to->w = 1.0f;
}

static void SleepZsWait(SleepZs* self, s32 number);

static void SleepZsLast(SleepZs* self, s32 number) {
    PrimSprite* sprite = SPRITES;
    Vec4* point = POINTS + number;
    s32 time = self->mTimes[number];
    Vec4* from = &self->mHead->mRow[3];

    sprite += number;
    if (time <= 80) {
        f32 size;

        SleepZsPlace(point, from, time);
        size = 2.0f + 1.5f * time;
        sprite->mWidth = size;
        sprite->mHeight = size;
        self->mTimes[number] = time + 1;
    } else {
        self->mTimes[number] = -300;
        point->x = 0.0f;
        point->y = 0.0f;
        point->z = 0.0f;
        point->w = 1.0f;
        sprite->mWidth = 2;
        sprite->mHeight = 2;
        sprite->r = 0;
        sprite->g = 0;
        sprite->b = 0;
        if (self->mIsEnding == 0) {
            self->mActs[number] = SleepZsWait;
        } else {
            self->mEnded++;
            if (self->mEnded >= kZs) {
                ActorEnd(self);
            }
        }
    }
}

static void SleepZsRise(SleepZs* self, s32 number) {
    s32 time;
    PrimSprite* sprite;
    Vec4* point;
    s16 step[3];
    f32 size;

    sprite = SPRITES;
    sprite += number;
    point = POINTS;
    point += number;
    time = self->mTimes[number];
    step[0] = 2;
    step[1] = 3;
    step[2] = 3;
    SleepZsPlace(point, &self->mHead->mRow[3], time);
    size = 2.0f + 1.5f * time;
    sprite->mWidth = size;
    sprite->mHeight = size;
    SleepZsColor(sprite, time, step);
    if (time >= 50) {
        self->mActs[number] = SleepZsLast;
    }
    self->mTimes[number] = time + 1;
}

static void SleepZsWait(SleepZs* self, s32 number) {
    s32 time = self->mTimes[number];
    PrimSprite* sprite = SPRITES;
    Vec4* point = POINTS + number;
    Vec4* from = &self->mHead->mRow[3];

    sprite += number;
    if (time >= 0) {
        s16 step[3];
        f32 size;

        step[0] = 2;
        step[1] = 3;
        step[2] = 3;
        SleepZsPlace(point, from, time);
        size = 2.0f + 1.5f * time;
        sprite->mWidth = size;
        sprite->mHeight = size;
        SleepZsColor(sprite, time, step);
        self->mActs[number] = SleepZsRise;
    }
    self->mTimes[number] = time + 1;
}

static void SleepZsUpdate(SleepZs* self) {
    Prim* prim;
    PrimSprite* sprites;
    s32 i;

    if (self->mHead == NULL) {
        ActorSendToOwner(self, 0xFF02, (s32)self);
        ActorEnd(self);
        return;
    }
    prim = self->mPrim;
    PrimUseTexture(prim, gTextureSet);
    memcpy(gScratchpad, prim->mPoints[prim->mBuffer], kZs * sizeof(Vec4));
    sprites = SPRITES;
    memcpy(sprites, prim->mVertices[prim->mBuffer], kZs * sizeof(PrimSprite));
    for (i = 0; i < kZs; i++) {
        self->mActs[i](self, i);
    }
    prim->mBuffer ^= 1;
    memcpy(prim->mPoints[prim->mBuffer], gScratchpad, kZs * sizeof(Vec4));
    memcpy(prim->mVertices[prim->mBuffer], sprites, kZs * sizeof(PrimSprite));
}

static void SleepZsEnd(SleepZs* self) {
    Prim* prim = self->mPrim;

    if (prim != NULL) {
        PrimDelete(prim);
    }
}

static void SleepZsFill(SleepZs* self, Texture* texture) {
    Vec4* point = self->mPrim->mPoints[0];
    PrimSprite* sprite = self->mPrim->mVertices[0];
    s32* time = self->mTimes;
    s32 i;

    for (i = 0; i < kZs; i++) {
        *time++ = -i * 30;
        point->x = 0.0f;
        point->y = 0.0f;
        point->z = 0.0f;
        point->w = 1.0f;
        point++;
        sprite->u0 = 0;
        sprite->u1 = 0x1000;
        sprite->v0 = 0;
        sprite->v1 = 0x1000;
        sprite->mWidth = 2;
        sprite->mHeight = 2;
        sprite->r = 0;
        sprite->g = 0;
        sprite->b = 0;
        sprite->a = 128;
        sprite++;
        self->mActs[i] = SleepZsWait;
    }
}

static s32 SleepZsInit(SleepZs* self) {
    Texture* texture;
    Prim* prim;

    if (self->mHead == NULL) {
        return -1;
    }
    self->mEnded = 0;
    prim = self->mPrim = PrimNew(0xA0004, 1, kZs, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0xD16246);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    SleepZsFill(self, texture);
    memcpy(prim->mPoints[1], prim->mPoints[0], kZs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kZs * sizeof(PrimSprite));
    return 0;
}

void* NewSleepZs(Matrix* head) {
    SleepZs* self = ActorNew(6, kActorNoLowMemory, sizeof(SleepZs), 0);

    if (self != NULL) {
        self->mIsEnding = 0;
        self->mHead = head;
        ActorSetFuncs(self, (ActorFunc)SleepZsUpdate, (ActorFunc)SleepZsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SleepZsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
