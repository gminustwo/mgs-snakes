#include "Engine/Actor.h"
#include "Game/Effects.h"
#include "Game/SceneActors.h"
#include "Game/SmokeWisps.h"

/* For a scene: a place where bits fly off, and light flashes, whenever a message says so. */

typedef struct SparkSpray {
    Actor mActor;                   /* 0x00 */
    s32 x30_;                       /* 0x30 */
    Matrix mMatrix;                 /* 0x34 */
    Vec4 x74_;                      /* 0x74  the color it was made with; not used here */
    Vec4 mColor;                    /* 0x84  of the bits: red, green, blue, alpha, up to 255 */
    u32 mFlashColor;                /* 0x94  red is the lowest byte */
} SparkSpray;
CHECK_SIZEOF(SparkSpray, 0x98);

void SparkSprayUpdate(SparkSpray* self) {
}

void SparkSprayEnd(SparkSpray* self) {
}

s32 SparkSprayInit(SparkSpray* self) {
    return 0;
}

void SparkSprayBurst(Matrix* at, Vec4 color) {
    Angles from;
    Angles range;

    from.x = -128;
    from.y = -128;
    from.z = 0;
    range.x = 256;
    range.y = 256;
    range.z = 0;
    fn_7F1D4CD8(24, at, &from, &range, &color, 15, 1.0f, 32.0f, 0.0f, 1.0f);
}

s32 SparkSprayMessage(SparkSpray* self, s32 message, s32* words) {
    switch (message) {
    case 0:
        self->mColor.x = words[1];
        self->mColor.y = words[2];
        self->mColor.z = words[3];
        self->mColor.w = words[4] * 2;
        if (self->mColor.w > 255.0f) {
            self->mColor.w = 255.0f;
        }
        break;
    case 1:
        self->mFlashColor = 0;
        self->mFlashColor += words[1] & 0xFF;
        self->mFlashColor += (words[2] & 0xFF) << 8;
        self->mFlashColor += (words[3] & 0xFF) << 16;
        if (words[4] * 2 > 0xFF) {
            self->mFlashColor += 0xFF000000;
        } else {
            self->mFlashColor += words[4] * 2 << 24;
        }
        break;
    case 2:
        SparkSprayBurst(&self->mMatrix, self->mColor);
        if (words[1] == 1) {
            ActorLink(self, NewSmokeWisps(&self->mMatrix, self->mFlashColor, 1.0f));
        }
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)words;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewSparkSpray(const Matrix* at, Vec4* color) {
    SparkSpray* self = ActorNew(8, 0x2000, sizeof(SparkSpray), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SparkSprayUpdate, (ActorFunc)SparkSprayEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ((PlacedActor*)self)->mMatrix = *at;
        self->mMatrix = *at;
        color->w *= 2.0f;
        if (color->w > 255.0f) {
            color->w = 255.0f;
        }
        self->x74_ = *color;
        self->mFlashColor += 64;
        self->mFlashColor += 64 << 8;
        self->mFlashColor += 64 << 16;
        self->mFlashColor += 32 << 24;
        if (SparkSprayInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SparkSprayMessage);
    }
    return self;
}
