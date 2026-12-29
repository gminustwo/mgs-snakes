#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Bullet.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/HitEffects.h"
#include "Game/Situation.h"
#include "Game/Target.h"
#include "Game/Walls.h"

/* Bullet.mFlags */
enum {
    kBulletSeen = 1,                /* a line is drawn */
    kBulletHitEffect = 2,
    kBulletHitEffect2 = 0x20,
    kBulletNoWalls = 0x10,
    kBulletHarmless = 0x80,
    kBulletKind100 = 0x100,         /* its target has kTargetHasParts as well */
    kBulletKind200 = 0x200,         /* its target's kind has one more bit */
    kBulletForward = 0x1000,        /* goes along the gun's z, not against its y */
    kBulletNoise5 = 0x4000,         /* the walls it hits make a noise */
    kBulletNoise = 0x6000
};

/* Bullet.mState */
enum {
    kBulletAtWall = 1,
    kBulletFoundWall = 2
};

/* A wall or floor of the map (the same struct as in Control.c), as far as it matters here. */
typedef struct Bullet {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Target mTarget;                 /* 0x1B0  the way it went in this frame */
    TargetDamage mDamage;           /* 0x270 */
    Vec4 mWallPlace;                /* 0x290  where it will meet a wall, or its end */
    Vec4 mBefore;                   /* 0x2A0  where it was a frame ago */
    Vec4 mStart;                    /* 0x2B0 */
    Vec4 x2c0_;                     /* 0x2C0  half a step after it */
    Matrix mGun;                    /* 0x2D0 */
    Prim* mPrim;                    /* 0x310 */
    u16 mFlags;                     /* 0x314  kBullet... */
    u16 mTime;                      /* 0x316  frames until it is at mWallPlace */
    u16 mFrames;                    /* 0x318  up to 2: then the line is shown */
    u16 mState;                     /* 0x31A */
    ControlWall mWall;              /* 0x31C  the one it meets */
    s32 mWallKinds;                 /* 0x36C */
    u32 mWallSort;                  /* 0x370  fn_7F10B744's result: 2: a floor (a guess) */
    s32 x374_;                      /* 0x374  1 */
    s32 mDistance;                  /* 0x378 */
    Vec4 mBouncePlace;              /* 0x37C  mWallPlace as it was at first */
    Vec4 mNormal;                   /* 0x38C  the wall's */
    s32 mIsOver;                    /* 0x39C */
    s32 mFramesOver;                /* 0x3A0 */
    s32 x3a4_;                      /* 0x3A4 */
    s32 mMeetsWall;                 /* 0x3A8 */
    s32 mRicochets;                 /* 0x3AC  how many are left */
    s32 mForce;                     /* 0x3B0  for the next one */
    s32 mSpeed;                     /* 0x3B4 */
    u8 x3b8_[8];
} Bullet;
CHECK_OFFSETOF(Bullet, mWall, 0x31C);
CHECK_SIZEOF(Bullet, 0x3C0);


static void BulletHits(Target* attack, Target* target, void* data) {
    Bullet* self = data;

    if (target->mName == 0xE1CD03) {
        return;
    }
    if ((u32)attack->mSide == 2) {
        Vec4 middle;

        TargetMiddle(&middle, target);
        if (fn_7F10B744(gShownGrounds, &attack->x80_, &middle, 0x10F, ~0x40000, ~0x40000)) {
            TargetForgetKind(attack, target);
            return;
        }
    }
    lbl_805577A0++;
    lbl_8055779C = 0;
    if (self->mFlags & kBulletSeen) {
        self->mPrim->mPoints[self->mPrim->mBuffer][2] = attack->x80_;
    }
    ActorEnd(self);
}

/* The mark on the wall (a guess). */
void BulletHitEffect2(Bullet* self) {
    Matrix at;
    ControlWall* wall;
    ControlWall* floor;
    s32 sort = self->mWallSort;

    if (!(self->mFlags & kBulletHitEffect2) || sort == 0) {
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

void BulletHitEffect(Bullet* self) {
    Matrix at;
    Vec4 way;
    s32 sort = self->mWallSort;
    s32 strength;

    if (!(self->mFlags & kBulletHitEffect) || sort == 0) {
        return;
    }
    at = self->mGun;
    at.mRow[3].x = self->mWallPlace.x;
    at.mRow[3].y = self->mWallPlace.y;
    at.mRow[3].z = self->mWallPlace.z;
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
    HitEffect(WallMaterial(self->mWallKinds), &at, &way);
    if (self->mFlags & kBulletNoise) {
        strength = 6;
        if (self->mFlags & kBulletNoise5) {
            strength = 5;
        }
        if (gHitResult >= 9) {
            strength = gHitResult;
        }
        NoiseMake(strength, &self->mWallPlace, self->mControl.mMapBit);
    }
}

static void BulletUpdate(Bullet* self) {
    Matrix place;

    if (!self->mIsOver) {
        if (self->mState & kBulletAtWall) {
            MapSetCurrent(gTextureSet);
            BulletHitEffect(self);
            BulletHitEffect2(self);
            TargetAimAtHeld((struct TargetHolder*)&self->mWall, &self->mTarget, self->mWallSort - 1);
            if (self->mRicochets > 0 && self->mMeetsWall == 1) {
                Matrix gun = self->mGun;

                gun.mRow[3].x = self->mBouncePlace.x;
                gun.mRow[3].y = self->mBouncePlace.y;
                gun.mRow[3].z = self->mBouncePlace.z;
                MirrorMatrix(&self->mNormal, &gun, &gun);
                if (self->mRicochets > 0) {
                    fn_7F09104C(&gun, self->mRicochets - 1, self->mForce, self->mSpeed);
                } else {
                    lbl_805577A4++;
                    lbl_8055779C++;
                }
            }
            self->mIsOver = 1;
            self->mFramesOver = 0;
            self->mControl.mStep = lbl_7F493220;
        } else {
            Vec4 from;
            Vec4 to;

            from = self->mControl.mPosition;
            fn_7F023170(&self->mControl);
            TransformGet(&place);
            to = self->mControl.mPosition;
            if (--self->mTime == 0) {
                if ((s8)self->mControl.mWallCount > 0) {
                    Vec4 wall;
                    f32 distance;

                    fn_7F10B7C4(&wall);
                    distance = VecDistance(&from, &self->mWallPlace);
                    if (VecDistance(&from, &wall) < distance) {
                        self->mWallPlace = wall;
                        fn_7F10B784(&self->mWall, &self->mWallKinds);
                        self->mWallSort = fn_7F10B7E4();
                    } else {
                        to = self->mWallPlace;
                    }
                } else {
                    to = self->mWallPlace;
                }
                self->mState |= kBulletAtWall;
            } else if ((s8)self->mControl.mWallCount > 0) {
                fn_7F10B784(&self->mWall, &self->mWallKinds);
                fn_7F10B7C4(&self->mWallPlace);
                self->mWallSort = fn_7F10B7E4();
                self->mState |= kBulletAtWall;
            }
            if (self->mState & kBulletAtWall) {
                self->mState &= ~kBulletAtWall;
                if (self->mMeetsWall == 1) {
                    Matrix gun;

                    MapSetCurrent(gTextureSet);
                    BulletHitEffect(self);
                    BulletHitEffect2(self);
                    gun = self->mGun;
                    gun.mRow[3].x = self->mBouncePlace.x;
                    gun.mRow[3].y = self->mBouncePlace.y;
                    gun.mRow[3].z = self->mBouncePlace.z;
                    MirrorMatrix(&self->mNormal, &gun, &gun);
                    if (self->mRicochets > 0) {
                        fn_7F09104C(&gun, self->mRicochets - 1, self->mForce, self->mSpeed);
                    } else {
                        lbl_8055779C++;
                        lbl_805577A4++;
                    }
                }
                self->mIsOver = 1;
                self->mFramesOver = 0;
                self->mControl.mStep = lbl_7F493220;
            }
            if (!(self->mFlags & kBulletHarmless)) {
                Target* target = &self->mTarget;

                TargetSetLine(target, &from, &to, gTextureSet);
                TargetAdd(target);
            }
            if (self->mFlags & kBulletSeen) {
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
                points[0] = self->mBefore;
                points[1] = from;
                points[2] = to;
                self->mBefore = from;
            }
        }
    } else {
        s32 frames = self->mFramesOver;

        if (frames == 0 && self->x374_ != 0) {
            self->mPrim->mFlags |= 0x3000;
        }
        if (frames >= 3) {
            ActorEnd(self);
        } else {
            self->mFramesOver = frames + 1;
        }
    }
}

static void BulletEnd(Bullet* self) {
    fn_7F023E10(&self->mControl);
    if (self->mFlags & kBulletSeen) {
        PrimDelete(self->mPrim);
    }
}

/* Where it goes, and which wall it will meet. */
static s32 BulletAim(Bullet* self, u32 range, u32 speed, s32 size) {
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
    if (!(flags & kBulletForward)) {
        way.x = way.z = 0.0f;
        way.y = -(f32)speed;
        TransformSet(gun);
        TransformDirections(&way, &way, 1);
        VecSetLength(&way, &control->mStep, VecLength(&way), speed);
        self->mStart = control->mPosition;
        control->mPosition.x += 0.5f * control->mStep.x;
        control->mPosition.y += 0.5f * control->mStep.y;
        control->mPosition.z += 0.5f * control->mStep.z;
        way.x = way.z = 0.0f;
        way.y = -(f32)range;
        TransformPoints(&way, &way, 1);
    } else {
        way.x = way.y = 0.0f;
        way.z = speed;
        TransformSet(gun);
        TransformDirections(&way, &way, 1);
        VecSetLength(&way, &control->mStep, VecLength(&way), speed);
        self->mStart = control->mPosition;
        control->mPosition.x += 0.5f * control->mStep.x;
        control->mPosition.y += 0.5f * control->mStep.y;
        control->mPosition.z += 0.5f * control->mStep.z;
        way.x = way.y = 0.0f;
        way.z = range;
        TransformPoints(&way, &way, 1);
    }
    self->mMeetsWall = 0;
    if (flags & kBulletNoWalls) {
        distance = range;
        self->mWallPlace = way;
        self->mWallKinds = 0;
        self->mWallSort = 0;
    } else if ((self->mWallSort = fn_7F10B744(control->mMap, &control->mPosition, &way, 0x10F, ~0x40000, ~0x40000)) != 0) {
        fn_7F10B7A4(&way);
        distance = VecLength(&way);
        fn_7F10B7C4(&self->mWallPlace);
        fn_7F10B784(&self->mWall, &self->mWallKinds);
        WallNormal(&self->mNormal, &self->mWall);
        VecNormalize(&self->mNormal, &self->mNormal);
        self->mState |= kBulletFoundWall;
        self->mMeetsWall = 1;
    } else {
        distance = range;
        self->mWallPlace = way;
        self->mWallKinds = 0;
    }
    self->mDistance = distance;
    self->mBouncePlace = self->mWallPlace;
    self->mTime = (s32)(distance / speed) + 1;
    if (flags & kBulletNoWalls) {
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

static void BulletMakeTarget(Bullet* self, s32 side, u32 size, s32 force, s32 weapon, s32 flags) {
    TargetDamage* damage;
    Target* target;
    Vec4 box;
    Vec4 push;

    target = &self->mTarget;
    damage = &self->mDamage;
    box.x = box.y = box.z = size;
    if (self->mFlags & kBulletKind100) {
        TargetInit(target, 0x5050400, gTextureSet, side, &box, &lbl_7F493220);
    } else {
        TargetInit(target, 0x5010400, gTextureSet, side, &box, &lbl_7F493220);
    }
    TargetSetName(target, weapon);
    if (flags & kBulletKind200) {
        TargetSetKind(target, 1ULL << weapon | 0x1000000000000000ULL);
    } else {
        TargetSetKind(target, 1ULL << weapon);
    }
    push = self->mControl.mStep;
    if (VecLength(&push) > 1000.0f) {
        VecSetLength(&push, &push, 0.0f, 1000.0f);
    }
    TargetSetDamage(target, damage, 0, 0xFF, 0, force, &push);
    TargetSetFunc(target, BulletHits, self);
}

/* Its line: from where it was two frames ago, brighter towards its head. */
static s32 BulletMakeLine(Bullet* self, Matrix* gun, u32 range, s32 flags) {
    Prim* prim;
    Vec4* points;
    PrimVertex* vertices;
    s32 i;

    prim = self->mPrim = PrimNew(0x110001, 1, 3, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mAlpha = 0x48;
    for (i = 0; i < 2; i++) {
        vertices = prim->mVertices[i];
        points = prim->mPoints[i];
        points[0] = points[1] = points[2] = lbl_7F493220;
        vertices[0].r = vertices[1].r = vertices[2].r = 0x82;
        vertices[0].g = vertices[1].g = vertices[2].g = 0x55;
        vertices[0].b = vertices[1].b = vertices[2].b = 0x2A;
        vertices[1].r = (u32)vertices[2].r / 2;
        vertices[1].g = (u32)vertices[2].g / 2;
        vertices[1].b = (u32)vertices[2].b / 2;
        vertices[0].r = vertices[0].g = vertices[0].b = 0;
        vertices[0].a = 0;
        vertices[1].a = 0x40;
        vertices[2].a = 0x80;
        vertices[0].q = vertices[1].q = vertices[2].q = 0x1000;
        vertices[0].mFlags = 0x8FFF;
        vertices[1].mFlags = 0xFFF;
        vertices[2].mFlags = 0xFFF;
    }
    PSMTX44Copy(&kIdentityMatrix, &prim->mMatrix);
    prim->mFlags |= 0x3000;
    return 0;
}

static s32 BulletInit(Bullet* self, Matrix* gun, s32 flags, s32 side, u32 size, s32 force, u32 range, u32 speed, s32 weapon, s32 ricochets) {
    self->mState = 0;
    self->mGun = *gun;
    self->mFlags = flags;
    if (BulletAim(self, range, speed, size) < 0) {
        return -1;
    }
    BulletMakeTarget(self, side, size, force, weapon, flags);
    self->x374_ = 1;
    self->mIsOver = 0;
    self->mRicochets = ricochets;
    self->x3a4_ = 0;
    self->x2c0_.x = self->mControl.mPosition.x;
    self->x2c0_.y = self->mControl.mPosition.y;
    self->x2c0_.z = self->mControl.mPosition.z;
    if (flags & kBulletSeen) {
        if (BulletMakeLine(self, gun, range, flags) < 0) {
            return -1;
        }
    }
    return 0;
}

void* NewBullet(Matrix* gun, s32 flags, s32 side, u32 size, s32 force, u32 range, u32 speed, s32 weapon, s32 ricochets) {
    Bullet* self = ActorNew(8, 0x2000, sizeof(Bullet), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BulletUpdate, (ActorFunc)BulletEnd);
        if (BulletInit(self, gun, flags, side, size, force, range, speed, weapon, ricochets) < 0) {
            ActorEnd(self);
            return NULL;
        }
        fn_7F2568E4(weapon);
    }
    return self;
}

void* fn_7F09104C(Matrix* gun, s32 ricochets, s32 force, s32 speed) {
    Bullet* self = NewBullet(gun, 0x8027, 1, 150, force, 20000, speed, 3, ricochets);

    if (self != NULL) {
        self->mSpeed = speed;
        self->mForce = force;
        self->mRicochets = ricochets;
    }
    return self;
}

s32 WallMaterial(s32 kinds) {
    return (u32)kinds >> 28;
}

void WallNormal(Vec4* to, const ControlWall* wall) {
    if (!wall->mIsFloor) {
        to->x = wall->z1 - wall->z0;
        to->y = 0.0f;
        to->z = wall->x0 - wall->x1;
    } else {
        to->x = wall->mNormalX;
        to->y = wall->mNormalY;
        to->z = wall->mNormalZ;
    }
}
