#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Bullet.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/HitEffects.h"
#include "Game/JeepSnake.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Game/WaterBlast.h"
#include "Game/WaterEntry.h"
#include "Runtime/Convert.h"

/* The bullet of most guns: Game/Bullet.c without the ricochets, but it falls into water and can be a model instead of a line. */

/* GunBullet.mFlags; the lower ones as in Game/Bullet.c */
enum {
    kBulletSeen = 1,                /* a line is drawn, */
    kBulletHitEffect = 2,
    kBulletNoWalls = 0x10,
    kBulletHitEffect2 = 0x20,
    kBulletGreen = 0x40,            /* the line's color; without this and the next one it is yellow */
    kBulletHarmless = 0x80,
    kBulletKind100 = 0x100,         /* its target has kTargetHasParts as well */
    kBulletKind200 = 0x200,         /* its target's kind has one more bit */
    kBulletRed = 0x400,
    kBulletForward = 0x1000,        /* goes along the gun's z, not against its y */
    kBulletNoise5 = 0x4000,         /* the walls it hits make a noise */
    kBulletNoise = 0x6000,
    kBulletModel = 0x8000           /* with kBulletSeen: or a model */
};

/* GunBullet.mState */
enum {
    kBulletAtWall = 1,
    kBulletInWater = 2
};

typedef struct GunBullet {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Target mTarget;                 /* 0x1B0  the way it went in this frame */
    TargetDamage mDamage;           /* 0x270 */
    Vec4 mWallPlace;                /* 0x290  where it will meet a wall, or its end */
    Vec4 mBefore;                   /* 0x2A0  where it was a frame ago */
    Matrix mGun;                    /* 0x2B0 */
    Prim* mPrim;                    /* 0x2F0 */
    u16 mFlags;                     /* 0x2F4  kBullet... */
    u16 mTime;                      /* 0x2F6  frames until it is at mWallPlace */
    u16 mFrames;                    /* 0x2F8  up to 2: then the line is shown */
    u16 mState;                     /* 0x2FA */
    Object* mObject;                /* 0x2FC  with kBulletModel */
    u8 x300_[8];
    ControlWall mWall;              /* 0x308  the one it meets */
    s32 mWallKinds;                 /* 0x358 */
    u32 mWallSort;                  /* 0x35C  fn_7F10B744's result: 2: a floor (a guess) */
    s32 mWaterFrames;               /* 0x360  since it is in the water */
    u8 x364_[0xC];
} GunBullet;
CHECK_OFFSETOF(GunBullet, mWall, 0x308);
CHECK_SIZEOF(GunBullet, 0x370);

static void GunBulletHits(Target* attack, Target* target, void* data) {
    GunBullet* self = data;

    if ((u32)attack->mSide == 2) {
        Vec4 middle;

        TargetMiddle(&middle, target);
        if (fn_7F10B744(gShownGrounds, &attack->x80_, &middle, 0xF, 0x44, 0x44)) {
            TargetForgetKind(attack, target);
            return;
        }
    }
    if ((self->mFlags & kBulletSeen) && (self->mFlags & kBulletModel)) {
        /* the model stays where it is */
    } else if (self->mFlags & kBulletSeen) {
        self->mPrim->mPoints[self->mPrim->mBuffer][2] = attack->x80_;
    }
    ActorEnd(self);
}

/* The mark on the wall (a guess). */
static void GunBulletHitEffect2(GunBullet* self) {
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

static void GunBulletHitEffect(GunBullet* self) {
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
    lbl_805803C0 = 0;
    if (sort == 2) {
        if (self->mWallKinds & 0x200) {
            return;
        }
        if ((self->mWallKinds & 0x100) && JeepSnakeIsThere()) {
            lbl_805803C0 = 1;
        }
        way.x = self->mWall.mNormalX;
        way.y = self->mWall.mNormalY;
        way.z = self->mWall.mNormalZ;
        if (self->mWallKinds & 0x1000000) {
            f32 y = way.y;

            way.y = way.z;
            way.z = y;
        }
    } else {
        if (self->mWallKinds & 0x200) {
            return;
        }
        if ((self->mWallKinds & 0x100) && JeepSnakeIsThere()) {
            lbl_805803C0 = 1;
        }
        way.x = self->mWall.z1 - self->mWall.z0;
        way.y = 0.0f;
        way.z = self->mWall.x0 - self->mWall.x1;
    }
    VecNormalize(&way, &way);
    HitEffect(WallMaterial(self->mWallKinds), &at, &way);
    lbl_805803C0 = 0;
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

static void GunBulletUpdate(GunBullet* self) {
    if (self->mState & kBulletAtWall) {
        MapSetCurrent(gTextureSet);
        GunBulletHitEffect(self);
        GunBulletHitEffect2(self);
        TargetAimAtHeld((struct TargetHolder*)&self->mWall, &self->mTarget, self->mWallSort - 1);
        ActorEnd(self);
    } else {
        Vec4 from;
        Vec4 to;
        Vec4 step;

        from = self->mControl.mPosition;
        fn_7F023170(&self->mControl);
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
        if (!(self->mState & kBulletInWater)) {
            PSVEC4Subtract(&to, &from, &step);
            if (WaterEntry(&from, &step, 25.0f, 75.0f)) {
                self->mState |= kBulletInWater;
                self->mWaterFrames = 1;
                if (lbl_80556DE8) {
                    SoundPlayAt(lbl_80556DE8, &from, 0);
                }
                if ((u32)self->mTarget.mSide == 1 && gState->x15b0_ == 1) {
                    if (gState->mDifficulty < 40) {
                        self->mTarget.mSide = 0;
                    }
                    self->mTarget.mSide |= 4;
                }
            }
        }
        if (self->mState & kBulletInWater) {
            if ((self->mWaterFrames & 1) && from.y > lbl_80556DEC - 3000.0f) {
                NewWaterStreak(&from, &to, AbsF((from.y - to.y) / self->mControl.mStep.y));
            }
            self->mWaterFrames++;
        }
        if (!(self->mFlags & kBulletHarmless)) {
            Target* target = &self->mTarget;

            TargetSetLine(target, &from, &to, gTextureSet);
            TargetAdd(target);
        }
        if ((self->mFlags & kBulletSeen) && (self->mFlags & kBulletModel)) {
            TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
            TransformToObject(self->mObject);
        } else if (self->mFlags & kBulletSeen) {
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
}

static void GunBulletEnd(GunBullet* self) {
    fn_7F023E10(&self->mControl);
    if ((self->mFlags & kBulletSeen) && (self->mFlags & kBulletModel)) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    } else if (self->mFlags & kBulletSeen) {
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
static s32 GunBulletAim(GunBullet* self, u32 range, u32 speed, s32 size) {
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
        STEP_LEFT_W(control->mStep, speed);
        way.x = way.z = 0.0f;
        way.y = -(f32)range;
        TransformPoints(&way, &way, 1);
    } else {
        way.x = way.y = 0.0f;
        way.z = speed;
        TransformSet(gun);
        TransformDirections(&way, &way, 1);
        VecSetLength(&way, &control->mStep, VecLength(&way), speed);
        STEP_LEFT_W(control->mStep, speed);
        way.x = way.y = 0.0f;
        way.z = range;
        TransformPoints(&way, &way, 1);
    }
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
    } else {
        distance = range;
        self->mWallPlace = way;
        self->mWallKinds = 0;
    }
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

static void GunBulletMakeTarget(GunBullet* self, s32 side, u32 size, s32 force, s32 weapon, s32 flags) {
    Target* target;
    TargetDamage* damage;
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
        /* here what GunBulletAim left on the stack: the flags if it looked for no wall, else a place in the code */
        s32 flags = self->mFlags;
        push.w = flags & kBulletNoWalls ? *(f32*)&flags * 1000.0f : __builtin_inff();
#endif
    }
    TargetSetDamage(target, damage, 0, 0xFF, 0, force, &push);
    TargetSetFunc(target, GunBulletHits, self);
}

/* Its line: from where it was two frames ago, brighter towards its head. */
static s32 GunBulletMakeLine(GunBullet* self, Matrix* gun, u32 range, s32 flags) {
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

static s32 GunBulletMakeModel(GunBullet* self) {
    self->mObject = ObjectNew(ResourceGet(ResourceId(0x512F7F, 'k')), 0x30, 0);
    if (self->mObject == NULL) {
        return -1;
    }
    ObjectShow(self->mObject);
    return 0;
}

static s32 GunBulletInit(GunBullet* self, Matrix* gun, u32 flags, s32 side, u32 size, u32 force, u32 range, u32 speed, s32 weapon) {
    self->mState = 0;
    self->mGun = *gun;
    self->mFlags = flags;
    if (flags & kBulletModel) {
        force = (s32)(0.25f * force);
        speed = TO_U32(0.75 * speed);
    }
    if (GunBulletAim(self, range, speed, size) < 0) {
        return -1;
    }
    GunBulletMakeTarget(self, side, size, force, weapon, flags);
    if ((flags & kBulletSeen) && (self->mFlags & kBulletModel)) {
        self->mControl.mRotation.z = 0x400;
        self->mControl.mTurn.z = 0x400;
        if (GunBulletMakeModel(self) < 0) {
            return -1;
        }
    } else if (flags & kBulletSeen) {
        if (GunBulletMakeLine(self, gun, range, flags) < 0) {
            return -1;
        }
    }
    return 0;
}

void* fn_7F27727C(Matrix* gun, s32 flags, s32 side, u32 size, s32 force, u32 range, u32 speed, s32 weapon) {
    GunBullet* self = ActorNew(8, 0x2000, sizeof(GunBullet), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GunBulletUpdate, (ActorFunc)GunBulletEnd);
        if (GunBulletInit(self, gun, flags, side, size, force, range, speed, weapon) < 0) {
            ActorEnd(self);
            return NULL;
        }
        fn_7F2568E4(weapon);
    }
    return self;
}
