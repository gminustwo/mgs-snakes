#ifndef GAME_STORMSQUAD_H
#define GAME_STORMSQUAD_H

#include "Engine/Actor.h"
#include "Game/Watcher.h"
#include "Game/WatcherRaid.h"

/* The other kind of actor that has the parts of Game/Watcher.h (made at 7F3891xx, his files lie from 7F3754xx to 7F3959xx): guards who come
 * during the alarm and hunt Snake as one group. The actor of 7F3749E4 leads them. Most names are guesses. */

enum { kStormMembers = 16 };

/* What one of them has besides WatcherWork: work->mStorm. */
typedef struct StormMember {
    Vec4 mAt;                       /* 0x00  where he aims, or goes to */
    s32 mPlace;                     /* 0x10  the zone to go to, see Game/Ground.h; 0xFF: none (a guess) */
    s32 x14_;                       /* 0x14  another place */
    s32 x18_;                       /* 0x18  flags; 2, 4, 8, 0x10: the way he looks (a guess) */
    s32 x1c_;                       /* 0x1C  WatcherSquad.mPlace when he last knew it */
    s16 x20_;                       /* 0x20  the step of what he does, or how long it takes */
    s16 x22_;                       /* 0x22 */
    s32 x24_;                       /* 0x24  how far he walks to the one before him, or to Snake if he is the first */
    s32 mWalk;                      /* 0x28  how far he walks to Snake */
    s16 mFlags;                     /* 0x2C  2: option 'd', 0x20: option 'o' */
    s16 x2e_;                       /* 0x2E */
    u64 x30_;                       /* 0x30  WatcherActs.mFlags of the one before him */
    s8 x38_;                        /* 0x38  option 'e', his kind; 1, 2: with a shield, 2: and a lamp on it (Game/GuardShield.h), 3: with trait 0x10, 4: without a model */
    s8 mOrder;                      /* 0x39  0: the nearest to Snake */
    u16 x3a_;                       /* 0x3A */
    s16 x3c_;                       /* 0x3C  WatcherActs.mLife of the last frame */
    s8 x3e_;                        /* 0x3E  x308_ and x30c_ to go on with */
    s8 x3f_;                        /* 0x3F */
    s32 x40_;                       /* 0x40 */
    Vec4 x44_;                      /* 0x44  a place to go back to (a guess) */
    s32 x54_;                       /* 0x54 */
    u8 x58_[0x4];
    s32 x5c_;                       /* 0x5C  1: he lives and is drawn, 0: not (a guess; his lamp looks at it); it begins at -60 and counts up */
    u8 x60_[0x10];
} StormMember;
CHECK_SIZEOF(StormMember, 0x70);
CHECK_OFFSETOF(StormMember, mFlags, 0x2C);
CHECK_OFFSETOF(StormMember, mOrder, 0x39);
CHECK_OFFSETOF(StormMember, x5c_, 0x5C);

/* A box: while Snake is in it they take him for being at another place (option 'c'; a guess). */
typedef struct StormBox {
    Vec4 mMin;                      /* 0x00 */
    Vec4 mMax;                      /* 0x10 */
    Vec4 mMiddle;                   /* 0x20 */
    s32 mMap;                       /* 0x30  its bit */
} StormBox;
CHECK_SIZEOF(StormBox, 0x34);

/* What their leader keeps: work->mStormSquad. It lies in his actor from 0x28 on (Game/StormSquad.c). */
typedef struct StormSquad {
    Vec4 mMin;                      /* 0x000  the box around those who are near Snake and see him */
    Vec4 mMax;                      /* 0x010 */
    Vec4 x20_;                      /* 0x020  somewhere to look at; its middle (a guess) */
    WatcherTeam mTeam;              /* 0x030 */
    WatcherGroup mGroups[1];        /* 0x048 */
    WatcherRaid mRaids[1];          /* 0x174 */
    WatcherSquad* mSquad;           /* 0x1B4 */
    s32* mPlaces[1][kStormMembers]; /* 0x1B8  each one's Control.mPlace, NULL: there is none */
    s32 x1f8_;                      /* 0x1F8  how many have 8 or 0x10 in their mFlags */
    s32 mState;                     /* 0x1FC  1: the alarm, 2: they search, 0: neither */
    s32 x200_;                      /* 0x200 */
    u32 mFlags;                     /* 0x204 */
    s32 x208_;                      /* 0x208 */
    s32 x20c_;                      /* 0x20C */
    s32 x210_;                      /* 0x210 */
    u8 x214_;                       /* 0x214 */
    u8 x215_;                       /* 0x215  option 's' */
    u8 x216_[0x2];
    u8 x218_[1];                    /* 0x218  by group */
    u8 x219_;                       /* 0x219 */
    u8 x21a_;                       /* 0x21A */
    u8 x21b_;                       /* 0x21B */
    u8 x21c_;                       /* 0x21C */
    u8 x21d_;                       /* 0x21D */
    u8 x21e_;                       /* 0x21E */
    u32 x220_;                      /* 0x220  frames */
    u8 x224_;                       /* 0x224 */
    u8 x225_;                       /* 0x225 */
    u16 x226_;                      /* 0x226 */
    u32 x228_;                      /* 0x228  frames that Snake is at the same place */
    u32 x22c_;                      /* 0x22C  how near they come, or the like */
    s16 x230_;                      /* 0x230 */
    u16 x232_;                      /* 0x232  frames */
    s32 mSnakePlaceLast;            /* 0x234 */
    s32 x238_;                      /* 0x238  a place */
    s32 x23c_;                      /* 0x23C */
    u64 mSnakeStatus;               /* 0x240  of the last frame */
    s16 mBoxCount;                  /* 0x248 */
    s16 mBox;                       /* 0x24A  the one he is in */
    Vec4 mBoxAt;                    /* 0x24C  what they take for his place then, */
    Vec4 mBoxEnds[2];               /* 0x25C  the ends of a line there */
    s32 mBoxPlace;                  /* 0x27C  see Game/Ground.h, -1: he is in none */
    StormBox* mBoxes;               /* 0x280 */
    s32 x284_[1][kStormMembers];    /* 0x284  by WatcherWork.x132_ and mNumber; 0xFF: none */
    Control* x2c4_;                 /* 0x2C4 */
    s32 x2c8_;                      /* 0x2C8  a member's number */
    s32 mSound;                     /* 0x2CC  what one of them said last, */
    s32 mSoundWait;                 /* 0x2D0  frames until the next one speaks, */
    s32 mSoundPlace;                /* 0x2D4  and where Snake was then */
    s32 mSnakePlace;                /* 0x2D8  see Game/Ground.h: where they go for him */
} StormSquad;
CHECK_OFFSETOF(StormSquad, mSquad, 0x1B4);
CHECK_OFFSETOF(StormSquad, mFlags, 0x204);
CHECK_OFFSETOF(StormSquad, x22c_, 0x22C);
CHECK_OFFSETOF(StormSquad, mBoxPlace, 0x27C);
CHECK_OFFSETOF(StormSquad, mSnakePlace, 0x2D8);
CHECK_SIZEOF(StormSquad, 0x2E0);

#endif
