#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Bullet.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/SceneBullet.h"
#include "Game/Target.h"
#include "Game/Walls.h"

/* A shot in a cutscene: Game/Bullet.c without the line's start (0x10 bytes less from 0x2B0 on), and with lines of three colors. */

/* mFlags, as far as they matter here */
enum {
    kBulletSeen = 1,                /* a line is drawn */
    kBulletNoWalls = 0x10,
    kBulletGreen = 0x40,
    kBulletHarmless = 0x80,
    kBulletKind100 = 0x100,         /* its target has kTargetHasParts as well */
    kBulletKind200 = 0x200,         /* its target's kind has one more bit */
    kBulletRed = 0x400
};

/* mState */
enum {
    kBulletAtWall = 1,
    kBulletFoundWall = 2
};

typedef struct SceneBullet {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Target mTarget;                 /* 0x1B0  the way it went in this frame */
    TargetDamage mDamage;           /* 0x270 */
    Vec4 mWallPlace;                /* 0x290  where it will meet a wall, or its end */
    Vec4 mBefore;                   /* 0x2A0  where it was a frame ago */
    Vec4 x2b0_;                     /* 0x2B0  half a step after its start */
    Matrix mGun;                    /* 0x2C0 */
    Prim* mPrim;                    /* 0x300 */
    u16 mFlags;                     /* 0x304  kBullet... */
    u16 mTime;                      /* 0x306  frames until it is at mWallPlace */
    u16 mFrames;                    /* 0x308  up to 2: then the line is shown */
    u16 mState;                     /* 0x30A */
    ControlWall mWall;              /* 0x30C  the one it meets */
    s32 mWallKinds;                 /* 0x35C */
    u32 mWallSort;                  /* 0x360  fn_7F10B744's result: 2: a floor (a guess) */
    s32 x364_;                      /* 0x364  1 */
    s32 mDistance;                  /* 0x368 */
    Vec4 mBouncePlace;              /* 0x36C  mWallPlace as it was at first */
    Vec4 mNormal;                   /* 0x37C  the wall's */
    s32 mIsOver;                    /* 0x38C */
    s32 mFramesOver;                /* 0x390 */
    s32 x394_;                      /* 0x394 */
    s32 mMeetsWall;                 /* 0x398 */
    s32 mRicochets;                 /* 0x39C  how many are left */
} SceneBullet;
CHECK_OFFSETOF(SceneBullet, mWall, 0x30C);
CHECK_SIZEOF(SceneBullet, 0x3A0);

/* Bullet.c's: this file's own had the same names (a guess), and the linker kept one of each. They read this struct as if it were the
   other one, so most fields are wrong for them. That is the game's mistake. */
void BulletHits(Target* attack, Target* target, void* data);                /* 7F08FD88 */


static void SceneBulletUpdate(SceneBullet* self) {
    Matrix place;

    if (!self->mIsOver) {
        if (self->mState & kBulletAtWall) {
            BulletHitEffect((struct Bullet*)self);
            BulletHitEffect2((struct Bullet*)self);
            TargetAimAtHeld((struct TargetHolder*)&self->mWall, &self->mTarget, self->mWallSort - 1);
            if (self->mRicochets > 0 && self->mMeetsWall == 1) {
                Matrix gun = self->mGun;

                gun.mRow[3].x = self->mBouncePlace.x;
                gun.mRow[3].y = self->mBouncePlace.y;
                gun.mRow[3].z = self->mBouncePlace.z;
                MirrorMatrix(&self->mNormal, &gun, &gun);
                if (self->mRicochets > 0) {
                    SceneBulletFire(&gun, self->mRicochets - 1);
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

                    BulletHitEffect((struct Bullet*)self);
                    BulletHitEffect2((struct Bullet*)self);
                    gun = self->mGun;
                    gun.mRow[3].x = self->mBouncePlace.x;
                    gun.mRow[3].y = self->mBouncePlace.y;
                    gun.mRow[3].z = self->mBouncePlace.z;
                    MirrorMatrix(&self->mNormal, &gun, &gun);
                    if (self->mRicochets > 0) {
                        SceneBulletFire(&gun, self->mRicochets - 1);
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

        if (frames == 0 && self->x364_ != 0) {
            self->mPrim->mFlags |= 0x3000;
        }
        if (frames >= 3) {
            ActorEnd(self);
        } else {
            self->mFramesOver = frames + 1;
        }
    }
}

static void SceneBulletEnd(SceneBullet* self) {
    fn_7F023E10(&self->mControl);
    if (self->mFlags & kBulletSeen) {
        PrimDelete(self->mPrim);
    }
}

/* VecSetLength never sets the w that it makes longer. In the game it is a place in the code (7F3B3674, where TransformDirections goes on)
 * as a float, times the speed: endless from 2 on. The push of a hit gets it, and BloodSplash.c uses it there. */
#ifdef __MWERKS__
#define STEP_LEFT_W(step, speed)
#else
#define STEP_LEFT_W(step, speed) ((step).w = 2.48848372e38f * (speed))
#endif

/* Where it goes, and which wall it will meet. */
static s32 SceneBulletAim(SceneBullet* self, u32 range, u32 speed, s32 size) {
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
    way.x = way.y = 0.0f;
    way.z = speed;
    TransformSet(gun);
    TransformDirections(&way, &way, 1);
    VecSetLength(&way, &control->mStep, VecLength(&way), speed);
    STEP_LEFT_W(control->mStep, speed);
    control->mPosition.x += 0.5f * control->mStep.x;
    control->mPosition.y += 0.5f * control->mStep.y;
    control->mPosition.z += 0.5f * control->mStep.z;
    way.x = way.y = 0.0f;
    way.z = range;
    TransformPoints(&way, &way, 1);
    self->mMeetsWall = 0;
    if (flags & kBulletNoWalls) {
        distance = range;
        self->mWallPlace = way;
        self->mWallKinds = 0;
        self->mWallSort = 0;
    } else if ((self->mWallSort = fn_7F10B744(control->mMap, &control->mPosition, &way, 5, 0x44, 0x44)) != 0) {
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

static void SceneBulletMakeTarget(SceneBullet* self, s32 side, u32 size, s32 force, s32 weapon, s32 flags) {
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
#ifndef __MWERKS__
        /* here what SceneBulletAim left on the stack: the size if it looked for no wall, else again a place in the code */
        push.w = self->mFlags & kBulletNoWalls ? *(f32*)&size * 1000.0f : __builtin_inff();
#endif
    }
    TargetSetDamage(target, damage, 0, 0xFF, 0, force, &push);
    TargetSetFunc(target, BulletHits, self);
}

/* Its line: from where it was two frames ago, brighter towards its head. */
static s32 SceneBulletMakeLine(SceneBullet* self, const Matrix* gun, u32 range, s32 flags) {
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
        if (flags & kBulletGreen) {
            vertices[0].r = vertices[1].r = vertices[2].r = 0x40;
            vertices[0].g = vertices[1].g = vertices[2].g = 0xA4;
            vertices[0].b = vertices[1].b = vertices[2].b = 0x20;
            vertices[0].r = vertices[0].g = vertices[0].b = 0;
        } else if (flags & kBulletRed) {
            vertices[0].r = vertices[1].r = vertices[2].r = 0xFF;
            vertices[0].g = vertices[1].g = vertices[2].g = 0x40;
            vertices[0].b = vertices[1].b = vertices[2].b = 0x40;
            vertices[0].r = vertices[0].g = vertices[0].b = 0;
        } else {
            vertices[0].r = vertices[1].r = vertices[2].r = 0x82;
            vertices[0].g = vertices[1].g = vertices[2].g = 0x55;
            vertices[0].b = vertices[1].b = vertices[2].b = 0x2A;
            vertices[1].r = (u32)vertices[2].r / 2;
            vertices[1].g = (u32)vertices[2].g / 2;
            vertices[1].b = (u32)vertices[2].b / 2;
            vertices[0].r = vertices[0].g = vertices[0].b = 0;
        }
        vertices[0].a = 0xFF;
        vertices[1].a = 0xFF;
        vertices[2].a = 0xFF;
        vertices[0].q = vertices[1].q = vertices[2].q = 0x1000;
        vertices[0].mFlags = 0x8FFF;
        vertices[1].mFlags = 0xFFF;
        vertices[2].mFlags = 0xFFF;
    }
    PSMTX44Copy(&kIdentityMatrix, &prim->mMatrix);
    prim->mFlags |= 0x3000;
    return 0;
}

static s32 SceneBulletInit(SceneBullet* self, const Matrix* gun, s32 flags, s32 side, s32 size, s32 force, s32 range, s32 speed, s32 weapon,
                           s32 ricochets) {
    self->mState = 0;
    self->mGun = *gun;
    self->mFlags = flags;
    if (SceneBulletAim(self, range, speed, size) < 0) {
        return -1;
    }
    SceneBulletMakeTarget(self, side, size, force, weapon, flags);
    self->x364_ = 1;
    self->mIsOver = 0;
    self->mRicochets = ricochets;
    self->x394_ = 0;
    self->x2b0_.x = self->mControl.mPosition.x;
    self->x2b0_.y = self->mControl.mPosition.y;
    self->x2b0_.z = self->mControl.mPosition.z;
    if (flags & kBulletSeen) {
        if (SceneBulletMakeLine(self, gun, range, flags) < 0) {
            return -1;
        }
    }
    return 0;
}

void* NewSceneBullet(const Matrix* gun, s32 flags, s32 side, s32 size, s32 force, s32 range, s32 speed, s32 weapon, s32 ricochets) {
    SceneBullet* self = ActorNew(8, 0x2000, sizeof(SceneBullet), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneBulletUpdate, (ActorFunc)SceneBulletEnd);
        if (SceneBulletInit(self, gun, flags, side, size, force, range, speed, weapon, ricochets) < 0) {
            ActorEnd(self);
            return NULL;
        }
        fn_7F2568E4(weapon);
    }
    return self;
}

static s32 sSize = 500;
static s32 sForce = 1;
static s32 sRange = 20000;
static s32 sSpeed = 500;
static s32 sWeapon = 2;
static s32 sFlags = 0x8027;
static s32 sSide = 1;

void* SceneBulletFire(const Matrix* gun, s32 ricochets) {
    SceneBullet* self = NewSceneBullet(gun, sFlags, sSide, sSize, sForce, sRange, sSpeed, sWeapon, ricochets);

    if (self != NULL) {
        self->mRicochets = ricochets;
    }
    return self;
}
