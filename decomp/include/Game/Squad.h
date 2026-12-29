#ifndef GAME_SQUAD_H
#define GAME_SQUAD_H

#include "Game/Genome.h"
#include "Game/Map.h"

/* The guards of Game/Genome.h that come one after the other until enough of them are dead, and what they know together. */

enum { kSquadSlots = 8 };

enum {                              /* SquadSlot.mState */
    kSlotEmpty = 0,
    kSlotOut = 1,                   /* he is dead; another one may come */
    kSlotLives = 2
};

typedef struct SquadSlot {
    s32 mTime;                      /* 0x0  until the next one comes */
    s32 mState;                     /* 0x4 */
    s32 mStep;                      /* 0x8 */
    Genome* mGuard;                 /* 0xC */
} SquadSlot;
CHECK_SIZEOF(SquadSlot, 0x10);

typedef struct SquadPair {
    u16 mKey;
    u16 mValue;
} SquadPair;

typedef struct SquadTable {
    u16 mKey;                       /* 0x0 */
    u16 mCount;                     /* 0x2 */
    SquadPair mPairs[8];            /* 0x4 */
} SquadTable;
CHECK_SIZEOF(SquadTable, 0x24);

typedef struct Squad {
    s32 x00_;
    s32 x04_;
    s32 mCount;                     /* 0x008  of guards */
    s32 mFrames;                    /* 0x00C  goes up by two a frame */
    s32 mStateTime;                 /* 0x010  frames of gSquadState */
    s32 mCalmTime;                  /* 0x014  counts down when the alarm is over */
    s32 mAlarm;                     /* 0x018  0 to 255, goes down by 4 a frame to the highest one of the guards */
    s32 mAlarmStep;                 /* 0x01C  0: calm, 1: alarm, 2: over */
    s32 mNoise;                     /* 0x020  of the last frame */
    s32 x24_;
    s32 mSnakePlace;                /* 0x028  where they believe Snake: the place, */
    s32 mSnakeMap;                  /* 0x02C  the map, */
    Angles mSnakeAt;                /* 0x030  and the point */
    s16 mZoneCount;                 /* 0x038  where new guards come from: */
    s16 mZone;                      /* 0x03A  the number of the one to use now, */
    s16 mZones[4];                  /* 0x03C  and the map's zones; option 'v' */
    s32 mOrder[kSquadSlots];        /* 0x044  0, 1, 2 .. */
    s32 mMissing;                   /* 0x064  guards that died */
    Map* mMap;                      /* 0x068 */
    SquadTable mTable;              /* 0x06C  see SquadTableFind */
    SquadSlot mSlots[kSquadSlots];  /* 0x090 */
    s32 mFlags;                     /* 0x110  for a frame; 1: a new guard may come */
    s16 x114_;
    s16 mAlarmWait;                 /* 0x116  counts down */
    s16 mDead;                      /* 0x118  guards that were killed (a guess) */
    u8 x11a_[0x1A];
    s16 mAlarmStart;                /* 0x134  1: raise the alarm, 2: it was raised */
    u8 x136_[0xA];
    s32 mEndScript;                 /* 0x140  option 'e', -1: none */
    s32 mScripts[kSquadSlots];      /* 0x144  option 'a', the first is called with the alarm; -1: none */
} Squad;
CHECK_SIZEOF(Squad, 0x164);
CHECK_OFFSETOF(Squad, mSlots, 0x90);
CHECK_OFFSETOF(Squad, mAlarmStart, 0x134);

typedef struct SquadAlarm {
    s32 mStep;                      /* 0x0  Squad.mAlarmStep */
    s32 mLeast;                     /* 0x4  Squad.mAlarm is that high at least */
    s32 x8_;
} SquadAlarm;

extern Squad gSquad;                /* 805592DC */
extern SquadAlarm gSquadAlarm;      /* 80559440 */
extern s32 gSquadState;             /* 8055944C  0 to 16, by where Snake is and how many of them are dead */
extern s32 gSquadCall;              /* 805592C8  frames until one of them may talk again (a guess) */
extern s32 gSnakeSeenMap;           /* 805592CC  where Snake was last seen, */
extern Angles gSnakeSeenAt;         /* 805592D0 */
extern s32 gSnakeSeenPlace;         /* 805592D8 */

s32 SquadAdd(Genome* guard);                        /* 7F0A0274  his number, -1: there is no room */
void SquadRemove(s32 number);                       /* 7F0A02D0 */
void SquadSetLeast(s32 alarm);                      /* 7F0A02F4 */
void SquadTellPlace(void);                          /* 7F0A0304  gSnakeSeenAt becomes mSnakeAt */
s32 SquadTableFind(s32 key, s32 pair);              /* 7F0A0344  0: another key's, -1: not there */
s32 SquadIsAlarmed(void);                           /* 7F0A03A4  mAlarmWait > 0 */
void SquadGuardDied(void);                          /* 7F0A03C0 */
void SquadRaiseAlarm(void);                         /* 7F0A03E0 */
void* NewSquad(s32 name, s32 maps);                 /* 7F0A1924 */

#endif
