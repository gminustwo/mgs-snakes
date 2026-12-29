#include "Engine/Light.h"
#include "Game/SparkBurst.h"
#include "Game/SparkDots.h"
#include "Game/SparkStreaks.h"

void SparkBurstUpdate(SparkBurst* self) {
    if ((f32)self->mFlash > 0.0f) {
        Vec4 at;
        f32 part = self->mFlash / self->mFlashLength;       /* the game's mistake: whole numbers, 1 at first and then 0 */
        f32 size = self->mFlashSize;
        s32 r = self->mColor[0] * part;
        s32 g = self->mColor[1] * part;
        s32 b = self->mColor[2] * part;

        at = self->mFlashPlace;
        at.w = 1.0f;
        LightAddPoint(&at, size, 2.0f * size, r << 24 | g << 16 | b << 8, 0x300);
        self->mFlash -= 5;
        if ((f32)self->mFlash < 0.0f) {
            self->mFlash = 0;
        }
    }
    if (self->mGoesWithSparks) {
        self->mLife -= 5;
        if (self->mLife <= 0) {
            ActorEnd(self);
        }
    }
}

void SparkBurstEnd(SparkBurst* self) {
}

/* 0: sparks, value[1] many, for value[2], spread by value[3]. 1: another color. 0x8000 moves it. */
s32 SparkBurstMessage(void* p, s32 message, s32 value) {
    SparkBurst* self = p;

    switch (message) {
    case 0: {
        s32 count = ((s32*)value)[1];
        s32 life = ((s32*)value)[2];
        s32 angle = ((s32*)value)[3];
        Vec4 color;
        Angles spread;
        void* sparks;

        spread.x = spread.y = angle;
        spread.z = 0;
        spread.w = 0;
        color.x = self->mColor[0];
        color.y = self->mColor[1];
        color.z = self->mColor[2];
        color.w = self->mAlpha;
        self->mFlashPlace.x = self->mMatrix.mRow[3].x;
        self->mFlashPlace.y = self->mMatrix.mRow[3].y;
        self->mFlashPlace.z = self->mMatrix.mRow[3].z;
        self->mFlashPlace.w = 1.0f;
        sparks = NewSparkStreaks(count, &self->mMatrix, &spread, &color, life, 1.0f, 100.0f);
        if (sparks == NULL) {
            break;
        }
        if (self->mGoesWithSparks) {
            ActorLink(self, sparks);
        }
        spread.x *= 2;
        spread.y *= 2;
        sparks = NewSparkDots(count, &self->mMatrix, &spread, &color, life, 0.1f, 50.0f);
        if (sparks == NULL) {
            break;
        }
        if (self->mGoesWithSparks) {
            ActorLink(self, sparks);
        }
        if (self->mFlashSize > 1.0f) {
            self->mFlashLength = 15;
            self->mFlash = (f32)self->mFlashLength;
        } else {
            self->mFlashLength = 0;
            self->mFlash = 0;
        }
        self->mLife = life;
        break;
    }
    case 1: {
        s32 r = ((s32*)value)[1];
        s32 g = ((s32*)value)[2];
        s32 b = ((s32*)value)[3];
        s32 a = ((s32*)value)[4];

        if (r > 255) {
            r = 255;
        }
        if (g > 255) {
            g = 255;
        }
        if (b > 255) {
            b = 255;
        }
        if (a > 255) {
            a = 255;
        }
        self->mColor[0] = r;
        self->mColor[1] = g;
        self->mColor[2] = b;
        self->mAlpha = a;
        break;
    }
    case 0x8000:
        ((SparkBurst*)p)->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(p, message, value);
    }
    return 0;
}

SparkBurst* NewSparkBurst(const Matrix* at, u32 color, f32 flashSize) {
    SparkBurst* self = ActorNew(9, kActorNoLowMemory, sizeof(SparkBurst), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SparkBurstUpdate, (ActorFunc)SparkBurstEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mColor[0] = color;
        self->mColor[1] = color >> 8;
        self->mColor[2] = color >> 16;
        self->mAlpha = color >> 24;
        self->mFlashSize = flashSize;
        ActorSetMessage(self, SparkBurstMessage);
    }
    return self;
}

SparkBurst* NewSparkBurstYellow(const Matrix* at) {
    return NewSparkBurst(at, 0x8000FFFF, 1000.0f);
}
