#ifndef GAME_MESHLAG_H
#define GAME_MESHLAG_H

#include "Engine/Object.h"
#include "Game/MeshMorph.h"

/* A model whose skin lags behind when it moves fast: vertices on the side that is turned away from the way stay for some frames where
   the part has been. The first part here has the others hang on it. */

/* A file of kind 'c': the parts' vertices. */
typedef struct LagPart {
    MorphShape mShape;              /* 0x00  a vertex's w: how much of it goes with the part, the rest with its parent */
    s32 x30_[2];
} LagPart;
CHECK_SIZEOF(LagPart, 0x38);

typedef struct LagFile {
    u8 x00_[4];
    s32 mPartCount;                 /* 0x04 */
    u8 x08_[8];
    LagPart mParts[1];              /* 0x10  as many as the model has */
} LagFile;
CHECK_OFFSETOF(LagFile, mParts, 0x10);

typedef struct MeshLag {
    MeshCopy mCopy;                 /* 0x00 */
    MorphShape* mShape;             /* 0x30 */
    Vec4* mDirections;              /* 0x34  one for each vertex. Never set here: the game's mistake, or its user's work */
    Vec4* mWork;                    /* 0x38 */
    Matrix* mPlaces;                /* 0x3C  where the part was, a ring */
    s32 mAt;                        /* 0x40  the next one to be written */
    s32 mPlaceCount;                /* 0x44 */
    s32 mDelay;                     /* 0x48  frames it is late now; -1: it isn't used */
    s32 mMostDelay;                 /* 0x4C */
    s32 mIsOn;                      /* 0x50 */
} MeshLag;
CHECK_SIZEOF(MeshLag, 0x54);

typedef struct MeshLags {
    MeshLag** mLags;                /* 0x0 */
    Object* mObject;                /* 0x4 */
    s32 mFirst;                     /* 0x8  the object's part that mLags[0] is */
    s32 mCount;                     /* 0xC */
} MeshLags;
CHECK_SIZEOF(MeshLags, 0x10);

MeshLags* NewMeshLags(Object* object, LagFile* file, s32 first, s32 count, s32 flags, s32 delay);       /* 7F0F9C84  flags: kCopy... */
void MeshLagsFree(MeshLags* lags);                          /* 7F0F9D40 */
void MeshLagsUpdate(MeshLags* lags, s32 isOn);              /* 7F0F9D9C */

#endif
