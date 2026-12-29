#ifndef GAME_PUTMAGAZINE_H
#define GAME_PUTMAGAZINE_H

#include "Engine/Actor.h"
#include "Engine/Instances.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Game/BoxSweep.h"
#include "Game/LightsScaled.h"
#include "Game/MeshMorph.h"
#include "Game/PutTools.h"
#include "Game/Spots.h"
#include "Game/Target.h"

/* Magazines that lie or stand around, with a cover that opens when they are shot at: they jump, fall and tip over, pages and paper dust fly.
   The game's messages call it NewPutMagazineObject. */

#define PI 3.1415927f

enum { kDust = 60, kPages = 20, kMagazineCopies = 3 };

/* The highest bits of the counters below. */
enum { kNothingMoves = 0x08000000 };

/* What the magazines and the dust have in common. */
typedef struct LooseSheet {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mSpeed;                    /* 0x10 */
    s16 mRoll, mYaw;                /* 0x20  4096 is a full turn; a roll of 1024 and more is upside down */
    s16 mRollSpeed, mYawSpeed;      /* 0x24 */
    s32 mState;                     /* 0x28  kMagazine.. or kDust.. */
} LooseSheet;
CHECK_SIZEOF(LooseSheet, 0x2C);

enum {                              /* LooseSheet.mState */
    kSheetRests = 0,
    kDustFalls = 1,
    kDustTips = 2,

    kMagazineNew = -1,              /* nobody has hit it */
    kMagazineOpens = -2,
    kMagazineSettles = 1,           /* it lies, and its cover still moves */
    kMagazineTips = 2,
    kMagazineFalls = 3,
    kMagazineDust = 4,              /* more: frames until then, in which it flies through everything */
    kMagazineFlies = 10
};

typedef struct Dust {
    LooseSheet mSheet;              /* 0x00 */
    Instance* mInstance;            /* 0x2C */
} Dust;
CHECK_SIZEOF(Dust, 0x30);

struct PutMagazines;

typedef struct Magazine {
    LooseSheet mSheet;              /* 0x000 */
    Object* mObject;                /* 0x02C  two parts, the second one is the cover */
    f32 mOpen, mOpenSpeed;          /* 0x030  radians, 0 to PI */
    Lighting mLighting;             /* 0x038 */
    u8 xb8_[8];
    Target mTargets[2];             /* 0x0C0  the magazine, the cover */
    TargetDamage mDamages[2];       /* 0x240 */
    MeshCopy mCopies[kMagazineCopies];      /* 0x280  the picture is moved on them: the first one's of the closed magazine, then the open one's */
    Model* mOpenModel;              /* 0x310  it gets that when it is hit first */
    struct PutMagazines* mOwner;    /* 0x314 */
    s16 mTitle;                     /* 0x318  0 to 8: which of the covers in the picture */
    s16 mWait;                      /* 0x31A  frames until it can be hit again */
    f32 mHeight;                    /* 0x31C */
    s32 mIsCounted;                 /* 0x320  in the owner's mHitCount */
    u8 x324_[0xC];
} Magazine;
CHECK_OFFSETOF(Magazine, mCopies, 0x280);
CHECK_SIZEOF(Magazine, 0x330);

typedef struct MagazinePage {
    s32 mTime;                      /* 0x00  left until it is turned; below -10: it is free */
    f32 mAngle;                     /* 0x04 */
    f32 mStep;                      /* 0x08 */
    Magazine* mMagazine;            /* 0x0C */
    MeshMorph* mMorph;              /* 0x10 */
    Object* mObject;                /* 0x14 */
} MagazinePage;
CHECK_SIZEOF(MagazinePage, 0x18);

/* The shapes that a page bends to, a file of the kind 'c'. */
typedef struct PageShapes {
    s32 x0_;
    s32 mCount;                     /* 0x04 */
    u8 x8_[8];
    struct {
        MorphShape mShape;          /* 0x00 */
        u8 x30_[8];
    } mShapes[1];                   /* 0x10 */
} PageShapes;

typedef struct PutMagazines {
    ActorListEnd mActor;            /* 0x0000  as much as an actor that has no owner needs */
    s32 mName;                      /* 0x0020  for messages */
    s32 mMap;                       /* 0x0024 */
    s32 mHitFunc;                   /* 0x0028  script functions: a magazine was hit first, */
    s32 mManyFunc;                  /* 0x002C  and the 11th was */
    u8 x30_[0x3C4];
    s32 x3f4_;                      /* 0x03F4  another list's counter: only its bit kNothingMoves is cleared, at the end */
    Instances* mDust2;              /* 0x03F8  every second one looks like this, */
    Instances* mDust1;              /* 0x03FC  or this */
    Dust mDust[kDust];              /* 0x0400 */
    s32 mDustNext;                  /* 0x0F40  | kNothingMoves */
    MagazinePage mPages[kPages];    /* 0x0F44 */
    s32 mPageFlags;                 /* 0x1124  kNothingMoves */
    Magazine* mMagazines;           /* 0x1128 */
    s32 mCount;                     /* 0x112C  | kNothingMoves */
    Model* mPageModel;              /* 0x1130 */
    Model* mDustModel;              /* 0x1134 */
    PageShapes* mPageShapes;        /* 0x1138 */
    u8 x113c_[8];
    s32 mBoxesNumber;               /* 0x1144  1: another kind of place, where all fall the same way */
    CollideBox* mBoxes;             /* 0x1148  what they fall on */
    Spot mSpot;                     /* 0x114C  what others hear or see of it */
    Vec4 mWay;                      /* 0x116C  where the magazines fly when they are hit */
    u8 x117c_[4];
    Target mTarget;                 /* 0x1180  a box around all */
    TargetDamage mDamage;           /* 0x1240 */
    s32 mHitCount;                  /* 0x1260 */
    s32 mIsMessy;                   /* 0x1264  the option 'a': all of them lie about after MagazinesScatter */
    u8 x1268_[8];
} PutMagazines;
CHECK_OFFSETOF(PutMagazines, mMagazines, 0x1128);
CHECK_SIZEOF(PutMagazines, 0x1270);

#define kSpotCalls 0x10000001       /* bits of mSpot.mValue: a noise is made as long as one of them is set */

extern PutMagazines* lbl_80581600;                              /* the newest one */

/* PutMagazine.c */
void MagazineFree(Magazine* magazine);                          /* 7F32BF34  not its memory */
void MagazinePageFree(MagazinePage* page);                      /* 7F32BFC8 */
void* NewPutMagazines(s32 name, s32 map);                       /* 7F32C240 */

/* PutMagazineMove.c */
f32 MagazineBox(Magazine* magazine, const Matrix* matrix, Vec4* size, Vec4* middle);    /* 7F32C2C8  returns how far it reaches down */
void MagazineDustUpdate(PutMagazines* self);                    /* 7F32CBDC */
void MagazinePagesUpdate(PutMagazines* self);                   /* 7F32CEF8 */
void MagazinePlaceParts(Magazine* magazine);                    /* 7F32D444  opened as far as it is */
void MagazinesUpdate(PutMagazines* self);                       /* 7F32D4FC */

/* PutMagazineHit.c */
void MagazineMoveTexture(Magazine* magazine, s32 copy);         /* 7F32DAA0  to its title */
s32 MagazineOpen(Magazine* magazine);                           /* 7F32DC24  -1: no memory */
void MagazineHit(Magazine* magazine);                           /* 7F32DD7C */

/* PutMagazineMake.c */
void MagazinesMakeSpot(PutMagazines* self);                     /* 7F32E0E4 */
void MagazinesScatterFirst(PutMagazines* self);                 /* 7F32E150 */
s32 MagazineMakeTarget(Magazine* magazine, Target* target, TargetDamage* damage, s32 map, s32 flags, Vec* min, Vec* max,
                       const Vec4* at);                         /* 7F32E2C8 */
s32 MagazinesFindBoxes(PutMagazines* self);                     /* 7F32E4B0  these four: 0, or -1 */
s32 MagazinesMakeDust(PutMagazines* self, s32 map);             /* 7F32E514 */
s32 MagazinesMakePages(PutMagazines* self);                     /* 7F32E668 */
s32 MagazinesMake(PutMagazines* self, s32 map);                 /* 7F32E6A8 */

/* PutMagazineScatter.c */
void MagazinesScatter(PutMagazines* self);                      /* 7F32EE2C  many lie on the floor at once */
void MagazinesMessages(PutMagazines* self);                     /* 7F32F430 */

#endif
