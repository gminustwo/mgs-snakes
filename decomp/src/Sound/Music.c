#include "Game/MaterialSounds.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"
#include "Sound/Driver.h"
#include "Sound/Playing.h"
#include "Sound/SoundMath.h"
#include "Sound/Voice.h"

/* The part of the sound driver that plays the music. A piece of music is one of eight streams (0x1000001 to 0x1000008), played by two voices
   that take turns; the second and the third piece play together, one of them silent. The driver has kept much of an older one that played
   music note by note: the tracks and their volumes are still computed, but only those of the first two are used. */

typedef struct MusicVoice {
    u32 mVoice;                     /* 0x00 */
    u32 mOldVoice;                  /* 0x04  the one that was stopped last; no one reads it */
    s32 mCode;                      /* 0x08  the piece of music */
    s32 mCommand;                   /* 0x0C  the fade that goes on */
    s32 mLastCommand;               /* 0x10  0: it plays */
    s32 mLevel;                     /* 0x14  0 to 0x10000: how much is taken away from its volume */
    s32 mStep;                      /* 0x18  for each frame */
    s32 mWay;                       /* 0x1C  1: mLevel grows, -1: it shrinks */
    s32 mVolume;                    /* 0x20  in percent */
} MusicVoice;
CHECK_SIZEOF(MusicVoice, 0x24);

/* one of the old driver's channels */
typedef struct DriverChannel {
    s32 mIsOn;                      /* 0x00  a guess */
    u8 x4_[0x18];
    s32 x1c_, x20_, x24_;
    u8 x28_[0xD4];
} DriverChannel;
CHECK_SIZEOF(DriverChannel, 0xFC);

typedef struct Effect {
    s32 x0_, x4_, x8_;
} Effect;

#define kNothing 0xFFFFFFFF
#define kLoudest 0xFFFF             /* a track's volume */
#define kSilent 0x10000             /* all of it is taken away */
#define kNotStarted 123             /* stands for a voice that didn't start */

/* The pieces 2 and 3 play together. */
#define IS_ONE_OF_PAIR(voice) ((voice)->mCode == 0x1000003 || (voice)->mCode == 0x1000002)


static s32 sWait;                           /* 80581768  frames until the next look whether the music has ended */
static s32 sPending;                        /* 8058176C  a fade for when the music has started */
static MusicVoice* sOther;                  /* 80581770 */
static MusicVoice* sNow;                    /* 80581774 */
static MusicVoice sVoices[2];               /* 80581778 */
static s32 lbl_805817C0;
static s32 sDuckStep;                       /* 805817C4 */
static s32 sDuck;                           /* 805817C8  the music is turned down by it: 0 to 0xFFF0 */
static s32 sDuckGoal;                       /* 805817CC */
static s32 sDuckSaved;                      /* 805817D0 */
static s32 lbl_805817D4;                    /* not 0: music can't be started or stopped; no one sets it */
static s32 lbl_805817E0[kMusicTracks];
static s32 lbl_80581860[kSoundTracks];
static s32 lbl_80581910[kSoundTracks];      /* not 0: a track that the duck doesn't reach */
static s32 lbl_805819C0;
static s32 lbl_805819C4;
static s32 lbl_805819C8;
static s32 lbl_805819CC;
static s32 lbl_805819F4;
static u8 lbl_805819F8[0x120];
static s32 lbl_80581B18;
static s32 lbl_80581B20;
static s32 lbl_80581B24;
static s32 lbl_80581F4C;
static s32 lbl_80581F50;
static s32 lbl_80581F54;
static s32 lbl_80581F58[2];
static s32 lbl_80581F60[2];
static s32 lbl_80581F68[2];
static DriverChannel* lbl_80581F70;
static DriverChannel lbl_80581F74[kSoundTracks];
static s32 lbl_80584AC4[2];
static s32 lbl_80584ACC[2];
static s32 lbl_80584AD4[2];
static u8 lbl_80584ADC[0x400];
static s32 lbl_80584EDC;
static u8 lbl_80584EE0[kSoundTracks][0x3C];
static s32 lbl_80585930[2];
static s32 lbl_80585938;
static u32 lbl_8058593C;
static s32 lbl_80585940;
static s32 lbl_80585944;
static s32 lbl_80585948;
static s32 lbl_8058594C;
static s32 lbl_80585950;
static s32 lbl_80585954;
static s32 lbl_80585958;
static s32 lbl_8058595C;
static s32 lbl_80585960;
static s32 lbl_80585964;
static s32 lbl_80585968;
static u32 lbl_8058596C;
static s32 lbl_80585970;
static s32 lbl_80585974;
static s32 lbl_80585984;
static s32 lbl_80585988[12];
static s32 lbl_805859B8[12];
static Effect lbl_805859E8[12];
static Effect lbl_80585A78[12];
static s32 lbl_80585B08;
static u32 lbl_80585B0C;
static s32 sQuiet;                          /* 80585B14  taken away from all tracks */
static s32 lbl_80585B60;
static s32 lbl_80585B64;
static s32 lbl_80585B68;
static s32 sDuckLeast;                      /* 80585B6C  the least that sDuck counts for (a guess); no one sets it */
static s32 lbl_80585B70;
static s32 sVolumes[kMusicTracks];          /* 80585B74  0 to 0x10000: what is left of it */
static s32 sFaded[2];                       /* 80585BF4  a bit for each track that has faded out */
static s32 lbl_80585BFC;                    /* all of them have */
static s32 sFadeInWanted;                   /* 80585C00  the command for a fade that the next music starts with (a guess); no one sets it */
static s32 sFades[kMusicTracks];            /* 80585C04  0 to 0x10000: how much of a track is taken away */
static s32 sFadeSteps[kMusicTracks];        /* 80585C84  added to sFades every frame */
static s32 sFadeInStep;                     /* 80585D04  taken from each of sFades every frame */
static s32 sPaused;                         /* 80585D08 */
static s32 lbl_80585D0C;
static s32 sState;                          /* 80585D10  3: music plays, 4: none */
static u32 sPlaying;                        /* 80585D14  the code of the music, kNothing: none */
static u32 lbl_80585D18;
static s32 lbl_80585D1C;
/* What a part of the driver that isn't in the game anymore leaves for MusicStatus. */
static s32 lbl_80585D20;
static s32 lbl_80585D24;
static u32 lbl_80585D28;
static u32 lbl_80585D2C[2];
static s32 lbl_80585D34;
static s32 lbl_80585D38[2];
static s32 lbl_80585D40[2];
static u32 lbl_80585D48[2];
static u32 lbl_80585D50;
static u32 lbl_80585D54[2];
static u32 lbl_80585D5C;
static u32 lbl_80585D60[2];
static s32 lbl_80585D68;
static s32 lbl_80585D6C[2];
static SoundTimes sStatusCopy;              /* 80585D74 */
static volatile SoundTimes sStatus;         /* 80585D94 */

SoundSide gSoundSides[2];
SoundTrack gSoundTracks[kSoundTracks];
s32 gSpeechVolumeOn;
s32 gMusicRead;
s32 gMusicWrite;
s32 gMusicWaiting[kMusicWaiting];
s32 lbl_805819D0;
u8 lbl_80581B1C;
u8 lbl_80581B1D;
s32 lbl_80581B28;
s32 lbl_80585978;
s32 lbl_8058597C;
s32 lbl_80585B10;

static void MusicCommand(s32 command);
static void VoicesSwap(void);
static s32 LastCommand(void);
static void FadeInStart(void);
static void ChannelsStart(void);
static void MusicVolumes(void);
static void VoicesClear(void);

/* How long the old voice takes to end, in frames. */
static s32 FadeFrames(s32 command) {
    s32 frames = 60;

    switch (command) {
    case 0x1FFFF0A:
        frames = 30;
        break;
    case 0x1FFFF03:
    case 0x1FFFF0B:
    case 0x1FFFF26:
        frames = 60;
        break;
    case 0x1FFFF04:
    case 0x1FFFF0C:
    case 0x1FFFF27:
        frames = 180;
        break;
    case 0x1FFFF05:
    case 0x1FFFF0D:
    case 0x1FFFF28:
        frames = 255;
        break;
    }
    return frames;
}

/* Takes one command and lets the music go on. */
static void MusicStep(void) {
    s32 command;
    s32 isNew = 0;
    s32 i;

    if (gMusicWaiting[gMusicRead] != 0) {
        u8 on = OSDisableInterrupts();

        command = gMusicWaiting[gMusicRead];
        gMusicWaiting[gMusicRead] = 0;
        gMusicRead = (gMusicRead + 1) & (kMusicWaiting - 1);
        OSRestoreInterrupts(on);
    } else {
        command = 0;
    }
    if (command == 0 && sPlaying != kNothing && sNow->mVoice != 0) {
        if (sWait) {
            sWait--;
        } else if (fn_80051BB0(sNow->mVoice, 0, 0) == 0) {
            MusicCommand(0x1FFFF29);
            command = sPlaying;             /* from the beginning again */
            sPlaying = kNothing;
        }
    }
    if (command != 0) {
        switch (command) {
        case 0x1FFFF2B:
            fn_80051688(sNow->mVoice, 3, 1, 0);
            if (IS_ONE_OF_PAIR(sNow) && IS_ONE_OF_PAIR(sOther)) {
                fn_80051688(sNow->mVoice, 3, 1, 0);         /* the game's mistake: the other one was meant */
            }
            sPaused = 1;
            break;
        case 0x1FFFF01:
            fn_80051688(sNow->mVoice, 3, 1, 0);
            if (IS_ONE_OF_PAIR(sNow) && IS_ONE_OF_PAIR(sOther)) {
                fn_80051688(sOther->mVoice, 3, 1, 0);
            }
            sPaused = 1;
            break;
        case 0x1FFFF02:
            if (lbl_805817D4 == 0) {
                fn_80051688(sNow->mVoice, 5, 15, 0);
                if (IS_ONE_OF_PAIR(sNow) && IS_ONE_OF_PAIR(sOther)) {
                    fn_80051688(sOther->mVoice, 5, 15, 0);
                }
            }
            sPaused = 0;
            break;
        case 0x1FFFF03:
        case 0x1FFFF04:
        case 0x1FFFF05:
            if (lbl_805817D4 == 0) {
                MusicCommand(command);
            }
            break;
        case 0x1FFFF26:
        case 0x1FFFF27:
        case 0x1FFFF28:
        case 0x1FFFF29:
            MusicCommand(command);
            break;
        case 0x1FFFF06:
        case 0x1FFFF07:
        case 0x1FFFF08:
        case 0x1FFFF09:
        case 0x1FFFF2A:
            MusicCommand(command);
            break;
        case 0x1FFFF0A:
        case 0x1FFFF0B:
        case 0x1FFFF0C:
        case 0x1FFFF0D:
            MusicCommand(command);
            sPlaying = kNothing;
            break;
        case 0x1FFFF10:
        case 0x1FFFF11:
        case 0x1FFFF12:
            break;
        case 0x1FFFF20:
        case 0x1FFFF21:
            break;
        case 0x1FFFF22:
            lbl_80585B60 = 1;
            break;
        case 0x1FFFF23:
            lbl_80585B60 = 0;
            break;
        case 0x1FFFFFD:
            fn_800516D4(0x100, 0xFFFF, 1, 0, 0, 3);
            break;
        case 0x1FFFFFE:
            fn_800516D4(0, 0xFFFF, 1, 0, 0, 3);
            break;
        case 0x1FFFFFF:
            fn_80051688(sNow->mVoice, 2, 3, 0);
            sNow->mOldVoice = sNow->mVoice;
            sNow->mVoice = 0;
            sNow->mLastCommand = 0x1FFFFFF;
            fn_80051688(sOther->mVoice, 2, 3, 0);
            sOther->mOldVoice = sOther->mVoice;
            sOther->mVoice = 0;
            sOther->mLastCommand = 0x1FFFFFF;
            sPlaying = kNothing;
            break;
        case 0xFF0000FF:
            lbl_805817C0 = 1;
            break;
        case 0xFF000101:
            MusicCommand(command);
            break;
        case 0xFF000102:
            MusicCommand(command);
            break;
        case 0xFF000103:
            MusicCommand(command);
            break;
        case 0xFF000104:
            MusicCommand(command);
            break;
        case 0xFF000105:
            MusicCommand(command);
            break;
        case 0xFF000106:
            MusicCommand(command);
            break;
        case 0xFF000107:
            MusicCommand(command);
            break;
        case 0xFF000108:
            MusicCommand(command);
            break;
        case 0x1000001:
        case 0x1000002:
        case 0x1000003:
        case 0x1000004:
        case 0x1000005:
        case 0x1000006:
        case 0x1000007:
        case 0x1000008:
            if (sPlaying != command && lbl_805817D4 == 0) {
                u16 sound;
                u16 second = 0;
                u8 volume;
                u8 secondVolume = 0;

                isNew = 1;
                if (sPlaying == kNothing) {
                    for (i = 0; i < kMusicTracks; i++) {
                        sFadeSteps[i] = 0;
                        sFades[i] = 0;
                        sVolumes[i] = 0;
                    }
                    sFaded[0] = sFaded[1] = 0;
                    sNow->mLevel = 0;
                    sNow->mWay = 0;
                    sOther->mLevel = 0;
                    sOther->mWay = 0;
                }
                sPlaying = command;
                sPaused = 0;
                lbl_80581B20 = 0;
                lbl_80581B1C = 0;
                lbl_80581B1D = 0;
                lbl_80581B24 = 0;
                if (LastCommand() == 0) {
                    MusicCommand(0x1FFFF0B);
                }
                VoicesSwap();
                sound = NumberedSoundGet(command, &volume);
                sNow->mVolume = volume;
                sNow->mCode = command;
                sNow->mCommand = 0;
                sNow->mLastCommand = 0;
                if (command == 0x1000002) {
                    second = NumberedSoundGet(0x1000003, &secondVolume);
                    sOther->mVolume = secondVolume;
                    sOther->mCode = 0x1000003;
                    sOther->mCommand = 0;
                    sOther->mLastCommand = 0;
                } else if (command == 0x1000003) {
                    second = NumberedSoundGet(0x1000002, &secondVolume);
                    sOther->mVolume = secondVolume;
                    sOther->mCode = 0x1000002;
                    sOther->mCommand = 0;
                    sOther->mLastCommand = 0;
                }
                if (sound) {
                    if (second) {
                        sNow->mOldVoice = 0;
                        sOther->mOldVoice = 0;
                        fn_80050360(sound, second, &sNow->mVoice, &sOther->mVoice, volume, secondVolume, 5, 5, 0, 0, 0);
                    } else {
                        sNow->mOldVoice = 0;
                        sNow->mVoice = fn_800501FC(sound, volume, NULL, 0, 0, 0, 5, 0, 0x40000, 0);
                    }
                    if (sNow->mVoice == 0) {
                        sNow->mVoice = kNotStarted;
                        sWait = 50;
                    } else if (sPending) {
                        if (sPending == 0x1FFFF29) {
                            sNow->mLevel = 0;
                            sNow->mWay = 0;
                        } else {
                            MusicCommand(sPending - 0x23);      /* 0x1FFFF26 to 28 to 0x1FFFF03 to 5 */
                        }
                        sPending = 0;
                    }
                } else {
                    sPlaying = kNothing;
                }
            }
            break;
        default:
            if ((command & 0xFFF00000) == 0xFF800000) {
                switch (command & 0x7F0000) {
                case 0:
                    sDuckGoal = command & 0xFFF0;
                    switch (command & 0xF) {
                    case 0:
                        sDuckStep = 0;
                        sDuck = command & 0xFFF0;
                        break;
                    case 1:
                        sDuckStep = 100;
                        break;
                    }
                    break;
                }
            }
            break;
        }
    }
    if (isNew == 1) {
        if (sPlaying != 0 && sPlaying != kNothing) {
            ChannelsStart();
            FadeInStart();
            if (lbl_805819D0) {
                s32 n;

                for (n = 0; n < kMusicTracks; n++) {
                    gSoundTracks[n].mVolume = gSoundTracks[n].mGoal = 0;
                    gSoundTracks[n].mStep = 0;
                    gSoundTracks[n].x14_ = 0;
                    gSoundTracks[n].x10_ = 0;
                }
                lbl_805819D0 = 0;
            } else {
                s32 n;

                for (n = 0; n < kMusicTracks; n++) {
                    gSoundTracks[n].mVolume = gSoundTracks[n].mGoal = kLoudest;
                    gSoundTracks[n].mStep = 0;
                    gSoundTracks[n].x14_ = 0;
                    gSoundTracks[n].x10_ = 0;
                }
            }
        }
        sState = 3;
    } else if (fn_80051BB0(sNow->mVoice, 0, 0)) {
        sState = 3;
        MusicVolumes();
    } else {
        sState = 4;
    }
}

static s32 LastCommand(void) {
    return sNow->mLastCommand;
}

static void FadeInStep(s32 command) {
    s32 i;

    switch (command) {
    case 0x1FFFF03:
        sFadeInStep = 0x147;
        break;
    case 0x1FFFF04:
        sFadeInStep = 0x6D;
        break;
    case 0x1FFFF05:
        sFadeInStep = 0x41;
        break;
    }
    if (sFadeInStep == 0) {
        sFadeInStep = 1;
    }
    for (i = 0; i < kMusicTracks; i++) {
        sFadeSteps[i] = 0;
    }
    sFaded[0] = sFaded[1] = 0;
}

static void FadeInStart(void) {
    s32 i;

    if (sFadeInWanted == 0) {
        sFadeInStep = 0;
        for (i = 0; i < kMusicTracks; i++) {
            sFadeSteps[i] = 0;
        }
        for (i = 0; i < kMusicTracks; i++) {
            sFades[i] = 0;
        }
    } else {
        switch (sFadeInWanted) {
        case 0x1FFFF03:
        case 0x1FFFF04:
        case 0x1FFFF05:
            FadeInStep(sFadeInWanted);
            for (i = 0; i < kMusicTracks; i++) {
                sFades[i] = kSilent;
            }
            sFadeInWanted = 0;
            break;
        }
    }
    sFaded[0] = sFaded[1] = 0;
    lbl_80585BFC = 0;
}

/* The volumes of the tracks, and from the first two those of the voices. */
static void MusicVolumes(void) {
    s32 all = 0;
    s32 any = 0;
    s32 i, k, level;
    u32 share, less, duck;

    for (i = 0; i < kMusicTracks; i++) {
        all |= sFadeSteps[i];
    }
    if (all) {
        for (i = 0; i < kMusicTracks; i++) {
            if (sFadeSteps[i]) {
                sFades[i] += sFadeSteps[i];
                if (sFades[i] >= kSilent) {
                    if (i < 24) {
                        sFaded[0] |= 1 << i;
                    } else {
                        sFaded[1] |= 1 << (i - 24);
                    }
                    sFades[i] = kSilent;
                    sFadeSteps[i] = 0;
                }
                if (sFaded[0] == 0xFFFFFF && sFaded[1] == 0xFF) {
                    if (sPlaying == kNothing) {
                        sState = 4;
                    } else {
                        lbl_80585BFC = 1;
                    }
                } else {
                    lbl_80585BFC = 0;
                }
            }
        }
    } else {
        if (sQuiet) {
            if ((sQuiet -= 0x7A) < 0) {
                sQuiet = 0;
            }
        }
        if (sFadeInStep) {
            for (i = 0; i < kMusicTracks; i++) {
                if (sFades[i] <= sFadeInStep) {
                    sFades[i] = 0;
                } else {
                    sFades[i] -= sFadeInStep;
                }
                any |= sFades[i];
            }
            if (any == 0) {
                sFadeInStep = 0;
            }
        }
    }
    if (sDuckGoal != sDuck) {
        if (sDuck < sDuckGoal) {
            sDuck += sDuckStep;
            if (sDuck > sDuckGoal) {
                sDuck = sDuckGoal;
            }
        } else {
            sDuck -= sDuckStep;
            if (sDuck < sDuckGoal) {
                sDuck = sDuckGoal;
            }
        }
    }
    duck = sDuck > sDuckLeast ? sDuck : sDuckLeast;
    for (i = 0; i < kMusicTracks; i++) {
        share = kSilent;
        if (duck >= sQuiet && lbl_80581910[i] == 0) {
            less = duck;
        } else {
            less = sQuiet;
        }
        if (i == 1) {
            for (k = 0; k < 1; k++) {       /* a track has one voice (a guess) */
                if (sOther->mLevel > less) {
                    less = sOther->mLevel;
                    break;
                }
            }
        } else {
            for (k = 0; k < 1; k++) {
                if (sNow->mLevel > less) {
                    less = sNow->mLevel;
                    break;
                }
            }
        }
        if (less > share) {
            share = 0;
        } else {
            share -= less;
        }
        if (gSoundTracks[i].mVolume != gSoundTracks[i].mGoal) {
            gSoundTracks[i].mVolume += gSoundTracks[i].mStep;
            if (gSoundTracks[i].mStep >= 0) {
                if (gSoundTracks[i].mVolume > gSoundTracks[i].mGoal) {
                    gSoundTracks[i].mVolume = gSoundTracks[i].mGoal;
                    gSoundTracks[i].mStep = 0;
                }
            } else if ((s32)gSoundTracks[i].mVolume < (s32)gSoundTracks[i].mGoal) {
                gSoundTracks[i].mVolume = gSoundTracks[i].mGoal;
                gSoundTracks[i].mStep = 0;
            }
        }
        sVolumes[i] = share * gSoundTracks[i].mVolume / kLoudest;
    }
    level = sVolumes[0] * 100 / kSilent;
    level = fn_800520D8(sNow->mVolume * level / 100) / 2;
    if (level <= -452) {
        level = -904;
    }
    fn_800506B8(sNow->mVoice, level, 0);
    level = sVolumes[1] * 100 / kSilent;
    level = fn_800520D8(sOther->mVolume * level / 100) / 2;
    if (level <= -452) {
        level = -904;
    }
    fn_800506B8(sOther->mVoice, level, 0);
}

static void DriverInit(void) {
    for (lbl_8058593C = 0; lbl_8058593C < kSoundTracks; lbl_8058593C++) {
        lbl_80581F70 = &lbl_80581F74[lbl_8058593C];
        lbl_80581F70->mIsOn = 0;
        lbl_80581F70->x24_ = 0;
        lbl_80581F70->x20_ = 0;
        lbl_80581F70->x1c_ = 0;
    }
    lbl_80584AD4[0] = lbl_80584AD4[1] = 0;
    lbl_80584ACC[0] = lbl_80584ACC[1] = 0;
    sPlaying = 0;
    memset(gMusicWaiting, 0, sizeof(gMusicWaiting));
    gMusicRead = 0;
    lbl_80585D18 = 0;
    sPaused = 0;
    lbl_80581B20 = 0;
    lbl_80581B1C = 0;
    lbl_80581B1D = 0;
    lbl_80581B24 = 0;
    lbl_805817D4 = 0;
    sDuckGoal = 0;
    sDuck = 0;
    sDuckSaved = 0;
    sDuckStep = 0;
    lbl_805817C0 = 0;
    VoicesClear();
}

static void ChannelReset(s32 i) {
    lbl_80581910[i] = 0;
    lbl_80581860[i] = 0;
}

static void ChannelsStart(void) {
    s32 i;

    lbl_80585930[0] = 0;
    lbl_80585930[1] &= 0xFFFF00;
    for (i = 0; i < kMusicTracks; i++) {
        if (i == 0) {
            lbl_80581F74[i].mIsOn = 1;
            ChannelReset(i);
        } else if (i < 24) {
            lbl_80585930[0] |= 1 << i;
        } else {
            lbl_80585930[1] |= 1 << (i - 24);
        }
    }
    lbl_80584AD4[0] = 0;
    lbl_80584AD4[1] &= 0xFFFF00;
    lbl_80581B28 = 0;
}

s32 fn_7F39991C(void) {
    return sDuckSaved = sDuckGoal;
}

void fn_7F399934(void) {
    SoundCommandNow(sDuckSaved | 0xFF800001);
}

/* How fast a fade is, of kSilent for each frame. */
static s32 FadeStep(s32 command) {
    s32 step = 0;

    switch (command) {
    case 0x1FFFF0E:
    case 0x1FFFF2A:
        step = 0x5555;
        break;
    case 0x1FFFF06:
    case 0x1FFFF0A:
        step = 0x28F;
        break;
    case 0x1FFFF03:
    case 0x1FFFF07:
    case 0x1FFFF0B:
        step = 0x147;
        break;
    case 0x1FFFF04:
    case 0x1FFFF08:
    case 0x1FFFF0C:
        step = 0x6D;
        break;
    case 0x1FFFF05:
    case 0x1FFFF09:
    case 0x1FFFF0D:
        step = 0x41;
        break;
    }
    return step;
}

static void VoicesClear(void) {
    memset(sVoices, 0, sizeof(sVoices));
    sNow = &sVoices[0];
    sOther = &sVoices[1];
    sPending = 0;
}

static void VoicesSwap(void) {
    MusicVoice* now = sNow;

    sNow = sOther;
    sOther = now;
}

/* A voice fades out and is forgotten. */
static void VoiceEnd(MusicVoice* voice, s32 command, s32 step) {
    s32 frames = FadeFrames(command);

    fn_80051688(voice->mVoice, 6, 6, 0);
    fn_80051688(voice->mVoice, 2, (u8)frames, 0);
    voice->mOldVoice = voice->mVoice;
    voice->mVoice = 0;
    voice->mCommand = command;
    voice->mLastCommand = command;
    voice->mWay = 1;
    voice->mStep = step;
}

/* 0x1FFFF03 to 5 fade the music in, 6 to 9 out until it pauses, 0A to 0D until it ends, 26 to 29 are for the next music;
   0xFF000102 and 103 change over between the two pieces that play together. */
static void MusicCommand(s32 command) {
    s32 step = FadeStep(command);

    switch (command) {
    case 0x1FFFF03:
    case 0x1FFFF04:
    case 0x1FFFF05:
        fn_80051BB0(sNow->mVoice, 0, 0);
        sNow->mCommand = command;
        sNow->mWay = -1;
        sNow->mStep = step;
        break;
    case 0x1FFFF26:
    case 0x1FFFF27:
    case 0x1FFFF28:
    case 0x1FFFF29:
        sPending = command;
        break;
    case 0x1FFFF06:
    case 0x1FFFF07:
    case 0x1FFFF08:
    case 0x1FFFF09:
    case 0x1FFFF2A:
        fn_80051BB0(sNow->mVoice, 0, 0);
        sNow->mCommand = command;
        sNow->mWay = 1;
        sNow->mStep = step;
        break;
    case 0x1FFFF0A:
    case 0x1FFFF0B:
    case 0x1FFFF0C:
    case 0x1FFFF0D:
        fn_80051BB0(sNow->mVoice, 0, 0);
        VoiceEnd(sNow, command, step);
        if (IS_ONE_OF_PAIR(sNow)) {
            step = FadeStep(0x1FFFF0E);
            VoiceEnd(sOther, 0x1FFFF0E, step);
        }
        break;
    case 0xFF000102:
        if (sNow->mCode == 0x1000003) {
            VoicesSwap();
        }
        if (sNow->mCode == 0x1000002) {
            sNow->mCommand = command;
            sNow->mWay = -1;
            sNow->mStep = FadeStep(0x1FFFF0C);
            if (sOther->mCode == 0x1000003) {
                sOther->mCommand = command;
                sOther->mWay = 1;
                sOther->mStep = FadeStep(0x1FFFF0C);
            }
        }
        break;
    case 0xFF000103:
        if (sNow->mCode == 0x1000002) {
            VoicesSwap();
        }
        if (sNow->mCode == 0x1000003) {
            sNow->mCommand = command;
            sNow->mWay = -1;
            sNow->mStep = FadeStep(0x1FFFF0D);
            if (sOther->mCode == 0x1000002) {
                sOther->mCommand = command;
                sOther->mWay = 1;
                sOther->mStep = FadeStep(0x1FFFF0D);
            }
        }
        break;
    case 0xFF000101:
        break;
    }
}

static void VoicesFade(void) {
    s32 i;
    MusicVoice* voice;

    for (i = 0, voice = sVoices; i < 2; i++, voice++) {
        switch (voice->mWay) {
        case 0:
            break;
        case -1:
            voice->mLevel -= voice->mStep;
            if (voice->mLevel < 0) {
                voice->mLevel = 0;
                voice->mWay = 0;
                voice->mStep = 0;
            }
            break;
        case 1:
            voice->mLevel += voice->mStep;
            if (voice->mLevel >= kSilent) {
                voice->mLevel = kSilent;
                voice->mWay = 0;
                voice->mStep = 0;
                switch (voice->mCommand) {
                case 0x1FFFF06:
                case 0x1FFFF07:
                case 0x1FFFF08:
                case 0x1FFFF09:
                case 0x1FFFF2A:
                    fn_80051688(voice->mVoice, 3, 0, 0);
                    if (IS_ONE_OF_PAIR(voice)) {
                        MusicVoice* other = voice == sNow ? sOther : sNow;

                        if (IS_ONE_OF_PAIR(other)) {
                            fn_80051688(other->mVoice, 3, 0, 0);
                        }
                    }
                    break;
                }
            }
            break;
        }
    }
}

/* Groups: 5 is the music, 0x18 and 0x30 are left playing by the kinds 1 to 3. */
void fn_7F399F58(s32 frames, s32 kind) {
    u8 others[3] = {5, 0, 0};
    u8 group;

    switch (kind) {
    case 0:
        fn_80051548(NULL, 255, others, 1, 3, frames, 0, 7);
        break;
    case 1:
        others[1] = 0x30;
        fn_80051548(NULL, 255, others, 2, 2, frames, 0, 4);
        others[0] = 0x18;
        fn_80051548(NULL, 255, others, 1, 3, frames, 0, 1);
        group = 0x18;
        fn_80051548(&group, 1, NULL, 0, 8, 10, 60, 1);
        group = 0x30;
        fn_80051548(&group, 1, NULL, 0, 8, 10, 60, 4);
        break;
    case 2:
    case 3:
        others[1] = 0x18;
        others[2] = 0x30;
        fn_80051548(NULL, 255, others, 3, 3, frames, 0, 4);
        others[0] = 0x18;
        fn_80051548(NULL, 255, others, 1, 3, frames, 0, 1);
        break;
    }
}

void fn_7F39A0F4(s32 frames, s32 kind) {
    u8 others[3] = {5, 0, 0};
    u8 group;

    switch (kind) {
    case 0:
        fn_80051548(NULL, 255, others, 1, 5, frames, 0, 7);
        break;
    case 1:
        others[1] = 0x30;
        fn_80051548(NULL, 255, others, 2, 5, frames, 0, 4);
        others[0] = 0x18;
        fn_80051548(NULL, 255, others, 1, 5, frames, 0, 1);
        group = 0x18;
        fn_80051548(&group, 1, NULL, 0, 9, 5, 0, 1);
        group = 0x30;
        fn_80051548(&group, 1, NULL, 0, 9, 5, 0, 4);
        break;
    case 2:
    case 3:
        others[1] = 0x18;
        others[2] = 0x30;
        fn_80051548(NULL, 255, others, 3, 5, frames, 0, 4);
        others[0] = 0x18;
        fn_80051548(NULL, 255, others, 1, 5, frames, 0, 1);
        break;
    }
}

static void MusicStatus(void);

void MusicUpdate(void) {
    VoicesFade();
    MusicStep();
    MusicStatus();
}

/* Clears all of the driver's memory. */
void MusicClear(void) {
    memset(lbl_805817E0, 0, sizeof(lbl_805817E0));
    memset(&lbl_80581B18, 0, sizeof(lbl_80581B18));
    memset(&lbl_80585BFC, 0, sizeof(lbl_80585BFC));
    memset(sFaded, 0, sizeof(sFaded));
    memset(&lbl_80585D0C, 0, sizeof(lbl_80585D0C));
    memset(&lbl_80585B70, 0, sizeof(lbl_80585B70));
    memset(sVolumes, 0, sizeof(sVolumes));
    memset(&lbl_80585B60, 0, sizeof(lbl_80585B60));
    memset(&sPaused, 0, sizeof(sPaused));
    memset(&sState, 0, sizeof(sState));
    memset(&lbl_80585B68, 0, sizeof(lbl_80585B68));
    memset(lbl_80581860, 0, sizeof(lbl_80581860));
    memset(lbl_80581910, 0, sizeof(lbl_80581910));
    memset(&lbl_80581B28, 0, sizeof(lbl_80581B28));
    memset(&lbl_805819C8, 0, sizeof(lbl_805819C8));
    memset(&lbl_805819CC, 0, sizeof(lbl_805819CC));
    memset(&lbl_805819C0, 0, sizeof(lbl_805819C0));
    memset(&lbl_80585984, 0, sizeof(lbl_80585984));
    memset(lbl_805859B8, 0, sizeof(lbl_805859B8));
    memset(&gSpeechVolumeOn, 0, sizeof(gSpeechVolumeOn));
    memset(lbl_80585988, 0, sizeof(lbl_80585988));
    memset(&lbl_80581B24, 0, sizeof(lbl_80581B24));
    memset(&lbl_80585B10, 0, sizeof(lbl_80585B10));
    memset(&lbl_80585978, 0, sizeof(lbl_80585978));
    memset(&lbl_8058597C, 0, sizeof(lbl_8058597C));
    memset(&sQuiet, 0, sizeof(sQuiet));
    memset(&lbl_8058595C, 0, sizeof(lbl_8058595C));
    memset(&lbl_80585D1C, 0, sizeof(lbl_80585D1C));
    memset(&lbl_805819D0, 0, sizeof(lbl_805819D0));
    memset(&lbl_805819F4, 0, sizeof(lbl_805819F4));
    memset(sFadeSteps, 0, sizeof(sFadeSteps));
    memset(sFades, 0, sizeof(sFades));
    memset(&sFadeInWanted, 0, sizeof(sFadeInWanted));
    memset(&sFadeInStep, 0, sizeof(sFadeInStep));
    memset(&lbl_80585B64, 0, sizeof(lbl_80585B64));
    memset(&sDuckLeast, 0, sizeof(sDuckLeast));
    memset(&lbl_80581F50, 0, sizeof(lbl_80581F50));
    memset(lbl_805819F8, 0, sizeof(lbl_805819F8));
    memset(gSoundTracks, 0, sizeof(gSoundTracks));
    memset(lbl_80585A78, 0, sizeof(lbl_80585A78));
    memset(lbl_805859E8, 0, sizeof(lbl_805859E8));
    memset(&lbl_80581F70, 0, sizeof(lbl_80581F70));
    memset(lbl_80581F74, 0, sizeof(lbl_80581F74));
    memset(lbl_80584EE0, 0, sizeof(lbl_80584EE0));
    memset(gSoundSides, 0, sizeof(gSoundSides));
    memset(&lbl_80584EDC, 0, sizeof(lbl_80584EDC));
    memset(lbl_80584ADC, 0, sizeof(lbl_80584ADC));
    memset(&lbl_80585938, 0, sizeof(lbl_80585938));
    memset(&lbl_80581B1C, 0, sizeof(lbl_80581B1C));
    memset(&lbl_80581B1D, 0, sizeof(lbl_80581B1D));
    memset(&lbl_80585958, 0, sizeof(lbl_80585958));
    memset(&lbl_80581B20, 0, sizeof(lbl_80581B20));
    memset(&lbl_805819C4, 0, sizeof(lbl_805819C4));
    memset(&lbl_80585940, 0, sizeof(lbl_80585940));
    memset(lbl_80584AC4, 0, sizeof(lbl_80584AC4));
    memset(lbl_80584ACC, 0, sizeof(lbl_80584ACC));
    memset(lbl_80584AD4, 0, sizeof(lbl_80584AD4));
    memset(&lbl_80585950, 0, sizeof(lbl_80585950));
    memset(&lbl_8058594C, 0, sizeof(lbl_8058594C));
    memset(&lbl_80585948, 0, sizeof(lbl_80585948));
    memset(&lbl_80585944, 0, sizeof(lbl_80585944));
    memset(&lbl_8058593C, 0, sizeof(lbl_8058593C));
    memset(lbl_80581F58, 0, sizeof(lbl_80581F58));
    memset(lbl_80581F60, 0, sizeof(lbl_80581F60));
    memset(lbl_80581F68, 0, sizeof(lbl_80581F68));
    memset(&lbl_80585D18, 0, sizeof(lbl_80585D18));
    memset(&sPlaying, 0, sizeof(sPlaying));
    memset(lbl_80585930, 0, sizeof(lbl_80585930));
    memset(&lbl_80581F4C, 0, sizeof(lbl_80581F4C));
    memset(&lbl_80581F54, 0, sizeof(lbl_80581F54));
    memset(&lbl_80585B0C, 0, sizeof(lbl_80585B0C));
    memset(&lbl_80585B08, 0, sizeof(lbl_80585B08));
    memset(&lbl_80585954, 0, sizeof(lbl_80585954));
    memset(&lbl_80585974, 0, sizeof(lbl_80585974));
    memset(&lbl_8058596C, 0, sizeof(lbl_8058596C));
    memset(&lbl_80585960, 0, sizeof(lbl_80585960));
    memset(&lbl_80585970, 0, sizeof(lbl_80585970));
    memset(&lbl_80585968, 0, sizeof(lbl_80585968));
    memset(&lbl_80585964, 0, sizeof(lbl_80585964));
    memset(&gMusicWrite, 0, sizeof(gMusicWrite));
    memset(&gMusicRead, 0, sizeof(gMusicRead));
    memset(gMusicWaiting, 0, sizeof(gMusicWaiting));
}

void MusicInit(void) {
    s32 i;

    memset((void*)&sStatus, 0, sizeof(sStatus));
    DriverInit();
    lbl_80585970 = 0;
    for (i = 0; i < 12; i++) {
        lbl_80585A78[i].x8_ = 0;
    }
    for (i = 0; i < 16; i++) {
        gSoundTracks[i].mVolume = kLoudest;
        gSoundTracks[i].mGoal = kLoudest;
        gSoundTracks[i].mStep = 0;
        gSoundTracks[i].mPan = 0x20;
        gSoundTracks[i].x14_ = 0;
        gSoundTracks[i].x10_ = 0;
    }
    for (i = 16; i < 32; i++) {
        gSoundTracks[i].mVolume = 0;
        gSoundTracks[i].mGoal = 0;
        gSoundTracks[i].mStep = 0;
        gSoundTracks[i].mPan = 0x20;
        gSoundTracks[i].x14_ = 0;
        gSoundTracks[i].x10_ = 0;
    }
    gSoundSides[0].mVolume = gSoundSides[1].mVolume = 0x3F;
    gSoundSides[0].mPan = gSoundSides[1].mPan = 0x20;
}

static void MusicStatus(void) {
    u32 flags;
    s32 i;

    sStatus.x0_ = 0;
    flags = 0;
    if (sPaused) {
        flags |= 0x100000;
    }
    if (lbl_80585D2C[0]) {
        flags |= 0x80000;
    }
    if (lbl_80585D2C[1]) {
        flags |= 0x40000;
    }
    if (lbl_80585D28) {
        flags |= 0x20000;
    }
    if (lbl_80585D20) {
        flags |= 0x10000;
    }
    if (lbl_80585D24) {
        flags |= 0x8000;
    }
    if (sState == 3) {
        flags |= 0x4000;
    }
    if (lbl_80585D40[1]) {
        flags |= 0x2000;
    }
    if (lbl_80585D40[0]) {
        flags |= 0x1000;
    }
    if (lbl_80585D54[1] || lbl_80585D50) {
        flags |= 0x40;
    }
    if (lbl_80585D54[0]) {
        flags |= 0x20;
    }
    if (lbl_80585D60[1] || lbl_80585D5C) {
        flags |= 0x10;
    }
    if (lbl_80585D60[0]) {
        flags |= 8;
    }
    if (lbl_8058596C || lbl_805819CC) {
        flags |= 4;
    }
    if (lbl_80585B0C || lbl_805819CC) {
        flags |= 2;
    }
    if (lbl_80585D18 || lbl_805819CC) {
        flags |= 1;
    } else {
        for (i = 0; i < kMusicWaiting; i++) {
            if (gMusicWaiting[i] >= 0x1000001) {
                flags |= 1;
                break;
            }
        }
    }
    sStatus.mFlags = flags & 0x7FFFFFFF;
    sStatus.x8_ = lbl_80585D6C[0];
    if (lbl_80585D48[1]) {
        sStatus.xc_ = lbl_80585D6C[1];
        sStatus.mStreams[0] = lbl_80585D38[0];
        sStatus.mStreams[1] = lbl_80585D38[1];
    } else {
        sStatus.xc_ = lbl_80585D68;
        sStatus.mStreams[0] = lbl_80585D38[0];
        sStatus.mStreams[1] = lbl_80585D34;
    }
}

SoundTimes* fn_7F39AD00(void) {
    u8 on = OSDisableInterrupts();

    memcpy(&sStatusCopy, (void*)&sStatus, sizeof(sStatus));
    OSRestoreInterrupts(on);
    return &sStatusCopy;
}
