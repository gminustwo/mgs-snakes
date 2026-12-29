#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/Effects.h"
#include "Game/JetFlame.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The flame behind a missile ("flare0"): 16 lights in a row that trembles, from one color to another. When the motor starts it flares up and
   smoke begins to trail behind it (fn_7F183A90). */

enum { kLights = 16 };

enum {                              /* what the owner's byte says; 0 is nothing yet (a guess) */
    kFlameStarts = 1,
    kFlameBurns = 2,
    kFlameEnds = 3
};

typedef struct JetFlame {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30  for messages, 0: none; always 0 here */
    u8 x34_[4];
    Prim* mPrim;                    /* 0x38 */
    const Matrix* mAt;              /* 0x3C */
    u8 x40_[4];
    s32 mTime;                      /* 0x44 */
    f32 mSize;                      /* 0x48 */
    s8* mState;                     /* 0x4C  or NULL */
    s8 mLast;                       /* 0x50  what it was in the frame before */
    u32 mFrom, mTo;                 /* 0x54  colors at the missile and at the end, red in the highest byte */
    Message* mMessages;             /* 0x5C */
} JetFlame;
CHECK_SIZEOF(JetFlame, 0x60);

static s32 JetFlameIsStopped(JetFlame* self) {
    Message* message;
    s32 count, i;

    count = MessagesFor(self->mName, &self->mMessages);
    message = self->mMessages;
    for (i = 0; i < count; i++, message++) {
        switch (message->mWords[0]) {
        case 0:
            return 1;
        }
    }
    return 0;
}

static void JetFlameUpdate(JetFlame* self) {
    Vec4 way;
    s32 i;
    Vec4* point;
    PrimSprite* sprite;
    s32 buffer;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    if (self->mState != NULL) {
        if (*self->mState < kFlameBurns) {
            self->mSize = 120.0f + 0.8f * self->mSize;
        } else {
            if (self->mLast == kFlameStarts) {
                self->mSize = 5000.0f + 500.0f * RandomBothWays();
                fn_7F183A90((void*)self->mAt, (u8*)self->mState, 1800, 250, 1000);
            } else {
                self->mSize = 40.0f + 0.95f * self->mSize;
            }
        }
        self->mLast = *self->mState;
    } else {
        self->mSize = 800.0f;
    }
    for (i = 0; i < kLights; i++) {
        way = self->mAt->mRow[2];
        PSVEC4Scale(&way, &way, 1500.0f + 100.0f * i);
        PSVEC4Subtract(&self->mAt->mRow[3], &way, point);
        point->x += 50.0f * RandomBothWays();
        point->y += 50.0f * RandomBothWays();
        point->z += 50.0f * RandomBothWays();
        if (i <= 10) {
            sprite->mWidth = 200.0f + self->mSize * i / 16.0f;
            sprite->mHeight = 200.0f + self->mSize * i / 16.0f;
        } else {
            sprite->mWidth = 200.0f + self->mSize * (20 - i) / 16.0f;
            sprite->mHeight = 200.0f + self->mSize * (20 - i) / 16.0f;
        }
        point++;
        sprite++;
    }
    self->mTime++;
    if (self->mName == 0) {
        if (*self->mState == kFlameEnds) {
            ActorEnd(self);
        }
    } else if (JetFlameIsStopped(self)) {
        ActorEnd(self);
    }
}

static void JetFlameEnd(JetFlame* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 JetFlameMakePrim(JetFlame* self, Prim* prim, Texture* texture) {
    Vec4 way;
    s32 i;
    Vec4* point;
    PrimSprite* sprite;
    s32 r1, g1, b1, a1, r2, g2, b2, a2;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    r1 = (self->mFrom & 0xFF000000) >> 24;
    g1 = (self->mFrom & 0xFF0000) >> 16;
    b1 = (self->mFrom & 0xFF00) >> 8;
    a1 = self->mFrom & 0xFF;
    r2 = (self->mTo & 0xFF000000) >> 24;
    g2 = (self->mTo & 0xFF0000) >> 16;
    b2 = (self->mTo & 0xFF00) >> 8;
    a2 = self->mTo & 0xFF;
    for (i = 0; i < kLights; i++) {
        f32 size;

        way = self->mAt->mRow[2];
        PSVEC4Scale(&way, &way, 750.0f + 100.0f * i);
        PSVEC4Subtract(&self->mAt->mRow[3], &way, point);
        point->x += 50.0f * RandomBothWays();
        point->y += 50.0f * RandomBothWays();
        point->z += 50.0f * RandomBothWays();
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        if (self->mState != NULL) {
            sprite->r = r1 * (16 - i) / 16 + r2 * i / 16;
            sprite->g = g1 * (16 - i) / 16 + g2 * i / 16;
            sprite->b = b1 * (16 - i) / 16 + b2 * i / 16;
            sprite->a = a1 * (16 - i) / 16 + a2 * i / 16;
        } else {
            sprite->r = 0x80;
            sprite->g = 0x60 * (16 - i) / 16;
            sprite->b = 0x20;
            sprite->a = 0x3C * (16 - i) / 16;
        }
        size = 200.0f + 250.0f * i / 16.0f;
        sprite->mWidth = size;
        sprite->mHeight = size;
        if (i <= 10) {
            sprite->mWidth = 200.0f + self->mSize * i / 16.0f;
            sprite->mHeight = 200.0f + self->mSize * i / 16.0f;
        } else {
            sprite->mWidth = 200.0f + self->mSize * (20 - i) / 16.0f;
            sprite->mHeight = 200.0f + self->mSize * (20 - i) / 16.0f;
        }
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kLights * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kLights * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 JetFlameInit(JetFlame* self, const Matrix* at) {
    Prim* prim;
    Texture* texture;

    self->mAt = at;
    self->mSize = 4000.0f + 500.0f * RandomBothWays();
    self->mTime = 0;
    prim = self->mPrim = PrimNew(0xA0004, kLights, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("flare0_msk"));
    JetFlameMakePrim(self, prim, texture);
    return 0;
}

void* fn_7F182B74(const Matrix* at, u8* state, u32 from, u32 to) {
    JetFlame* self = ActorNew(9, kActorNoLowMemory, sizeof(JetFlame), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)JetFlameUpdate, (ActorFunc)JetFlameEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = 0;
        self->mState = (s8*)state;
        self->mLast = *self->mState;
        self->mFrom = from;
        self->mTo = to;
        if (JetFlameInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
