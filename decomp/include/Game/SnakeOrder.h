#ifndef GAME_SNAKEORDER_H
#define GAME_SNAKEORDER_H

#include "Game/SnakeActor.h"

/* What a script tells Snake to do comes as a message: a number, then its values. Files that know such a number add themselves to one list,
 * and those that want to be asked every frame whether something of their own happens now to another. */
typedef s32 (*SnakeOrderFunc)(SnakeActor* self, Message* message, s32 count);       /* 1: he does it, 0: not now, -1: he can't */
typedef s32 (*SnakeTriggerFunc)(SnakeActor* self);                                  /* 1: it happens (a guess) */

typedef struct SnakeOrder {
    s32 mNumber;                    /* 0x0 */
    SnakeOrderFunc mRun;            /* 0x4 */
    SnakeAct mAct;                  /* 0x8  what follows, or NULL */
    struct SnakeOrder* mNext;       /* 0xC */
} SnakeOrder;
CHECK_SIZEOF(SnakeOrder, 0x10);

typedef struct SnakeTrigger {
    SnakeTriggerFunc mAsk;          /* 0x0 */
    struct SnakeTrigger* mNext;     /* 0x4 */
} SnakeTrigger;

/* What he does when his life is gone; the newest one that applies counts. */
typedef struct SnakeEndAct {
    struct SnakeEndAct* mNext;      /* 0x0 */
    SnakeAct mAct;                  /* 0x4 */
    s32 (*mAsk)(SnakeActor* self);  /* 0x8  1: this one, NULL: always */
} SnakeEndAct;
CHECK_SIZEOF(SnakeEndAct, 0xC);

extern SnakeEndAct* lbl_80580AC8;
void fn_7F28EF3C(SnakeEndAct* end, SnakeAct act, s32 (*ask)(SnakeActor* self));     /* puts it on the list, */
void fn_7F28EF58(SnakeEndAct* end);                                                 /* and takes it off */

/* The numbers of his motions with what he holds: SnakeActor.mMotions .. x410_ are the same (a guess). */
typedef struct SnakeMotions {
    s16* mMotions;                  /* 0x0 */
    s16* x4_;
    s16* mMore;                     /* 0x8 */
} SnakeMotions;

/* What the file that has him now (the water, the ladder) puts in the place of the usual. */
extern s32 lbl_80580AAC;            /* the motion file he keeps, -1: none (a guess) */
extern SnakeAct lbl_80580AB0[3];    /* what he does once in place of the first three of lbl_7F485D9C, or NULL */
extern void (*lbl_80580AC0)(SnakeActor* self, u64 kinds, s32 isDead);               /* in place of what a hit does, or NULL */
extern s32 (*lbl_80580AC4)(SnakeActor* self, Target* attack, Target* target);       /* in place of the rest of it, or NULL. 1: it was enough */

extern u64 lbl_80580AF0;            /* mKind of all that hit him in this frame */

extern SnakeMotions* lbl_805808DC;
extern SnakeAct lbl_7F485DAC[];     /* right behind lbl_7F485D9C: he stands in a box (a guess) */

extern SnakeTrigger lbl_80580AD4;   /* the heads of the two lists: only their mNext is used */
extern SnakeOrder lbl_80580ADC;
extern u8 lbl_805809AC;             /* 1: while he looks at this frame's messages (Game/SnakeMessages.c) */

s32 MessageWordOr(Message* message, s32 word, s32 other);     /* one of its words; other: it has not so many */
void SnakeOrderAdd(SnakeOrder* order, s32 number, SnakeOrderFunc run, SnakeAct act);
void SnakeTriggerAdd(SnakeTrigger* trigger, SnakeTriggerFunc ask);
void SnakeTriggerRemove(SnakeTrigger* trigger);                    /* takes it off the list */
void fn_7F29108C(SnakeActor* self, s32 flags, s32 x42c);    /* sets x434_ and x42c_, -1: not that one */
void SnakeForcedEyesOn(SnakeActor* self);                         /* the first person begins, */
void SnakeForcedEyesOff(SnakeActor* self);                         /* and ends */

#endif
