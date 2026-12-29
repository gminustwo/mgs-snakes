#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AxisTurn.h"
#include "Game/Bullet.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/HexTiles.h"
#include "Game/HitEffects.h"
#include "Game/HitStreaks.h"
#include "Game/ShotStreaks.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Game/TwinGunShot.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* 0 to n - 1; rand gives 15 bits */
#define RANDOM(n) ((u32)(rand() * (n)) >> 15)

/* TwinGunShot.mFlags, those of Game/Bullet.c */
enum {
    kShotSeen = 1,                  /* a streak is drawn */
    kShotHitEffect = 2,
    kShotNoTiles = 4,
    kShotNoWalls = 0x10,
    kShotHitEffect2 = 0x20,
    kShotHarmless = 0x80,
    kShotParts = 0x100,             /* its target has kTargetHasParts as well */
    kShotForward = 0x1000,          /* goes along the gun's z, not against its y */
    kShotNoise5 = 0x4000,           /* the walls it hits make a noise */
    kShotNoise = 0x6000
};

typedef struct TwinGunShot {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Target mTarget;                 /* 0x1B0  the way it went in this frame */
    TargetDamage mDamage;           /* 0x270 */
    Vec4 mWallPlace;                /* 0x290  where it will meet a wall, or its end */
    Vec4 mBefore;                   /* 0x2A0  where it was a frame ago */
    Matrix mGun;                    /* 0x2B0 */
    Prim* mPrim;                    /* 0x2F0 */
    u16 mFlags;                     /* 0x2F4  kShot... */
    u16 mTime;                      /* 0x2F6  frames until it is at mWallPlace */
    u16 mFrames;                    /* 0x2F8  up to 2: then the streak is shown */
    u16 mIsAtWall;                  /* 0x2FA */
    ControlWall mWall;              /* 0x2FC  the one it meets */
    s32 mWallKinds;                 /* 0x34C */
    u32 mWallSort;                  /* 0x350  fn_7F10B744's result: 2: a floor (a guess) */
    u8 x354_[0xC];
} TwinGunShot;
CHECK_OFFSETOF(TwinGunShot, mWall, 0x2FC);
CHECK_SIZEOF(TwinGunShot, 0x360);

/* The four corners of a line as wide as this, as the camera sees it. */
static void StreakCorners(Vec4* corners, Vec4* from, Vec4* to, f32 width) {
    Vec4 a, b, way;

    TransformSet(&gChannels[0].mWorldToScreen);
    TransformPoints(from, &a, 1);
    TransformPoints(to, &b, 1);
    way.x = b.y * a.w - a.y * b.w;
    way.y = a.x * b.w - b.x * a.w;
    way.z = 0.0f;
    way.w = 0.0f;
    VecNormalize(&way, &way);
    a.x = -way.y;
    a.y = way.x;
    a.z = 0.0f;
    a.w = 0.0f;
    TransformSet(&gChannels[0].mCamera);
    TransformDirections(&way, &way, 1);
    TransformDirections(&a, &a, 1);
    PSVEC4Scale(&way, &way, width);
    PSVEC4Scale(&a, &a, width);
    PSVEC4Add(to, &way, &corners[0]);
    PSVEC4Subtract(to, &way, &corners[1]);
    PSVEC4Add(from, &way, &corners[2]);
    PSVEC4Subtract(from, &way, &corners[3]);
    PSVEC4Add(&corners[0], &a, &corners[0]);
    PSVEC4Add(&corners[1], &a, &corners[1]);
    PSVEC4Subtract(&corners[2], &a, &corners[2]);
    PSVEC4Subtract(&corners[3], &a, &corners[3]);
}

static void TwinGunShotHits(Target* attack, Target* target, void* data) {
    TwinGunShot* self = data;

    if (self->mFlags & kShotSeen) {
        self->mPrim->mPoints[self->mPrim->mBuffer][2] = attack->x80_;
    }
    ActorEnd(self);
}

/* The mark on the wall (a guess). */
static void TwinGunShotHitEffect2(TwinGunShot* self) {
    Matrix at;
    ControlWall* wall;
    ControlWall* floor;
    s32 sort = self->mWallSort;

    if (!(self->mFlags & kShotHitEffect2) || sort == 0) {
        return;
    }
    wall = &self->mWall;
    at = self->mGun;
    at.mRow[3].x = self->mWallPlace.x;
    at.mRow[3].y = self->mWallPlace.y;
    at.mRow[3].z = self->mWallPlace.z;
    if (sort == 2) {
        if (self->mWallKinds & 0x1000) {
            return;
        }
        floor = wall;
        wall = NULL;
    } else {
        if (self->mWallKinds & 0x1000) {
            return;
        }
        floor = NULL;
    }
    HitEffect2(WallMaterial(self->mWallKinds), &at, wall, floor);
}

#define DOT(a, b) ((a).x * (b).x + (a).y * (b).y + (a).z * (b).z)
#define MIRROR(row, normal, twice)      \
    (row).x -= (twice) * (normal).x;    \
    (row).y -= (twice) * (normal).y;    \
    (row).z -= (twice) * (normal).z

static void TwinGunShotHitEffect(TwinGunShot* self) {
    Matrix at[2];                   /* the gun as the wall mirrors it; the gun, moved to the wall */
    Vec4 way;
    f32 twice;                      /* how far it goes into the wall, there and back */
    s32 sort = self->mWallSort;
    s32 strength;

    if (!(self->mFlags & kShotHitEffect) || sort == 0) {
        return;
    }
    at[1] = self->mGun;
    at[1].mRow[3].x = self->mWallPlace.x;
    at[1].mRow[3].y = self->mWallPlace.y;
    at[1].mRow[3].z = self->mWallPlace.z;
    if (sort == 2) {
        if (self->mWallKinds & 0x200) {
            return;
        }
        way.x = self->mWall.mNormalX;
        way.y = self->mWall.mNormalY;
        way.z = self->mWall.mNormalZ;
    } else {
        if (self->mWallKinds & 0x200) {
            return;
        }
        way.x = self->mWall.z1 - self->mWall.z0;
        way.y = 0.0f;
        way.z = self->mWall.x0 - self->mWall.x1;
    }
    VecNormalize(&way, &way);
    if (self->mFlags & kShotNoise) {
        strength = 6;
        if (self->mFlags & kShotNoise5) {
            strength = 5;
        }
        NoiseMake(strength, &self->mWallPlace, self->mControl.mMapBit);
    }
    at[0] = at[1];
    twice = DOT(at[0].mRow[0], way);
    twice *= 2.0f;
    MIRROR(at[0].mRow[0], way, twice);
    twice = DOT(at[0].mRow[1], way);
    twice *= 2.0f;
    MIRROR(at[0].mRow[1], way, twice);
    twice = DOT(at[0].mRow[2], way);
    twice *= 2.0f;
    MIRROR(at[0].mRow[2], way, twice);
    PSVEC4Scale(&at[0].mRow[0], &at[0].mRow[0], -1.0f);
    PSVEC4Scale(&at[0].mRow[1], &at[0].mRow[1], -1.0f);
    PSVEC4Scale(&at[0].mRow[2], &at[0].mRow[2], -1.0f);
    NewHitStreaks(&at[0]);
    SoundPlayAt(0x489, &self->mWallPlace, 1);
}

static void TwinGunShotUpdate(TwinGunShot* self) {
    if (self->mIsAtWall) {
        if (!(self->mWallKinds & 0x1000000) && !(self->mFlags & kShotNoTiles)) {
            Matrix at = kIdentity;

            at.mRow[3] = self->mWallPlace;
            at.mRow[3].w = 1.0f;
            NewHexTiles(&at, 1.0f);
        }
        MapSetCurrent(gTextureSet);
        TwinGunShotHitEffect(self);
        TwinGunShotHitEffect2(self);
        TargetAimAtHeld((struct TargetHolder*)&self->mWall, &self->mTarget, self->mWallSort - 1);
        ActorEnd(self);
    } else {
        Vec4 from;
        Vec4 to;

        from = self->mControl.mPosition;
        fn_7F023170(&self->mControl);
        to = self->mControl.mPosition;
        if ((s8)self->mControl.mWallCount > 0) {
            fn_7F10B784(&self->mWall, &self->mWallKinds);
            fn_7F10B7C4(&self->mWallPlace);
            self->mWallSort = fn_7F10B7E4();
            self->mIsAtWall = 1;
        } else if (--self->mTime == 0) {
            to = self->mWallPlace;
            self->mIsAtWall = 1;
        }
        if (!(self->mFlags & kShotHarmless)) {
            Target* target = &self->mTarget;

            TargetSetLine(target, &from, &to, gTextureSet);
            TargetAdd(target);
        }
        if (self->mFlags & kShotSeen) {
            Vec4* points;

            to.w = from.w = 1.0f;
            if (self->mFrames < 2) {
                if (++self->mFrames == 2) {
                    self->mPrim->mFlags &= ~0x3000;
                }
                self->mBefore = from;
            }
            self->mPrim->mBuffer ^= 1;
            points = self->mPrim->mPoints[self->mPrim->mBuffer];
            StreakCorners(points, &self->mBefore, &to, 20.0f + (s32)RANDOM(5));
            self->mBefore = from;
        }
    }
}

static void TwinGunShotEnd(TwinGunShot* self) {
    fn_7F023E10(&self->mControl);
    if (self->mFlags & kShotSeen) {
        PrimDelete(self->mPrim);
    }
}

/* Where it goes, and which wall it will meet. */
static s32 TwinGunShotAim(TwinGunShot* self, u32 range, u32 speed, s32 size) {
    Matrix* gun;
    Control* control;
    s32 flags;
    Vec4 way;
    f32 distance;

    flags = self->mFlags;
    control = &self->mControl;
    gun = &self->mGun;
    if (fn_7F022FB4(control, 0, gTextureSet, 0) < 0) {
        return -1;
    }
    control->mPosition.x = gun->mRow[3].x;
    control->mPosition.y = gun->mRow[3].y;
    control->mPosition.z = gun->mRow[3].z;
    control->mRotation = control->mTurn = gNoAngles;
    if (!(flags & kShotForward)) {
        way.x = way.z = 0.0f;
        way.y = -(f32)speed;
        TransformSet(gun);
        TransformDirections(&way, &way, 1);
        VecSetLength(&way, &control->mStep, VecLength(&way), speed);
        way.x = way.z = 0.0f;
        way.y = -(f32)range;
        TransformPoints(&way, &way, 1);
    } else {
        way.x = way.y = 0.0f;
        way.z = speed;
        TransformSet(gun);
        TransformDirections(&way, &way, 1);
        VecSetLength(&way, &control->mStep, VecLength(&way), speed);
        way.x = way.y = 0.0f;
        way.z = range;
        TransformPoints(&way, &way, 1);
    }
    if (flags & kShotNoWalls) {
        distance = range;
        self->mWallPlace = way;
        self->mWallKinds = 0;
        self->mWallSort = 0;
    } else if ((self->mWallSort = fn_7F10B744(control->mMap, &control->mPosition, &way, 5, 0x44, 0x44)) != 0) {
        fn_7F10B7A4(&way);
        distance = VecLength(&way);
        fn_7F10B7C4(&self->mWallPlace);
        fn_7F10B784(&self->mWall, &self->mWallKinds);
    } else {
        distance = range;
        self->mWallPlace = way;
        self->mWallKinds = 0;
    }
    self->mTime = (s32)(distance / speed) + 1;
    if (flags & kShotNoWalls) {
        control->mFlags |= 0x403;
    } else {
        fn_7F023F7C(control, size, size, size * 2);
        control->xc0_ = 10;
        control->x9c_ |= 0x40;
        control->xb4_ |= 0x40;
        control->mFlags |= 0x102;
    }
    return 0;
}

static void TwinGunShotMakeTarget(TwinGunShot* self, s32 side, u32 size, s32 force, s32 weapon) {
    Vec4 box;
    Target* target;
    TargetDamage* damage;

    target = &self->mTarget;
    damage = &self->mDamage;
    box.x = box.y = box.z = size;
    if (self->mFlags & kShotParts) {
        TargetInit(target, 0x5050000, gTextureSet, side, &box, &lbl_7F493220);
    } else {
        TargetInit(target, 0x5010000, gTextureSet, side, &box, &lbl_7F493220);
    }
    TargetSetKind(target, 1ULL << weapon);
    TargetSetDamage(target, damage, 0, 0xFF, 0, force, &self->mControl.mStep);
    TargetSetFunc(target, TwinGunShotHits, self);
}

/* Its streak: from where it was two frames ago. */
static s32 TwinGunShotMakeLine(TwinGunShot* self, Matrix* gun, u32 range, s32 flags) {
    void* texture;
    Prim* prim;
    PrimVertex* vertex;
    Vec4* points;
    s32 i;
    f32 low = 0.0f;
    f32 high = 4096.0f;

    texture = TextureFind(0x36D73B);
    prim = self->mPrim = PrimNew(0xB0002, 1, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    for (i = 0; i < 2; i++) {
        vertex = prim->mVertices[i];
        points = prim->mPoints[i];
        points[0] = points[1] = points[2] = points[3] = lbl_7F493220;
        vertex[0].r = 0xC4;
        vertex[0].g = 0x80;
        vertex[0].b = 0x40;
        vertex[0].a = 0x80;
        vertex[1].r = 0xC4;
        vertex[1].g = 0x80;
        vertex[1].b = 0x40;
        vertex[1].a = 0x80;
        vertex[2].r = 0xC4;
        vertex[2].g = 0x80;
        vertex[2].b = 0x40;
        vertex[2].a = 0x80;
        vertex[3].r = 0xC4;
        vertex[3].g = 0x80;
        vertex[3].b = 0x40;
        vertex[3].a = 0x80;
        vertex[0].u = low;
        vertex[0].v = low;
        vertex[0].q = 0x1000;
        vertex[1].u = high;
        vertex[1].v = low;
        vertex[1].q = 0x1000;
        vertex[2].u = low;
        vertex[2].v = high;
        vertex[2].q = 0x1000;
        vertex[3].u = high;
        vertex[3].v = high;
        vertex[3].q = 0x1000;
        vertex[0].mFlags = 0x8FFF;
        vertex[1].mFlags = 0x8FFF;
        vertex[2].mFlags = 0xFFF;
        vertex[3].mFlags = 0xFFF;
    }
    PSMTX44Copy(&kIdentityMatrix, &prim->mMatrix);
    prim->mFlags |= 0x3000;
    return 0;
}

static s32 TwinGunShotInit(TwinGunShot* self, Matrix* gun, s32 flags, s32 side, u32 size, s32 force, u32 range, u32 speed, s32 weapon) {
    self->mGun = *gun;
    self->mFlags = flags;
    if (TwinGunShotAim(self, range, speed, size) < 0) {
        return -1;
    }
    TwinGunShotMakeTarget(self, side, size, force, weapon);
    if (flags & kShotSeen) {
        TwinGunShotMakeLine(self, gun, range, flags);
    }
    return 0;
}

void* NewTwinGunShot(Matrix* gun, s32 flags, s32 side, u32 size, s32 force, u32 range, u32 speed, s32 weapon) {
    TwinGunShot* self = ActorNew(8, 0x2000, sizeof(TwinGunShot), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TwinGunShotUpdate, (ActorFunc)TwinGunShotEnd);
        if (TwinGunShotInit(self, gun, flags, side, size, force, range, speed, weapon) < 0) {
            ActorEnd(self);
            return NULL;
        }
        fn_7F2568E4(weapon);
    }
    NewShotStreaks(gun);
    return self;
}

/* The barrels, one table for each of the two functions. */
static Vec4 sLeft1[3] = {
    {-1700.0f, -500.0f, -200.0f, 1.0f},
    {-1700.0f, -500.0f, 0.0f, 1.0f},
    {-1700.0f, -500.0f, 200.0f, 1.0f}
};
static Vec4 sRight1[3] = {
    {1700.0f, -500.0f, -200.0f, 1.0f},
    {1700.0f, -500.0f, 0.0f, 1.0f},
    {1700.0f, -500.0f, 200.0f, 1.0f}
};
static Vec4 sLeft2[3] = {
    {-1700.0f, -500.0f, -200.0f, 1.0f},
    {-1700.0f, -500.0f, 0.0f, 1.0f},
    {-1700.0f, -500.0f, 200.0f, 1.0f}
};
static Vec4 sRight2[3] = {
    {1700.0f, -500.0f, -200.0f, 1.0f},
    {1700.0f, -500.0f, 0.0f, 1.0f},
    {1700.0f, -500.0f, 200.0f, 1.0f}
};

void* fn_7F2D7790(const Matrix* at, s32 isRight, s32 barrel) {
    Vec4* barrels;
    Matrix gun, turn;

    if (isRight == 0) {
        barrels = sLeft1;
    } else {
        barrels = sRight1;
    }
    gun = *at;
    MatrixApply(&gun, &barrels[barrel], &gun.mRow[3]);
    if (isRight == 0) {
        MatrixAbout(&turn, 0.0f, 0.0f, 1.0f, TurnToRadians(-0x400));
    } else {
        MatrixAbout(&turn, 0.0f, 0.0f, 1.0f, TurnToRadians(0x400));
    }
    PSMTX44Concat(&turn, &gun, &gun);
    return NewTwinGunShot(&gun, kShotSeen | kShotHitEffect, 1, 100, 16, 40000, 1800, 0x33);
}

void* fn_7F2D78E4(const Matrix* at, s32 isRight, s32 barrel) {
    Vec4* barrels;
    Matrix gun, turn;

    if (isRight == 0) {
        barrels = sLeft2;
    } else {
        barrels = sRight2;
    }
    gun = *at;
    MatrixApply(&gun, &barrels[barrel], &gun.mRow[3]);
    if (isRight == 0) {
        MatrixAbout(&turn, 0.0f, 0.0f, 1.0f, TurnToRadians(-0x400));
    } else {
        MatrixAbout(&turn, 0.0f, 0.0f, 1.0f, TurnToRadians(0x400));
    }
    PSMTX44Concat(&turn, &gun, &gun);
    return NewTwinGunShot(&gun, kShotSeen | kShotHitEffect | kShotNoTiles, 1, 100, 16, 40000, 1800, 0x33);
}
