#include "Game/Breath.h"
#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/SmokePlume.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

enum { kPuffs = 5, kPictures = 30, kPictureColumns = 8 };

typedef struct BreathPuff {
    Vec4 mSpeed;                    /* 0x00 */
    s32 mTime;                      /* 0x10  below 0: it waits, 0: it starts now */
    s32 mPicture;                   /* 0x14  of the texture, 8 in a row */
    u8 x18_[8];
} BreathPuff;
CHECK_SIZEOF(BreathPuff, 0x20);

typedef struct Breath {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Prim* mPrim;                    /* 0x020 */
    Texture* mTexture;              /* 0x024 */
    BreathPuff mPuffs[kPuffs];      /* 0x028 */
    Matrix mFixedAt;                /* 0x0C8 */
    Vec4 mOffset;                   /* 0x108 */
    f32 mTexelU, mTexelV;           /* 0x118 */
    f32 mPictureU, mPictureV;       /* 0x120 */
    f32 mGrow;                      /* 0x128 */
    s32* mFlags;                    /* 0x12C  kBreath... */
    s32 mIsWarm;                    /* 0x130  seen by the goggles that show warmth */
    const Matrix* mAt;              /* 0x134 */
    s32 mName;                      /* 0x138  0: it stays where it began */
    s32 mNumber;                    /* 0x13C */
    s32 mIsOver;                    /* 0x140  no puff starts any more */
    s32 mRiseTime;                  /* 0x144 */
} Breath;
CHECK_SIZEOF(Breath, 0x148);

static void BreathReadMessages(Breath* self) {
    Message* message;
    BreathPuff* puff;
    s32 i;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsOver = 1;
            puff = self->mPuffs;
            for (i = 0; i < kPuffs; i++) {
                if (puff->mTime < 0) {
                    puff->mTime = 0;
                }
                puff++;
            }
            break;
        }
        message--;
    }
}

static void BreathMove(Breath* self, Texture* texture) {
    Vec4 at, wind;
    Vec4* point;
    PrimSprite* sprite;
    BreathPuff* puff;
    s32 i, fade;
    s32 left = kPuffs;
    s32 buffer, color;
    f32 column, row, u, v;

    if (lbl_8059F24C & 1) {
        fade = 8;
    } else {
        if (*self->mFlags & kBreathStill) {
            fade = 1;
        } else if (*self->mFlags & kBreathOfSnake) {
            fade = lbl_80575900 / 5 + 1;
        } else {
            fade = lbl_80575900 / 6 + 1;
        }
        if (self->mIsWarm) {
            fade = 22;
        }
    }
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    puff = self->mPuffs;
    for (i = 0; i < kPuffs; i++) {
        if (puff->mTime > 0) {
            PSVEC4Add(point, &puff->mSpeed, point);
            if (puff->mTime == self->mRiseTime) {
                puff->mSpeed.y += 5.0f;
            }
            if (*self->mFlags & kBreathStill) {
                sprite->mWidth += self->mGrow;
                sprite->mHeight += self->mGrow;
            } else {
                WindGet(&wind, 1.25f);
                PSVEC4Add(&puff->mSpeed, &wind, &puff->mSpeed);
                sprite->mWidth += self->mGrow;
                sprite->mHeight += self->mGrow;
            }
            color = sprite->r - fade;
            if (color <= 0) {
                color = 0;
                left--;
            }
            sprite->r = color;
            sprite->g = sprite->r;
            sprite->b = sprite->r;
            if (*self->mFlags & kBreathDense) {
                sprite->a = 52;
            } else {
                sprite->a = 42;
            }
            column = puff->mPicture % kPictureColumns;
            row = puff->mPicture / kPictureColumns;
            u = texture->mU + (s32)column * (32.0f * self->mTexelU);
            v = texture->mV + (s32)row * (64.0f * self->mTexelV);
            sprite->u0 = (s32)(4096.0f * u);
            sprite->v0 = (s32)(4096.0f * v);
            sprite->u1 = 4096.0f * (self->mPictureU + u);
            sprite->v1 = 4096.0f * (self->mPictureV + v);
            puff->mTime++;
        } else if (puff->mTime == 0) {
            if (self->mIsOver) {
                left--;
            } else {
                at.x = self->mOffset.x;
                at.y = self->mOffset.y;
                at.z = self->mOffset.z;
                if (*self->mFlags & kBreathOfSnake && SnakeActorPtr != NULL) {
                    TransformSet(&SnakeActorPtr->mObject->mParts[12].mMatrix);
                } else if (self->mName) {
                    TransformSet((Matrix*)self->mAt);
                } else {
                    TransformSet(&self->mFixedAt);
                }
                TransformPoints(&at, point, 1);
                sprite->mWidth = 20;
                sprite->mHeight = 20;
                if (lbl_8059F24C & 1) {
                    sprite->r = 255;
                    sprite->g = 255;
                    sprite->b = 255;
                    sprite->a = 255;
                    self->mIsWarm = 1;
                } else {
                    sprite->r = 52;
                    if (*self->mFlags & 8) {
                        sprite->r = 52;
                    }
                    sprite->g = 52;
                    sprite->b = 52;
                    if (*self->mFlags & kBreathDense) {
                        sprite->a = 52;
                    } else {
                        sprite->a = 42;
                    }
                }
                puff->mPicture = (u32)Random() % kPictures;
                u = texture->mU + puff->mPicture % kPictureColumns * (32.0f * self->mTexelU);
                v = texture->mV + puff->mPicture / kPictureColumns * (64.0f * self->mTexelV);
                sprite->u0 = (s32)(4096.0f * u);
                sprite->v0 = (s32)(4096.0f * v);
                sprite->u1 = 4096.0f * (self->mPictureU + u);
                sprite->v1 = 4096.0f * (self->mPictureV + v);
                TransformMove(&at);
                at.y = 0.0f;
                at.z = 6.0f;
                TransformDirections(&at, &puff->mSpeed, 1);
                if (*self->mFlags & kBreathSlow) {
                    PSVECScale(&puff->mSpeed, &puff->mSpeed, 0.25f);
                }
                puff->mTime++;
            }
        } else {
            puff->mTime++;
        }
        point++;
        sprite++;
        puff++;
    }
    if (left == 0) {
        ActorEnd(self);
    }
}

static void BreathUpdate(Breath* self) {
    Prim* prim;

    if (self->mName) {
        BreathReadMessages(self);
    }
    prim = self->mPrim;
    if (*self->mFlags & kBreathShown) {
        prim->mFlags &= ~0x3000;
    } else {
        prim->mFlags |= 0x3000;
    }
    PrimUseTexture(prim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    memcpy(prim->mPoints[prim->mBuffer], prim->mPoints[1 - prim->mBuffer], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[prim->mBuffer], prim->mVertices[1 - prim->mBuffer], kPuffs * sizeof(PrimSprite));
    BreathMove(self, self->mTexture);
}

static void BreathEnd(Breath* self) {
    if (self->mName) {
        BreathNumberFree(self->mNumber);
    }
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void BreathSetPrim(Breath* self, Texture* texture) {
    Vec4* point = self->mPrim->mPoints[0];
    PrimSprite* sprite = self->mPrim->mVertices[0];
    BreathPuff* puff = self->mPuffs;
    s32 i;
    f32 u, v;

    for (i = 0; i < kPuffs; i++) {
        point->x = 0.0f;
        point->y = 0.0f;
        point->z = 0.0f;
        point->w = 1.0f;
        puff->mSpeed.x = 0.0f;
        puff->mSpeed.y = 0.0f;
        puff->mSpeed.z = 0.0f;
        puff->mSpeed.w = 1.0f;
        puff->mTime = -i * 5;
        puff->mPicture = (u32)Random() % kPictures;
        u = texture->mU + puff->mPicture % kPictureColumns * (32.0f * self->mTexelU);
        v = texture->mV + puff->mPicture / kPictureColumns * (64.0f * self->mTexelV);
        sprite->u0 = (s32)(4096.0f * u);
        sprite->v0 = (s32)(4096.0f * v);
        sprite->u1 = 4096.0f * (self->mPictureU + u);
        sprite->v1 = 4096.0f * (self->mPictureV + v);
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        sprite->r = 0;
        sprite->g = 0;
        sprite->b = 0;
        sprite->a = 0;
        point++;
        puff++;
        sprite++;
    }
}

static s32 BreathInit(Breath* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(kPrimSprites | kPrimTextured | kPrimBlended, kPuffs, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = self->mTexture = TextureFind(0xF7C767);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    self->mTexelU = texture->mScaleU / 255.0f;
    self->mTexelV = texture->mScaleV / 255.0f;
    self->mPictureU = 31.0f * self->mTexelU;
    self->mPictureV = 63.0f * self->mTexelV;
    self->mIsWarm = 0;
    BreathSetPrim(self, texture);
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    if (*self->mFlags & kBreathStill) {
        self->mGrow = 10.0f;
    } else {
        self->mGrow = 12.0f;
    }
    if (*self->mFlags & kBreathSlow) {
        self->mRiseTime = 2;
        self->mGrow -= 2.0f;
    } else {
        self->mRiseTime = 8;
    }
    self->mName = 0;
    self->mNumber = 0;
    self->mIsOver = 0;
    return 0;
}

void* fn_7F20C798(const Matrix* at, const Vec4* offset, s32* flags) {
    Breath* self = ActorNew(6, kActorNoLowMemory, sizeof(Breath), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BreathUpdate, (ActorFunc)BreathEnd);
        self->mFixedAt = *at;
        self->mOffset = *offset;
        self->mFlags = flags;
        if (BreathInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewBreathOf(s32 name, s32 number, const Matrix* at, const Vec4* offset, s32* flags) {
    Breath* self = fn_7F20C798(at, offset, flags);

    if (self != NULL) {
        self->mAt = at;
        self->mName = name;
        self->mNumber = number;
        self->mIsOver = 0;
    }
    return self;
}

s32 BreathNumberTake(void) {
    s32 number;

    for (number = 0; number < 64; number++) {
        u64 bit = 1ULL << number;

        if (!(lbl_8057F6B0 & bit)) {
            lbl_8057F6B0 |= bit;
            return number;
        }
    }
    return number;
}

void BreathNumberFree(s32 number) {
    lbl_8057F6B0 &= ~(1ULL << number);
}
