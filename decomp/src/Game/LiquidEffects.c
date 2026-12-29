#include "Engine/Transform.h"
#include "Game/HitEffects.h"
#include "Game/LiquidFight.h"
#include "Game/SoundPlace.h"

/* Small things that go on next to Liquid's moves: up to eight functions that are called every frame until they take themselves off the list. */

static void LiquidSpits(Liquid* self);
static void LiquidNoEffect(Liquid* self);
static void LiquidSteps(Liquid* self);

static LiquidEffect sEffects[] = {LiquidSpits, LiquidNoEffect, LiquidSteps};

s32 LiquidEffectAdd(Liquid* self, s32 number) {
    s32 i;

    for (i = 0; i < kLiquidEffects; i++) {
        if (self->mEffects[i] == NULL) {
            self->mEffects[i] = sEffects[number];
            return 1;
        }
    }
    return 0;
}

static s32 LiquidEffectRemove(Liquid* self, LiquidEffect effect) {
    s32 i;

    for (i = 0; i < kLiquidEffects; i++) {
        if (self->mEffects[i] == effect) {
            self->mEffects[i] = NULL;
            return 1;
        }
    }
    return 0;
}

void LiquidEffectsRun(Liquid* self) {
    s32 i;

    for (i = 0; i < kLiquidEffects; i++) {
        if (self->mEffects[i] != NULL) {
            self->mEffects[i](self);
        }
    }
}

static Vec4 sMouth = {5.0f, -500.0f, 80.0f, 0.0f};          /* a guess */

/* Once, a sound; the place that is made for it isn't used. */
static void LiquidSpits(Liquid* self) {
    Matrix place;

    TransformSet(&self->mBody.mObject->mParts[6].mMatrix);
    TransformMove(&sMouth);
    TransformGet(&place);
    SoundPlayFull(&self->mControl.mPosition, 0x83F);
    LiquidEffectRemove(self, LiquidSpits);
}

static void LiquidNoEffect(Liquid* self) {
}

/* The sounds of his feet, at certain frames of his motions. */
static void LiquidSteps(Liquid* self) {
    MaterialSound sound;
    Motion* motion = self->mBody.mMotion;
    s32 frame = motion->mLayers->mFrame;
    s32 kind = 0;

    switch (self->mMotion) {
    case 8:
        if (frame == 22) {
            kind = 2;
        } else if (frame == 0) {
            kind = 2;
        }
        break;
    case 10:
        if (frame == 15) {
            kind = 2;
        }
        break;
    case 11:
        if (frame == 7 || frame == 38) {
            kind = 18;
        } else if (frame == 34) {
            kind = 2;
        }
        break;
    case 13:
        if (frame == 27) {
            kind = 2;
        } else if (frame == 12 || frame == 34) {
            kind = 18;
        }
        break;
    case 12:
        if (frame == 25) {
            kind = 2;
        } else if (frame == 3 || frame == 8 || frame == 39) {
            kind = 18;
        }
        break;
    }
    if (kind != 0) {
        fn_7F114248(&sound, kind, 0, motion->mStepSounds[0], motion->mStepSounds[1]);
        if (sound.mSound != 0) {
            kind = sound.mSound;
        }
        if (kind != 0xFFFF) {
            SoundPlayAt(kind, &self->mControl.mPosition, 1);
        }
    }
}
