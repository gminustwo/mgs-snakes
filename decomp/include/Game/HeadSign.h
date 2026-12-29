#ifndef GAME_HEADSIGN_H
#define GAME_HEADSIGN_H

#include "Engine/Prim.h"
#include "Game/Target.h"

/* What appears over somebody's head: "!", hearts and the like (one of the textures is "heart_msk"; the others' names aren't known). Each is
   a sprite moved by a little program of bytes (Game/HeadSign.c). */

/* How a sprite starts. */
typedef struct SignStart {
    Vec4 mPlace;                    /* 0x00  seen from the head */
    Vec4 mVelocity;                 /* 0x10 */
    s16 mProgram;                   /* 0x20  which of the kind's programs it runs */
    s16 mFrame;                     /* 0x22  of the texture */
} SignStart;
CHECK_SIZEOF(SignStart, 0x24);

typedef struct SignKind {
    u32 mTexture;                   /* 0x00 */
    s16 mColumns;                   /* 0x04  the frames in a row of the texture */
    s16 mRows;                      /* 0x06  a guess */
    s16 mFrames;                    /* 0x08 */
    s16 mPriority;                  /* 0x0A */
    s16 mWidth, mHeight;            /* 0x0C */
    s16 mGray;                      /* 0x10  its color at the start */
    s16 mDraw;                      /* 0x12  how it is drawn: kSignBlend, kSignFog */
    s16 mFlags;                     /* 0x14  kSignUnseen, kSignUnturned */
    SignStart* mStart;              /* 0x18 */
    u8* mPrograms;                  /* 0x1C  size, how many, where each begins (all s16 but the count), the programs */
} SignKind;
CHECK_SIZEOF(SignKind, 0x20);

enum {
    kSignBlend = 0xF,               /* 0: over the picture, 1: taken from it, 2: half of each (guesses) */
    kSignFog = 0x10,                /* PrimNew gets kPrimFog */
    kSignUnseen = 4,                /* hidden while bit 0 of gSnakeStatus is set */
    kSignUnturned = 8               /* only the head's place counts, not its direction */
};

void* NewHeadSign(Matrix* part, s32 r4, SignKind* kind);    /* 7F219198  one sprite. r4 isn't used */
/* 7F219258  the same for one that can be hit. place gets where it is, every frame; size is only kept */
void* NewHeadSignHit(Matrix* part, s32 r4, SignKind* kind, Target* target, Vec4* place, Vec4* size);

/* A figure's sign by its number (Game/HeadSign.c). part: the matrix of its head; its last row is scaled by its w. */
void* fn_7F219808(Matrix* part, s32 what);
void* NewHeadSignLow(Matrix* part, s32 what);               /* 7F21994C  a third nearer to the head */
/* 7F2199B8  can be hit: sets the size of the box, and its place every frame. target: the figure's */
void* fn_7F2199B8(Matrix* part, s32 what, Target* target, Vec4* place, Vec4* size);

#endif
