#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/PlacedSprite.h"
#include "Sdk/MTX.h"

/* One sprite at a place that its owner moves. The owner can also change its color and hide it. */

enum {                              /* mFlags */
    kSpriteState = 1,               /* mState is looked at */
    kSpriteLife = 2,
    kSpriteNearer = 4,
    kSpriteColor = 8,               /* mColor is copied in every frame */
    kSpriteMessages = 0x10,         /* mName is asked for messages; nothing sets it */
    kSpriteHidden = 0x100
};

typedef struct PlacedSprite {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    s32 mLife;                      /* 0x34 */
    Vec4* mPlace;                   /* 0x38 */
    f32 mNearer;                    /* 0x3C  so much toward the camera */
    u32* mColor;                    /* 0x40  the lowest byte is the red; or NULL */
    s32* mState;                    /* 0x44  or NULL */
    s32 mFlags;                     /* 0x48 */
    s32 mName;                      /* 0x4C  for messages; never set */
} PlacedSprite;
CHECK_SIZEOF(PlacedSprite, 0x50);

static void PlacedSpriteUpdate(PlacedSprite* self) {
    if (self->mFlags & kSpriteState) {
        s32 state = *self->mState;

        if (state & kPlacedSpriteNew) {
            if (state & kPlacedSpriteShow) {
                self->mFlags &= ~kSpriteHidden;
                self->mPrim->mFlags &= ~0x3000;
            }
            if (state & kPlacedSpriteHide) {
                self->mFlags |= kSpriteHidden;
                self->mPrim->mFlags |= 0x3000;
            }
            if (state & kPlacedSpriteEnd) {
                self->mFlags |= kSpriteHidden;
                self->mPrim->mFlags |= 0x3000;
                ActorEnd(self);
            }
            *self->mState = 0;
        }
    } else if (self->mFlags & kSpriteMessages) {
        Message* message;
        s32 count = MessagesFor(self->mName, &message);

        message += count - 1;
        while (--count >= 0) {
            switch (message->mWords[0]) {
            case 0:
                self->mFlags &= ~kSpriteHidden;
                self->mPrim->mFlags &= ~0x3000;
                break;
            case 1:
                self->mFlags |= kSpriteHidden;
                self->mPrim->mFlags |= 0x3000;
                break;
            }
            message--;
        }
    }
    if (self->mFlags & kSpriteLife) {
        if (--self->mLife < 0) {
            self->mFlags |= kSpriteHidden;
            self->mPrim->mFlags |= 0x3000;
            ActorEnd(self);
        }
    }
    if (!(self->mFlags & kSpriteHidden)) {
        Vec4* point;
        PrimSprite* sprite;

        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
        if (self->mPlace != NULL) {
            *point = *self->mPlace;
            if (self->mFlags & kSpriteNearer) {
                Vec4 way;

                PSVEC4Subtract(&gChannels[0].mCamera.mRow[3], point, &way);
                VecNormalize(&way, &way);
                PSVECScale(&way, &way, self->mNearer);
                PSVEC4Add(point, &way, point);
            }
        }
        if (self->mFlags & kSpriteColor) {
            sprite->r = *self->mColor;
            sprite->g = *self->mColor >> 8;
            sprite->b = *self->mColor >> 16;
            sprite->a = *self->mColor >> 24;
        }
    }
}

static void PlacedSpriteEnd(PlacedSprite* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static void PlacedSpriteFill(PlacedSprite* self, Prim* prim, Texture* texture, s32 width, s32 height) {
    Vec4* point = prim->mPoints[0];
    Vec4* otherPoint = prim->mPoints[1];
    PrimSprite* sprite = prim->mVertices[0];
    PrimSprite* other = prim->mVertices[1];

    *point = *self->mPlace;
    *otherPoint = *self->mPlace;
    sprite->u0 = 0;
    sprite->v0 = 0;
    sprite->u1 = 0x1000;
    sprite->v1 = 0x1000;
    sprite->mWidth = width;
    sprite->mHeight = height;
    if (self->mColor != NULL) {
        sprite->r = *self->mColor;
        sprite->g = *self->mColor >> 8;
        sprite->b = *self->mColor >> 16;
        sprite->a = *self->mColor >> 24;
    } else {
        sprite->r = 0x80;
        sprite->g = 0x80;
        sprite->b = 0x80;
        sprite->a = 0x80;
    }
    *other = *sprite;
}

static s32 PlacedSpriteInit(PlacedSprite* self, u32 textureName, Vec4* place, u32* color, s32 width, s32 height, s32 life, s32* state,
                            f32 nearer) {
    Prim* prim;
    Texture* texture;

    texture = TextureFind(textureName);
    if (texture == NULL) {
        return -1;
    }
    prim = self->mPrim = PrimNew(0xA0004, 1, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    if (state != NULL) {
        switch (*state & 0x30000) {
        case kPlacedSpriteAdd:
            prim->mAlpha = 0x48;
            break;
        case kPlacedSpriteSubtract:
            prim->mAlpha = 0x42;
            break;
        case kPlacedSpriteMix:
            prim->mAlpha = 0x44;
            break;
        }
    }
    prim->mFlags |= 0xE000;
    if (place == NULL) {
        return -1;
    }
    if (state == NULL && life == 0) {
        return -1;
    }
    self->mPlace = place;
    self->mNearer = nearer;
    self->mState = state;
    self->mLife = life;
    self->mColor = color;
    self->mFlags = 0;
    if (state != NULL) {
        self->mFlags |= kSpriteState;
    }
    if (life != 0) {
        self->mFlags |= kSpriteLife;
    }
    if (color != NULL && !(*state & kPlacedSpriteOneColor)) {       /* the game's mistake: state may be NULL */
        self->mFlags |= kSpriteColor;
    }
    if (0.0f != nearer) {
        self->mFlags |= kSpriteNearer;
    }
    PlacedSpriteFill(self, prim, texture, width, height);
    return 0;
}

void* NewPlacedSprite(u32 texture, Vec4* place, u32* color, s32 width, s32 height, s32 life, s32* state, f32 nearer) {
    PlacedSprite* self;

    self = ActorNew(9, 0x1000, sizeof(PlacedSprite), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PlacedSpriteUpdate, (ActorFunc)PlacedSpriteEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (PlacedSpriteInit(self, texture, place, color, width, height, life, state, nearer) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
