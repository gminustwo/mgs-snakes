#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"

/* The task that plays the music for how much the guards know: a tune for each of the levels in gState->x13e_ and one for when bit 1 of
 * gGameStatus is set. Tunes change in steps: fade the old one, wait some frames, start the new one. */

enum { kSounds = 32, kSoundAlarm = 0x2A };

/* mMode; the step functions wait, start a tune, and then have it running */
enum {
    kModeCalm,
    kModeStatus,
    kModeAlert,                             /* level 1 */
    kModeEvasion,                           /* level 2 */
    kModeCaution,                           /* level 3 */
    kModeNothing
};

enum { kStepStart, kStepStop, kStepPlays };

/* mFlags, from the script's 's' and by message */
enum {
    kMusicStays = 0x10,                     /* don't stop it at the end of this task */
    kMusicPaused = 0x40
};

/* tunes: what MusicPlaying returns */
enum {
    kTuneStatus = 0x1000001,
    kTuneAlert = 0x1000002,
    kTuneEvasion = 0x1000003,
    kTuneCaution = 0x1000004,
    kTuneCalm = 0x1000005
};

/* commands for a tune that plays */
enum {
    kFadeOut3 = 0x1FFFF03,                  /* the names are guesses */
    kFadeOut6 = 0x1FFFF06,
    kFadeOut8 = 0x1FFFF08,
    kFadeOut10 = 0x1FFFF0A,
    kFadeOut11 = 0x1FFFF0B,
    kFadeIn26 = 0x1FFFF26,
    kFadeIn29 = 0x1FFFF29
};

typedef struct SoundLevel {
    s16 mPan;
    s16 mVolume;
} SoundLevel;

typedef struct AlertMusic {
    ActorListEnd mActor;                    /* 0x00 */
    s32 mName;                              /* 0x20 */
    s32 mMode;                              /* 0x24 */
    s32 mStep;                              /* 0x28 */
    u32 mTime;                              /* 0x2C */
    s32 x30_;
    s32 mSent;                              /* 0x34  -1: nothing yet for this tune */
    s32 mWanted;                            /* 0x38  by message: a command for the calm tune */
    s32 mAlarmHeard;                        /* 0x3C  by message: the next alert makes no sound of its own */
    s32 mFlags;                             /* 0x40 */
    SoundLevel mLevels[kSounds];            /* 0x44  only set */
} AlertMusic;
CHECK_SIZEOF(AlertMusic, 0xC4);

/* only cleared */
static s32 sCleared[kSounds];
static s32 sCleared2[kSounds];

/* The line is the caller's in the original source, left from debugging. */
static void SendMusic(s32 code, s32 line) {
    SoundCommandNow(code);
}

static void LevelsInit(AlertMusic* self) {
    s32 i;

    for (i = 0; i < kSounds; i++) {
        self->mLevels[i].mPan = 0x20;
        self->mLevels[i].mVolume = 0x3F;
    }
}

static void fn_7F11602C(AlertMusic* self) {
}

static void PlayTune(AlertMusic* self, s32 tune) {
    SendMusic(tune, 429);
    self->mSent = -1;
}

static void CalmStart(AlertMusic* self) {
    if (self->mTime > 16) {
        SendMusic(kFadeIn26, 449);
        PlayTune(self, kTuneCalm);
        SendMusic(0xFF000101, 451);
        self->mStep = kStepPlays;
        self->mTime = 0;
    } else {
        self->mTime++;
    }
}

static void CalmStop(AlertMusic* self) {
    if (self->mTime > 16) {
        SendMusic(kFadeOut6, 476);
        self->mStep = kStepStart;
        self->mTime = 0;
    } else {
        self->mTime++;
    }
}

static void CalmPlays(AlertMusic* self) {
}

static void StatusStart(AlertMusic* self) {
    if (self->mTime > 4) {
        SendMusic(kFadeIn29, 518);
        PlayTune(self, kTuneStatus);
        SendMusic(0xFF000104, 520);
        self->mStep = kStepPlays;
        self->mTime = 0;
    } else {
        self->mTime++;
    }
}

static void StatusPlays(AlertMusic* self) {
}

static void AlertStart(AlertMusic* self) {
    if (self->mTime > 4) {
        SendMusic(kFadeIn29, 562);
        PlayTune(self, kTuneAlert);
        SendMusic(0xFF000102, 564);
        self->mStep = kStepPlays;
        self->mTime = 0;
    } else {
        self->mTime++;
    }
}

static void AlertPlays(AlertMusic* self) {
}

static void EvasionStart(AlertMusic* self) {
    if (self->mTime > 4) {
        SendMusic(kFadeIn26, 605);
        PlayTune(self, kTuneEvasion);
        SendMusic(0xFF000103, 607);
        self->mStep = kStepPlays;
        self->mTime = 0;
    } else {
        self->mTime++;
    }
}

static void EvasionPlays(AlertMusic* self) {
}

static void CautionStart(AlertMusic* self) {
    if (self->mTime > 4) {
        SendMusic(kFadeIn26, 648);
        PlayTune(self, kTuneCaution);
        self->mStep = kStepPlays;
        self->mTime = 0;
    } else {
        self->mTime++;
    }
}

static void CautionStop(AlertMusic* self) {
    if (self->mTime > 16) {
        SendMusic(kFadeOut6, 685);
        self->mStep = kStepStart;
        self->mTime = 0;
    } else {
        self->mTime++;
    }
}

static void CautionPlays(AlertMusic* self) {
}

static void NothingPlays(AlertMusic* self) {
}

static void CalmSteps(AlertMusic* self) {
    switch (self->mStep) {
    case kStepStart:
        CalmStart(self);
        break;
    case kStepStop:
        CalmStop(self);
        break;
    case kStepPlays:
        CalmPlays(self);
        break;
    }
}

static void StatusSteps(AlertMusic* self) {
    switch (self->mStep) {
    case kStepStart:
        StatusStart(self);
        break;
    case kStepPlays:
        StatusPlays(self);
        break;
    }
}

static void AlertSteps(AlertMusic* self) {
    switch (self->mStep) {
    case kStepStart:
        AlertStart(self);
        break;
    case kStepPlays:
        AlertPlays(self);
        break;
    }
}

static void EvasionSteps(AlertMusic* self) {
    switch (self->mStep) {
    case kStepStart:
        EvasionStart(self);
        break;
    case kStepPlays:
        EvasionPlays(self);
        break;
    }
}

static void CautionSteps(AlertMusic* self) {
    switch (self->mStep) {
    case kStepStart:
        CautionStart(self);
        break;
    case kStepStop:
        CautionStop(self);
        break;
    case kStepPlays:
        CautionPlays(self);
        break;
    }
}

static void NothingSteps(AlertMusic* self) {
    switch (self->mStep) {
    case kStepPlays:
        NothingPlays(self);
        break;
    }
}

/* Out of each mode into the next. */

static void CalmNext(AlertMusic* self) {
    if (gGameStatus & 1) {
        if (MusicPlaying() == kTuneStatus) {
            SendMusic(0xFF000104, 904);
        } else {
            SendMusic(kFadeOut6, 909);
        }
        self->mMode = kModeStatus;
        self->mStep = kStepStart;
        self->mTime = 0;
    } else if (gState->x13e_ == 1) {
        if (!self->mAlarmHeard) {
            SoundPlay(0x14, 0x3F, kSoundAlarm);
        } else {
            self->mAlarmHeard = 0;
        }
        self->mMode = kModeAlert;
        if (MusicPlaying() != kTuneAlert && MusicPlaying() != kTuneEvasion) {
            SendMusic(kFadeOut6, 933);
            self->mStep = kStepStart;
        } else {
            SendMusic(kFadeOut3, 938);
            self->mStep = kStepPlays;
        }
        self->mTime = 0;
    } else if (gState->x13e_ == 2) {
        self->mMode = kModeEvasion;
        if (MusicPlaying() != kTuneAlert && MusicPlaying() != kTuneEvasion) {
            SendMusic(kFadeOut6, 951);
            self->mStep = kStepStart;
        } else {
            SendMusic(kFadeOut3, 956);
            self->mStep = kStepPlays;
        }
        self->mStep = kStepStart;           /* the original's mistake: always */
        self->mTime = 0;
    } else if (gState->x13e_ == 3) {
        self->mMode = kModeCaution;
        self->mStep = kStepStart;
        self->mTime = 0;
    }
}

static void StatusNext(AlertMusic* self) {
    if (gState->x13e_ == 1) {
        if (!self->mAlarmHeard) {
            SoundPlay(0x14, 0x3F, kSoundAlarm);
        } else {
            self->mAlarmHeard = 0;
        }
        self->mMode = kModeAlert;
        if (MusicPlaying() == kTuneStatus) {
            SendMusic(0xFF0000FF, 1015);
            SendMusic(0xFF000102, 1016);
            self->mStep = kStepStart;
        } else {
            self->mStep = kStepStart;
        }
        self->mTime = 0;
    } else if (gState->x13e_ == 2) {
        SendMusic(0xFF0000FF, 1031);
        SendMusic(0xFF000103, 1032);
        self->mMode = kModeEvasion;
        self->mStep = kStepStart;
        self->mTime = 0;
    } else if (!(gGameStatus & 1)) {
        SendMusic(0xFF000104, 1043);
        if (gState->x13e_ == 0) {
            self->mMode = kModeCalm;
        } else {
            self->mMode = kModeCaution;
        }
        self->mStep = kStepStop;
        self->mTime = 0;
    }
}

static void AlertNext(AlertMusic* self) {
    if (gState->x13e_ != 1) {
        if (gGameStatus & 1) {
            SendMusic(0xFF000104, 1091);
            self->mMode = kModeStatus;
            self->mStep = kStepPlays;
            self->mTime = 0;
        } else if (gState->x13e_ == 0) {
            SendMusic(kFadeOut10, 1100);
            self->mMode = kModeCalm;
            self->mStep = kStepStart;
            self->mTime = 0;
        } else if (gState->x13e_ == 2) {
            SendMusic(0xFF000103, 1109);
            self->mMode = kModeEvasion;
            self->mStep = kStepPlays;
            self->mTime = 0;
        } else if (gState->x13e_ == 3) {
            SendMusic(kFadeOut8, 1118);
            self->mMode = kModeCaution;
            self->mStep = kStepStart;
            self->mTime = 0;
        }
    }
}

static void EvasionNext(AlertMusic* self) {
    if (gState->x13e_ != 2) {
        if (gGameStatus & 1) {
            SendMusic(0xFF000104, 1158);
            self->mMode = kModeStatus;
            self->mStep = kStepPlays;
            self->mTime = 0;
        } else if (gState->x13e_ == 0) {
            SendMusic(kFadeOut8, 1167);
            self->mMode = kModeCalm;
            self->mStep = kStepStart;
            self->mTime = 0;
        } else if (gState->x13e_ == 1) {
            if (!self->mAlarmHeard) {
                SoundPlay(0x14, 0x3F, kSoundAlarm);
            } else {
                self->mAlarmHeard = 0;
            }
            SendMusic(0xFF000102, 1183);
            self->mMode = kModeAlert;
            self->mStep = kStepPlays;
            self->mTime = 0;
        } else if (gState->x13e_ == 3) {
            SendMusic(kFadeOut8, 1192);
            self->mMode = kModeCaution;
            self->mStep = kStepStart;
            self->mTime = 0;
        }
    }
}

static void CautionNext(AlertMusic* self) {
    if (gGameStatus & 1) {
        if (MusicPlaying() == kTuneStatus) {
            SendMusic(0xFF000104, 1232);
        } else {
            SendMusic(kFadeOut6, 1237);
        }
        self->mMode = kModeStatus;
        self->mStep = kStepStart;
        self->mTime = 0;
    } else if (gState->x13e_ == 1) {
        self->mMode = kModeAlert;
        if (MusicPlaying() != kTuneAlert && MusicPlaying() != kTuneEvasion) {
            if (!self->mAlarmHeard) {
                SoundPlay(0x14, 0x3F, kSoundAlarm);
            } else {
                self->mAlarmHeard = 0;
            }
            SendMusic(kFadeOut6, 1257);
            self->mStep = kStepStart;
        } else {
            SendMusic(kFadeOut3, 1262);
            self->mStep = kStepPlays;
        }
        self->mTime = 0;
    } else if (gState->x13e_ == 2) {
        self->mMode = kModeEvasion;
        if (MusicPlaying() != kTuneAlert && MusicPlaying() != kTuneEvasion) {
            SendMusic(kFadeOut6, 1274);
            self->mStep = kStepStart;
        } else {
            SendMusic(kFadeOut3, 1279);
            self->mStep = kStepPlays;
        }
        self->mStep = kStepStart;           /* as in CalmNext */
        self->mTime = 0;
    } else if (gState->x13e_ == 0) {
        self->mMode = kModeCalm;
        self->mStep = kStepStart;
        self->mTime = 0;
    }
}

static void AlertMusicModes(AlertMusic* self) {
    if (!(self->mFlags & kMusicPaused)) {
        switch (self->mMode) {
        case kModeCalm:
            CalmSteps(self);
            CalmNext(self);
            break;
        case kModeStatus:
            StatusSteps(self);
            StatusNext(self);
            break;
        case kModeAlert:
            AlertSteps(self);
            AlertNext(self);
            break;
        case kModeEvasion:
            EvasionSteps(self);
            EvasionNext(self);
            break;
        case kModeCaution:
            CautionSteps(self);
            CautionNext(self);
            break;
        case kModeNothing:
            NothingSteps(self);
            break;
        }
    }
}

static void AlertMusicMessages(AlertMusic* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        s32* words = message->mWords;

        switch (words[0]) {
        case 0:
            self->mWanted = words[1];
            break;
        case 1:
            self->mFlags |= kMusicStays;
            break;
        case 2:
            self->mFlags |= kMusicPaused;
            break;
        case 3:
            self->mFlags &= ~kMusicPaused;
            break;
        case 4:
            self->mAlarmHeard = 1;
            break;
        }
        message--;
    }
}

static void AlertMusicWanted(AlertMusic* self) {
    if (MusicPlaying() == kTuneCalm && self->mSent != self->mWanted) {
        SendMusic(self->mWanted, 1415);
        self->mSent = self->mWanted;
    }
}

static void AlertMusicUpdate(AlertMusic* self) {
    AlertMusicMessages(self);
    AlertMusicModes(self);
    AlertMusicWanted(self);
    fn_7F11602C(self);
}

static void AlertMusicEnd(AlertMusic* self) {
    if (!(self->mFlags & kMusicStays)) {
        SendMusic(kFadeOut11, 1485);
    }
    SendMusic(0xFF800001, 1493);
}

static s32 AlertMusicInit(AlertMusic* self, s32 name, s32 script) {
    s32 i;

    self->mFlags = ScriptNumber('s', 0);
    self->mName = name;
    self->mTime = 0;
    self->x30_ = 0;
    self->mSent = -1;
    self->mWanted = -1;
    self->mAlarmHeard = 0;
    LevelsInit(self);
    for (i = 0; i < kSounds; i++) {
        sCleared[i] = 0;
        sCleared2[i] = 0;
    }
    if (!(self->mFlags & kMusicPaused)) {
        switch (gState->x13e_) {
        case 0:
            if (MusicPlaying() == kTuneCalm) {
                self->mMode = kModeCalm;
                self->mStep = kStepStart;
            } else {
                self->mMode = kModeAlert;
                self->mStep = kStepStart;
            }
            break;
        case 1:
            if (MusicPlaying() == kTuneStatus || MusicPlaying() == kTuneAlert || MusicPlaying() == kTuneEvasion) {
                SendMusic(0xFF000102, 1616);
                self->mMode = kModeAlert;
                self->mStep = kStepPlays;
            } else {
                self->mMode = kModeAlert;
                self->mStep = kStepStart;
            }
            break;
        case 2:
            if (MusicPlaying() == kTuneStatus || MusicPlaying() == kTuneAlert || MusicPlaying() == kTuneEvasion) {
                SendMusic(0xFF000103, 1638);
                self->mMode = kModeEvasion;
                self->mStep = kStepPlays;
            } else {
                self->mMode = kModeEvasion;
                self->mStep = kStepStart;
            }
            break;
        case 3:
            self->mMode = kModeAlert;
            self->mStep = kStepStart;
            break;
        }
    }
    return 0;
}

/* In the table of actors, hash 2DFCA0. */
void* NewAlertMusic(s32 name, s32 script) {
    AlertMusic* self = ActorNew(4, 0x2000, sizeof(AlertMusic), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)AlertMusicUpdate, (ActorFunc)AlertMusicEnd);
        if (AlertMusicInit(self, name, script) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
