#ifndef GAME_EVENTTRAP_H
#define GAME_EVENTTRAP_H

#include "types.h"

/* What the script wants to happen when somebody does something somewhere. */

enum {                              /* EventTrap.mOptions */
    kTrapOnce = 1,                  /* "c" */
    kTrapCalls = 2,                 /* "p": a function of the script, else a block */
    kTrapOption4 = 4,               /* "I" */
    kTrapOption8 = 8                /* "A" */
};

enum {                              /* EventTrap.mConditions */
    kTrapDirection = 1,             /* "d" */
    kTrapStance = 2,                /* "s" */
    kTrapButton = 4,                /* "b", "k" */
    kTrapItem = 8,                  /* "i" */
    kTrapWeapon = 0x10,             /* "w" */
    kTrapLength = 0x20,             /* "L" */
    kTrapA = 0x1000                 /* "a" */
};

typedef struct EventTrap {
    u32 mName;                      /* 0x00  who, hash of the name */
    u32 mEvent;                     /* 0x04  what: 0x3F any (a guess) */
    u32 mMessage;                   /* 0x08  "m" */
    u32 mMap;                       /* 0x0C */
    u16 mOptions;                   /* 0x10 */
    u16 mConditions;                /* 0x12 */
    s16 mDelay;                     /* 0x14  "d" once more: frames (a guess) */
    s16 x16_;                       /* 0x16 */
    void* mCode;                    /* 0x18  a block of the script, or the hash of a function's name */
    s16 mDirections;                /* 0x1C  how many */
    s16 mDirection[4];              /* 0x1E */
    s16 mRange[3];                  /* 0x26 */
    u16 mHold;                      /* 0x2C  "H": the pad's number */
    u16 mLength;                    /* 0x2E  "L": GameState.x13e_ */
    s8 mButtons[4];                 /* 0x30  how many, then that many places in gButtonBits */
    s8 mStances[4];                 /* 0x34  the same: places in gStanceBits, */
    s8 mItems[4];                   /* 0x38  items, */
    s8 mWeapons[4];                 /* 0x3C  and weapons */
} EventTrap;
CHECK_SIZEOF(EventTrap, 0x40);
CHECK_OFFSETOF(EventTrap, mButtons, 0x30);

enum { kButtons = 16 };
extern u16 gButtonBits[kButtons];                               /* 7F47A688  the PlayStation 2's bit of each button */
extern u64 gStanceBits[18];                                     /* 7F47A6A8  SnakeStatus' bits for each stance */
#define ALL_STANCES 0x1010240020FFFFFFULL                       /* those in its first word */

void fn_7F0FFD60(EventTrap* trap, char* at);                    /* adds it, unless it is there already */
void TrapsClear(void);                                          /* 7F10005C */
s32 TrapsRemoveCommand(char* at);                               /* 7F100114  a command: "n" the names */

#endif
