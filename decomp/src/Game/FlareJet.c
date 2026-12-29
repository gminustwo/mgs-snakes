#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/EffectMath.h"
#include "Game/FlareJet.h"
#include "Runtime/String.h"

/* The glow behind something that flies (Game/SceneTrail.c): a line of sprites back from it, from one color to another. */

enum { kSprites = 16 };

typedef struct FlareJet {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Matrix* mPlace;                 /* 0x34 */
    u8 x38_[4];
    s32 mAge;                       /* 0x3C */
    f32 mWidth;                     /* 0x40 */
    s8* mState;                     /* 0x44  its owner's: 0: on, 1: off */
    s8 mBefore;                     /* 0x48  what that was in the last frame */
    u32 mNear, mFar;                /* 0x4C  the colors */
    s32 mStrength;                  /* 0x54 */
} FlareJet;
CHECK_SIZEOF(FlareJet, 0x58);

static f32 sSizes[kSprites] = {0.1f, 0.1f, 0.2f, 0.2f, 0.3f, 0.3f, 0.4f, 0.5f, 1.2f, 1.2f, 0.5f, 0.4f, 0.3f, 0.2f, 0.1f, 0.1f};

static void FlareJetUpdate(FlareJet* self) {
    s32 i, buffer;
    Vec4* point;
    PrimSprite* vertex;
    Vec4 back;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    vertex = self->mPrim->mVertices[buffer];
    if (*self->mState == 0) {
        if (self->mBefore == 1) {
            self->mWidth = 250.0f * RandomBothWays() + self->mStrength * 4;
        } else {
            self->mWidth = 0.8f * self->mWidth + 0.2f * self->mStrength;
        }
    }
    self->mBefore = *self->mState;
    for (i = 0; i < kSprites; i++) {
        back = self->mPlace->mRow[2];
        EffectScale(&back, &back, 40.0f * i);
        EffectSubtract(point, &self->mPlace->mRow[3], &back);
        point->x += 50.0f * RandomBothWays();
        point->y += 50.0f * RandomBothWays();
        point->z += 50.0f * RandomBothWays();
        vertex->mWidth = self->mWidth * sSizes[i] + 200.0f;
        vertex->mHeight = self->mWidth * sSizes[i] + 200.0f;
        point++;
        vertex++;
    }
    self->mAge++;
    if (*self->mState == 1) {
        self->mPrim->mFlags |= 0x1000;
    } else {
        self->mPrim->mFlags &= ~0x1000;
    }
}

static void FlareJetEnd(FlareJet* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 FlareJetMakePrim(FlareJet* self, Prim* prim, Texture* texture) {
    s32 i;
    Vec4* point;
    PrimSprite* vertex;
    s32 r1, g1, b1, a1, r2, g2, b2, a2;
    Vec4 back;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    r1 = self->mNear & 0xFF;
    g1 = self->mNear >> 8 & 0xFF;
    b1 = self->mNear >> 16 & 0xFF;
    a1 = self->mNear >> 24 & 0xFF;
    r2 = self->mFar & 0xFF;
    g2 = self->mFar >> 8 & 0xFF;
    b2 = self->mFar >> 16 & 0xFF;
    a2 = self->mFar >> 24 & 0xFF;
    for (i = 0; i < kSprites; i++) {
        back = self->mPlace->mRow[2];
        EffectScale(&back, &back, 75.0f * i);
        EffectSubtract(point, &self->mPlace->mRow[3], &back);
        point->x += 50.0f * RandomBothWays();
        point->y += 50.0f * RandomBothWays();
        point->z += 50.0f * RandomBothWays();
        point++;
        vertex->u0 = 0;
        vertex->v0 = 0;
        vertex->u1 = 0x1000;
        vertex->v1 = 0x1000;
        vertex->r = r1 * (kSprites - i) / kSprites + r2 * i / kSprites;
        vertex->g = g1 * (kSprites - i) / kSprites + g2 * i / kSprites;
        vertex->b = b1 * (kSprites - i) / kSprites + b2 * i / kSprites;
        vertex->a = a1 * (kSprites - i) / kSprites + a2 * i / kSprites;
        vertex->mWidth = 250.0f * i / 16.0f + 200.0f;
        vertex->mHeight = 250.0f * i / 16.0f + 200.0f;
        vertex->mWidth = self->mWidth * i / 16.0f + 200.0f;
        vertex->mHeight = self->mWidth * i / 16.0f + 200.0f;
        vertex++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kSprites * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kSprites * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 FlareJetInit(FlareJet* self, Matrix* place) {
    Prim* prim;
    Texture* texture;

    self->mPlace = place;
    self->mWidth = 250.0f * RandomBothWays() + 4000.0f;
    self->mAge = 0;
    prim = self->mPrim = PrimNew(kPrimTextured | kPrimBlended | kPrimSprites, kSprites, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("flare0_msk"));
    FlareJetMakePrim(self, prim, texture);
    return 0;
}

static s32 FlareJetMessage(FlareJet* self, s32 message, s32 value) {
    switch (message) {
    case kJetOn:
        self->mStrength = 0.5f * ((s32*)value)[1];
        *self->mState = 0;
        break;
    case kJetOff:
        *self->mState = 1;
        break;
    case kJetOff2:
        *self->mState = 1;
        break;
    case 0x8000:
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewFlareJet(Matrix* place, s8* state, u32 near, u32 far) {
    FlareJet* self = ActorNew(9, kActorNoLowMemory, sizeof(FlareJet), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FlareJetUpdate, (ActorFunc)FlareJetEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mState = state;
        *self->mState = 1;
        self->mBefore = *self->mState;
        self->mNear = near;
        self->mFar = far;
        if (FlareJetInit(self, place) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)FlareJetMessage);
    }
    return self;
}
