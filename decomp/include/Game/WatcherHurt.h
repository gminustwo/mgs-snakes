#ifndef GAME_WATCHERHURT_H
#define GAME_WATCHERHURT_H

#include "Game/Watcher.h"

/* One long source file of the game, 7F1588E0 to 7F163C2C: what is done to a guard, and what he does then. Its two halves use each other's
 * functions, and these are the ones. Near to Game/GuardActs.c and Game/GuardHurt.c. */

enum {                              /* WatcherActs.xf0e_: his wounds (guesses) */
    kHurtArm1 = 1,
    kHurtArm2 = 2,
    kHurtLeg1 = 4,
    kHurtLeg2 = 8,
    kHurtLegs = 12,
    kHurtAny = 15
};

#define BULLET_KINDS 0x800000004801CLL      /* Target.mKind */

/* What a hit in one place of the body does. The table lies among the data of a later file, near 7F16C910. */
typedef struct HitPlace {
    s32 mMotion;                    /* 0x0 */
    u8 mPart;                       /* 0x4  of the body */
    u8 mLies;                       /* 0x5  goes to WatcherActs.mLies */
    u8 x6_[2];
} HitPlace;
CHECK_SIZEOF(HitPlace, 8);

typedef struct HitPlaces {
    s32 mCounts[5];                 /* 0x00 */
    HitPlace* mLists[5];            /* 0x14  for the boxes of WatcherHits, the last one: how he falls */
} HitPlaces;

extern HitPlaces lbl_7F47C448;
extern s32 lbl_80571110;                                    /* how long guards sleep (a guess), */
extern s32 lbl_8057110C;                                    /* and lie stunned */

/* The first half. */
s32 fn_7F158A98(WatcherActs* acts);                         /* 1: he goes over a low wall that he touches */
s32 fn_7F158D8C(WatcherActs* acts);                         /* 1: he fell too far */
void fn_7F1590E8(WatcherActs* acts);                        /* he lies as the ground slopes, */
void fn_7F159128(WatcherActs* acts);                        /* or level */
void fn_7F159138(WatcherActs* acts);                        /* sparks where a shot does nothing */
void fn_7F1591C8(WatcherActs* acts);
void fn_7F159298(WatcherActs* acts, s32 part, Vec4* at);    /* something flies off that part (a guess) */
void fn_7F15932C(WatcherActs* acts, s32 r4, s32 r5);        /* blood where he was hit */
void fn_7F159390(WatcherActs* acts);                        /* the same for a cut (a guess) */
void fn_7F15A1CC(WatcherActs* acts);
void fn_7F15A218(WatcherActs* acts);                        /* forgets what hit him, */
void fn_7F15A298(WatcherActs* acts);                        /* and who holds him: lets go */
void fn_7F15A2C4(WatcherActs* acts);
void fn_7F15A314(WatcherActs* acts);                        /* both */
void fn_7F15A348(WatcherActs* acts);
s32 fn_7F15A3CC(Target* targets, s32 count);                /* the first one that was hit, -1: none */
s32 fn_7F15A4F8(WatcherActs* acts);                         /* 1: he does something else now */
void fn_7F15BB28(WatcherActs* acts, s32 time);              /* from here on: acts */
void fn_7F15BEE4(WatcherActs* acts, s32 time);
void fn_7F15BFDC(WatcherActs* acts, s32 time);
void fn_7F15C8D4(WatcherActs* acts, s32 time);
void fn_7F15CBD0(WatcherActs* acts, s32 time);
void fn_7F15CE04(WatcherActs* acts, s32 time);              /* falls asleep */
void fn_7F15D05C(WatcherActs* acts, s32 time);              /* falls */
void fn_7F15D470(WatcherActs* acts, s32 time);              /* is thrown down */
void fn_7F15DA00(WatcherActs* acts, s32 time);              /* goes over a low wall */
void fn_7F15E1C4(WatcherActs* acts, s32 time);              /* fell too far */

/* The second: Game/WatcherHits.c. fn_7F15EF6C and fn_7F163064 are in Game/Watcher.h. */
void fn_7F15E3E8(WatcherActs* acts, s32 time);              /* lies there until it is clear what becomes of him */
void fn_7F15E7CC(WatcherActs* acts, s32 time);              /* is hit where he lies */
void fn_7F15EA74(WatcherActs* acts, s32 time);              /* sleeps or is stunned */
void fn_7F15ECE4(WatcherActs* acts, s32 time);              /* dies of his hurt legs */
void fn_7F15EE20(WatcherActs* acts, s32 time);              /* dies with the motion mMotion */
void fn_7F15F298(WatcherActs* acts, s32 time);              /* is out of the world */
void fn_7F15F3E8(WatcherActs* acts, s32 time);              /* wakes up */
void fn_7F15F644(WatcherActs* acts, s32 time);              /* is blinded (a guess) */
void fn_7F15F780(WatcherActs* acts, s32 time);              /* coughs (a guess), or stays away from fire */
void fn_7F15F898(WatcherActs* acts, s32 time);
void fn_7F15F95C(WatcherActs* acts, s32 time);              /* staggers from a hit */
void fn_7F15FDFC(WatcherActs* acts, s32 time);              /* is pushed aside */
void fn_7F15FFB8(WatcherActs* acts, s32 time);              /* is gone at once, his body stays for a moment */
void fn_7F1600D0(WatcherActs* acts, s32 time);              /* is gone after a while: there is nothing he needs */
s32 fn_7F1602E0(WatcherActs* acts);                         /* WatcherActs.mObey */
s32 fn_7F162058(WatcherActs* acts);                         /* WatcherActs.mCheck: looks at all that hit or touched him */
void fn_7F163720(WatcherWork* work);                        /* the call to the script when he was hit (a guess) */
void fn_7F163C2C(WatcherWork* work);                        /* what he thinks while something is done to him; a frame */

#endif
