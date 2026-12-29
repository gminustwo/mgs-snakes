#ifndef GAME_SQUADRADIO_H
#define GAME_SQUADRADIO_H

#include "Engine/Math.h"

struct WatcherWork;                 /* Game/Watcher.h */

/* What the usual guards and their headquarters say over the radio, one after the other: Game/SquadMembers.c plays it, the script gives the
 * tables (7F172804). A line is a sound of the voice's and the number of a stream (StreamPlayVoice). Most names here are guesses.
 *
 * What fn_7F16D914 is asked for: the lowest 12 bits are the line's number, by guard with another 56 for each kind of voice; the highest
 * four how much it matters. */
enum {
    kRadioDuringAlarm = 0x2000,     /* also with 0x400 in the squad's options, if kRadioNotThen is there */
    kRadioNotThen = 0x4000,
    kRadioCutsAll = 0x8000,         /* SquadRadioStop is quick with it (a guess) */
    kRadioMore = 0x10000,           /* the second part of the table */
    kRadioByName = 0x20000,         /* the number is one of gRadioNamed */
    kRadioNoClick = 0x40000,        /* without the noise at the beginning, */
    kRadioByPlace = 0x1000,         /* the number is one of gRadioPlaces */
    kRadioAllClear = 0x100000,      /* one line only, gRadioClear */
    kRadioNoWatch = 0x200000,       /* it doesn't end with him (a guess) */
    kRadioOther = 0x400000,         /* one line only, gRadioOther */
    kRadioNoClickAfter = 0x800000,  /* it ends with the noise (a guess) */
    kRadioAnswer = 0x1000000,       /* one of gRadioAnswers */
    kRadioHeadquarters = 0x2000000, /* one of gRadioLines2 */
    kRadioFromHim = 0x4000000       /* it comes from where he is */
};

typedef struct RadioPlace {         /* option 'j' */
    s8 mZone;                       /* 0x0  a map's number */
    u8 x1_[3];
    s16 x4_, x6_;                   /* 0x4  two numbers more that it is found by */
    s32 mSound;                     /* 0x8  0 or less: the end */
    s32 mTime;                      /* 0xC  its length / 5 (a guess) */
} RadioPlace;
CHECK_SIZEOF(RadioPlace, 0x10);

typedef struct RadioNamed {         /* option 'f' */
    s16 x0_, x2_;                   /* 0x0  what it is found by */
    s32 mSound;                     /* 0x4  0 or less: the end */
    s32 mText;                      /* 0x8 */
} RadioNamed;
CHECK_SIZEOF(RadioNamed, 0xC);

typedef struct RadioAnswers {       /* option 'x' */
    s32 mCount;                     /* 0x0 */
    s32 mSounds[4];                 /* 0x4 */
} RadioAnswers;
CHECK_SIZEOF(RadioAnswers, 0x14);

extern RadioPlace gRadioPlaces[16];     /* 80571128 */
extern RadioNamed gRadioNamed[16];      /* 80571228 */
extern s32 gRadioTexts[512];            /* 805712E8  by line: the stream, 100: none, */
extern s32 gRadioSounds[512];           /* 80571AE8  and the sound; option 'v' */
extern s32 lbl_805722E8;                /* option 'y': the text that goes with the next one (a guess) */
extern s32 gRadioOther;                 /* 805722EC  a sound */
extern s32 gRadioClearText;             /* 805722F0 */
extern s32 gRadioClear;                 /* 805722F4  a sound */
extern s32 gRadioLines2[16];            /* 805722F8 */
extern RadioAnswers gRadioAnswers[16];  /* 80572338 */
extern s32 gCallLevel;                  /* 80572478  what fn_7F16E180 plays: how much it matters, */
extern s32 gCallVoice;                  /* 8057247C  and its voice */
extern s32 gRadioPlaceName;             /* 80572480  the number of the answer that names the place (a guess) */
extern s32 gRadioNextCount;             /* 80572484  what is said next, the last one first */
extern s32 gRadioNext[4];               /* 80572488 */
extern s32 gRadioTime;                  /* 80572498  frames, 0: nobody speaks */
extern s32 gRadioLevel;                 /* 8057249C */
extern s32 gRadioStream;                /* 805724A0 */
extern s32 gRadioText;                  /* 805724A4 */
extern u32 gRadioVoice;                 /* 805724A8 */
extern s32 gRadioFlags;                 /* 805724AC  of what is said now, */
extern struct WatcherWork* gRadioSpeaker;   /* 805724B0  and who says it, NULL: nobody in particular */
extern struct WatcherWork* gShoutBy;    /* 805724B4  who shouts, */
extern s32 gShout;                      /* 805724B8  what, */
extern s32 gShoutTime;                  /* 805724BC  and frames until somebody else may */

struct MapRoutes* fn_7F16CED4(s32 number);
s32 fn_7F16CDD0(const Vec4* at);        /* the number of the MapRoutes a point is in, -1: none that is open */
s32 fn_7F16D570(s32 a, s32 b, s32 voice, struct WatcherWork* work);     /* says one of gRadioNamed: 0xF0: it can't be now, -1: there is none */
void fn_7F16DDE0(void);                 /* nobody has said anything */
void fn_7F16DE54(void);                 /* a frame of it */
s32 fn_7F16E180(u16 line, u8 volume, const Vec4* at, u16 sound, s32 level);     /* says it; the voice, 0: another one matters more */

#endif
