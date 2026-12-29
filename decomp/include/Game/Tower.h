#ifndef GAME_TOWER_H
#define GAME_TOWER_H

#include "Game/Map.h"
#include "Game/Squad.h"
#include "Game/TowerGuard.h"

/* The squad of Game/TowerGuard.h: the same as Game/Ambush.h, but its state goes by where Snake is on his way up. */

typedef struct TowerSlot {
    s32 mTime;                      /* 0x0  until the next one comes */
    s32 mState;                     /* 0x4  kSlotEmpty ... */
    s32 mStep;                      /* 0x8 */
    TowerGuard* mGuard;             /* 0xC */
} TowerSlot;
CHECK_SIZEOF(TowerSlot, 0x10);

typedef struct Tower {
    s32 x00_;
    s32 x04_;
    s32 mCount;                     /* 0x008  of guards */
    s32 mFrames;                    /* 0x00C */
    s32 mStateTime;                 /* 0x010  frames since the first state */
    s32 mCalmTime;                  /* 0x014  counts down when the alarm is over */
    s32 mAlarm;                     /* 0x018  0 to 255, goes down by 4 a frame to the highest one of the guards */
    s32 mReturn;                    /* 0x01C  how the next guard comes; 0: calm, 1: alarm, 2: over */
    s32 x20_;
    s32 mSnakePlace;                /* 0x024  where they believe Snake: the place, */
    s32 mSnakeMap;                  /* 0x028  the map, */
    Vec4 mSnakeAt;                  /* 0x02C  and the point */
    s16 mZoneCount;                 /* 0x03C  where new guards come from: */
    s16 mZone;                      /* 0x03E  the number of the one to use now, */
    s16 mZones[4];                  /* 0x040  and the map's zones; option 'v', but then Snake's own */
    s32 mOrder[kSquadSlots];        /* 0x048  0, 1, 2 .. */
    s32 mMissing;                   /* 0x068  guards that died */
    Map* mMap;                      /* 0x06C */
    SquadTable mTable;              /* 0x070 */
    TowerSlot mSlots[kSquadSlots];  /* 0x094 */
    s32 mFlags;                     /* 0x114  for a frame; 1: a new guard may come */
    s32 x118_;
    s32 mCalmScript;                /* 0x11C  option 'e', these three: -1: none */
    s32 mStartScript;               /* 0x120  option 't': Snake comes in below */
    s32 mNoiseScript;               /* 0x124  option 'u': or makes a noise there */
    s32 mStatusBefore;              /* 0x128  GameStatus(0x80) */
} Tower;
CHECK_SIZEOF(Tower, 0x12C);
CHECK_OFFSETOF(Tower, mSlots, 0x94);

/* gTowerState: 0 below, 1 to 9 on the way up, 10 when he is there */
enum {
    kTowerStates = 16,
    kTowerTop = 10,
    kTowerEnds = 16,                /* the guards go, */
    kTowerOver = 17                 /* then the squad */
};

extern Tower gTower;                /* 80561AF0 */
extern SquadAlarm gTowerAlarm;      /* 80561C1C */
extern s32 gTowerState;             /* 80561C28 */
extern s32 lbl_80561AD0;            /* only cleared */
extern s32 gTowerCall;              /* 80561AD4  frames until one of them may talk again (a guess) */
extern s32 gTowerSeenMap;           /* 80561AD8  where Snake was last seen, */
extern Vec4 gTowerSeenAt;           /* 80561ADC */
extern s32 gTowerSeenPlace;         /* 80561AEC */

s32 TowerAdd(TowerGuard* guard);                    /* 7F0F6900  his number, -1: there is no room */
void TowerRemove(s32 number);                       /* 7F0F695C */
void TowerSetLeast(s32 alarm);                      /* 7F0F6980 */
void TowerTellPlace(void);                          /* 7F0F6990  where Snake was seen becomes mSnakeAt */
void* NewTower(s32 name, s32 maps);                 /* 7F0F76A4 */

#endif
