#ifndef GAME_BOOKOBJECT_H
#define GAME_BOOKOBJECT_H

#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Game/Body.h"
#include "Game/MeshMorph.h"
#include "Game/MovingWalls.h"
#include "Game/PutTools.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* The book that lies on the ground ("PutBook" in the game's messages): it falls, lands, opens, leafs through its pages, and flies up when
   something hits it. Game/BookObject.c makes it, Game/BookMoves.c moves it. */

enum { kBookPages = 20, kBookPageFrames = 20 };

enum {                              /* BookBody.mState */
    kBookLies = 0,
    kBookOpens = 1,                 /* and settles */
    kBookFallsOver = 2,             /* it is on the ground, but doesn't lie yet */
    kBookFalls = 3,
    kBookThrown = 12                /* it falls for so many frames without looking for the ground, until 3 is left */
};

typedef struct BookMove {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mStep;                     /* 0x10 */
    Angles mAngles;                 /* 0x20 */
    Angles mTurn;                   /* 0x28  added each frame */
} BookMove;
CHECK_SIZEOF(BookMove, 0x30);

/* The book without its pages: two covers. */
typedef struct BookBody {
    BookMove mMove;                 /* 0x000 */
    Target mTargets[2];             /* 0x030  one for each cover */
    TargetDamage mDamage[2];        /* 0x1B0 */
    Lighting mLighting;             /* 0x1F0 */
    Angles mStart;                  /* 0x270  mAngles at first */
    s32 mState;                     /* 0x278 */
    Object* mObject;                /* 0x27C */
    u8 x280_[4];
    void* mOwner;                   /* 0x284  the BookObject */
    s32 mSounds;                    /* 0x288  not 0: it still makes a sound when it falls over */
    f32 mLift;                      /* 0x28C  millimeters above the ground */
    f32 mStartY;                    /* 0x290 */
    f32 mOpen;                      /* 0x294  the angle between the covers, radians */
    f32 mOpenStep;                  /* 0x298 */
} BookBody;
CHECK_SIZEOF(BookBody, 0x2A0);
CHECK_OFFSETOF(BookBody, mObject, 0x27C);

/* A page that turns from one cover to the other. */
typedef struct BookPage {
    s32 mFrames;                    /* 0x00  until it is there; it is freed at -10, -11: there is none */
    f32 mAngle;                     /* 0x04  from the first cover */
    f32 mStep;                      /* 0x08 */
    BookBody* mBody;                /* 0x0C */
    MeshMorph* mMorph;              /* 0x10  bends it; NULL: not made */
    Object* mObject;                /* 0x14 */
} BookPage;
CHECK_SIZEOF(BookPage, 0x18);

typedef struct BookObject {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030  for messages that nobody heeds; nothing sets it */
    s32 mMap;                       /* 0x034 */
    s32 mGrounds;                   /* 0x038 */
    BookPage mPages[kBookPages];    /* 0x03C */
    s32 mFlags;                     /* 0x21C  0x8000000: no page turns */
    BookBody mBody;                 /* 0x220 */
    Model* mPageModel;              /* 0x4C0 */
    MorphFile* mPageShapes;         /* 0x4C4 */
    f32 mStartY;                    /* 0x4C8 */
    u8 x4cc_[4];
    s16 mBlinks;                    /* 0x4D0 */
    s16 mGoes;                      /* 0x4D2  its floor has gone: it blinks as soon as it is down again */
    ControlWall mFloor;             /* 0x4D4  what it was put on */
    Rider mRider;                   /* 0x524  on that floor, if it moves */
    s32 mWait;                      /* 0x534  frames; hits don't count as long as it isn't 0 */
    u8 x538_[8];
} BookObject;
CHECK_SIZEOF(BookObject, 0x540);
CHECK_OFFSETOF(BookObject, mBody, 0x220);
CHECK_OFFSETOF(BookObject, mFloor, 0x4D4);

/* Game/BookMoves.c */
void BookPagesMove(BookObject* self);                                       /* 7F341C6C */
void BookPlaceCovers(BookBody* self);                                       /* 7F342190 */
void BookBodyMove(BookObject* self);                                        /* 7F34222C  a frame, unless it lies */
void BookHit(Target* attack, Target* target, void* data);                   /* 7F3425F4  something hit it: a TargetFunc */

/* Game/BookObject.c */
void BookPageEnd(BookPage* page);                                           /* 7F343094 */
void* NewBookObject(Body* body, const Angles* angles);                      /* 7F3432F8  where that body's object is, and with its model.
                                                                               Messages: 1: it blinks */

/* 0 to 4095, 4096 a turn, as radians from -PI to PI. */
#define BOOK_TURN(turn) (3.14159265f * ((turn) - (((turn) << 1) & 0x1000)) / 2048.0f)

/* turned about z, x, y */
INLINE void MatrixTurnBy(Matrix* to, const Matrix* from, const Angles* by) {
    s32 turn;

    turn = by->z & 0xFFF;
    MatrixTurnZ(from, to, BOOK_TURN(turn));
    turn = by->x & 0xFFF;
    MatrixTurnX(to, to, BOOK_TURN(turn));
    turn = by->y & 0xFFF;
    MatrixTurnY(to, to, BOOK_TURN(turn));
}

#endif
