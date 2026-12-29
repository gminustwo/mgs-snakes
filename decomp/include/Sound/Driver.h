#ifndef SOUND_DRIVER_H
#define SOUND_DRIVER_H

#include "Types.h"

/* The part of the sound driver that plays the music, and what the sound commands (Sound/Commands.c) set in it. The meanings are read from
   the code of Sound/Commands.c and Sound/Music.c. */

/* one of the music's tracks; volumes are 0 to 0xFFFF */
typedef struct SoundTrack {
    s32 mStep;                      /* 0x00  added to mVolume until it is mGoal */
    u32 mVolume;                    /* 0x04 */
    u32 mGoal;                      /* 0x08 */
    s32 mPan;                       /* 0x0C  0x20: the middle */
    s32 x10_;                       /* 0x10  -0x800 to 0x7E0, set by command 0xF8 */
    s32 x14_;
} SoundTrack;
CHECK_SIZEOF(SoundTrack, 0x18);

/* two more volumes that commands 0xFBFE and 0xFBFF set; no one reads them in these two files */
typedef struct SoundSide {
    s32 mVolume;                    /* 0x0  0 to 0x3F */
    s32 x4_;
    s32 mPan;                       /* 0x8 */
    s32 xc_;
} SoundSide;
CHECK_SIZEOF(SoundSide, 0x10);

/* What the driver does, for the others. */
typedef struct SoundTimes {
    s32 x0_;
    u32 mFlags;                     /* 0x04  0x100000: paused, 0x4000: music plays */
    s32 x8_;
    s32 xc_;
    s32 mStreams[2];                /* 0x10 */
    s32 x18_[2];
} SoundTimes;
CHECK_SIZEOF(SoundTimes, 0x20);

#define kSoundTracks 44
#define kMusicTracks 32             /* the first ones belong to the music */
#define kMusicWaiting 16

extern SoundTrack gSoundTracks[kSoundTracks];       /* 80581B2C */
extern SoundSide gSoundSides[2];                    /* 805819D4 */
extern s32 gMusicWaiting[kMusicWaiting];            /* 80585B20  commands that wait for the driver, 0: none */
extern s32 gMusicWrite;                             /* 80585B1C  where the next one goes */
extern s32 gMusicRead;                              /* 80585B18 */
extern s32 gSpeechVolumeOn;                         /* 80585980  fn_7F397048 does nothing while it is 0 */
extern s32 lbl_805819D0;                            /* the tracks of the next music start silent */
extern u8 lbl_80581B1C;
extern u8 lbl_80581B1D;
extern s32 lbl_80581B28;
extern s32 lbl_80585978;
extern s32 lbl_8058597C;
extern s32 lbl_80585B10;                            /* set by the commands 0xFF000005 and 6 */

void MusicClear(void);                              /* 7F39A2B8  all of the driver's memory */
void MusicInit(void);                               /* 7F39A93C */
void MusicUpdate(void);                             /* 7F39A290  each frame */
SoundTimes* fn_7F39AD00(void);                      /* a copy of what the driver does */
s32 fn_7F39991C(void);                              /* remembers how much the music is turned down, and returns it */
void fn_7F399934(void);                             /* turns it down that much again */
void fn_7F399F58(s32 frames, s32 kind);             /* silences what plays, for the menus (a guess); kind 0: all */
void fn_7F39A0F4(s32 frames, s32 kind);             /* and brings it back */

#endif
