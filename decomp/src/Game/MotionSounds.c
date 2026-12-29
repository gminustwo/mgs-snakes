#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Resource.h"
#include "Engine/Scratchpad.h"
#include "Game/HitEffects.h"
#include "Game/MotionSounds.h"
#include "Game/MotionStream.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Sound/Playing.h"

/* Steps and other sounds that go with motions. */

/* An event that is due. */
typedef struct DueSound {
    s32 mSound;                     /* 0x0 */
    s16 mPart;                      /* 0x4 */
    s16 mKind;                      /* 0x6 */
    s16 mLayer;                     /* 0x8 */
    s16 mTime;                      /* 0xA */
    s32 xc_;
} DueSound;
CHECK_SIZEOF(DueSound, 0x10);

typedef struct SoundWork {
    s32 mCount;                     /* 0x000 */
    MaterialSound mSound;           /* 0x004 */
    s32 x8_[2];
    u64 mParts[64];                 /* 0x010  for each layer the parts that no later layer moves */
    DueSound mDue[1];               /* 0x210 */
} SoundWork;
CHECK_OFFSETOF(SoundWork, mDue, 0x210);


static s32 SoundsPlayEvent(SoundLayer* layer, s32 number, Object* object);

/* Does nothing: called when there is no zone under a place (Game/SnakeSwim.c). */
void fn_7F10E198(const Vec4* at) {
}

MotionSounds* fn_7F10E19C(s32 layers, s32 name, s32 r5) {
    SoundFile* file;
    MotionSounds* sounds;
    s32 size;
    s32 i;

    file = ResourceGet(ResourceId(name, 's'));
    if (file == NULL) {
        return NULL;
    }
    size = layers * sizeof(SoundLayer) + 0x20;
    sounds = GV_AllocMemory(size);
    if (sounds == NULL) {
        return NULL;
    }
    MemClear(sounds, size);
    sounds->mFile = file;
    sounds->mCount = layers;
    if (file->mMagic == 0x154F6) {
        sounds->mIsFile = 1;
    }
    for (i = 0; i < layers; i++) {
        sounds->mLayers[i].mSpeed = 5.0f;
    }
    return sounds;
}

void fn_7F10E25C(MotionSounds* sounds) {
    if (sounds != NULL) {
        GV_FreeMemory(sounds);
    }
}

static void SoundsRun(MotionSounds* sounds) {
    SoundLayer* layer;
    SoundEvent* event;
    s32 i;

    if (sounds == NULL) {
        return;
    }
    if (sounds->mFile == NULL) {
        return;
    }
    layer = sounds->mLayers;
    for (i = 0; i < sounds->mCount; i++, layer++) {
        if ((layer->mFlags & kSoundsPlay) && !(layer->mFlags & kSoundsWait)) {
            layer->mTime += layer->mSpeed;
            event = layer->mNext;
            while (layer->mTime >= event->mTime && event->mTime != 0xFFFF) {
                if (!(layer->mFlags & kSoundsSilent)) {
                    s32 isDone = 0;

                    if (sounds->mFunc != NULL) {
                        isDone = sounds->mFunc(layer, i, sounds->mObject);
                    }
                    if (!isDone) {
                        switch (sounds->mIsFile) {
                        case 1:
                            SoundsPlayEvent(layer, i, sounds->mObject);
                            break;
                        }
                    }
                }
                event = (SoundEvent*)((u8*)event + event->mSize);
                layer->mNext = event;
            }
            if ((layer->mFlags & kSoundsRepeat) && layer->mTime >= layer->mLength) {
                layer->mTime -= layer->mLength;
                layer->mNext = (SoundEvent*)(sounds->mFile->mMotions[layer->mNumber].mData + sounds->mFile->mMotions[layer->mNumber].mEventsAt);
            }
            if (event->mTime == 0xFFFF && !(layer->mFlags & kSoundsRepeat)) {
                layer->mFlags = 0;
                return;
            }
        }
    }
}

void fn_7F10E420(MotionSounds* sounds, f32 speed) {
    s32 i;

    if (sounds == NULL) {
        return;
    }
    for (i = 0; i < sounds->mCount; i++) {
        sounds->mLayers[i].mSpeed = speed;
    }
}

void fn_7F10E454(MotionSounds* sounds, s32 number, s32 motion, s32 flags, s32 length) {
    SoundFile* file;
    SoundLayer* layer;

    if (sounds == NULL) {
        return;
    }
    sounds->mLayers[number].mFlags = 0;
    file = sounds->mFile;
    if (file == NULL) {
        return;
    }
    if (motion >= file->mCount) {
        return;
    }
    if (!file->mMotions[motion].mIsUsed) {
        return;
    }
    layer = &sounds->mLayers[number];
    layer->mSounds = (EventSounds*)file->mMotions[motion].mData;
    layer->mNext = (SoundEvent*)(file->mMotions[motion].mData + file->mMotions[motion].mEventsAt);
    layer->mNumber = motion;
    layer->mTime = 0.0f;
    layer->mLength = length;
    layer->mFlags = flags;
}

void fn_7F10E4FC(MotionSounds* sounds, s32 layer) {
    if (sounds == NULL) {
        return;
    }
    sounds->mLayers[layer].mFlags = 0;
}

static s32 SoundsPlayEvent(SoundLayer* layer, s32 number, Object* object) {
    struct EventSound* sound = &layer->mSounds->mSounds[layer->mNext->mSound];
    Vec4* at = &object->mParts[sound->mPart].mMatrix.mRow[3];

    switch (sound->mKind) {
    case 0:
        SoundPlayAt(sound->mSound, at, 0);
        break;
    case 1:
        SoundPlayAt(sound->mSound, at, 1);
        break;
    case 2:
        SoundPlayAt(sound->mSound, at, 2);
        break;
    case 3:
        SoundPlayAt(sound->mSound, at, 0);
        break;
    case 4:
        SoundPlayAt(sound->mSound, at, 3);
        break;
    case 5:
        SoundPlayAt(sound->mSound, at, 4);
        break;
    }
    return 1;
}

/* Puts the event aside for fn_7F10E66C. */
static s32 SoundsKeepEvent(SoundLayer* layer, s32 number, Object* object) {
    SoundWork* work = (SoundWork*)gScratchpad;
    struct EventSound* sound = &layer->mSounds->mSounds[layer->mNext->mSound];
    DueSound* due = &work->mDue[work->mCount++];

    due->mSound = sound->mSound;
    due->mPart = sound->mPart;
    due->mKind = sound->mKind;
    due->mLayer = number;
    due->mTime = layer->mTime;
    return 1;
}

void fn_7F10E66C(MotionSounds* sounds, Motion* motion, Object* object, BodyShadow* shadow) {
    SoundWork* work = (SoundWork*)gScratchpad;
    u64 left;
    MotionLayer* layer;
    DueSound* due;
    s32 i;

    if (sounds == NULL) {
        return;
    }
    left = -1;
    layer = &motion->mLayers[motion->mLayerCount - 1];
    for (i = motion->mLayerCount - 1; i >= 0; layer--, i--) {
        if (layer->mFlags & 0x80000000) {
            work->mParts[i] = left & (s32)layer->mBones;
            left &= (s32)~layer->mBones;
            sounds->mLayers[i].mSpeed = motion->mLayers[i].mSpeed;
            if (layer->mFlags & 2) {
                sounds->mLayers[i].mFlags |= kSoundsWait;
            } else {
                sounds->mLayers[i].mFlags &= ~kSoundsWait;
            }
        }
    }
    work->mCount = 0;
    sounds->mFunc = SoundsKeepEvent;
    SoundsRun(sounds);
    if (work->mCount == 0) {
        return;
    }
    due = work->mDue;
    for (i = 0; i < work->mCount; i++, due++) {
        Vec4 place;
        Vec4 seen;
        Vec4* at;

        if (!(work->mParts[due->mLayer] & (1 << due->mPart))) {
            continue;
        }
        if (object != NULL) {
            at = &object->mParts[due->mPart].mMatrix.mRow[3];
        } else {
            seen.x = shadow->mSkeleton->mBones[due->mPart].mPlace.x;
            seen.y = shadow->mSkeleton->mBones[due->mPart].mPlace.y;
            seen.z = shadow->mSkeleton->mBones[due->mPart].mPlace.z;
            seen.w = 1.0f;
            MatrixApply(&shadow->mMatrices[shadow->mBuffer][due->mPart], &seen, &place);
            at = &place;
        }
        if (motion->x58_ != -1) {
            s32 sound = due->mSound;
            s32 step1 = motion->mStepSounds[0];
            s32 step2 = motion->mStepSounds[1];

            if (sound == 0x77F || sound == 0x780) {
                s32 other = fn_7F3980DC();

                if (other != -1) {
                    step1 = other;
                    step2 = other;
                }
                if (sound == 0x77F) {
                    sound = 0x13;
                } else {
                    sound = 3;
                }
            }
            fn_7F114248(&work->mSound, sound, motion->x58_, step1, step2);
        } else {
            work->mSound.mSound = due->mSound & 0xFFF;
            work->mSound.mResult = 0;
            work->mSound.x3_ = 0;
        }
        if (work->mSound.mSound != 0xFFFF) {
            switch (due->mKind) {
            case 0:
                SoundPlayAt(work->mSound.mSound, at, 0);
                break;
            case 1:
                SoundPlayAt(work->mSound.mSound, at, 1);
                break;
            case 2:
                SoundPlayAt(work->mSound.mSound, at, 2);
                break;
            case 3:
                SoundPlayAt(work->mSound.mSound, at, 1);
                break;
            case 4:
                SoundPlayAt(work->mSound.mSound, at, 3);
                break;
            case 5:
                SoundPlayAt(work->mSound.mSound, at, 4);
                break;
            }
            NoiseMake(work->mSound.mResult, at, motion->mMap);
        }
    }
}
