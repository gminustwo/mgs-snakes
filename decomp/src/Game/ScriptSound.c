#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/Effects.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Waterfall.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* A sound that a stage's script starts, at a place or everywhere, and that is made louder and softer until it is over. */

enum {                              /* mFlags; the letters are the script's options */
    kSoundStarted = 1,
    kSoundPlaced = 2,               /* 'D': the sound library does the distance */
    kSoundEverywhere = 4,           /* no 'p' */
    kSoundRepeats = 8,              /* 'T': again a second after its end */
    kSoundSteady = 0x10             /* 'f': always at its own volume */
};

enum {                              /* mKind */
    kSoundListed = 1,               /* known by its number in a list, option 'g' */
    kSoundStreamed = 4              /* option 's' */
};

typedef struct ScriptSound {
    ActorListEnd mActor;            /* 0x00 */
    s32 mName;                      /* 0x20 */
    Vec4 mPlace;                    /* 0x24 */
    u32 mVoice;                     /* 0x34  0: none */
    s32 mRange;                     /* 0x38  a guess */
    s32 mFlags;                     /* 0x3C */
    u16 mSound;                     /* 0x40 */
    u16 mNumber;                    /* 0x42 */
    u16 mMode;                      /* 0x44  'E': 1: louder with the camera's z, 2: by the way from the camera, like a waterfall */
    u8 mKind;                       /* 0x46 */
    u8 mWait;                       /* 0x47  frames */
    u8 mVolume;                     /* 0x48  percent */
    u8 mPriority;                   /* 0x49  a guess */
} ScriptSound;
CHECK_SIZEOF(ScriptSound, 0x4C);


/* Its messages are read, but none means anything. */
static void ScriptSoundReadMessages(ScriptSound* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        message--;
    }
}

/* A sound's volume for its place. kind 1: volume as it is, 2: as the distance says, 3: the same for loud sounds, 4: at least volume, 5: as 3, but
   without a place at times (SnakeStatus). moves 1: it goes to that place. */
void fn_7F176740(s32 voice, s32 moves, const Vec4* place, s32 kind, u8 volume) {
    u8 percent = 0xFF;
    const Vec4* at;

    switch (kind) {
    case 1:
        percent = volume;
        break;
    case 2:
        percent = SoundVolumePercent(SoundVolumeAt(place, 0), volume);
        break;
    case 3:
        percent = SoundVolumePercent(SoundVolumeAt(place, 1), volume);
        break;
    case 4:
        percent = SoundVolumePercent(SoundVolumeAt(place, 1), 100);
        if (volume > percent) {
            percent = volume;
        }
        break;
    case 5:
        if (SnakeStatus(0x83, 0)) {
            at = NULL;
        } else {
            at = place;
        }
        percent = SoundVolumePercent(SoundVolumeAt(at, 1), volume);
        break;
    }
    if (percent != 0xFF) {
        s32 level = fn_80052050(percent);

        fn_800506B8(voice, level, 5);
    }
    if (moves == 1 && place != NULL) {
        fn_800510DC(voice, place);
    }
}

static void ScriptSoundUpdate(ScriptSound* self) {
    u8 volume;

    if (gPause & 2) {
        return;
    }
    if (fn_7F191DD8() > 0) {
        return;
    }
    ScriptSoundReadMessages(self);
    if (self->mWait != 0) {
        self->mWait--;
    }
    if (!(self->mFlags & kSoundStarted)) {
        Vec4* place = &self->mPlace;

        if (self->mFlags & kSoundEverywhere) {
            place = NULL;
        }
        self->mFlags |= kSoundStarted;
        if (self->mKind == kSoundListed) {
            if (self->mSound != 0) {
                if (self->mFlags & kSoundPlaced) {
                    self->mVoice = fn_8004FFC4(self->mSound, self->mVolume, place, self->mRange, 0, 1, self->mPriority, 0, 0);
                } else {
                    self->mVoice = fn_80050158(self->mSound, 0, place, self->mPriority, 0, 0);
                }
            }
        } else if (self->mKind == kSoundStreamed) {
            self->mVoice = fn_800501FC(self->mSound, 0, place, 0, 0, 0, self->mPriority, 0, 0, 0x20);
        }
    } else if (self->mMode == 1) {
        Vec4* eye = SnakePlace();
        u8 share;
        s32 level;

        fn_8004F994(0, self->mSound, &volume, 0, 0);
        if (eye != NULL) {
            s32 z = eye->z;

            z = z < 11000 ? 11000 : z > 26000 ? 26000 : z;
            share = (z - 11000) * 100 / 15000;
        } else {
            share = 0;
        }
        level = fn_80052050((u8)(volume * share / 100));
        fn_800506B8(self->mVoice, level, 10);
    } else if (self->mMode == 2) {
        WaterfallSoundUpdate(self->mVoice, &self->mPlace, 95, 5);
    } else if (self->mFlags & kSoundSteady) {
        fn_7F176740(self->mVoice, 0, &self->mPlace, 1, self->mVolume);
    } else if (!(self->mFlags & kSoundPlaced)) {
        fn_7F176740(self->mVoice, 0, &self->mPlace, 2, self->mVolume);
    }
    if (!fn_80051BB0(self->mVoice, 0, 0)) {
        if (self->mFlags & kSoundRepeats) {
            if (self->mWait == 0) {
                self->mFlags &= ~kSoundStarted;
                self->mWait = 60;
            }
        } else {
            ActorEnd(self);
        }
    }
}

static void ScriptSoundEnd(ScriptSound* self) {
    if (self->mVoice != 0) {
        fn_80050B54(self->mVoice, 5);
        self->mVoice = 0;
    }
}

static s32 ScriptSoundInit(ScriptSound* self, s32 name, s32 script) {
    self->mName = name;
    self->mKind = 0;
    self->mWait = 0;
    self->mVoice = 0;
    self->mSound = ScriptNumber('s', 0);
    self->mRange = ScriptNumber('r', 10000);
    self->mNumber = ScriptNumber('g', 0);
    self->mVolume = ScriptNumber('v', 100);
    self->mPriority = ScriptNumber('I', 26);
    self->mMode = ScriptNumber('E', 0);
    self->mFlags = 0;
    self->mFlags |= ScriptFind('D') != NULL ? kSoundPlaced : 0;
    self->mFlags |= ScriptFind('T') != NULL ? kSoundRepeats : 0;
    self->mFlags |= ScriptFind('f') != NULL ? kSoundSteady : 0;
    if (ScriptFind('p') != NULL) {
        s32 place[4];

        ScriptInts(ScriptMore(), place);
        self->mPlace.x = place[0];
        self->mPlace.y = place[1];
        self->mPlace.z = place[2];
    } else {
        self->mPlace.x = self->mPlace.y = self->mPlace.z = 0.0f;
        self->mFlags |= kSoundEverywhere;
    }
    if (self->mSound == 0 || self->mNumber == 0) {
        if (self->mNumber != 0) {
            self->mKind = kSoundListed;
            self->mSound = fn_8004F994(self->mNumber, 0, NULL, 0, 0);
        } else if (self->mSound != 0) {
            self->mKind = kSoundStreamed;
        }
    }
    return 0;
}

void* NewScriptSound(s32 name, s32 script) {
    ScriptSound* self = ActorNew(8, 0x2000, sizeof(ScriptSound), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScriptSoundUpdate, (ActorFunc)ScriptSoundEnd);
        if (ScriptSoundInit(self, name, script) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
