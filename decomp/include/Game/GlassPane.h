#ifndef GAME_GLASSPANE_H
#define GAME_GLASSPANE_H

#include "Engine/Actor.h"
#include "Engine/Object.h"
#include "Game/AimTarget.h"
#include "Game/BoxSweep.h"
#include "Game/MovingWalls.h"
#include "Game/Spots.h"
#include "Game/Target.h"

/* A pane of glass that shots break. The game's messages call it "NewPutGlassObject". It is made of a flat model: each triangle is a
 * piece that can crack and fall out by itself, with its broken edges and its falling dust (Game/GlassDust.c).
 * Its functions are in two source files: Game/GlassPaneMake.c has 7F327830-7F3291A4. */

typedef struct GlassPiece {
    s16 mState;                     /* 0x00  0: whole, 2 falls now, 3: gone */
    s16 mPoints[3];                 /* 0x02  the corners' numbers in the model, the last one first */
    Vec4* mCorners[3];              /* 0x08  in the model's points as floats, z made 0 */
    Vec4* mBackPoints;              /* 0x14  its strips in mEdges: 15 points on one side of the pane */
    PrimVertex* mBackVertices;      /* 0x18 */
    Vec4* mFrontPoints;             /* 0x1C  and 15 on the other */
    PrimVertex* mFrontVertices;     /* 0x20 */
    Vec4* mFacePoints;              /* 0x24  its 16 points in mFaces */
    PrimVertex* mFaceVertices;      /* 0x28 */
    struct GlassPiece* mNeighbors[3];       /* 0x2C  across each side, or NULL */
} GlassPiece;
CHECK_SIZEOF(GlassPiece, 0x38);

typedef struct GlassPane {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    CollideBox* mBoxes;             /* 0x020  what the dust falls on */
    s32 mMap;                       /* 0x024 */
    s32 mName;                      /* 0x028 */
    s32 x2c_;                       /* 0x02C  the script's 'O' */
    s32 x30_;                       /* 0x030  the script's 'W' */
    f32 mThickness;                 /* 0x034  half of it, 10 unless the script has 'K' */
    Target* mAttack;                /* 0x038  what hits it now, or NULL */
    Target mTarget;                 /* 0x040 */
    TargetDamage mDamage;           /* 0x100 */
    AimTarget mAim;                 /* 0x120 */
    Spot mSpot;                     /* 0x140 */
    Matrix mMatrix;                 /* 0x160 */
    Prim* mWhole;                   /* 0x1A0  the unbroken pane */
    Prim* mEdges;                   /* 0x1A4  the broken one */
    Prim* mFaces;                   /* 0x1A8 */
    Prim* mBroken;                  /* 0x1AC  with a third texture: shown behind the broken one (a guess) */
    Prim* x1b0_[3];                 /* 0x1B0 */
    u8 x1bc_[0x10];
    GlassPiece* mPieces;            /* 0x1CC */
    s16 mPieceCount;                /* 0x1D0 */
    s16 x1d2_;                      /* 0x1D2  how many frames the prims' two copies still differ */
    Model* mModel;                  /* 0x1D4 */
    void* mCv2;                     /* 0x1D8  a file of the kind 'c' ("CV2"), its points at 0x18 */
    void* mMarks;                   /* 0x1DC  a MarkedWall */
    s32 mModelName;                 /* 0x1E0 */
    s32 x1e4_;                      /* 0x1E4 */
    u8 x1e8_[4];
    s32 mDust;                      /* 0x1EC  splinters of each piece, 15 */
    Texture* mTexture;              /* 0x1F0  whole */
    Texture* mEdgeTexture;          /* 0x1F4 */
    Texture* mBrokenTexture;        /* 0x1F8  or NULL */
    struct DrawCall* mDrawCall;     /* 0x1FC */
    void* x200_;                    /* 0x200 */
    s32 mHasWall;                   /* 0x204  the script's 'c': nobody gets through while it is whole, */
    s32 mWallKind;                  /* 0x208  bits 28-31 of that wall's flags */
    s32 mStart;                     /* 0x20C  the script's 'B'. 1: some pieces are missing, 2: all */
    MovingWall* mWall;              /* 0x210 */
    Rider mRider;                   /* 0x214 */
    u8 x224_[0xC];
} GlassPane;
CHECK_SIZEOF(GlassPane, 0x230);
CHECK_OFFSETOF(GlassPane, mMatrix, 0x160);
CHECK_OFFSETOF(GlassPane, mPieces, 0x1CC);
CHECK_OFFSETOF(GlassPane, mStart, 0x20C);

/* Game/GlassPane.c */
void* NewGlassPane(s32 name, s32 map);                          /* 7F325F50  the script's command; NULL: no memory, or something is missing */
/* 7F32621C  without a script: for the road of the jeep chase. r4 goes to x1e4_ */
void* NewGlassPaneAt(s32 model, s32 r4, s32 texture, s32 edgeTexture, const Angles* rotation, Vec4* place, s32 dust);

/* Game/GlassHit.c */
void fn_7F326344(GlassPane* self);                              /* a frame of x1d2_: copies the shown points to the other buffers */
s32 fn_7F3270F8(GlassPane* self, s32 sound, s32 hasDust);       /* breaks most pieces, by chance; 1: there were some */
s32 fn_7F3271AC(GlassPane* self, s32 sound, s32 hasDust);       /* breaks all */
s32 fn_7F327254(GlassPane* self);                               /* how many whole pieces have three neighbors */
void fn_7F3272B0(void* wall, void* self, s32 value, s32 what);
void fn_7F327330(Target* attack, Target* target, void* self);

/* Game/GlassPaneMake.c. -1: it didn't work */
s32 fn_7F328754(GlassPane* self);                               /* its model and prims */
s32 fn_7F328808(GlassPane* self, s32 map);                      /* its target */
s32 fn_7F3289C8(GlassPane* self, s32 map);                      /* its wall */
s32 fn_7F328D3C(GlassPane* self, s32 map);                      /* its boxes */
s32 fn_7F328D90(GlassPane* self, s32 map);                      /* its marks */
void fn_7F328DF4(GlassPane* self);                              /* its spot */
void fn_7F328E5C(GlassPane* self);                              /* the pieces that are missing from the start */
s32 fn_7F328ED8(GlassPane* self, s32 map);                      /* reads the script */
void fn_7F3291A4(GlassPane* self);                              /* its messages */

#endif
