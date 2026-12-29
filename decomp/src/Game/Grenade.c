#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/ObjectDraw.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Bullet.h"
#include "Game/Control.h"
#include "Game/CountedExplosion.h"
#include "Game/Effects.h"
#include "Game/Grenade.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/LooseThing.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/MovingWalls.h"
#include "Game/Situation.h"
#include "Game/SnakeReset.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StunBlast.h"
#include "Game/Tank.h"
#include "Game/TankGrenade.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Game/WaterEntry.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Something thrown: it flies, bounces, rolls and goes off. */

enum { kChaffGrenade = 10, kStunGrenade = 11, kMagazine = 16, kFragGrenade = 17 };       /* gWeaponNames */

enum { kGrenades = 16, kGrenadeName = 0x2B, kTrailFrames = 60 };

enum {                              /* Grenade.mFlags */
    kGrenadeBounces = 1,            /* off mNormal */
    kGrenadeOnSlope = 2,
    kGrenadeHitSomebody = 4,
    kGrenadeLies = 8,
    kGrenadeCarried = 0x20,         /* guess: something may still move the place where it lies */
    kGrenadeInWater = 0x40,
    kGrenadeHeard = 0x80
};

enum { kGrenadeFlies = 0, kGrenadeRolls = 1 };      /* Grenade.mState; 2 to 4: on a part of the tank (TankGrenadeUpdate) */

typedef struct Grenade {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Control mControl;               /* 0x020 */
    Body mBody;                     /* 0x100 */
    Matrix mStart;                  /* 0x12C  where it was thrown */
    u8 x16c_[4];
    Target mAttack;                 /* 0x170  a line along its way */
    Target mTarget;                 /* 0x230  so that explosions reach it */
    s32 mSide;                      /* 0x2F0 */
    s32 mWeapon;                    /* 0x2F4 */
    s32 mMaps;                      /* 0x2F8 */
    s32 mFuse;                      /* 0x2FC */
    Vec4 mMiddle;                   /* 0x300  of the model */
    Vec4 mSlide;                    /* 0x310  down a slope */
    Vec4 mStepBefore;               /* 0x320 */
    Vec4 mNormal;                   /* 0x330 */
    s16 mSpin;                      /* 0x340 */
    s16 mWait;                      /* 0x342  below 0: frames until it hits anybody */
    s16 mBounces;                   /* 0x344 */
    s16 mFlags;                     /* 0x346 */
    Target* mHit;                   /* 0x348 */
    Angles mTurn;                   /* 0x34C */
    s32 x354_;                      /* 0x354  1: it has hit somebody */
    s32 mState;                     /* 0x358 */
    s16 mYaw;                       /* 0x35C  where it turns to while it rolls */
    s16 mFallTime;                  /* 0x35E  frames without ground */
    LooseThing mThing;              /* 0x360 */
    u8 x374_[0x10];
    s16 mLiesTime;                  /* 0x384 */
    s16 mThrown;                    /* 0x386  TankGrenadeUpdate's flags, */
    Vec4 mOnTank;                   /* 0x388  and where it lies on the tank */
    s32 mUnderWater;                /* 0x398  1: thrown there */
    Prim* mTrail;                   /* 0x39C  only in the fight with the tank */
    Vec4 mTrailEnds[4];             /* 0x3A0 */
    Vec4 mTrailMiddle;              /* 0x3E0 */
    Matrix mTrailMatrix;            /* 0x3F0 */
    Lighting mLighting;             /* 0x430 */
} Grenade;
CHECK_SIZEOF(Grenade, 0x4B0);
CHECK_OFFSETOF(Grenade, mTrailMatrix, 0x3F0);

typedef s32 (*GrenadeOnTankFunc)(Control* control, s32 fuse, s16* flags, s32* part, Vec4* local);
typedef s32 (*GrenadeHitManFunc)(Vec4* at, s16* flags);

extern s32 lbl_8057F960;            /* 1: Psycho Mantis sets them all off (Game/MantisBoss.c) */

void TargetTakePush(Target* attack, Target* target);        /* Game/Target.c */

static void GrenadeAddThing(Grenade* self, s32 weapon) {
    LooseThing* thing = &self->mThing;

    thing->mKind = weapon;
    thing->mPosition = &self->mControl.mPosition;
    thing->mStep = &self->mControl.mStep;
    LooseThingAdd(thing);
    lbl_80580949++;
}

static void GrenadeRemoveThing(Grenade* self) {
    LooseThingRemove(&self->mThing);
}

/* It flies against somebody. */
static void GrenadeAttackFunc(Target* attack, Target* target, void* data) {
    Grenade* self = data;
    Vec4 middle;

    TargetMiddle(&middle, target);
    if (fn_7F10B744(gShownGrounds, &attack->x80_, &middle, 0xF, 0x84, 0x84)) {
        TargetForgetKind(attack, target);
        return;
    }
    if (self->mFlags & kGrenadeHitSomebody) {
        target->mHit &= ~(attack->mFlags & kTargetKinds);
        target->mKind &= ~attack->mKind;
        return;
    }
    if (self->x354_ == 0) {
        self->x354_ = 1;
    }
    self->mNormal = attack->mSize;
    self->mFlags |= kGrenadeBounces;
    self->mHit = target;
    if (lbl_80556DEC < attack->x80_.y) {
        SoundPlayAt(0x69, &attack->x80_, 1);
    }
    self->mFlags |= kGrenadeHitSomebody;
}

/* An explosion or a kick sends it flying, another explosion sets it off soon. */
static void GrenadeTargetFunc(Target* attack, Target* target, void* data) {
    Grenade* self = data;
    TargetDamage damage __attribute__((aligned(16)));
    Vec4 step;

    if (attack->mKind & 0x203E0) {
        if (self->mFuse > 8) {
            self->mFuse = 8;
        }
        return;
    }
    if (!(attack->mKind & 0x80000000683FELL)) {
        target->mHit &= ~(attack->mFlags & kTargetKinds);
        target->mKind &= ~attack->mKind;
        return;
    }
    damage.x00_ = lbl_7F493220;
    target->mDamage = &damage;
    TargetTakePush(attack, target);
    step = damage.x00_;
    if (step.y < 0.0f) {
        step.y = -step.y;
    } else if (AbsF(step.y) < 0.1f) {
        step.y = 32.0f;
    }
    if (attack->mDamage != NULL && (attack->mDamage->x10_ & 4)) {
        PSVEC4Scale(&step, &step, 8.0f);
    }
    if (step.x < -128.0f) {
        step.x = -128.0f;
    }
    if (step.z < -128.0f) {
        step.z = -128.0f;
    }
    if (step.x > 128.0f) {
        step.x = 128.0f;
    }
    if (step.z > 128.0f) {
        step.z = 128.0f;
    }
    if (step.y > 128.0f) {
        step.y = 128.0f;
    }
    PSVEC4Add(&self->mControl.mStep, &step, &self->mControl.mStep);
    self->mStepBefore = self->mControl.mStep;
    target->mDamage = NULL;
    self->mState = kGrenadeFlies;
    self->mBounces = 0;
    self->mFlags &= ~(kGrenadeHeard | kGrenadeLies | kGrenadeOnSlope | kGrenadeBounces);
    self->mControl.mFlags |= 0x102;
    if (self->mWeapon == kMagazine) {
        self->mControl.mHeight = 40.0f;
    }
    ObjectUseTextures(self->mBody.mObject, gAllMaps);
    self->mFuse = 0;
}

static void GrenadeGoAlong(Grenade* self) {
    Vec4 place;

    if ((self->mFlags & kGrenadeCarried) && (self->mFlags & kGrenadeLies)) {
        if (fn_7F2BBB00(&place, self->mControl.mMap, &self->mControl.mPosition, 0, 0)) {
            self->mControl.mPosition = place;
            ObjectUseTextures(self->mBody.mObject, gAllMaps);
        } else {
            self->mFlags &= ~kGrenadeCarried;
        }
    }
}

/* Moves it and places its model. -1: it is gone. */
static s32 GrenadeMove(Grenade* self) {
    Vec4 place;
    Vec4 at;
    Vec4 offset;

    if (!(self->mFlags & kGrenadeLies) || (self->mFlags & kGrenadeCarried)) {
        if (self->mControl.mPosition.y > 0.0f) {
            self->mControl.mPosition.y = (s32)(0.999f + self->mControl.mPosition.y);
        } else {
            self->mControl.mPosition.y = (s32)self->mControl.mPosition.y;
        }
        fn_7F023170(&self->mControl);
    }
    GrenadeGoAlong(self);
    if (lbl_8057F958 != NULL &&
        ((GrenadeOnTankFunc)lbl_8057F958)(&self->mControl, self->mFuse, &self->mThrown, &self->mState, &self->mOnTank)) {
        self->mFlags |= kGrenadeLies;
    }
    if (ControlIsNowhere(&self->mControl)) {
        return -1;
    }
    if ((!(self->mFlags & kGrenadeLies) || (self->mFlags & kGrenadeCarried)) &&
        MapBoxHolds(gShownGrounds, &self->mControl.mPosition, 0xDDDDB2)) {
        return -1;
    }
    if (self->mThing.mFlags & 1) {
        return -1;
    }
    MatrixGetPlace(&self->mBody.mObject->mMatrix, &place);
    TransformMake(&place, &self->mTurn);
    TransformGet2(&self->mBody.mObject->mMatrix);
    TransformDirections(&self->mMiddle, &offset, 1);
    PSVEC4Subtract(&self->mControl.mPosition, &offset, &at);
    MatrixSetPlace(&at, &self->mBody.mObject->mMatrix);
    if (self->mFlags & kGrenadeLies) {
        if (self->mLiesTime < kTrailFrames) {
            self->mLiesTime++;
        }
    } else {
        self->mLiesTime = 0;
    }
    if (lbl_8057F958 != NULL && (self->mWeapon == kFragGrenade || self->mWeapon == kStunGrenade) && self->mWait >= 0 && self->mTrail != NULL) {
        self->mTrailMatrix = kIdentity;
        PSVEC4Add(&self->mTrailMatrix.mRow[3], &self->mTrailMiddle, &self->mTrailMatrix.mRow[3]);
        PSVEC4Add(&self->mTrailMatrix.mRow[3], &self->mControl.mPosition, &self->mTrailMatrix.mRow[3]);
        GrenadeTrailUpdate(self->mTrail, &self->mTrailMatrix, self->mTrailEnds, 1.0f);
    }
    if (self->mTrail != NULL && self->mLiesTime >= kTrailFrames) {
        PrimDelete(self->mTrail);
        self->mTrail = NULL;
    }
    return 0;
}

/* On a slope it rolls down, two millimeters a frame faster each time. */
static void GrenadeRoll(Grenade* self) {
    Vec4 normal;
    Vec4 step;
    s32 pitch;
    f32 length;

    normal.x = self->mControl.mFloor->mNormalX;
    normal.y = self->mControl.mFloor->mNormalY;
    normal.z = self->mControl.mFloor->mNormalZ;
    self->mNormal = normal;
    pitch = VecPitch(&normal) & 0xFFF;
    if (AngleBetween(pitch, 0x400) > 0x80 && AngleBetween(pitch, -0x400) > 0x80) {
        self->mFlags |= kGrenadeOnSlope;
        step = self->mControl.mStep;
        step.y = 0.0f;
        length = VecLength(&step);
        if (PSVECDotProduct(&normal, &step) < 0.0f) {
            length = 0.0f;
        }
        normal.y = 0.0f;
        VecSetLength(&normal, &step, 0.0f, 2.0f + length);
        self->mControl.mStep.x = step.x;
        self->mControl.mStep.z = step.z;
        self->mControl.mStep.y = 0.0f;
        self->mSlide = self->mControl.mStep;
    } else {
        self->mFlags &= ~kGrenadeOnSlope;
        self->mControl.mStep.y = 0.0f;
        self->mSlide = lbl_7F493220;
    }
}

/* It touches a wall or the ground: finds the normal, makes the noise, and lets it roll after the third time. */
static void GrenadeTouch(Grenade* self) {
    Vec4 normal;
    Vec4 at;
    s32 what;
    s32 maps;

    if (self->mControl.mWallCount == 0) {
        return;
    }
    if (self->mControl.mPosition.y > lbl_80556DEC && !(self->mFlags & kGrenadeLies)) {
        if (self->mWeapon != kMagazine) {
            SoundPlayAt(0x2B, &self->mControl.mPosition, 1);
        } else {
            SoundPlayAt(0x48, &self->mControl.mPosition, 0);
        }
    }
    what = fn_7F10B7E4();
    fn_7F10B7C4(&at);
    if (what == 1) {
        normal.x = self->mControl.mFloor->z1 - self->mControl.mFloor->z0;
        normal.y = 0.0f;
        normal.z = self->mControl.mFloor->x0 - self->mControl.mFloor->x1;
        self->mNormal = normal;
        self->mFlags |= kGrenadeBounces;
        return;
    }
    self->mFlags |= kGrenadeBounces;
    if (at.y < self->mControl.mPosition.y) {
        self->mBounces++;
        if (!(self->mFlags & kGrenadeHeard) && self->mBounces == 2) {
            maps = MapsAt(gAllMaps, &self->mControl.mPosition);
            if (maps != 0 && self->mControl.mPosition.y > lbl_80556DEC) {
                if (self->mWeapon != kMagazine) {
                    if (lbl_8057F95C == NULL || !((GrenadeHitManFunc)lbl_8057F95C)(&self->mControl.mPosition, &self->mThrown)) {
                        NoiseMake(6, &self->mControl.mPosition, maps);
                    }
                } else {
                    NoiseMakeBy(6, &self->mControl.mPosition, maps, 1);
                }
            }
            self->mFlags |= kGrenadeHeard;
        }
        if (self->mBounces >= 4 || self->mControl.mPosition.y < lbl_80556DEC) {
            self->mState = kGrenadeRolls;
            self->mFallTime = 0;
            if (self->mWeapon == kMagazine) {
                self->mYaw = rand() * 0xFFF;
            }
            self->mControl.mFlags &= ~0x102;
            GrenadeRoll(self);
            return;
        }
    }
    normal.x = self->mControl.mFloor->mNormalX;
    normal.y = self->mControl.mFloor->mNormalY;
    normal.z = self->mControl.mFloor->mNormalZ;
    self->mNormal = normal;
}

/* Whom a stun grenade stuns, and whom it only blinds (a guess). It reaches further in the easy games. */
static void GrenadeStun(Grenade* self) {
    s32 near, far;

    switch (gState->mDifficulty) {
    case 40:
    case 50:
        near = 6000;
        far = 12000;
        break;
    case 30:
        near = 8000;
        far = 16000;
        break;
    default:
        near = 16000;
        far = 32000;
        break;
    }
    fn_7F23ADAC(&self->mBody.mObject->mMatrix.mRow[3], self->mSide, near, near, 0, 0, kStunGrenade, 6);
    fn_7F23ADAC(&self->mBody.mObject->mMatrix.mRow[3], self->mSide, far, far, 0, 0, 0x2E, 6);
}

static void GrenadeUpdate(Grenade* self) {
    Vec4 way;
    Vec4 before;
    Vec4 moved;
    Vec4 step;
    s32 places[2];
    s32 maps;
    f32 water;
    f32 length;
    u32 shown;

    MapSetCurrent(gAllMaps);
    if (!fn_7F2BBBE0() && !GameStatus(0x40000000) && !(self->mThing.mFlags & 4)) {
        if (--self->mFuse <= 0 || (self->mThing.mFlags & 0x10) || lbl_8057F960) {
            switch (self->mWeapon) {
            case kMagazine:
                if (!(self->mFlags & kGrenadeLies)) {
                    goto move;
                }
                if (GrenadeMove(self) < 0) {
                    ActorEnd(self);
                    return;
                }
                goto end;
            case kChaffGrenade:
                if (self->mBody.mObject->mMatrix.mRow[3].y <= lbl_80556DEC && lbl_8058096C != NULL) {
                    lbl_8058096C(&self->mControl.mPosition, 0, 1000, 2000, 0, 0, kChaffGrenade, 9);
                    SoundPlayAt(0x882, &self->mControl.mPosition, 0);
                } else {
                    NewCountedExplosion(&self->mBody.mObject->mMatrix);
                }
                break;
            case kStunGrenade:
                if (self->mBody.mObject->mMatrix.mRow[3].y <= lbl_80556DEC && lbl_8058096C != NULL) {
                    lbl_8058096C(&self->mControl.mPosition, 0, 1000, 2000, 0, 0, kStunGrenade, 9);
                    SoundPlayAt(0x882, &self->mControl.mPosition, 0);
                } else {
                    NewStunBlast(&self->mBody.mObject->mMatrix);
                    GrenadeStun(self);
                }
                break;
            default: {
                s32 isQuiet = 0;

                isQuiet |= self->mSide == 1;

                if (self->mBody.mObject->mMatrix.mRow[3].y <= lbl_80556DEC && lbl_8058096C != NULL) {
                    lbl_8058096C(&self->mControl.mPosition, self->mSide, 1000, 2000, 40, 10, self->mWeapon, 1);
                } else {
                    fn_7F23ADAC(&self->mControl.mPosition, self->mSide, 2500, 5000, 40, 10, self->mWeapon, isQuiet);
                }
                break;
            }
            }
            ActorEnd(self);
            return;
        }
    }
move:
    if (self->mWait < 0) {
        self->mWait++;
    }
    switch (self->mState) {
    case 0:
    case 2:
    case 3:
    case 4:
        if (self->mFlags & kGrenadeBounces) {
            MirrorDirection(&self->mNormal, &self->mStepBefore, &way);
            way.y *= 0.5f;
            way.x /= 3.0f;
            way.z /= 3.0f;
            self->mControl.mStep = way;
            self->mSpin *= -1;
            self->mFlags &= ~kGrenadeBounces;
        }
        self->mStepBefore = self->mControl.mStep;
        before = self->mControl.mPosition;
        self->mTurn.x += self->mSpin;
        self->mTurn.y += self->mSpin;
        if (GrenadeMove(self) < 0) {
            ActorEnd(self);
            return;
        }
        GrenadeTouch(self);
        water = fn_7F0224C0(self->mControl.mPosition.x);
        if (before.y > water && self->mControl.mPosition.y <= water && self->mWeapon != kMagazine) {
            self->mControl.mPosition.y = water;
            lbl_8058096C(&self->mControl.mPosition, self->mSide, 750, 750, 40, 10, self->mWeapon, 9);
            SoundPlayAt(0x882, &self->mControl.mPosition, 0);
            ActorEnd(self);
        }
        PSVEC4Subtract(&self->mControl.mPosition, &before, &step);
        if (!(self->mFlags & kGrenadeInWater)) {
            if (WaterEntry(&before, &step, 75.0f, 125.0f)) {
                self->mFlags |= kGrenadeInWater;
            }
        }
        if (self->mControl.mPosition.y <= lbl_80556DEC) {
            if (self->mUnderWater == 0) {
                self->mControl.mStep.x = 0.0f;
                self->mControl.mStep.z = 0.0f;
                self->mControl.mStep.y = -8.0f;
            } else {
                self->mControl.mStep.y -= 2.7f;
            }
        } else if (lbl_8057F958 != NULL) {
            self->mControl.mStep.y += TankGrenadeGravity();
        } else {
            self->mControl.mStep.y -= 9.0f;
        }
        if (self->mWait >= 0) {
            TargetSetLine(&self->mAttack, &before, &self->mControl.mPosition, gAllMaps);
            TargetAdd(&self->mAttack);
        }
        break;
    case kGrenadeRolls:
        before = self->mControl.mPosition;
        if (self->mWeapon == kMagazine) {
            self->mControl.mHeight = 20.0f;
        }
        if (GrenadeMove(self) < 0) {
            ActorEnd(self);
            return;
        }
        if (!(self->mFlags & kGrenadeLies) && (self->mControl.mOnGround & 1)) {
            GrenadeRoll(self);
        }
        PSVEC4Subtract(&self->mControl.mPosition, &before, &moved);
        if (!(self->mFlags & kGrenadeOnSlope)) {
            self->mControl.mStep.x /= 1.5f;
            self->mControl.mStep.z /= 1.5f;
        }
        if (self->mWeapon == kMagazine) {
            self->mTurn.x = EaseAngleBy4(self->mTurn.x & 0xFFF, 0);
            self->mTurn.y = EaseAngleBy4(self->mTurn.y & 0xFFF, self->mYaw);
            self->mTurn.z = EaseAngleBy4(self->mTurn.z & 0xFFF, 0x400);
        } else {
            if (AbsF(moved.x) > 0.1f || AbsF(moved.z) > 0.1f) {
                self->mYaw = VecYaw(&moved) + 0x400;
            }
            self->mTurn.x = EaseAngleBy4(self->mTurn.x & 0xFFF, 0);
            self->mTurn.y = EaseAngleBy4(self->mTurn.y & 0xFFF, self->mYaw);
            moved.x = self->mControl.mStep.x;
            moved.y = 0.0f;
            moved.z = self->mControl.mStep.z;
            length = VecLength(&moved);
            self->mTurn.z += 4096.0f * length / 240.0f;
        }
        if (!(self->mFlags & kGrenadeLies)) {
            if (self->mControl.mOnGround & 1) {
                self->mControl.mStep.y = 0.0f;
                self->mFallTime = 0;
            } else if (++self->mFallTime >= 16) {
                self->mState = kGrenadeFlies;
                self->mBounces = 0;
                self->mFlags &= ~kGrenadeOnSlope;
                self->mControl.mFlags |= 0x102;
                if (self->mWeapon == kMagazine) {
                    self->mControl.mHeight = 40.0f;
                }
            }
            self->mControl.mStep.y -= self->mControl.mHeight - 8.0f;
            if (self->mControl.mFloor->mFlags & kMovingThing) {
                self->mFallTime = 16;
                return;
            }
            if (self->mFallTime > 0) {
                return;
            }
            if (AbsF(self->mControl.mStep.x) < 1.0f && AbsF(self->mControl.mStep.z) < 1.0f) {
                self->mControl.mStep = lbl_7F493220;
                self->mFlags |= kGrenadeCarried | kGrenadeLies;
            } else if (self->mControl.mWallCount != 0) {
                self->mControl.mStep = lbl_7F493220;
                self->mFlags |= kGrenadeCarried | kGrenadeLies;
            }
            if (self->mFlags & kGrenadeLies) {
                PlacesBeside(&self->mControl.mPosition, 0, 100, places);
                maps = MapBit(PlaceMap(places[0]));
                maps |= MapBit(PlaceMap(places[1]));
                shown = GroundsMaps(maps);
                ObjectUseTextures(self->mBody.mObject, shown);
            }
        }
        break;
    }
end:
    TargetSetPlace(&self->mTarget, &self->mControl.mPosition, gAllMaps);
    if (self->mThing.mFlags & 2) {
        self->mBody.mObject->mFlags |= 0x3000;
    }
}

static void GrenadeEnd(Grenade* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    TargetEnd(&self->mTarget);
    GrenadeRemoveThing(self);
    lbl_80580949--;
    if (self->mTrail != NULL) {
        PrimDelete(self->mTrail);
        self->mTrail = NULL;
    }
}

static s32 GrenadeInitControl(Grenade* self, s32 weapon, Matrix* at, Vec4* velocity) {
    Control* control = &self->mControl;
    Vec4 place;
    Vec4 offset;

    if (fn_7F022FB4(control, weapon, gAllMaps, 0) < 0) {
        return -1;
    }
    MatrixGetPlace(at, &place);
    TransformSet(at);
    TransformDirections(&self->mMiddle, &offset, 1);
    TransformDirections(velocity, &control->mStep, 1);
    PSVEC4Add(&place, &offset, &control->mPosition);
    if (fn_7F10B744(gShownGrounds, &control->mPosition, &place, 0xF, 0x84, 0x84)) {
        control->mPosition = place;
    }
    fn_7F023F7C(control, 40, 80, 80);
    control->x9c_ = 0x84;
    control->xb4_ = 0x2000084;
    control->mFlags |= 0x102;
    return 0;
}

static void GrenadeInitTargets(Grenade* self) {
    Vec4 size;
    Target* target = &self->mAttack;

    TargetInit(target, 0x5010401, gAllMaps, 2, &lbl_7F493220, &lbl_7F493220);
    TargetSetKind(target, 0x80000000000LL);
    TargetSetFunc(target, GrenadeAttackFunc, self);
    TargetSetName(target, kGrenadeName);
    self->mWait = -4;

    target = &self->mTarget;
    size.x = size.y = size.z = 40.0f;
    TargetInit(target, 0x2100001, gAllMaps, 3, &size, &lbl_7F493220);
    TargetSetFunc(target, GrenadeTargetFunc, self);
    TargetSetName(target, kGrenadeName);
    TargetAdd(target);
}

static Vec4 sFragMiddle = {29.5f, -110.5f, 20.5f, 0.0f};
static Vec4 sMagazineMiddle = {0.0f, 0.0f, 0.0f, 0.0f};
static Vec4 sOtherMiddle = {29.5f, -108.5f, 5.0f, 0.0f};
static f32 sTrailWidth = 0.025f;        /* of the model's size */

static s32 GrenadeInit(Grenade* self, Matrix* at, Vec4* velocity, s32 weapon, s32 model) {
    switch (weapon) {
    case kMagazine:
        self->mMiddle = sMagazineMiddle;
        break;
    case kFragGrenade:
        self->mMiddle = sFragMiddle;
        break;
    default:
        self->mMiddle = sOtherMiddle;
        break;
    }
    if (GrenadeInitControl(self, weapon, at, velocity) < 0) {
        return -1;
    }
    fn_7F04272C(&self->mBody, model, 0x32);
    if (self->mBody.mObject == NULL) {
        return -1;
    }
    fn_7F023E5C(&self->mControl, &self->mBody);
    self->mBody.mTextureSet = gAllMaps;
    self->mBody.mObject->mMatrix = *at;
    ObjectUseTextures(self->mBody.mObject, gAllMaps);
    GrenadeInitTargets(self);
    self->mHit = NULL;
    self->mState = kGrenadeFlies;
    GrenadeAddThing(self, weapon);
    if (at->mRow[3].y <= lbl_80556DEC) {
        self->mUnderWater = 1;
        self->mControl.mStep.x *= 0.3f;
        self->mControl.mStep.z *= 0.3f;
    } else {
        self->mUnderWater = 0;
    }
    switch (fn_7F022504()) {
    case 5:
    case 13:
    case 38:
    case 39:
        ObjectSetKind(self->mBody.mObject, 3);
        ObjectSetLighting(self->mBody.mObject, &self->mLighting);
        LightsAt(&self->mBody.mObject->mMatrix.mRow[3], &self->mLighting, &self->mBody.mObject->mLights);
        break;
    default:
        ObjectSetLighting(self->mBody.mObject, &self->mLighting);
        LightsAt(&self->mBody.mObject->mMatrix.mRow[3], &self->mLighting, &self->mBody.mObject->mLights);
        break;
    }
    return 0;
}

void* fn_7F23E814(Matrix* at, Vec4* velocity, s32 side, s32 weapon, s32 model, s32 fuse) {
    Grenade* self;
    LooseThing* thing;
    LooseThing* oldest;

    if (lbl_80580949 >= kGrenades) {
        oldest = NULL;
        for (thing = lbl_805809C0; thing != NULL; thing = thing->mNext) {
            if (gWeaponFlags[thing->mKind] & 0x2000) {
                oldest = thing;
            }
        }
        if (oldest != NULL) {
            oldest->mFlags |= 1;
        }
    }
    self = ActorNew(8, 0x2000, sizeof(Grenade), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GrenadeUpdate, (ActorFunc)GrenadeEnd);
        if (GrenadeInit(self, at, velocity, weapon, model) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mMaps = gAllMaps;
        self->mStart = *at;
        self->mSide = side;
        self->mWeapon = weapon;
        self->mFuse = fuse;
        if (self->mFuse == 0) {
            self->mFuse = 1;
        }
        self->mSpin = 0x60;
        fn_7F2568E4(weapon);
        if (lbl_8057F958 != NULL && (self->mWeapon == kFragGrenade || self->mWeapon == kStunGrenade)) {
            self->mTrail = GrenadeTrailNew(at);
            PSVEC4Scale(&self->mBody.mObject->mMin, &self->mTrailEnds[0], sTrailWidth);
            PSVEC4Scale(&self->mBody.mObject->mMax, &self->mTrailEnds[1], sTrailWidth);
            PSVEC4Scale(&self->mBody.mObject->mMin, &self->mTrailEnds[2], sTrailWidth);
            PSVEC4Scale(&self->mBody.mObject->mMax, &self->mTrailEnds[3], sTrailWidth);
            PSVEC4Add(&self->mTrailEnds[0], &self->mTrailEnds[1], &self->mTrailMiddle);
            PSVEC4Scale(&self->mTrailMiddle, &self->mTrailMiddle, -0.5f);
        }
    }
    return self;
}
