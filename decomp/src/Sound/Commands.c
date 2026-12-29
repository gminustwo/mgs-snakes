#include "Engine/Script.h"
#include "Game/SoundPlace.h"
#include "Game/SquadRadio.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"
#include "Sound/Driver.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* The commands that the game gives to the sound driver, and those of the scripts. A command's top byte says what it does; 0 plays a sound. */

/* a sound that another one takes the place of */
typedef struct SoundSwap {
    u16 mFrom, mTo;
} SoundSwap;

#define kSwaps 4
#define kNoBank -1

/* a volume of 0 to 0x3F as one of 0 to 0xFFFF */
#define TRACK_VOLUME(v) (((v) << 10) + ((v) << 4) + ((v) >> 2))


static SoundSwap sSwaps[kSwaps];            /* 80581730 */
static s32 sSwapCount;                      /* 80581740 */
static s32 lbl_80581744;                    /* set by a script, -1: not */
static u16 lbl_80581748;                    /* set by the scenes' player; no one reads it */
static s32 sSpeechVolume;                   /* 8058174C  percent */
static s32 sMainBank;                       /* 80581750 */
static s32 sStageBank;                      /* 80581754 */
static s32 sOnlySound;                      /* 80581758  not 0: only this one is played. No one sets it */
static s32 sOnlyNumber;                     /* 8058175C  the same by the library's number */
static s32 lbl_80581760;                    /* set by the commands 0xFF000000 and 1; no one reads it */

void fn_7F396E64(void) {
    sStageBank = kNoBank;
    sMainBank = kNoBank;
    fn_7F39702C(0);
    while (fn_8004F500() != kNoBank) {
    }
    sOnlyNumber = 0;
    sOnlySound = 0;
    lbl_80581748 = 0;
    lbl_80581744 = -1;
    sSwapCount = 0;
    memset(sSwaps, 0, sizeof(sSwaps));
}

/* The stage's bank, on top of the main one. */
void fn_7F396F08(s32 bank) {
    bank &= 0xFFFFFF;
    if (sStageBank != bank) {
        if (sStageBank != kNoBank) {
            sStageBank = kNoBank;
            fn_8004F500();
        }
        fn_8004F318(bank, 0);
        sStageBank = bank;
    }
    lbl_80581744 = -1;
    sSwapCount = 0;
}

void fn_7F396F84(s32 bank) {
    bank &= 0xFFFFFF;
    if (sMainBank != bank) {
        s32 stage = sStageBank;

        if (stage != kNoBank) {
            sStageBank = kNoBank;
            fn_8004F500();
        }
        if (sMainBank != kNoBank) {
            sMainBank = kNoBank;
            fn_8004F500();
        }
        fn_8004F318(bank, 0);
        sMainBank = bank;
        if (stage != kNoBank) {
            fn_7F396F08(stage);
        }
    }
}

s32 fn_7F39701C(void) {
    return sSpeechVolume;
}

void fn_7F39702C(s32 percent) {
    if (percent <= 100 && percent >= 0) {
        sSpeechVolume = percent;
    }
}

void fn_7F397048(s32 playing, s32 other, u8 level, s32 percent) {
    s32 volume;

    if (gSpeechVolumeOn && level) {
        volume = fn_7F39701C();
        if (percent != -1) {
            volume = percent;
        }
        if (volume != 0) {
            volume = fn_80052050(volume * level / 100);
            if (playing != 0u) {
                fn_80051168(playing, volume);
            }
            if (other != 0u) {
                fn_80051168(other, volume);
            }
        }
    }
}

/* Plays a sound. code: its volume and its number. kind: 0 for the usual one. */
s32 SoundStart(s32 code, const Vec4* at, s32 kind, s32 flags) {
    u8 volume = (code >> 18) & 0x3F;
    s32 voice = 0;
    s32 other = 0;
    u16 sound = fn_7F398194(code);
    u16 line, number;
    s32 priority;
    u16 pair;               /* the second half of a sound in stereo */
    u8 percent, level;

    if (sound) {
        line = fn_7F3981E8(sound, &priority);
        if (line) {
            fn_7F16E180(line, SoundVolumePercent(volume, 100), at, sound, priority);
        } else {
            number = fn_8004F994(sound, 0, &percent, &pair, &level);
            if (sOnlyNumber == 0 || number == sOnlyNumber) {
                if (sOnlySound == 0 || sound == sOnlySound) {
                    if (number) {
                        volume = SoundVolumePercent(volume, percent);
                        if (pair) {
                            voice = fn_80050098(number, volume, 4.712389f, 0.0f, (u8)kind ? (u8)kind : 13, 0, flags);
                            other = fn_80050098(pair, volume, 1.5707964f, 0.0f, (u8)kind ? (u8)kind : 14, 0, flags);
                            fn_80051688(other, 11, sound, 0);
                        } else {
                            voice = fn_80050158(number, volume, at, (u8)kind ? (u8)kind : 12, 0, flags);
                        }
                        fn_7F397048(voice, other, level, -1);
                    }
                }
            }
        }
    }
    return voice;
}

void fn_7F3972D4(f32 view[3][4], const struct Camera* camera) {
    fn_800510B4(view, camera);
}

/* A command for the music waits until the driver's next turn; it is lost if too many wait. */
static void MusicSend(s32 code) {
    u8 on = OSDisableInterrupts();

    if (gMusicWaiting[gMusicWrite] == 0) {
        gMusicWaiting[gMusicWrite] = code;
        gMusicWrite = (gMusicWrite + 1) & (kMusicWaiting - 1);
    }
    OSRestoreInterrupts(on);
}

s32 SoundCommand(s32 code, const Vec4* at) {
    s32 track, pan, volume, time, count;

    if (code == 0xFF000000) {
        lbl_80581760 = 1;
    } else if (code == 0xFF000001) {
        lbl_80581760 = 0;
    } else if (code == 0xFF000002) {
    } else if ((code & 0xFF000000) == 0) {
        if (code & 0x1FFFF) {
            SoundStart(code, at, 0, 0);
        }
    } else if ((code & 0xFF000000) == 0x01000000) {
        MusicSend(code);
    } else if ((code & 0xFF000000) == 0x02000000) {
        fn_7F396F08(code & 0xFFFFFF);
    } else if ((code & 0xE0000000) == 0x80000000) {
    } else if ((code & 0xFF000000) == 0xF0000000) {
    } else if ((code & 0xFF000000) == 0xF1000000) {
    } else if ((code & 0xFF000000) == 0xF2000000) {
    } else if ((code & 0xFF000000) == 0xF3000000) {
    } else if ((code & 0xFF000000) == 0xF4000000) {
    } else if ((code & 0xFF000000) == 0xF5000000) {
    } else if ((code & 0xFF000000) == 0xF6000000) {
        if (code & 0x1FFFF) {
            SoundStart(code, at, 0, 0x800);
        }
    } else if ((code & 0xFF000000) == 0xF8000000) {
        track = (code >> 19) & 0x1F;
        gSoundTracks[track].x10_ = ((code & 0x7F000) - 0x40000) >> 7;
        gSoundTracks[track].mPan = (code >> 6) & 0x3F;
        gSoundTracks[track].mGoal = TRACK_VOLUME(code & 0x3F);
        gSoundTracks[track].mVolume = gSoundTracks[track].mGoal;
        gSoundTracks[track].mStep = 0;
    } else if ((code & 0xFF000000) == 0xF9000000) {
        fn_7F39702C(code & 0xFFFFFF);
    } else if ((code & 0xFF000000) == 0xFA000000) {
        switch (code & 0xF00) {
        case 0:
            lbl_80581B1D = code;
            break;
        case 0x100:
            lbl_80581B1C = code;
            break;
        }
    } else if ((code & 0xFF000000) == 0xFB000000) {
        if (code <= 0xFB1F3F3F) {
            track = (code >> 16) & 0x1F;
            pan = (code >> 8) & 0x3F;
            volume = TRACK_VOLUME(code & 0x3F);
            gSoundTracks[track].mPan = pan;
            gSoundTracks[track].mGoal = volume;
            gSoundTracks[track].mVolume = gSoundTracks[track].mGoal;
            gSoundTracks[track].mStep = 0;
        } else if ((code & 0xFF0000) == 0xFE0000u || (code & 0xFF0000) == 0xFF0000u) {
            track = (code >> 16) & 1;
            gSoundSides[track].mVolume = code & 0x3F;
            gSoundSides[track].mPan = (code >> 8) & 0x3F;
        }
    } else if (code >= 0xFC000000 && code <= 0xFC1F3FFF) {
        track = (code >> 16) & 0x1F;
        gSoundTracks[track].mPan = (code >> 8) & 0x3F;
    } else if (code >= 0xFD000000 && code <= 0xFD1F3FFF) {
        track = (code >> 16) & 0x1F;
        volume = ((code & 0x3F00) << 2) + ((code & 0x3F00) >> 4) + ((code & 0x3F00) >> 10);     /* as TRACK_VOLUME */
        gSoundTracks[track].mGoal = volume;
        if (gSoundTracks[track].mGoal == gSoundTracks[track].mVolume) {
            gSoundTracks[track].mStep = 0;
        } else {
            time = code & 0xFF;
            if (time) {
                gSoundTracks[track].mStep = (s32)(gSoundTracks[track].mGoal - gSoundTracks[track].mVolume) / (time * 10);
                if (gSoundTracks[track].mStep == 0) {
                    gSoundTracks[track].mStep = 1;
                }
            } else {
                gSoundTracks[track].mVolume = gSoundTracks[track].mGoal;
                gSoundTracks[track].mStep = 0;
            }
        }
    } else if ((code & 0xFF000000) == 0xFE000000) {
    } else if ((code & 0xF0000000) == 0xC0000000) {
        fn_7F396F84(code & 0xFFFFFF);
    } else if ((code & 0xFFF00000) == 0xFF800000) {
        switch (code & 0x7F0000) {
        case 0:
            MusicSend(code);
            break;
        }
    }

    switch (code) {
    case 0xFF000005:
        lbl_80585B10 = 1;
        break;
    case 0xFF000006:
        lbl_80585B10 = 0;
        break;
    case 0xFF000007:
        gSpeechVolumeOn = 1;
        break;
    case 0xFF000008:
        gSpeechVolumeOn = 0;
        break;
    case 0xFF000010:            /* commands that do nothing here; which ones there are is a guess */
    case 0xFF000011:
        break;
    case 0xFF000015:
        break;
    case 0xFF000014:
        lbl_805819D0 = 1;
        break;
    case 0xFF0000FD:
        count = fn_800516D4(0x7DA, 0x7DA, 12, 0, 0, 1);
        lbl_80585978 = 1;
        if (count) {
            fn_800518D4(-1, 24, 1, 1);
        }
        fn_80051828(2, 5, 3);
        if (count) {
            fn_800518D4(-1, 24, 1, 2);
        }
        break;
    case 0xFF0000FE:
        lbl_8058597C = 1;
        fn_80051828(2, 5, 3);
        break;
    case 0xFF0000FF:
        MusicSend(code);
        break;
    case 0xFF000100:
        lbl_80581B28 = 1;
        break;
    case 0xFF000101:
        MusicSend(code);
        break;
    case 0xFF000102:
        MusicSend(code);
        break;
    case 0xFF000103:
        MusicSend(code);
        break;
    case 0xFF000104:
        MusicSend(code);
        break;
    case 0xFF000105:
        MusicSend(code);
        break;
    case 0xFF000106:
        MusicSend(code);
        break;
    case 0xFF000107:
        MusicSend(code);
        break;
    case 0xFF000108:
        MusicSend(code);
        break;
    case 0xFFFFFFEC:
    case 0xFFFFFFED:
        break;
    case 0xFFFFFFFD:
        break;
    case 0xFFFFFFFF:
        break;
    }
    return 0;
}

/* Plays a sound: s its number, v its volume in percent, p a place. Its result is the voice. */
s32 fn_7F397978(char* at) {
    u16 sound;
    u8 volume, kind;
    s32 flags;
    s32 voice = 0;
    Vec4* place = NULL;
    Vec4 position;

    flags = 0;
    sound = ScriptNumber('s', 0);
    volume = ScriptNumber('v', 0);
    kind = ScriptNumber('g', 8);
    if (ScriptFind('u')) {
        flags |= 0x40000;
    }
    if (ScriptFind('p')) {
        position.x = ScriptNextNumber();
        position.y = ScriptNextNumber();
        position.z = ScriptNextNumber();
        place = &position;
    }
    if (sound) {
        voice = fn_800501FC(sound, volume, place, 0, 0, 0, kind, 0, flags, 0);
    }
    return voice;
}

/* Stops a voice (h), all of a group (g), all that play a sound by the library's number (N) or by the game's (s). f: in so many frames. */
s32 fn_7F397AB8(char* at) {
    s32 frames;
    u16 sound, number;
    u8 group;
    u32 voice;

    frames = ScriptNumber('f', 0);
    sound = ScriptNumber('s', 0);
    number = ScriptNumber('N', 0);
    group = ScriptNumber('g', 0);
    voice = ScriptNumber('h', 0);
    if (voice) {
        fn_80050B54(voice, (u8)frames);
    } else if (group) {
        fn_80051548(&group, 1, 0, 0, 2, frames, 0, 7);
    } else if (number) {
        fn_800516D4(number, number, 2, frames, 0, 3);
    } else if (sound) {
        fn_80051784(sound, 2, frames, 0, 4);
    }
    return 0;
}

/* Whether a voice or a sound plays. */
s32 fn_7F397BC0(char* at) {
    u16 number = 0;
    u16 sound, code;
    s32 voice;

    sound = ScriptNumber('s', 0);
    code = ScriptNumber('g', 0);
    voice = ScriptNumber('h', 0);
    if (code) {
        number = fn_8004F994(code, 0, NULL, NULL, NULL);
    }
    return fn_80051BB0(voice, number, sound);
}

/* Changes the volume (v, in percent) of a voice (h), a group (I), a number (g) or a sound (s) within f frames; O: another value. */
s32 fn_7F397C4C(char* at) {
    u8 volume;
    s32 frames;
    u16 sound, number;
    u8 group;
    s32 other;
    u32 voice;

    volume = ScriptNumber('v', 100);
    frames = ScriptNumber('f', 0);
    sound = ScriptNumber('s', 0);
    number = ScriptNumber('g', 0);
    group = ScriptNumber('I', 0);
    other = ScriptNumber('O', -1);
    voice = ScriptNumber('h', 0);
    if (voice) {
        s32 level = fn_80052050(volume);

        fn_800506B8(voice, level, frames);
        if (other > -1) {
            fn_80051130(voice, other);
        }
    } else if (group) {
        fn_80051548(&group, 1, 0, 0, 8, frames, volume, 7);
        if (other > -1) {
            fn_80051548(&group, 1, 0, 0, 10, other, 0, 7);
        }
    } else if (number) {
        fn_800516D4(number, number, 8, frames, volume, 3);
        if (other > -1) {
            fn_800516D4(number, number, 10, other, 0, 3);
        }
    } else if (sound) {
        fn_80051784(sound, 8, frames, volume, 4);
        if (other > -1) {
            fn_80051784(sound, 10, other, 0, 4);
        }
    }
    return 0;
}

/* The same choice of voices, for any action (a) of the library. */
s32 fn_7F397E10(char* at) {
    u8 volume;
    u16 sound, number;
    u8 group;
    u32 voice;
    s32 frames, action;

    volume = ScriptNumber('v', 100);
    sound = ScriptNumber('s', 0);
    number = ScriptNumber('g', 0);
    group = ScriptNumber('I', 0);
    voice = ScriptNumber('h', 0);
    frames = ScriptNumber('f', 0);
    action = ScriptNumber('a', 0);
    if (action) {
        if (voice) {
            fn_80052050(volume);
            fn_80051688(voice, action, frames, volume);
        } else if (group) {
            fn_80051548(&group, 1, 0, 0, action, frames, volume, 7);
        } else if (number) {
            fn_800516D4(number, number, action, frames, volume, 3);
        } else if (sound) {
            fn_80051784(sound, action, frames, volume, 4);
        }
    }
    return 0;
}

/* One of the numbers of a list (l), by chance. */
s32 fn_7F397F58(char* at) {
    s32 result = -1;
    s32 list[256];
    s32 count;

    if (ScriptFind('l')) {
        for (count = 0; count < 255; count++) {
            if (ScriptMore() == NULL) {
                break;
            }
            list[count] = ScriptNextNumber();
        }
        if (count) {
            result = list[rand() % count];
        }
    }
    return result;
}

void fn_7F397FE8(s32 r3) {
    lbl_80581748 = r3;
}

s32 fn_7F397FF4(char* at) {
    s32 sound = ScriptNumber('g', 0);
    s32 value = ScriptNumber('i', 0);
    u8 level = value;
    u16 pair;

    if (sound && value && value == level) {
        u16 number = fn_8004F994(sound, 0, NULL, &pair, NULL);

        fn_80051784(number, 6, level, 0, 3);
        if (pair) {
            fn_80051784(pair, 6, level, 0, 3);
        }
    }
    return 0;
}

s32 fn_7F3980A8(char* at) {
    lbl_80581744 = ScriptNumber('m', -1);
    return 0;
}

s32 fn_7F3980DC(void) {
    return lbl_80581744;
}

/* Which sounds are played for others: a list (l) of pairs, r: none. Unlike the other commands it has no result. */
void fn_7F3980EC(char* at) {
    s32 i;

    sSwapCount = 0;
    if (ScriptFind('r') == NULL && ScriptFind('l') != NULL) {
        for (i = 0; i < kSwaps; i++) {
            if (!ScriptMore()) {
                break;
            }
            sSwaps[i].mFrom = ScriptNextNumber();
            sSwaps[i].mTo = ScriptNextNumber();
            sSwapCount++;
        }
    }
}

u16 fn_7F398194(u16 sound) {
    s32 i;

    if (sSwapCount) {
        for (i = 0; i < sSwapCount; i++) {
            if (sound == sSwaps[i].mFrom) {
                return sSwaps[i].mTo;
            }
        }
    }
    return sound;
}

/* The line of speech (its number in the lists of the guards' speech, a guess) that is said for a sound, 0: it is no speech. */
u16 fn_7F3981E8(u16 sound, s32* priority) {
    u16 line = 0;
    s32 level = 3;

    switch (sound) {
    case 0x108:
        line = 3209;
        level = 2;
        break;
    case 0x109:
        line = 3344;
        level = 2;
        break;
    case 0x10A:
        line = 3476;
        level = 2;
        break;
    case 0x10B:
        line = 3606;
        level = 2;
        break;
    case 0x11C:
        line = 3218;
        level = 1;
        break;
    case 0x11D:
        line = 3353;
        level = 1;
        break;
    case 0x11E:
        line = 3485;
        level = 1;
        break;
    case 0x11F:
        line = 3615;
        level = 1;
        break;
    case 0x120:
        line = 3214;
        level = 2;
        break;
    case 0x121:
        line = 3349;
        level = 2;
        break;
    case 0x122:
        line = 3481;
        level = 2;
        break;
    case 0x123:
        line = 3611;
        level = 2;
        break;
    case 0x12C:
        line = 3285;
        break;
    case 0x12D:
        line = 3418;
        break;
    case 0x12E:
        line = 3550;
        break;
    case 0x12F:
        line = 3681;
        break;
    case 0x134:
        line = 3170;
        break;
    case 0x135:
        line = 3303;
        break;
    case 0x136:
        line = 3437;
        break;
    case 0x137:
        line = 3568;
        break;
    case 0x138:
        line = 3171;
        break;
    case 0x139:
        line = 3304;
        break;
    case 0x13A:
        line = 3438;
        break;
    case 0x13B:
        line = 3569;
        break;
    case 0x13C:
        line = 3172;
        break;
    case 0x13D:
        line = 3305;
        break;
    case 0x13E:
        line = 3439;
        break;
    case 0x13F:
        line = 3570;
        break;
    case 0x154:
        line = 3221;
        break;
    case 0x155:
        line = 3356;
        break;
    case 0x156:
        line = 3488;
        break;
    case 0x157:
        line = 3618;
        break;
    case 0x158:
        line = 3225;
        break;
    case 0x159:
        line = 3360;
        break;
    case 0x15A:
        line = 3492;
        break;
    case 0x15B:
        line = 3622;
        break;
    case 0x61D: {
        s32 list[18] = {0x192, 0x193, 0x194, 0x195, 0x196, 0x197, 0x198, 0x199, 0x19A,
                        0x19B, 0x19C, 0x19D, 0x19E, 0x19F, 0x1A0, 0x1A1, 0x1A2, 0x1A3};

        line = fn_800511E8(18, list);
        break;
    }
    case 0x866: {
        s32 list[5] = {0x1F4, 0x1F5, 0x1F6, 0x1F7, 0x1F8};

        line = fn_800511E8(5, list);
        level = 5;
        break;
    }
    case 0x867: {
        s32 list[3] = {0x1F9, 0x1FA, 0x1FB};

        line = fn_800511E8(3, list);
        level = 5;
        break;
    }
    }
    if (priority) {
        *priority = level;
    }
    return line;
}
