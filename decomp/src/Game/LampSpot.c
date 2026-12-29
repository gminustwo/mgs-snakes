#include "Game/LampSpot.h"
#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/PlacedSprite.h"
#include "Game/SpinTrail.h"

typedef struct LampSpot {
    Actor mActor;                   /* 0x00 */
    Vec4 mPlace;                    /* 0x30  now */
    u32 mGlowColor;                 /* 0x40  the lowest byte is the red */
    s32 mGlowState;                 /* 0x44  for NewPlacedSprite */
    Matrix* mMatrix;                /* 0x48 */
    Vec4 mAt;                       /* 0x4C  seen from there */
    GXColor mColor;                 /* 0x5C */
    s32 mTexture;                   /* 0x60 */
    s32* mState;                    /* 0x64 */
    void* mTrail;                   /* 0x68 */
    void* mGlow;                    /* 0x6C */
} LampSpot;
CHECK_SIZEOF(LampSpot, 0x70);

enum { kGlowState = kPlacedSpriteNew | kPlacedSpriteAdd | kPlacedSpriteShow };

static void ColorPack(s32 r, s32 g, s32 b, s32 a, u32* to) {
    *to = r | (g << 8 | (a << 24 | b << 16));
}

static void LampSpotUpdate(LampSpot* self) {
    TransformSet(self->mMatrix);
    TransformPoints(&self->mAt, &self->mPlace, 1);
    gCurrentMap = gTextureSet;
    if (*self->mState < 1) {
        if (self->mTrail != NULL) {
            ActorEndIfAlive(self->mTrail);
            self->mTrail = NULL;
        }
        if (self->mGlow != NULL) {
            ActorEndIfAlive(self->mGlow);
            self->mGlow = NULL;
        }
    } else {
        if (self->mTrail == NULL) {
            self->mTrail = NewSpinTrail(&self->mPlace, self->mColor, 5.0f);
            if (self->mTrail != NULL) {
                ActorLink(self, self->mTrail);
            }
        }
        if (self->mGlow == NULL) {
            self->mGlowState = kGlowState;
            self->mGlow = NewPlacedSprite(self->mTexture, &self->mPlace, &self->mGlowColor, 35, 35, 0, &self->mGlowState, 10.0f);
            if (self->mGlow != NULL) {
                ActorLink(self, self->mGlow);
            }
        }
    }
}

static void LampSpotEnd(LampSpot* self) {
}

static s32 LampSpotInit(LampSpot* self, Matrix* matrix, Vec4* at, GXColor* color, s32* state) {
    self->mMatrix = matrix;
    self->mAt = *at;
    self->mColor = *color;
    self->mState = state;
    self->mTrail = NULL;
    self->mGlow = NULL;
    self->mTexture = NameHash("svc_bonbori");
    ColorPack(self->mColor.r, self->mColor.g, self->mColor.b, self->mColor.a, &self->mGlowColor);
    self->mGlowState = kGlowState;
    return 1;
}

void* NewLampSpot(Matrix* matrix, Vec4* at, GXColor* color, s32* state) {
    LampSpot* self = ActorNew(6, 0x4000, sizeof(LampSpot), 0x40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LampSpotUpdate, (ActorFunc)LampSpotEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LampSpotInit(self, matrix, at, color, state) == 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
