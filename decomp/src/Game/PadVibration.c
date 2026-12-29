#include "Engine/Actor.h"
#include "Engine/Script.h"
#include "Game/GameTask.h"
#include "Game/PadVibration.h"
#include "Game/VibrationControl.h"

/* Makes a pad vibrate by two tables, one for each motor: pairs of bytes, how strong and for how many frames (at 60 a second), up to
 * 0, 0. */

enum {
    kVibrates1 = 1, kVibrates2 = 2,             /* PadVibration.mFlags: it has a table for this motor */
    kDone1 = 4, kDone2 = 8,                     /* and is through with it */
    kEveryFrame = 0x10,                         /* updated each frame, not every other one (a guess) */
};

enum { kPadVibrations = 16 };

typedef struct VibrationTrack {
    s32 mStrength;                  /* 0x0 */
    const u8* mNext;                /* 0x4 */
    const u8* mFirst;               /* 0x8 */
    f32 mLeft;                      /* 0xC  frames until the next pair */
} VibrationTrack;
CHECK_SIZEOF(VibrationTrack, 0x10);

typedef struct PadVibration {
    Actor mActor;                   /* 0x00 */
    u16 mFlags;                     /* 0x30 */
    u16 mDone;                      /* 0x32  the bits of mFlags it ends with */
    VibrationTrack mTracks[2];      /* 0x34 */
    s32 mLength;                    /* 0x54  of the longer table */
    f32 mScale;                     /* 0x58 */
    s32* mControl;                  /* 0x5C  NULL, its own, or its maker's */
    s32 mOwnControl;                /* 0x60 */
    s32 mAge;                       /* 0x64 */
    s32 mSlot;                      /* 0x68 */
} PadVibration;
CHECK_SIZEOF(PadVibration, 0x6C);

extern PadVibration* gPadVibrations[kPadVibrations];        /* 80556108 */
extern s32 gPadVibrationCount;                              /* 80556148 */
extern s32 gFrameTicks;                                     /* 80573508 */


/* On to the next pair. 0: that was the last one. */
static s32 VibrationTrackNext(VibrationTrack* track, s32 scale, f32 unused) {
    const u8* pair = track->mNext;

    track->mStrength = pair[0];
    track->mLeft = pair[1] * scale;
    if (track->mStrength == 0 && pair[1] == 0) {
        return 0;
    }
    track->mNext = pair + 2;
    return 1;
}

static s32 VibrationTrackLength(VibrationTrack* track, s32 scale) {
    const u8* pair = track->mNext;
    s32 length;

    if (pair == NULL) {
        return 0;
    }
    length = 0;
    while (pair[0] != 0 || pair[1] != 0) {
        length += pair[1] * scale;
        pair += 2;
    }
    return length;
}

static void PadVibrationMeasure(PadVibration* self, s32 scale) {
    s32 length1 = VibrationTrackLength(&self->mTracks[0], scale);
    s32 length2 = VibrationTrackLength(&self->mTracks[1], scale);

    if (length1 > length2) {
        self->mLength = length1;
    } else {
        self->mLength = length2;
    }
}

static s32 PadVibrationControl(PadVibration* self, s32 bits) {
    if (self->mControl == NULL) {
        return 0;
    }
    return *self->mControl & bits;
}

static void PadVibrationRestart(PadVibration* self) {
    self->mTracks[0].mNext = self->mTracks[0].mFirst;
    self->mTracks[1].mNext = self->mTracks[1].mFirst;
    self->mTracks[0].mLeft = 0.0f;
    self->mTracks[1].mLeft = 0.0f;
    self->mFlags &= ~(kDone1 | kDone2);
    self->mAge = 0;
}

static void PadVibrationControlClear(PadVibration* self, s32 bits);
static void PadVibrationControlSet(PadVibration* self, s32 value);

static void PadVibrationUpdate(PadVibration* self) {
    s32 scale, adds, mute;
    f32 speed, passed, left;
    VibrationTrack* track;

    if (PadVibrationControl(self, kStop)) {
        PadVibrationControlSet(self, 0);
        ActorEnd(self);
        return;
    }
    speed = self->mScale;
    scale = self->mFlags & kEveryFrame ? 1 : 2;
    adds = PadVibrationControl(self, kAdds);
    mute = PadVibrationControl(self, kMute);
    passed = speed * (scale + gFrameTicks);
    if (!(self->mFlags & kDone1) && (self->mFlags & kVibrates1)) {
        track = &self->mTracks[0];
        left = track->mLeft;
        if (left <= 0.0f) {
            s32 more = VibrationTrackNext(track, scale, speed);
            f32 late = -left;

            track->mLeft -= late;
            if (!more) {
                self->mFlags |= kDone1;
            }
        }
        track->mLeft -= passed;
        if (!mute) {
            if (adds) {
                PadMotorAdd(0, track->mStrength);
            } else {
                PadMotorSet(0, track->mStrength);
            }
        }
    }
    if (!(self->mFlags & kDone2) && (self->mFlags & kVibrates2)) {
        track = &self->mTracks[1];
        left = track->mLeft;
        if (left <= 0.0f) {
            s32 more = VibrationTrackNext(track, scale, speed);
            f32 late = -left;

            track->mLeft -= late;
            if (!more) {
                self->mFlags |= kDone2;
            }
        }
        track->mLeft -= passed;
        if (!mute) {
            if (adds) {
                PadMotor2Add(0, track->mStrength);
            } else {
                PadMotor2Set(0, track->mStrength);
            }
        }
    }
    if (PadVibrationControl(self, kRestart)) {
        PadVibrationRestart(self);
        PadVibrationControlClear(self, kRestart);
        return;
    }
    if ((self->mFlags & (kDone1 | kDone2)) == self->mDone) {
        if (PadVibrationControl(self, kLoops)) {
            PadVibrationRestart(self);
            return;
        }
        PadVibrationControlSet(self, 0);
        ActorEnd(self);
    }
    self->mAge++;
}

static void PadVibrationControlClear(PadVibration* self, s32 bits) {
    if (self->mControl != NULL) {
        *self->mControl &= ~bits;
    }
}

static void PadVibrationControlSet(PadVibration* self, s32 value) {
    if (self->mControl != NULL) {
        *self->mControl = value;
    }
}

static void PadVibrationEnd(PadVibration* self) {
    gPadVibrations[self->mSlot] = NULL;
    gPadVibrationCount--;
}

#define PAD_VIBRATION_START(self)                                                               \
    ActorSetFuncs(self, (ActorFunc)PadVibrationUpdate, (ActorFunc)PadVibrationEnd);             \
    self->mActor.mFlags |= 0x80;                                                                \
    self->mActor.mSibling = NULL;                                                               \
    self->mActor.mOwner = NULL;                                                                 \
    self->mActor.mChild = NULL;                                                                 \
    self->mActor.mMessage = ActorDefaultMessage

#define PAD_VIBRATION_ADD(self)                                                                 \
    gPadVibrations[gPadVibrationCount] = self;                                                  \
    self->mSlot = gPadVibrationCount;                                                           \
    gPadVibrationCount++

/* The second table begins behind the first one's end. */
#define PAD_VIBRATION_TABLES(self)                                                              \
    self->mTracks[0].mLeft = 0.0f;                                                              \
    self->mTracks[1].mNext = self->mTracks[0].mNext;                                            \
    while (VibrationTrackNext(&self->mTracks[1], 1, 1.0f)) {                                    \
    }                                                                                           \
    self->mTracks[1].mNext += 2;                                                                \
    self->mTracks[1].mLeft = 0.0f;                                                              \
    self->mDone = kDone1 | kDone2

/* script: "c" 0: while the game is paused too, "v" the tables' name */
void* PadVibrationCommand(s32 name, s32 script) {
    PadVibration* self;

    if (gPadVibrationCount >= kPadVibrations) {
        return (void*)1;
    }
    self = ActorNew(ScriptNumber('c', 0) ? 1 : 8, 0x2000, sizeof(PadVibration), 0);
    if (self != NULL) {
        PAD_VIBRATION_START(self);
        name = ScriptNumber('v', 0);
        self->mFlags = kVibrates1 | kVibrates2 | kEveryFrame;
        self->mTracks[0].mNext = VibrationTableFind(name);
        PAD_VIBRATION_TABLES(self);
        self->mTracks[0].mFirst = self->mTracks[0].mNext;
        self->mTracks[1].mFirst = self->mTracks[1].mNext;
        self->mScale = 1.0f;
        self->mControl = NULL;
        PAD_VIBRATION_ADD(self);
    }
    return self;
}

/* One table, for the motor given (1 or 2, + 0x100, 0x200: see above). */
void* NewPadVibration(const u8* table, s32 motor) {
    PadVibration* self;

    if (gPadVibrationCount >= kPadVibrations) {
        return NULL;
    }
    self = ActorNew(8, 0x2000, sizeof(PadVibration), 0);
    if (self != NULL) {
        PAD_VIBRATION_START(self);
        self->mTracks[(motor & 3) - 1].mNext = table;
        self->mFlags = (motor & 3) | 0x20;
        self->mTracks[(motor & 3) - 1].mLeft = 0.0f;
        self->mDone = (motor & 3) << 2;
        self->mScale = 1.0f;
        self->mControl = &self->mOwnControl;
        self->mOwnControl = (motor & (kLoops | kAdds)) | 1;
        self->mTracks[0].mFirst = self->mTracks[0].mNext;
        self->mTracks[1].mFirst = self->mTracks[1].mNext;
        PAD_VIBRATION_ADD(self);
    }
    return self;
}

/* Both tables from a resource, played so fast that they last as long as given (0: as they are). */
void* NewPadVibrationNamed(s32 name, s32 length, s32 list) {
    PadVibration* self;

    if (gPadVibrationCount >= kPadVibrations) {
        return NULL;
    }
    self = ActorNew(list, 0x2000, sizeof(PadVibration), 0);
    if (self != NULL) {
        PAD_VIBRATION_START(self);
        self->mFlags = kVibrates1 | kVibrates2 | kEveryFrame;
        self->mTracks[0].mNext = VibrationTableFind(name);
        PAD_VIBRATION_ADD(self);
        if (self->mTracks[0].mNext == NULL) {
            ActorEnd(self);
            return NULL;
        }
        PAD_VIBRATION_TABLES(self);
        if (length > 0) {
            PadVibrationMeasure(self, 1);
            self->mScale = (f32)self->mLength / length;
        } else {
            self->mScale = 1.0f;
        }
        self->mTracks[0].mFirst = self->mTracks[0].mNext;
        self->mTracks[1].mFirst = self->mTracks[1].mNext;
        self->mControl = NULL;
    }
    return self;
}

void* NewPadVibrationTimed(s32 name, s32 length) {
    return NewPadVibrationNamed(name, length, 8);
}

/* goes on while the game is paused */
void* NewPadVibrationInPause(s32 name) {
    return NewPadVibrationNamed(name, 0, 1);
}

/* Both tables from memory, controlled by the caller. */
void* NewPadVibrationControlled(const u8* tables, s32* control) {
    PadVibration* self;

    if (gPadVibrationCount >= kPadVibrations) {
        return NULL;
    }
    self = ActorNew(8, 0x2000, sizeof(PadVibration), 0);
    if (self != NULL) {
        PAD_VIBRATION_START(self);
        self->mFlags = kVibrates1 | kVibrates2 | kEveryFrame;
        self->mTracks[0].mNext = tables;
        PAD_VIBRATION_TABLES(self);
        self->mScale = 1.0f;
        self->mControl = control;
        self->mTracks[0].mFirst = self->mTracks[0].mNext;
        self->mTracks[1].mFirst = self->mTracks[1].mNext;
        PAD_VIBRATION_ADD(self);
    }
    return self;
}

void PadVibrationsInit(void) {
    s32 i;

    gPadVibrationCount = 0;
    for (i = 0; i < kPadVibrations; i++) {
        gPadVibrations[i] = NULL;
    }
}
