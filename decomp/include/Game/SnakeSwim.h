#ifndef GAME_SNAKESWIM_H
#define GAME_SNAKESWIM_H

#include "Game/Camera.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeOrder.h"

/* Snake under water. He walks on the ground ("SeabedWalk") or swims; the script puts him in with an order, and he gets out by himself at the
 * surface. Game/SnakeSwim.c has the tools and the first acts, Game/SnakeSwimActs.c the others and what starts and ends it. */

enum {                              /* lbl_80580C38 */
    kSwimLeft = 0,                  /* a guess: he is neither */
    kSwimWalks = 1,                 /* he stands or walks on the ground, or goes down to it */
    kSwimSwims = 2
};

/* A place that pushes him away, one of a list (guesses). */
typedef struct SwimPush {
    Vec4 mPlace;                    /* 0x00 */
    struct SwimPush* mNext;         /* 0x10 */
} SwimPush;

typedef struct SwimPushes {
    Actor mActor;                   /* 0x00 */
    SwimPush* mFirst;               /* 0x30 */
} SwimPushes;

extern s32 lbl_80580B68;            /* the name of the file with his motions, option 'm' */
extern s32 lbl_80580B6C;            /* option 'f', bits; 1: he swims along the axes only (a guess), 4: he can't get to the ground */
extern u32 lbl_80580B70;            /* option 'z': a map's bit, 0: none */
extern s32 lbl_80580B80;            /* frames, set when the swimming stroke with the dash begins (a guess) */
extern SwimPushes* lbl_80580B84;    /* or NULL */
extern s32 lbl_80580B88;            /* 1: he came in with the status bit 1 (a guess: first person) */
extern s32 lbl_80580B94;            /* gFrames of fn_7F2BE37C's last call */
extern s32 lbl_80580B98;            /* the yaw he turns to at a wall (a guess) */
extern s32 lbl_80580B9C;            /* the same when he sits down against it (a guess) */
extern void* lbl_80580BA0;          /* the LensBubbles of the moment he came up (nobody asks) */
extern Vec4 lbl_80580BA4;           /* where his air bubbles come from */
extern s32 lbl_80580BB4[4];         /* script functions, 0: none: options 'i' (before he is in, when he is), 'o' (the same for out) */
extern Vec4 lbl_80580BE4;           /* how far his body is from his place */
extern f32 lbl_80580BF4;            /* the camera's zoom, */
extern f32 lbl_80580BF8;            /* the same, */
extern f32 lbl_80580BFC;            /* and distance (guesses) */
extern s32 lbl_80580C2C;            /* flags of this frame */
extern Camera* lbl_80580C30;        /* the one that films him */
extern s32 lbl_80580C34;            /* how he swims: the place in lbl_7F486120 */
extern s32 lbl_80580C38;            /* kSwim.. */
extern f32 lbl_80580C3C;            /* how high he gets under the surface */
extern f32 lbl_80580C40;            /* the surface: lbl_80556DEC */
extern SnakeEndAct lbl_80580C44;
extern SnakeTrigger lbl_80580C50;
extern SnakeOrder lbl_80580C58;
extern Control* lbl_80580C68;       /* what the camera looks at in place of him, or NULL */
extern s32 lbl_80580C6C;            /* the damage he has taken, counted while lbl_80580C7C is set */
extern s32 lbl_80580C70;            /* 1: he has done something once (a guess) */
extern s32 lbl_80580C78;            /* a number for each kind of act, see fn_7F2BC324 */
extern s32 lbl_80580C7C;
extern s32 lbl_7F486118;            /* option 'e', a motion: he climbs out from the ground (a guess), -1: he can't */
extern s32 lbl_7F48611C;            /* option 'd', the same when he is dead (a guess) */
extern SnakeAct lbl_7F486120[5];    /* by lbl_80580C34 */
extern f32 lbl_7F486138;            /* option 'h' (a guess: how deep the camera goes) */
extern Angles lbl_7F486198;         /* y: how far his head and body are turned to the side he goes to */

/* 7F2BC324-7F2C0928, Game/SnakeSwim.c */
void fn_7F2BC324(s32 kind);                                 /* sets lbl_80580C78 */
void fn_7F2BC330(s32 bits);                                 /* sets bits of lbl_80580C74 */
void fn_7F2BC344(void);                                     /* the camera goes on, */
void fn_7F2BC438(void);                                     /* and off */
void fn_7F2BC4CC(SnakeActor* self, f32 height);             /* his height above the ground, -32767: it doesn't hold him */
f32 fn_7F2BC4D8(void);                                      /* lbl_80580C3C */
void fn_7F2BC510(SnakeActor* self);
s32 fn_7F2BC68C(SnakeActor* self);                          /* 1: ground and ceiling are near each other */
void fn_7F2BCDFC(SnakeActor* self);                         /* the camera's frame */
s32 fn_7F2BE37C(SnakeActor* self);                          /* keeps him off the walls; bits: which he touches */
void SwimKeepInside(SnakeActor* self);
void fn_7F2BEBA0(SnakeActor* self);                         /* adds fn_7F2C5604 to his step */
void fn_7F2BEC18(SnakeActor* self);                         /* counts in xa90_ how often the button is pressed */
void fn_7F2BEC84(SnakeActor* self, s32 part);               /* bubbles from a part of him; 12: his mouth */
void fn_7F2BED80(void);                                     /* what every act does first: bubbles, his air */
void fn_7F2BF26C(SnakeActor* self, s32 motion, s32 frames); /* begins it. frames < 0: 24 */
void fn_7F2BF2C4(SnakeActor* self);                         /* keeps him under the surface */
void fn_7F2BF310(SnakeActor* self);                         /* turns to where the stick points */
void fn_7F2BF5C0(SnakeActor* self);                         /* up and down */
void fn_7F2BF8E0(SnakeActor* self);                         /* the speed of his motion */
void fn_7F2BF90C(SnakeActor* self);                         /* keeps him between ground and ceiling */
void SwimCameraAhead(SnakeActor* self);
void SwimFloatAct(SnakeActor* self, s32 time);
void SwimSurfaceAct(SnakeActor* self, s32 time);
void SwimDiveAct(SnakeActor* self, s32 time);
void SwimComeUpAct(SnakeActor* self, s32 time);
void SwimWalkAct(SnakeActor* self, s32 time);               /* he walks: "SeabedWalk". SwimStandAct, he stands there, is in Game/SnakeActor.h */

/* 7F2C0C60-7F2C574C, Game/SnakeSwimActs.c */
void SwimLeaveGroundAct(SnakeActor* self, s32 time);
void fn_7F2C1220(SnakeActor* self);                         /* its counters begin anew */
void SwimStayAct(SnakeActor* self, s32 time);
void SwimSlowAct(SnakeActor* self, s32 time);
void SwimStrokeAct(SnakeActor* self, s32 time);
void SwimFastAct(SnakeActor* self, s32 time);
void SwimFastestAct(SnakeActor* self, s32 time);
void SwimDownAct(SnakeActor* self, s32 time);
void SwimTurnBackAct(SnakeActor* self, s32 time);
/* What he does when the right stick is pushed, see SwimRightStick (guesses): */
void fn_7F2C2C10(SnakeActor* self, s32 time);               /* to the right, */
void fn_7F2C2CA0(SnakeActor* self, s32 time);               /* to the left, */
void fn_7F2C2D30(SnakeActor* self, s32 time);               /* down */
s32 fn_7F2C5604(Vec4* step, Vec4* at, Vec4* place, f32 reach, f32 length);  /* the step away from the first of lbl_80580B84 that is so near;
                                                               1: there is one, place: where, or NULL */

#endif
