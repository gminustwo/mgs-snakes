#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/SmokePlume.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"

/* The sound of the wind in a snow storm: made from a script, it keeps six voices as loud and as far left or right as the wind blows seen
 * from the camera. More is heard when Snake leans on something or walks (guesses, by his status). */

typedef struct WindSound {
    Actor mActor;                   /* 0x00 */
    s8 mPan4;                       /* 0x30  0 to 64, 32: the middle; by voice */
    s8 mPan5;                       /* 0x31 */
    s8 x32_, x33_;                  /* 0x32 */
    s8 mVolume;                     /* 0x34  of 4 and 5 */
    s8 mVolumeNear;                 /* 0x35  of 10 and 11 */
    s8 mVolumeStance;               /* 0x36  of 12 and 13 with option 's' 1 */
    s8 mVolumeStill;                /* 0x37  and with 0 */
    s32 mKind;                      /* 0x38  option 's' */
    s32 mIsOff;                     /* 0x3C  GameState.x13e_, while that isn't 0 */
} WindSound;
CHECK_SIZEOF(WindSound, 0x40);

static f32 CosOf(s32 angle);

/* A step nearer. */
#define STEP_TO(value, goal, step)              \
    if ((value) - (step) > (goal)) {            \
        (value) -= (step);                      \
    } else if ((value) + (step) < (goal)) {     \
        (value) += (step);                      \
    } else {                                    \
        (value) = (goal);                       \
    }

static void WindSoundPlay(WindSound* self) {
    Camera* view = ViewGet(0);
    f32 strength;
    s32 share, volume, pan, angle, pan2;

    strength = (lbl_80575900 - 100.0f) / 500.0f;
    volume = (s32)(23.0f * strength) + 40;
    if (volume > 63) {
        volume = 63;
    }
    STEP_TO(self->mVolume, volume, 4);
    share = 1;
    if (self->mKind == 0) {
        if ((gSnakeStatus & 0x4000) && (gSnakeStatus & 1)) {
            if (gSnakeControl->mFound & 2) {
                volume = 0;
            }
            share = 2;
        } else {
            volume = 0;
        }
        STEP_TO(self->mVolumeStill, volume, 4);
        SoundAdjust(12, 32, self->mVolumeStill);
        SoundAdjust(13, 32, self->mVolumeStill);
    }
    pan = (s32)(31.0f * CosOf((lbl_7F47ED38.y - (view->mAngles.y - 0x400)) & 0xFFF)) + 32;
    STEP_TO(self->mPan5, pan, 1);
    SoundAdjust(5, self->mPan5, self->mVolume / share);
    pan = (s32)(31.0f * CosOf((lbl_7F47ED38.y + 0x800 - (view->mAngles.y - 0x400)) & 0xFFF)) + 32;
    STEP_TO(self->mPan4, pan, 2);
    SoundAdjust(4, self->mPan4, self->mVolume / share);
    volume = 0;
    angle = (lbl_7F47ED38.y + 0x800 - (view->mAngles.y - 0x400)) & 0xFFF;
    if (gSnakeStatus & 3) {
        volume = 16.0f * strength;
        if (volume > 16.0f) {
            volume = 16;
        }
        if (angle < 0x400) {
            volume += 47 - (s32)(16.0f * CosOf(angle));
        } else if (angle < 0x800) {
            volume += (s32)(16.0f * CosOf(angle)) + 47;
        } else {
            volume += 31;
        }
    }
    STEP_TO(self->mVolumeNear, volume, 4);
    if (SnakeStance() != 12) {
        volume = 0;
    }
    STEP_TO(self->mVolumeStance, volume, 4);
    if (angle < 0x400) {
        pan = (s32)(23.0f * CosOf(angle)) + 40;
        pan2 = (s32)(24.0f * CosOf(angle)) + 24;
    } else if (angle < 0x800) {
        pan = (s32)(24.0f * CosOf(angle)) + 40;
        pan2 = (s32)(24.0f * CosOf(angle)) + 24;
    } else if (angle < 0xC00) {
        pan = (s32)(31.0f * CosOf(angle)) + 47;
        pan2 = (s32)(16.0f * CosOf(angle)) + 16;
    } else {
        pan = (s32)(16.0f * CosOf(angle)) + 47;
        pan2 = (s32)(32.0f * CosOf(angle)) + 16;
    }
    SoundAdjust(11, pan, self->mVolumeNear / share);
    SoundAdjust(10, pan2, self->mVolumeNear / share);
    if (self->mKind == 1) {
        SoundAdjust(13, pan, self->mVolumeStance / share);
        SoundAdjust(12, pan2, self->mVolumeStance / share);
    }
}

static f32 CosOf(s32 angle) {
    return cosf(3.1415927f * angle / 2048.0f);
}

static void WindSoundUpdate(WindSound* self) {
    s16 now;

    switch (self->mIsOff) {
    case 0:
        now = gState->x13e_;
        if (now == 0) {
            WindSoundPlay(self);
        } else {
            self->mIsOff = now;
        }
        break;
    default:
        now = gState->x13e_;
        if (now == 0) {
            self->mIsOff = now;
        }
        break;
    }
}

static void WindSoundEnd(WindSound* self) {
}

static s32 WindSoundInit(WindSound* self) {
    self->mKind = ScriptNumber('s', 0);
    self->mIsOff = 0;
    self->mPan4 = 32;
    self->mPan5 = 32;
    self->x32_ = 32;
    self->x33_ = 32;
    self->mVolume = 32;
    self->mVolumeNear = 0;
    self->mVolumeStance = 32;
    self->mVolumeStill = 0;
    return 0;
}

void* NewWindSound(s32 name, s32 map) {
    WindSound* self = ActorNew(6, 0x4000, sizeof(WindSound), 0x40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WindSoundUpdate, (ActorFunc)WindSoundEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WindSoundInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
