#ifndef GAME_CASES_H
#define GAME_CASES_H

#include "Game/Body.h"

/* The empty cases that guns throw out: they fall, bounce with a sound and lie there until their place is needed. One actor has them all;
 * a stage's script makes it and says how many there may be. */

enum { kCaseKinds = 15, kCaseModels = 5 };

typedef struct Case {
    Vec4 mAt;                       /* 0x00 */
    Vec4 mVelocity;                 /* 0x10  mm a frame */
    Angles mSpin;                   /* 0x20  a frame */
    Angles mTurn;                   /* 0x28 */
    s16 mTime;                      /* 0x30 */
    s16 mLife;                      /* 0x32  frames until kCaseIsOld */
    u8 mFlags;                      /* 0x34 */
    u8 mKind;                       /* 0x35 */
    u8 mModel;                      /* 0x36 */
    s32 x38_;                       /* 0x38 */
    struct Case* mNext;             /* 0x3C  all of them, the newest first */
    struct Case* mNextOfKind;       /* 0x40  the same for each kind. Both lists are never taken apart */
} Case;
CHECK_SIZEOF(Case, 0x44);

enum {                              /* Case.mFlags */
    kCaseIsUsed = 1,
    kCaseIsOld = 2,
    kCaseMoves = 4
};

Case* CaseNew(s32 kind, Vec4* at, Vec4* velocity, Angles* turn, Angles* spin, s16 frames);      /* 7F26A04C  NULL: no room or no model */

/* Game/CaseThrow.c: one of each kind. way: as the gun throws it, mm a frame; holder and by, his place, are not used; all return 0 */
s32 ThrowCase0(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F2693D8 */
s32 ThrowCase2(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F2694BC */
s32 ThrowCase13(Vec4* at, Vec4* way, Angles* turn);         /* 7F26957C  a small one */
s32 ThrowCase3(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F26963C */
s32 ThrowCase7(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F2696FC */
s32 ThrowCase9(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F2697BC  with a trail of smoke */
s32 ThrowCase4(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F2698C8 */
s32 ThrowCase8(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F269988  twice as long as the others */
s32 ThrowCase5(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F269A48 */
s32 ThrowCase10(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F269B08 */
s32 ThrowCase6(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F269BC8 */
s32 ThrowCase12(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F269C88  with smoke */
s32 ThrowCase11(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F269D80 */
s32 ThrowCase14(Vec4* at, Vec4* way, Angles* turn, Body* holder, const Vec4* by);  /* 7F269E40  with smoke; "rub_shell_amo" */

#endif
