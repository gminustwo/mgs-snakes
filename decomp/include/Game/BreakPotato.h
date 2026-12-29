#ifndef GAME_BREAKPOTATO_H
#define GAME_BREAKPOTATO_H

#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Game/BoxSweep.h"
#include "Game/PutTools.h"
#include "Game/Spots.h"
#include "Game/Target.h"

/* A box of potatoes that breaks (the game's own file is brk_potato.c): shots make holes in it and rock it, the third one tips it over, its
 * flaps open and the potatoes roll out. They bounce, push each other, and burst when they are hit. */

struct BreakPotato;
struct Potato;
struct PotatoPiece;
typedef s32 (*PotatoFunc)(struct BreakPotato* self, struct Potato* potato);            /* 0: it lies still */
typedef s32 (*PotatoPieceFunc)(struct BreakPotato* self, struct PotatoPiece* piece);
typedef void (*PotatoBoxFunc)(struct BreakPotato* self);

/* Its first fields are those of a potato. */
typedef struct PotatoPiece {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mSpeed;                    /* 0x10 */
    s16 mPitch, mYaw;               /* 0x20 */
    s16 mPitchSpeed, mYawSpeed;     /* 0x24 */
    PotatoPieceFunc mAct;           /* 0x28  NULL: it lies still */
    Matrix* mMatrix;                /* 0x2C  of its part of the potato's object */
    u8 x30_[4];
} PotatoPiece;
CHECK_SIZEOF(PotatoPiece, 0x34);

typedef struct Potato {
    Vec4 mPlace;                    /* 0x000 */
    Vec4 mSpeed;                    /* 0x010 */
    s16 mPitch, mYaw;               /* 0x020 */
    s16 mPitchSpeed, mYawSpeed;     /* 0x024 */
    PotatoFunc mAct;                /* 0x028  NULL: nothing is left to do */
    Object* mObject;                /* 0x02C */
    struct BreakPotato* mOwner;     /* 0x030 */
    s16 mPieceCount;                /* 0x034  0: it is whole */
    s16 mRestTime;                  /* 0x036  frames since it nearly lay still */
    union {
        PotatoPiece* mPieces;       /* 0x038  once it has burst */
        Vec4* mFollows;             /*        with PotatoFollows: where it is */
        s32 mIsPushed;              /*        another one woke it */
    };
    Lighting mLighting;             /* 0x03C */
    u8 xbc_[4];
    Target mTarget;                 /* 0x0C0 */
    TargetDamage mDamage;           /* 0x180 */
} Potato;
CHECK_SIZEOF(Potato, 0x1A0);

enum { kPotatoFlaps = 5, kPotatoHoles = 20 };       /* parts of the box, the first one is the box itself; holes for each part */

typedef struct PotatoBox {
    Target mTarget;                 /* 0x000 */
    TargetDamage mDamage;           /* 0x0C0 */
    Vec4 mPlace;                    /* 0x0E0 */
    Lighting mLighting;             /* 0x0F0 */
    Angles mTurn;                   /* 0x170 */
    Angles mTurnSpeed;              /* 0x178 */
    Object* mObject;                /* 0x180 */
    Prim* mHoles[kPotatoFlaps];     /* 0x184 */
    s16 mNextHole[kPotatoFlaps];    /* 0x198 */
    s16 mFlaps[kPotatoFlaps];       /* 0x1A2  their angles */
    s16 mFlapSpeeds[kPotatoFlaps];  /* 0x1AC */
    s16 mMostYaw, mLeastYaw;        /* 0x1B6 */
    PotatoBoxFunc mAct;             /* 0x1BC  NULL: it stands still */
    s32 x1c0_;                      /* 0x1C0  the option 'f' */
    u8 x1c4_[4];
    f32 mGround;                    /* 0x1C8 */
    s16 mLife;                      /* 0x1CC  hits it takes; 0: it has fallen */
    s16 mWait;                      /* 0x1CE  frames in which no hit counts */
} PotatoBox;
CHECK_SIZEOF(PotatoBox, 0x1D0);

typedef struct BreakPotato {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    s32 mName;                      /* 0x020 */
    s32 mMaps;                      /* 0x024 */
    s32 mScript;                    /* 0x028  the function that is called when the box falls, or 0 */
    Potato* mPotatoes;              /* 0x02C */
    s32 mPotatoCount;               /* 0x030 */
    Model* mPotatoModel;            /* 0x034 */
    Model* mBrokenModel;            /* 0x038 */
    s16 mMoving;                    /* 0x03C  0: all potatoes lie still */
    s16 mKind;                      /* 0x03E  0 or 1: how big they are; 1 bursts with smoke */
    Potato* mFeet;                  /* 0x040  invisible ones behind the others, two for each figure that kicks them away */
    s32 mFootCount;                 /* 0x044 */
    s32 mMostFigures;               /* 0x048 */
    u8 x4c_[4];
    PotatoBox mBox;                 /* 0x050 */
    u8 x220_[4];
    Spot mSpot;                     /* 0x224 */
    CollideBox* mWalls;             /* 0x244  the stage's */
    CollideBox* mParts[6];          /* 0x248  the box's */
} BreakPotato;
CHECK_SIZEOF(BreakPotato, 0x260);

/* These went into every file with the header. */
static const f32 kNone = 0.0f;
static const f32 kPi = 3.1415927f;
static const f32 kHalfTurn = 2048.0f;

/* an angle from -2048 up to 2047, in radians */
#define POTATO_RADIANS(angle) (kPi * (((angle) & 0xFFF) - ((((angle) & 0xFFF) >> 11) << 12)) / kHalfTurn)

INLINE void MatrixTurnXYZ(Matrix* to, Matrix* from, Angles* turn) {
    s32 angle;

    angle = turn->x & 0xFFF;
    MatrixTurnX(from, to, POTATO_RADIANS(angle));
    angle = turn->y & 0xFFF;
    MatrixTurnY(to, to, POTATO_RADIANS(angle));
    angle = turn->z & 0xFFF;
    MatrixTurnZ(to, to, POTATO_RADIANS(angle));
}

extern Vec4 gPotatoBounce;                                      /* 7F48E300  what a bump leaves of a speed */
extern Vec4 gPotatoSizes[2];                                    /* 7F48E310  by BreakPotato.mKind */
extern Vec4 gPotatoPieceSizes[2];                               /* 7F48E330 */

/* the potatoes: Potatoes.c */
void* NewBreakPotato(s32 name, s32 maps);                       /* 7F33430C */
s32 PotatoPieceFalls(BreakPotato* self, PotatoPiece* piece);    /* 7F334394 */
s32 PotatoFollows(BreakPotato* self, Potato* potato);           /* 7F33465C  a foot */
s32 PotatoRests(BreakPotato* self, Potato* potato);             /* 7F3346E8  until somebody wakes it */
s32 PotatoBurst(BreakPotato* self, Potato* potato);             /* 7F3346F0 */
s32 PotatoFalls(BreakPotato* self, Potato* potato);             /* 7F334780 */

/* the box: PotatoBox.c */
void PotatoBoxPlace(PotatoBox* box, s32 maps);                  /* 7F334D1C */
void PotatoBoxPlaceFlaps(PotatoBox* box);                       /* 7F334FA4 */
void PotatoBoxLies(BreakPotato* self);                          /* 7F335194  hit when it has fallen */
void PotatoBoxFalls(BreakPotato* self);                         /* 7F335484 */
void PotatoBoxRocks(BreakPotato* self);                         /* 7F3357D0 */
/* where the flaps go, for a box that fell backwards and forwards, and the axis they turn about: 0: x, else z */
extern s16 gPotatoFlapsBack[kPotatoFlaps][2];                   /* 7F48E350 */
extern s16 gPotatoFlapsFront[kPotatoFlaps][2];                  /* 7F48E364 */

/* hits: PotatoHit.c */
void PotatoHit(Target* attack, Target* target, void* data);     /* 7F3358CC */
void PotatoBoxHit(Target* attack, Target* target, void* data);  /* 7F3362D8 */

/* PotatoPush.c; both return 1 when they woke one */
s32 PotatoesPushApart(BreakPotato* self, f32 square);           /* 7F3367AC  square: of the distance they keep */
s32 PotatoPushOthers(BreakPotato* self, Potato* potato, f32 reach);     /* 7F33698C */

/* making them: brk_potato.c */
s32 PotatoBoxInitSpot(BreakPotato* self);                       /* 7F336BA0 */
s32 PotatoBoxInitHoles(BreakPotato* self);                      /* 7F336C04 */
void PotatoMiddle(Vec4* size, Vec4* middle, Vec* max, Vec* min);        /* 7F336E48  of a box; size: half of it */
s32 PotatoBoxInitWalls(BreakPotato* self);                      /* 7F336F7C */
s32 PotatoTargetInit(Target* target, TargetDamage* damage, s32 maps, s32 flags, Vec* max, Vec* min, const Vec4* place,
                     TargetFunc func, void* data);              /* 7F336FE4 */
s32 PotatoSetModel(Potato* potato, s32 maps, Model* model, s32 flags, PotatoFunc act);      /* 7F3370C0  -1: it didn't work */
s32 PotatoBoxInit(BreakPotato* self, s32 maps);                 /* 7F3373C4 */
void PotatoBoxInitFallen(BreakPotato* self);                    /* 7F337B48 */
s32 PotatoesInit(BreakPotato* self, s32 maps);                  /* 7F337B8C  maps isn't used */

/* PotatoMessages.c */
void fn_7F337D5C(BreakPotato* self);                            /* the box has fallen before */
void fn_7F3383AC(BreakPotato* self);                            /* its messages */

#endif
