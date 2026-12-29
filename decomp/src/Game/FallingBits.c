#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Game/Effects.h"
#include "Game/QuadCorners.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Bits that are thrown up from a round place, fall and fade: 1024 corners, every four of them a square whose corners move on their own, so
   it is torn to a shred. The names are guesses. */

#define PI 3.1415937f

enum { kBits = 1024, kBitFrames = 120, kFadeFrames = 30 };

typedef struct FallingBits {
    Actor mActor;                   /* 0x0000 */
    s32 mIsEnding;                  /* 0x0030  no new ones, */
    s32 mFramesLeft;                /* 0x0034  and those there are fade */
    s32 mNext;                      /* 0x0038  the one that is thrown next */
    s32 mBuffer;                    /* 0x003C */
    s32 mFrames;                    /* 0x0040  until it ends; 0 or less: by itself never */
    u32 mColor;                     /* 0x0044  red is the highest byte, alpha the lowest */
    s32 mAlphas[kBitFrames];        /* 0x0048  by age */
    s32 mAges[kBits];               /* 0x0228 */
    Vec4 mVelocities[kBits];        /* 0x1228 */
    Vec4 mPlace;                    /* 0x5228 */
    f32 mRadius;                    /* 0x5238 */
    f32 mSpeed;                     /* 0x523C */
    Prim* mPrim;                    /* 0x5240 */
} FallingBits;
CHECK_SIZEOF(FallingBits, 0x5244);

static void FallingBitsUpdate(FallingBits* self) {
    f32 radius, turn;
    s32 count;
    s32* ages;
    f32 angle;
    Vec4* velocity;
    s32* age;
    f32 along;
    s32 k;
    Vec4* to;
    s32* alphas;
    f32 landed[4];                  /* where one went below that height: nobody reads it */
    s32 i;
    Prim* prim = self->mPrim;
    PrimVertex* vertex;
    s32 buffer;
    f32 fade;

    prim->mFlags &= ~0x3000;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    self->mBuffer = buffer;
    if (self->mIsEnding) {
        fade = self->mFramesLeft / 30.0f;
        self->mFramesLeft--;
        if (self->mFramesLeft < 0) {
            fn_7F1D0654(&self->mPlace, 600, 30000.0f);
            ActorEnd(self);
            prim->mFlags |= 0x3000;
            return;
        }
    } else {
        fade = 1.0f;
    }
    landed[3] = -1.0f;
    vertex = prim->mVertices[buffer];
    velocity = self->mVelocities;
    age = self->mAges;
    alphas = self->mAlphas;
    memcpy(prim->mPoints[buffer], prim->mPoints[1 - buffer], kBits * sizeof(Vec4));
    to = prim->mPoints[buffer];
    for (i = 0; i < kBits; i++, vertex++, to++, velocity++, age++) {
        if (++*age < kBitFrames) {
            PSVEC4Add(to, velocity, to);
            if ((i + 1) & 2) {
                vertex->a = 0;
            } else if (to->y < lbl_80556DEC) {
                if (vertex->a != 0) {
                    *(Vec4*)landed = *to;
                    landed[3] = 1.0f;
                    vertex->a = 0;
                }
            } else {
                vertex->a = fade * alphas[*age];
            }
            velocity->y += kGravity;
            PSVEC4Scale(velocity, velocity, 0.995f);
        } else {
            vertex->a = 0;
        }
    }
    if (!self->mIsEnding) {
        count = ((Random() >> 8 & 3) + 1) * 4;
        ages = self->mAges;
        for (k = 0; k < count; k++) {
            if (ages[self->mNext] < kBitFrames) {
                break;
            }
            velocity = self->mVelocities;
            velocity += self->mNext;
            to = prim->mPoints[self->mBuffer];
            to += self->mNext;
            ages[self->mNext] = 0;
            *to = self->mPlace;
            angle = 2.0f * PI * Random01();
            radius = self->mRadius * Random01();
            to->x += radius * sinf(angle);
            to->y += 0.1f * self->mRadius * Random01();
            to->z += radius * cosf(angle);
            turn = 2.0f * PI * Random01();
            along = 0.25f * (self->mSpeed * Random01());
            velocity->x = along * sinf(turn);
            velocity->y = self->mSpeed * Random01();
            velocity->z = along * cosf(turn);
            self->mNext++;
            if (self->mNext >= kBits) {
                self->mNext = 0;
            }
        }
    }
    if (self->mFrames > 0) {
        self->mFrames--;
        if (self->mFrames <= 0) {
            self->mIsEnding = 1;
            self->mFramesLeft = kFadeFrames;
        }
    }
}

static void FallingBitsEnd(FallingBits* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void FallingBitsMakePrim(FallingBits* self, Prim* prim, Texture* texture) {
    PrimVertex* vertices;
    PrimVertex* vertices2;
    s32 i;
    u8 r = self->mColor >> 24;
    u8 g = self->mColor >> 16;
    u8 b = self->mColor >> 8;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    vertices = prim->mVertices[0];
    vertices2 = prim->mVertices[1];
    for (i = 0; i < kBits / 4; i++) {
        SET_CORNER(0, 0, 0, 0x8FFF, r, g, b, 0);
        SET_CORNER(1, 0x1000, 0, 0x8FFF, 0, 0, 0, 0);
        SET_CORNER(2, 0, 0x1000, 0xFFF, 0, 0, 0, 0);
        SET_CORNER(3, 0x1000, 0x1000, 0xFFF, r, g, b, 0);
        vertices += 4;
        vertices2 += 4;
    }
    MemClear(prim->mPoints[0], kBits * sizeof(Vec4));
    MemClear(prim->mPoints[1], kBits * sizeof(Vec4));
}

static s32 FallingBitsInit(FallingBits* self) {
    s32 i;
    s32* at;
    f32 alpha;
    Prim* prim;
    Texture* texture;

    self->mNext = 0;
    alpha = (s32)(self->mColor & 0xFF);
    at = self->mAlphas;
    for (i = 0; i < kBitFrames - kFadeFrames; i++) {
        *at++ = alpha;
    }
    for (; i < kBitFrames; i++) {
        *at++ = alpha * (kBitFrames - i) / 30.0f;
    }
    at = self->mAges;
    for (i = 0; i < kBits; i++) {
        *at++ = kBitFrames;
    }
    texture = TextureFind(0x85FFA1);
    prim = self->mPrim = PrimNew(0x4B0002, 16, 64, 0);
    if (prim == NULL) {
        return -1;
    }
    FallingBitsMakePrim(self, prim, texture);
    self->mBuffer = prim->mBuffer;
    self->mIsEnding = 0;
    return 0;
}

void* NewFallingBits(const Vec4* at, f32 radius, f32 speed, u32 color, s32 frames) {
    FallingBits* self = ActorNew(6, kActorNoLowMemory, sizeof(FallingBits), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FallingBitsUpdate, (ActorFunc)FallingBitsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *at;
        self->mRadius = radius;
        self->mSpeed = speed;
        self->mColor = color;
        self->mFrames = frames;
        if (FallingBitsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
