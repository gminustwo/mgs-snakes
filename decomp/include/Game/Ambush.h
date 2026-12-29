#ifndef GAME_AMBUSH_H
#define GAME_AMBUSH_H

#include "Game/Ambusher.h"
#include "Game/Map.h"
#include "Game/Squad.h"

/* The squad of Game/Ambusher.h: the same as Game/Squad.h with less in it. Its guards change places by a clock, and it is over when
   three of them are dead. */

typedef struct AmbushSlot {
    s32 mTime;                      /* 0x0  until the next one comes */
    s32 mState;                     /* 0x4  kSlotEmpty ... */
    s32 mStep;                      /* 0x8 */
    Ambusher* mGuard;               /* 0xC */
} AmbushSlot;
CHECK_SIZEOF(AmbushSlot, 0x10);

typedef struct Ambush {
    s32 x00_;
    s32 x04_;
    s32 mCount;                     /* 0x008  of guards */
    s32 mFrames;                    /* 0x00C */
    s32 mStateTime;                 /* 0x010  frames of gAmbushState */
    s32 mCalmTime;                  /* 0x014  counts down when the alarm is over */
    s32 mAlarm;                     /* 0x018  0 to 255, goes down by 4 a frame to the highest one of the guards */
    s32 mReturn;                    /* 0x01C  how the next guard comes, 0: at once, 1: when one is missing (a guess) */
    s32 x20_;
    s32 mSnakePlace;                /* 0x024  where they believe Snake: the place, */
    s32 mSnakeMap;                  /* 0x028  the map, */
    Angles mSnakeAt;                /* 0x02C  and the point */
    s16 mZoneCount;                 /* 0x034  where new guards come from: */
    s16 mZone;                      /* 0x036  the number of the one to use now, */
    s16 mZones[4];                  /* 0x038  and the map's zones; option 'v' */
    s32 mOrder[kSquadSlots];        /* 0x040  the guards' numbers, the nearest to Snake first */
    s32 mMissing;                   /* 0x060  guards that died */
    Map* mMap;                      /* 0x064 */
    SquadTable mTable;              /* 0x068  see AmbushTableFind */
    AmbushSlot mSlots[kSquadSlots]; /* 0x08C */
    s32 mFlags;                     /* 0x10C  for a frame; 1: a new guard may come */
    s32 x110_;
    u8 x114_[0x18];
    s32 mEndScript;                 /* 0x12C  option 'e', -1: none */
} Ambush;
CHECK_SIZEOF(Ambush, 0x130);
CHECK_OFFSETOF(Ambush, mSlots, 0x8C);

/* gAmbushState: 0 to 11 are the parts of the clock, each for some seconds */
enum {
    kAmbushStates = 12,
    kAmbushFails = 13,              /* a guess: 0 after three seconds */
    kAmbushOver = 15,               /* enough of them are dead */
    kAmbushEnds = 16
};

extern Ambush gAmbush;              /* 8056196C */
extern SquadAlarm gAmbushAlarm;     /* 80561A9C */
extern s32 gAmbushState;            /* 80561AA8 */

s32 AmbushAdd(Ambusher* guard);                     /* 7F0E025C  his number, -1: there is no room */
void AmbushRemove(s32 number);                      /* 7F0E02B8 */
void AmbushSetLeast(s32 alarm);                     /* 7F0E02DC */
void AmbushTellPlace(void);                         /* 7F0E02EC  where Snake was seen becomes mSnakeAt */
s32 AmbushTableFind(s32 key, s32 pair);             /* 7F0E032C  0: another key's, -1: not there */
void* NewAmbush(s32 name, s32 maps);                /* 7F0E1210 */

extern s32 gAmbushSeenMap;          /* 8056195C  where Snake was last seen, */
extern Angles gAmbushSeenAt;        /* 80561960 */
extern s32 gAmbushSeenPlace;        /* 80561968 */

#endif
