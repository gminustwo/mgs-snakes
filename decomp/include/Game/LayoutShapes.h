#ifndef GAME_LAYOUTSHAPES_H
#define GAME_LAYOUTSHAPES_H

#include "Game/Layout.h"
#include "Game/Picture.h"

/* A layout (Game/Layout.h) in memory. Its shapes are pictures; each has states, and what is shown lies between two of them. Its movements
 * say when which shape goes to which state. (The names are guesses.) */

/* A point of a shape. Those of a state may leave out the place or the color: then the shape's own is kept. */
typedef struct LayoutPoint {
    Pair mPlace;                    /* 0x0 */
    u8 r, g, b, a;                  /* 0x8 */
    s8 mHasPlace : 1;               /* 0xC */
    s8 mHasColor : 1;
} LayoutPoint;
CHECK_SIZEOF(LayoutPoint, 0x10);

typedef struct LayoutState {
    s32 mName;                      /* 0x00 */
    s32 mTexture;                   /* 0x04  -1: none */
    s32 mSet;                       /* 0x08  of textures */
    f32 mLeft, mTop;                /* 0x0C  the part of the texture, 1 = all of it; -1: not given */
    f32 mAcross, mDown;             /* 0x14 */
    LayoutPoint* mPoints;           /* 0x1C  as many as the shape has */
    f32 mWidth, mHeight;            /* 0x20 */
    s32 mOrder;                     /* 0x28 */
    s32 mAlpha;                     /* 0x2C  how it blends */
    f32 mScale;                     /* 0x30  the picture's x20_ */
    f32 mMiddleX, mMiddleY;         /* 0x34  it turns about this */
    f32 mAngle;                     /* 0x3C  4096 is a full turn */
    s8 mBlends : 1;                 /* 0x40 */
    s8 mIsShown : 1;
    s8 mFlag40 : 1;                 /* it sets 0x40 */
    s8 mFlag80 : 1;                 /* and 0x80 of the picture */
} LayoutState;
CHECK_SIZEOF(LayoutState, 0x44);

typedef struct LayoutShape {
    s32 mName;                      /* 0x00  -1: none */
    u16 x04_;                       /* 0x04 */
    MantisPicture* mPicture;        /* 0x08 */
    s32 mPointCount;                /* 0x0C */
    LayoutPoint* mPoints;           /* 0x10  as they were last in a state */
    s32 mOrder;                     /* 0x14  the layout's, */
    s32 mStateOrder;                /* 0x18  to which this is added */
    s32 mTexture;                   /* 0x1C  what the picture has now, -1: none */
    s32 mSet;                       /* 0x20 */
    TexturePart mWhole;             /* 0x24  the picture's mWhole */
    f32 mWidth, mHeight;            /* 0x34 */
    f32 mScale;                     /* 0x3C */
    s32 mTurnsFar;                  /* 0x40  0: angles go up through 4096 */
    s32 mState;                     /* 0x44  where it was last, -1: in none */
    s16 mStateCount;                /* 0x48 */
    LayoutState* mStates;           /* 0x4C */
    s32 (*mShow)(struct LayoutShape* shape, s32 from, s32 to, f32 part);    /* 0x50  what lies between these two states */
} LayoutShape;
CHECK_SIZEOF(LayoutShape, 0x54);

/* One shape's part in a movement. */
typedef struct LayoutTrack {
    LayoutShape* mShape;            /* 0x00 */
    s32* mStart;                    /* 0x04  its orders in the file */
    s32 mAt;                        /* 0x08  the order it is at */
    s32 mWord;                      /* 0x0C  and that order */
    s32 mFrom, mTo;                 /* 0x10  states, -1: none; an event's second word is in mTo */
    s32 mLength;                    /* 0x18  of the order, in fifths of a frame */
    s32 mTime;                      /* 0x1C  since its start */
    s32 mTurnsFar;                  /* 0x20  for the shape */
} LayoutTrack;
CHECK_SIZEOF(LayoutTrack, 0x24);

typedef struct LayoutMove {
    s32 mName;                      /* 0x0 */
    s32 mTrackCount;                /* 0x4 */
    LayoutTrack* mTracks;           /* 0x8 */
    s32 mDone;                      /* 0xC  tracks that are at their end */
} LayoutMove;
CHECK_SIZEOF(LayoutMove, 0x10);

enum { kLayoutSets = 16 };

typedef struct LayoutData {
    u8 mVersion[4];                 /* 0x00  as in the file; the last three are its number */
    s32 mOrder;                     /* 0x04 */
    s32 mFlags;                     /* 0x08  what fn_7F2E7510 gave to its pictures */
    s32 mSetCount;                  /* 0x0C */
    s32 mSets[kLayoutSets];         /* 0x10  sets of textures it holds */
    s32 mShapeCount;                /* 0x50 */
    LayoutShape* mShapes;           /* 0x54 */
    s32 mMoveCount;                 /* 0x58 */
    LayoutMove* mMoves;             /* 0x5C */
} LayoutData;
CHECK_SIZEOF(LayoutData, 0x60);

/* The file: where its shapes, states and movements begin. */
typedef struct LayoutFile {
    s32 mVersion;                   /* 0x0 */
    s32 mShapes;                    /* 0x4 */
    s32 mStates;                    /* 0x8 */
    s32 mMoves;                     /* 0xC */
} LayoutFile;

LayoutData* fn_7F2E75B8(LayoutFile* file, s32 kind, s32 order, s32 flags);      /* makes one from its file; kind: the second argument of
                                                                                   fn_7F2E17D4 for its pictures. NULL: no memory */
void fn_7F2E76B8(LayoutData* layout);                                       /* frees it */
LayoutData* fn_7F2E7510(LayoutData* layout, s32 flags);                     /* sets flags of all its pictures */
LayoutData* fn_7F2E7560(LayoutData* layout, s32 flags);                     /* and clears them */
LayoutShape* fn_7F2E77DC(LayoutData* layout, s32 name);                     /* one of its shapes, or NULL */
MantisPicture* fn_7F2E781C(LayoutData* layout, s32 name);                   /* and its picture */

#endif
