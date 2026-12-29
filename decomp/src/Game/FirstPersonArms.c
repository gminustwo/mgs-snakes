#include "Game/FirstPersonArms.h"
#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Matrix.h"
#include "Engine/Pad.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/CameraWork.h"
#include "Game/Ground.h"
#include "Game/HeldGun.h"
#include "Game/Items.h"
#include "Game/SnakeActor.h"
#include "Game/Status.h"
#include "Game/WeaponUse.h"

enum { kArmsWeapons = 22, kUpperParts = 21, kParts = 55 };     /* from kUpperParts on: what the model has more than Snake's own (a guess) */

enum {                              /* *mState */
    kArmsHidden = 1,
    kArmsEnded = 2,                 /* told back: the motion has come to its end */
    kArmsAgain = 4,
    kArmsPlain = 0x10,              /* these say which place the arms have; the names of these are guesses */
    kArmsAim = 0x20,
    kArmsAim2 = 0x40,
    kArmsFollow = 0x80,             /* the parts below kUpperParts are posed like Snake's */
    kArmsOwnPlace = 0x100,          /* bits 12 to 15: the number in sOwnPlaces */
    kArmsNear = 0x200,
    kArmsNearer = 0x400
};

typedef struct FirstPersonArms {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Vec4 mStep;                     /* 0x05C */
    Vec4 mAt;                       /* 0x06C  follows gCameraFollowed */
    Vec4 mMove;                     /* 0x07C  how far the buttons push them */
    u8 x8c_[4];
    Target mTarget;                 /* 0x090 */
    TargetDamage mDamage;           /* 0x150 */
    Control* mControl;              /* 0x170 */
    Body* mOwner;                   /* 0x174  Snake's */
    Pad* mPad;                      /* 0x178 */
    s32 mWeapon;                    /* 0x17C */
    s32 mMotion;                    /* 0x180  that plays, -1: none */
    u8* mWanted;                    /* 0x184 */
    u8* mBlend;                     /* 0x188 */
    s16* x18c_;                     /* 0x18C */
    s32* mState;                    /* 0x190 */
    Angles mAngles;                 /* 0x194 */
    s32 mView;                      /* 0x19C */
    f32 mHeight;                    /* 0x1A0  of Snake above mAt; nobody uses it */
    s32 mRise;                      /* 0x1A4  frames until they are all the way up */
    s32 mFlags;                     /* 0x1A8  1: they begin at their place, 0x8000: they stay as they are */
    Camera* mCamera;                /* 0x1AC  the first person's, or NULL */
} FirstPersonArms;
CHECK_SIZEOF(FirstPersonArms, 0x1B0);
CHECK_OFFSETOF(FirstPersonArms, mTarget, 0x90);
CHECK_OFFSETOF(FirstPersonArms, mControl, 0x170);
CHECK_OFFSETOF(FirstPersonArms, mAngles, 0x194);

typedef struct ArmsHit {
    Vec4 mPush;                     /* 0x00 */
    u64 mKind;                      /* 0x10 */
    u8 mFrom, mTo;                  /* 0x18 */
    u8 x1a_, mForce;                /* 0x1A */
    f32 mMore;                      /* 0x1C */
    s32 mIsNew;                     /* 0x20 */
} ArmsHit;
CHECK_OFFSETOF(ArmsHit, mIsNew, 0x20);

/* The motions' numbers; 66: none. */
static s16 sNoWeapon[] = {0, 66, 66, 66, 66, 66, 0, 66, 66, 66, 66, 66};
static s16 sPistol[] = {0, 2, 3, 4, 66, 5, 0, 6, 7, 8, 66, 9};
static s16 sPistol2[] = {0, 2, 64, 65, 66, 5, 0, 6, 7, 8, 66, 9};
static s16 sRifle[] = {0, 2, 3, 4, 66, 5, 0, 6, 7, 8, 66, 9};
static s16 sThrown[] = {0, 10, 11, 12, 13, 14, 15, 16, 17};
static s16 sWeapon15[] = {0, 18, 19, 49, 21, 22, 0, 23, 24, 50, 26, 27};
static s16 sWeapon14[] = {0, 40, 42, 46, 66, 52, 0, 41, 51, 47, 66, 53};
static s16 sWeapon12[] = {0, 43, 66, 66, 66, 52, 66, 44, 66, 66, 66, 53};
static s16 sWeapon5[] = {0, 28, 29, 30, 66, 22, 0, 32, 33, 34, 66, 27};
static s16 sWeapon18[] = {0, 18, 19, 61, 21, 22, 0, 23, 24, 25, 26, 27};

static s16* sWeaponMotions[kArmsWeapons] = {
    sNoWeapon, sPistol, sRifle, sPistol, sNoWeapon, sWeapon5, sPistol, sPistol, sNoWeapon, sNoWeapon, sThrown,
    sThrown, sWeapon12, sNoWeapon, sWeapon14, sWeapon15, sThrown, sThrown, sWeapon18, sNoWeapon, sWeapon12, sNoWeapon
};
static s16 sMoreMotions[] = {1, 54, 55, 56, 57};

/* Where the arms are, seen from the eye; w: the camera looks up by that much. For each way to hold a weapon, and by SnakeStatus(0x20) */
static Vec4 sPlaces[] = {
    {0.0f, 500.0f, 240.0f, 0.0f},
    {3.0f, 550.0f, 301.0f, 0.0f},
    {-65.0f, 547.0f, 297.0f, 0.0f},
    {-65.0f, 552.0f, 352.0f, 0.0f},
    {15.0f, 521.0f, 94.0f, 0.0f},
    {-64.0f, 534.0f, 352.0f, 0.0f},
    {27.0f, 632.0f, 427.0f, 42.0f},
    {47.0f, 517.0f, 140.0f, 0.0f},
    {-45.0f, 559.0f, 14.0f, 0.0f},
    {-117.0f, 285.0f, 148.0f, 0.0f},
    {-84.0f, 192.0f, 28.0f, -23.0f},
    {-148.0f, 211.0f, -803.0f, 0.0f},
    {250.0f, 371.0f, 190.0f, 52.0f}
};
static Vec4 sPlacesAim2[] = {
    {3.0f, 550.0f, 301.0f, 0.0f},
    {-65.0f, 547.0f, 297.0f, 0.0f},
    {30.0f, 395.0f, 300.0f, 80.0f},
    {-65.0f, 552.0f, 352.0f, 0.0f},
    {-35.0f, 401.0f, 190.0f, 190.0f},
    {15.0f, 521.0f, 94.0f, 0.0f}
};
static Vec4 sPlacesAim[] = {
    {53.0f, 604.0f, -46.0f, 0.0f},
    {60.0f, 642.0f, -53.0f, 0.0f},
    {53.0f, 604.0f, -46.0f, 0.0f},
    {-8.0f, 404.0f, 140.0f, 0.0f},
    {47.0f, 492.0f, 96.0f, 0.0f},
    {-99.0f, 192.0f, -30.0f, -23.0f},
    {-33.0f, 203.0f, 283.0f, 0.0f}
};
static Vec4 sLowPlacesAim[] = {
    {-1.0f, 10.0f, 347.0f, 0.0f},
    {-5.0f, 0.0f, 347.0f, 0.0f},
    {-14.0f, 0.0f, 400.0f, 0.0f},
    {19.0f, 34.0f, 440.0f, 0.0f},
    {47.0f, 102.0f, 382.0f, 0.0f},
    {-70.0f, 119.0f, 579.0f, -87.0f},
    {31.0f, 168.0f, 792.0f, 0.0f}
};
static Vec4 sLowPlaces[] = {
    {0.0f, 0.0f, 0.0f, 0.0f},
    {52.0f, 115.0f, 558.0f, 0.0f},
    {-17.0f, 94.0f, 552.0f, 0.0f},
    {-14.0f, 101.0f, 552.0f, 0.0f},
    {14.0f, 140.0f, 472.0f, 0.0f},
    {-13.0f, 103.0f, 552.0f, 0.0f},
    {72.0f, 584.0f, 451.0f, 0.0f},
    {47.0f, 87.0f, 549.0f, 0.0f},
    {62.0f, 127.0f, 326.0f, 0.0f},
    {-117.0f, 285.0f, 148.0f, 0.0f},
    {-70.0f, 119.0f, 539.0f, -87.0f}
};
static Vec4 sLowPlacesAim2[] = {
    {52.0f, 140.0f, 558.0f, 0.0f},
    {-17.0f, 94.0f, 552.0f, 0.0f},
    {66.0f, 168.0f, 509.0f, 0.0f},
    {-14.0f, 101.0f, 552.0f, 0.0f},
    {47.0f, 102.0f, 537.0f, 0.0f},
    {-16.7f, 79.7f, 507.8f, 0.0f}
};

/* which of them, by weapon */
static s32 sPlaceOf[kArmsWeapons] = {0, 1, 2, 3, 0, 7, 12, 6, 0, 0, 8, 8, 9, 0, 10, 4, 8, 8, 4, 0, 11, 0};
static s32 sPlaceOfAim[kArmsWeapons] = {0, 0, 1, 2, 0, 4, 0, 0, 0, 0, 0, 0, 6, 0, 5, 3, 0, 0, 3, 0, 0, 0};
static s32 sPlaceOfAim2[kArmsWeapons] = {0, 0, 1, 3, 0, 4, 0, 0, 0, 0, 2, 2, 0, 0, 0, 5, 2, 2, 5, 0, 0, 0};

static Angles sTurns[] = {{0, 0, 0, 0}, {-69, 122, 0, 0}, {37, 210, 0, 0}, {-93, 56, 0, 0}, {678, 230, 0, 0}};
static s32 sTurnOf[kArmsWeapons] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 3, 0};
static s32 sLowTurnOf[kArmsWeapons] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2};

static Vec4 sOwnPlaces[] = {
    {0.0f, 500.0f, 0.0f, 0.0f},
    {29.0f, 353.0f, 94.0f, 0.0f},
    {336.0f, 494.0f, 15.0f, 0.0f},
    {0.0f, 500.0f, 0.0f, 0.0f},
    {0.0f, 500.0f, 240.0f, 0.0f},
    {81.0f, 298.0f, 94.0f, 0.0f}
};
static Vec4 sPlace = {0.0f, 0.0f, 0.0f, 0.0f};  /* the one they have now, on the way to the next */

static f32 sPitch;                  /* its w */
static ArmsHit sHit;
static s16* sMotions[3];            /* the weapon's from 0 on, nothing, the others from 12 on */
static Angles sTurn;                /* of part 6 (a guess: the chest) */

void fn_7F28DC5C(u64 kind, Vec4* push, s32 from, s32 to, s32 x16, s32 force, f32 more) {
    sHit.mPush = *push;
    sHit.mKind = kind;
    sHit.mFrom = from;
    sHit.mTo = to;
    sHit.x1a_ = x16;
    sHit.mForce = force;
    sHit.mMore = more;
    sHit.mIsNew = 1;
}

/* The body's frame when its first parts are to be Snake's: those behind them keep the way they hang on them. */
static void ArmsFollowSnake(Body* body) {
    Angles angles;
    Vec4 step;
    Matrix hangs[kParts];
    Matrix own;
    Matrix parent;
    Matrix now;
    BodyShadow* shadow;
    ObjectPart* part;
    ModelPart* model;
    s32 i;

    TransformGet2(&now);
    shadow = body->mShadow;
    body->mShadow = NULL;
    fn_7F0427FC(body);
    body->mShadow = shadow;
    angles.x = FirstPersonPitch[0].x;
    angles.y = 0;
    angles.z = 0;
    AnglesToTurnPitch(&angles, &SnakeActorPtr->mMotion->mTurns[1]);
    SnakeActorPtr->mMotion->mTurnedBones |= 2;
    PSVEC4Subtract(&now.mRow[3], &SnakeActorPtr->mObject->mMatrix.mRow[3], &step);
    for (i = kUpperParts; i < kParts; i++) {
        part = &body->mObject->mParts[i];
        model = part->mModel;

        own = part->mMatrix;
        parent = body->mObject->mParts[model->mParent].mMatrix;
        MatrixSetPlace(&lbl_7F493220, &own);
        MatrixSetPlace(&lbl_7F493220, &parent);
        MatrixInvert(&parent, &parent);
        PSMTX44Concat(&parent, &own, &hangs[i]);
    }
    body->mObject->mMatrix = SnakeActorPtr->mObject->mMatrix;
    PSVEC4Add(&body->mObject->mMatrix.mRow[3], &step, &body->mObject->mMatrix.mRow[3]);
    for (i = 0; i < kParts; i++) {
        part = &body->mObject->mParts[i];
        model = part->mModel;

        if (i < kUpperParts) {
            part->mMatrix = SnakeActorPtr->mObject->mParts[i].mMatrix;
        } else {
            parent = body->mObject->mParts[model->mParent].mMatrix;
            PSMTX44Concat(&parent, &hangs[i], &part->mMatrix);
            MatrixApply(&parent, &part->x120_, &part->mMatrix.mRow[3]);
        }
        PSVEC4Add(&part->mMatrix.mRow[3], &step, &part->mMatrix.mRow[3]);
    }
}

static void ArmsSetWeapon(FirstPersonArms* self, s32 weapon) {
    sMotions[0] = sWeaponMotions[weapon];
    sMotions[2] = sMoreMotions;
    self->mWeapon = weapon;
    self->mMotion = -1;
}

/* NULL: he doesn't look through his own eyes */
static Vec4* ArmsPlaces(s32 state) {
    Vec4* places = NULL;

    if (SnakeStatus(0x2000000000LL, 0)) {
        if (SnakeStatus(0x20, 0)) {
            if (state & kArmsAim2) {
                places = sLowPlacesAim2;
            } else if (state & kArmsAim) {
                places = sLowPlacesAim;
            } else {
                places = sLowPlaces;
            }
        } else {
            if (state & kArmsAim2) {
                places = sPlacesAim2;
            } else if (state & kArmsAim) {
                places = sPlacesAim;
            } else {
                places = sPlaces;
            }
        }
    }
    return places;
}

static void ArmsPlayMotion(FirstPersonArms* self) {
    s32 wanted, state, weapon, blend, x18c;

    if (self->mFlags & 0x8000) {
        return;
    }
    state = *self->mState;
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        state |= kArmsEnded;
    } else {
        state &= ~kArmsEnded;
    }
    weapon = SnakeStance();
    if (weapon != self->mWeapon) {
        ArmsSetWeapon(self, weapon);
    }
    wanted = *self->mWanted;
    x18c = *self->x18c_;
    blend = *self->mBlend;
    if (wanted == 66) {
        wanted = 0;
    }
    if (self->mMotion != wanted || (state & kArmsAgain)) {
        state &= ~kArmsAgain;
        if (!(gWeaponFlags[weapon] & 0x2000)) {
            if (wanted == 5 || wanted == 11 || self->mMotion == 5 || self->mMotion == 11) {
                blend = 10;
            }
        }
        if (wanted >= 12) {
            fn_7F042C94(&self->mBody, 0, sMotions[2][wanted - 12], x18c, 0xFFFFF, blend * 5);
        } else {
            fn_7F042C94(&self->mBody, 0, sMotions[0][wanted], x18c, 0xFFFFF, blend * 5);
        }
        self->mMotion = wanted;
    }
    *self->mState = state;
}

static void ArmsChoosePlace(FirstPersonArms* self) {
    s32 which, turn, state, weapon;
    Vec4* places;
    Vec4 at;

    if (self->mFlags & 0x8000) {
        return;
    }
    state = *self->mState;
    if (state & kArmsHidden) {
        self->mBody.mObject->mFlags |= kObjectNotIn << self->mView;
    } else {
        self->mBody.mObject->mFlags &= ~(kObjectNotIn << self->mView);
    }
    weapon = SnakeStance();
    if (self->mCamera != NULL && self->mCamera->mIsOn) {
        if (state & kArmsOwnPlace) {
            which = (state >> 12) & 0xF;
            places = sOwnPlaces;
            turn = sTurnOf[13];
        } else {
            if (state & kArmsPlain) {
                which = 0;
            } else if (state & kArmsAim2) {
                which = sPlaceOfAim2[weapon];
            } else if (state & kArmsAim) {
                which = sPlaceOfAim[weapon];
            } else {
                which = sPlaceOf[weapon];
            }
            places = ArmsPlaces(state);
            if (SnakeStatus(0x20, 0)) {
                turn = sLowTurnOf[SnakeStance()];
            } else {
                turn = sTurnOf[SnakeStance()];
            }
        }
        at = places[which];
        if (state & kArmsNearer) {
            at.z += 200.0f;
        } else if (state & kArmsNear) {
            at.z += 100.0f;
        }
        if (self->mFlags & 1) {
            sPlace = at;
            sPitch = places[which].w;
            sTurn = sTurns[turn];
            self->mFlags &= ~1;
        } else {
            EaseFAllBy4(&sPlace, &at, 3);
            sPitch = EaseFBy4(sPitch, places[which].w);
            EaseAnglesBy4(&sTurn, &sTurns[turn], 3);
        }
    } else {
        self->mFlags |= 1;
    }
    *self->mState = state & 0xFFFF088F;
}

static void ArmsMove(FirstPersonArms* self) {
    Matrix now;
    Vec4 push;
    Vec4 way;
    Vec4 at;
    Vec4 eye;
    Vec4 place;
    Vec4 turn;
    Angles angles;
    Pad* pad;

    EaseFAllBy4(&self->mAt, &gCameraFollowed[0], 3);
    EaseAnglesBy4(&self->mAngles, &FirstPersonPitch[0], 3);
    if (self->mCamera != NULL && self->mCamera->mIsOn) {
        TransformMake(&lbl_7F493220, &self->mAngles);
        pad = self->mPad;
        way = lbl_7F493220;
        if (pad->mButtons & 0xF000) {
            push = way;
            if (pad->mButtons & 0x2000) {
                push.x = -16.0f;
            } else if (pad->mButtons & 0x8000) {
                push.x = 16.0f;
            }
            if (pad->mButtons & 0x1000) {
                push.y = 16.0f;
            } else if (pad->mButtons & 0x4000) {
                push.y = -16.0f;
            }
            TransformDirections(&push, &way, 1);
        }
        EaseFAllBy16(&self->mMove, &way, 3);
        TransformGet2(&now);
        TransformSet(&now);
        TransformDirections(&sPlace, &place, 1);
        eye = gCameraFollowed[0];
        PSVEC4Subtract(&self->mAt, &place, &at);
        self->mHeight = EaseFBy8(self->mHeight, self->mOwner->mObject->mMatrix.mRow[3].y - at.y);
        PSVEC4Add(&at, &self->mMove, &at);
        angles = self->mAngles;
        if (--self->mRise > 0) {
            at.y -= 2.0f * self->mRise;
            angles.x = EaseAngleBy4(angles.x, angles.x + self->mRise * 2);
        }
        if (sTurn.y != 0) {
            AnglesToTurn(&sTurn, &turn);
        } else {
            AnglesToTurnPitch(&sTurn, &turn);
        }
        self->mBody.mMotion->mTurns[6] = turn;
        self->mBody.mMotion->mTurnedBones |= 1 << 6;
        TransformMake(&at, &angles);
        self->mCamera->mEye = eye;
        self->mCamera->mAngles.x = FirstPersonPitch[0].x + (s32)sPitch;
        if (self->mCamera->mAngles.x > 0x3FF) {
            self->mCamera->mAngles.x = 0x3FF;
        } else if (self->mCamera->mAngles.x < -0x3FF) {
            self->mCamera->mAngles.x = -0x3FF;
        }
        self->mCamera->mAngles.y = FirstPersonPitch[0].y;
        if (SnakeStance() == 2 && fn_7F24BF10()) {
            self->mOwner->mObject->mFlags &= ~0x1000000;
        } else {
            self->mOwner->mObject->mFlags |= 0x1000000;
        }
    } else {
        TransformSet(&self->mOwner->mObject->mMatrix);
        self->mBody.mObject->mFlags |= kObjectNotIn << self->mView;
        self->mRise = 16;
        self->mHeight = 0.0f;
        self->mOwner->mObject->mFlags |= 0x1000000;
    }
    if (*self->mState & kArmsFollow) {
        ArmsFollowSnake(&self->mBody);
    } else {
        fn_7F0427FC(&self->mBody);
    }
    self->mBody.mObject->mMatrix = self->mOwner->mObject->mMatrix;      /* TransformSet's place was only for the parts */
    *self->mState &= ~kArmsFollow;
    ObjectSetLighting(self->mBody.mObject, self->mOwner->mObject->mLight);
    self->mBody.mObject->mLights = self->mOwner->mObject->mLights;
}

/* The line has met a target. With something of the map between them the hit is taken back; else the vibration loses its flag 0x2000. */
static void ArmsHitFunc(Target* attack, Target* target, void* data) {
    FirstPersonArms* self = data;

    if (!(target->mFlags & 0x40) && fn_7F10B744(self->mControl->mMap, &attack->mPosition, &target->mPosition, 0xF, 0, 0)) {
        if (target->mKind == attack->mKind) {
            target->mHit &= ~1LL;
        }
        target->mKind &= ~attack->mKind;
    } else {
        VibrationControlClearFlags(&lbl_80580B64->mVibration, 0x2000);
    }
}

static void ArmsAttack(FirstPersonArms* self) {
    Target* target;
    ArmsHit* hit = &sHit;
    Vec4 from;
    Vec4 to;
    Vec4 way;

    if (hit->mIsNew == 0) {
        return;
    }
    hit->mIsNew = 0;
    target = &self->mTarget;
    TargetSetKind(target, hit->mKind);
    TargetSetDamage(target, &self->mDamage, 3, 0xFF, hit->x1a_, hit->mForce, &hit->mPush);
    MatrixGetPlace(&self->mBody.mObject->mParts[hit->mFrom].mMatrix, &from);
    MatrixGetPlace(&self->mBody.mObject->mParts[hit->mTo].mMatrix, &to);
    PSVEC4Subtract(&to, &from, &way);
    VecSetLength(&way, &way, 0.0f, hit->mMore + VecLength(&way));
    PSVEC4Add(&from, &way, &to);
    TargetSetLine(target, &from, &to, self->mControl->mMapBit);
    TargetAdd(target);
}

static void FirstPersonArmsUpdate(FirstPersonArms* self) {
    ArmsChoosePlace(self);
    ArmsMove(self);
    ArmsAttack(self);
    ArmsPlayMotion(self);
}

static void FirstPersonArmsEnd(FirstPersonArms* self) {
    fn_7F042AAC(&self->mBody);
    lbl_80580B5C = NULL;
}

static void ArmsSetTarget(FirstPersonArms* self) {
    Target* target = &self->mTarget;

    TargetInit(target, kTargetAttacks | kTargetHasParts | kTargetLine, 0, 2, &lbl_7F493220, &lbl_7F493220);
    TargetSetFunc(target, ArmsHitFunc, self);
    sHit.mIsNew = 0;
}

static s32 FirstPersonArmsSetUp(FirstPersonArms* self, s32 r4, s32 model, s32 motions) {
    Body* body = &self->mBody;

    fn_7F04272C(body, model, 0x122);
    fn_7F042C2C(body, 1, motions, 0);
    fn_7F042B6C(body, &self->mStep);
    if (self->mOwner->mObject != NULL) {
        ObjectSetLighting(body->mObject, self->mOwner->mObject->mLight);
        if (body->mShadow != NULL) {
            body->mShadow->mLight = self->mOwner->mObject->mLight;
        }
    } else if (self->mOwner->mShadow != NULL) {
        ObjectSetLighting(body->mObject, self->mOwner->mShadow->mLight);
        body->mShadow->mLight = self->mOwner->mShadow->mLight;
    }
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    body->mObject->mFlags |= 0x3000;
    if (body->mShadow != NULL) {
        body->mShadow->mFlags |= 0x300;
    }
    *self->mWanted = 0;
    self->mMotion = 0;
    lbl_80580B5C = body;
    ArmsSetWeapon(self, 0);
    ArmsSetTarget(self);
    return 0;
}

void* fn_7F28ED58(Control* control, Body* owner, s32 r5, s32 model, s32 motions, u8* motion, u8* blend, s16* x18c, s32* state, s32 view) {
    FirstPersonArms* self;

    if (lbl_80580B64 == NULL) {
        return NULL;
    }
    self = ActorNew(5, 0x2000, sizeof(FirstPersonArms), 0x10);
    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)FirstPersonArmsUpdate, (ActorFunc)FirstPersonArmsEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mControl = control;
    self->mOwner = owner;
    self->mWanted = motion;
    self->mBlend = blend;
    self->x18c_ = x18c;
    self->mState = state;
    self->mView = view;
    self->mCamera = fn_7F024B28(0xDBE3CD, 0);
    self->mAt = gSnakeControl->mPosition;
    self->mAngles = gSnakeControl->mRotation;
    self->mWeapon = SnakeStance();
    self->mPad = &gPads[view];
    self->mFlags = 1;
    if (FirstPersonArmsSetUp(self, r5, model, motions) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}

void fn_7F28EEE0(void) {
    sWeaponMotions[1] = sPistol;
}

void fn_7F28EEF8(void) {
    sWeaponMotions[1] = sPistol2;
}
