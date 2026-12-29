#ifndef GAME_JEEPCHASE_H
#define GAME_JEEPCHASE_H

#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/TurnMatrix.h"

/* The flight out of the tunnel at the end: Snake stands in a jeep that Meryl or Otacon drives, Liquid comes after them in another one.
 * The jeep stays where it is, and the road moves. What the two jeeps, their people and the road (7F092984) know of each other: */

enum {                              /* JeepChase.mDriver: what the driver is told. Guesses */
    kDriverSits = 1,
    kDriverStartles = 2,
    kDriverBrakes = 0x20,
    kDriverTurns = 0x200,
    kDriverDrives = 0x10000,
    kDriverHolds = 0x20000          /* stays in the middle of what it does */
};

typedef struct JeepChase {
    s32 x00_;
    Control* mJeep;                 /* 0x004  Snake's */
    Angles* mJeepRotation;          /* 0x008 */
    s32 mHasLiquid;                 /* 0x00C  1: his jeep was made */
    Control* mLiquidJeep;           /* 0x010 */
    Angles* mLiquidJeepRotation;    /* 0x014 */
    Angles mStepBefore;             /* 0x018 */
    Angles mStep;                   /* 0x020  how far the road moves in this frame */
    Vec4 mPlace;                    /* 0x028  where on the road Snake's jeep is */
    Vec4 x38_;                      /* 0x038 */
    s32 mEvent;                     /* 0x048  what the road says: 1, 3: begins; 7, 8: near the end */
    s32 mBeaten;                    /* 0x04C  how often Liquid was */
    s32 mIsOtacon;                  /* 0x050  the driver; 0: Meryl */
    s32 mSnake;                     /* 0x054  bits */
    s32 mDriver;                    /* 0x058  bits */
    s32 mLiquid;                    /* 0x05C  bits */
    s32 x60_;
    s32 x64_;                       /* 0x064 */
    Body* mSnakeBody;               /* 0x068 */
    Body* mDriverBody;              /* 0x06C */
    Body* mLiquidBody;              /* 0x070 */
    Body* mJeepBody;                /* 0x074 */
    Body* mLiquidJeepBody;          /* 0x078 */
    s32 x7c_;
    s32 x80_;                       /* 0x080 */
    s32 x84_;
    union {
        Matrix x88_;                /* 0x088  begins as one that does nothing */
        struct {
            u8 x88a_[0x30];
            Vec4 xb8_;              /* 0x0B8  its place: mStepBefore is added */
        };
    };
    s16 xc8_[4];
    s16 mSnakeHead[4];              /* 0x0D0 */
    s16 mDriverHead[4];             /* 0x0D8  where they are */
    s16 mLiquidHead[4];             /* 0x0E0 */
    u8 xe8_[0x2C];
    s32 x114_;                      /* 0x114  set by 7F093A5C */
    s32 x118_;                      /* 0x118  1: the next ones are set (fn_7F0B8AE4) */
    Matrix mSnakeMatrix;            /* 0x11C  a copy of his object's */
    s32* mSnakeHides;               /* 0x15C  not 0: he isn't shown */
    struct Target* mSnakeTarget;    /* 0x160 */
    s32 x164_;                      /* 0x164  not 0: he can't be hit (a guess) */
    s32* x168_;                     /* 0x168  not 0: fn_7F0B8AAC says 1 if */
    s32* mSnakeIsDead;              /* 0x16C  this one isn't either */
    Vec4 mSnakeScale;               /* 0x170 */
    s32 mTexts[16];                 /* 0x180  what is said, */
    s32 mVoices[16];                /* 0x1C0  and its sounds */
    s32 mVoice;                     /* 0x200  the one that plays */
} JeepChase;
CHECK_OFFSETOF(JeepChase, mSnakeBody, 0x68);
CHECK_OFFSETOF(JeepChase, xb8_, 0xB8);
CHECK_OFFSETOF(JeepChase, mDriverHead, 0xD8);
CHECK_OFFSETOF(JeepChase, x114_, 0x114);
CHECK_OFFSETOF(JeepChase, mVoice, 0x200);
CHECK_SIZEOF(JeepChase, 0x204);

extern JeepChase gJeepChase;        /* 80559078 */

/* The road: 16 pieces of 4000 mm, one after the other (7F0922A8). */
void fn_7F093820(s32 z, s16* to);                       /* the middle of the road there; y: its angle (a guess) */
s32 fn_7F0939F8(s32 z, s32 behind);                     /* the kind of the piece that far behind z */
void JeepChaseSay(s32 line);                            /* 7F09287C  begins one of mVoices */
s32 JeepChaseSpeaks(void);                              /* 7F09290C  somebody does */
void fn_7F0B8A24(void* snake);                          /* Snake's frame in either jeep (7F09C1B4, 7F0B01C8's) */
void fn_7F0B8AE4(struct Target* target, s32* hides, s32* x168, s32* isDead, f32 scale);
void fn_7F0B8B20(void);                                 /* forgets them */
void fn_7F0DC244(s32 what);                              /* sets 80561950: 1, 3, 4, 5 as the road ends (a guess: the camera) */
void fn_7F0DC234(void);                                 /* sets it to 0 */
s32 fn_7F0DC250(void);                                  /* returns it; the stage's table of actors has it for 0x67807F */

/* Game/JeepRoad.c: */
void fn_7F091A64(const Vec4* from, Vec4* to);           /* x, y, z alone */
void fn_7F091A80(const Vec4* from, Angles* to);         /* as whole numbers */
s32 fn_7F091AC8(void);                                  /* the option 'l' of the road's script: 1: the second way */
void fn_7F093F54(Matrix* matrix);                       /* moves a thing with the road */
s32 ScriptReadLines(char texts, char voices, s32* to, s32* to2, s32 count);     /* 7F0927E8  two options' values; count isn't used. 0 */
void* NewJeepRoad(s32 name, s32 map);                   /* 7F092D48 */

/* Each axis of a matrix made longer. fn_7F091928, which turns one about x, is in TurnMatrix.h. */
void fn_7F09199C(Matrix* matrix, const Vec4* by);

/* Game/JeepSnakeGun.c; the gun of the jeep in the garage uses them as well. fn_7F0B8128 in Game/JeepSnake.h is a third one: the garage
 * gives it an argument more than it has. */
extern Vec4 lbl_7F47836C;               /* the gun as the camera sees it (a guess): its place, */
extern Angles lbl_7F47837C;             /* x: its pitch, */
extern Matrix lbl_7F478384;             /* its matrix */
extern s16 lbl_805596C0, lbl_805596C2;  /* how his body leans when he is hit, now and before (a guess) */
void fn_7F0B82DC(s32 off, s32* buttons, s32* x, s32* y);        /* the pad; x and y: -128 to 128 */

#endif
