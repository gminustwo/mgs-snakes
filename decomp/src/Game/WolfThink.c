#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/CameraWork.h"
#include "Game/Effects.h"
#include "Game/Escort.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/GunShots.h"
#include "Game/Situation.h"
#include "Game/LaserGun.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Wolf.h"
#include "Sdk/MTX.h"

/* What Sniper Wolf does: she runs to one of her places, takes aim, shoots, loads again and goes on to the next one. */

#define PI 3.1415927f

/* Wolf.mState. The words are guesses from the sounds and from what follows what; the motions haven't been seen. */
enum {
    kLowAims = 0,                   /* at a place of the kind 0 */
    kHighBegins = 1,                /* kind 1 */
    kLowShoots = 2,
    kHighShoots = 3,
    kLowLeaves = 4,
    kHighLeaves = 5,
    kLowSettles = 6,
    kHighSettles = 7,
    kIsHit = 8,
    kFalls = 9,
    kStandsUp = 10,
    kLies = 11,                     /* beaten */
    kLowIsHit = 12,
    kLowFalls = 13,
    kLowGoesOn = 15,
    kLowLoads = 16,
    kHighLoads = 17,
    kChooses = 18,                  /* another place */
    kRuns = 19,
    kHides = 20,                    /* kind 2: she comes out on one side or the other */
    kHidden = 21,
    kLeftComes = 22,
    kLeftAims = 23,
    kLeftShoots = 24,
    kLeftGoes = 25,
    kRightComes = 26,
    kRightAims = 27,
    kRightShoots = 28,
    kRightGoes = 29,
    kRests = 30,                    /* kind 3 */
    kResting = 31,
    kRestEnds = 33,
    kHighAims = 34,
    kLeftShot = 35,
    kRightShot = 36,
    kHighShot = 37
};

enum { kMotionEnds = 4 };           /* MotionLayer.mFlags */


static f32 sBefore;                                         /* 80558E18 */
static s32 sHold;                                           /* 80558E1C */
static s32 sHighMove;                                       /* 80558E20 */
static s32 sLowMove;                                        /* 80558E24 */

static Vec4 sMuzzle = {17.5f, -954.0f, 89.7f, 0.0f};        /* seen from her hand */
/* The box that is touched: how far up from the bone it is, and its size. */
static s32 sWalkMove = -550;
static s32 sWalkX = 300;
static s32 sWalkY = 810;
static s32 sWalkZ = 150;
static s32 sHighForward = -50;
static s32 sHighX = 250;
static s32 sHighY = 660;
static s32 sHighZ = 250;
static s32 sLowForward = 50;
static s32 sLowX = 700;
static s32 sLowY = 300;
static s32 sLowZ = 350;

static void WolfTouchWalks(Wolf* self) {
    self->mTouchBone = 11;
    self->mTouchMove.y = sWalkMove;
    self->mTouchMove.x = 0;
    self->mTouch.mSize.x = sWalkX;
    self->mTouch.mSize.y = sWalkY;
    self->mTouch.mSize.z = sWalkZ;
}

static void WolfTouchHides(Wolf* self) {
    self->mTouchBone = 0;
    self->mTouchMove.y = 0;
    self->mTouchMove.x = 0;
    self->mTouch.mSize.x = 10.0f;
    self->mTouch.mSize.y = 800.0f;
    self->mTouch.mSize.z = 100.0f;
}

static void WolfTouchHigh(Wolf* self) {
    self->mTouchBone = 0;
    self->mTouchMove.y = sHighMove;
    self->mTouchMove.x = sHighForward;
    self->mTouch.mSize.x = sHighX;
    self->mTouch.mSize.y = sHighY;
    self->mTouch.mSize.z = sHighZ;
}

static void WolfTouchLow(Wolf* self) {
    self->mTouchBone = 0;
    self->mTouchMove.y = sLowMove;
    self->mTouchMove.x = sLowForward;
    self->mTouch.mSize.x = sLowX;
    self->mTouch.mSize.y = sLowY;
    self->mTouch.mSize.z = sLowZ;
}

/* the same as YawOf */
static s32 WolfYawOf(s32 x, s32 z) {
    return 4096.0f * Atan2F(x, z) / PI / 2.0f;
}

/* the way to "from", distance away: its pitch and yaw */
static void WolfAngles(s32 distance, const Vec4* from, const Vec4* to, Vec4* angles) {
    s32 y = (s32)from->y - (s32)to->y;
    s32 x = (s32)from->x - (s32)to->x;
    s32 z = (s32)from->z - (s32)to->z;

    angles->y = WolfYawOf(x, z) & 0xFFF;
    angles->x = WolfYawOf(distance, y) & 0xFFF;
    angles->z = 0.0f;
}

s32 WolfAimTime(void);

static void WolfSetAimTime(Wolf* self) {
    s32 time = WolfAimTime();
    s32 more = RandomUnsigned(32);

    self->mAimTime = more + time;
}

/* how long she takes aim, by the difficulty */
s32 WolfAimTime(void) {
    switch (gState->mDifficulty) {
    case 40:
        return 180;
    case 50:
        return 40;
    case 10:
        return 450;
    default:
        return 300;
    }
}

static void WolfBeginAim(Wolf* self, s32 state) {
    WolfSetAimTime(self);
    self->mSwayShift = RandomSigned(120);
    self->mSwaySpeed = RandomUnsigned(16);
    self->mState = state;
}

static void WolfClearTurns(Angles* turns, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        *turns++ = gNoAngles;
    }
}

/* Turns her upper body to what she aims at; the longer she still takes, the more it sways. */
static void WolfAim(Wolf* self) {
    Matrix hand;
    Vec4 at;
    Vec4 way;
    f32 pitch, side, up, sway, rise, yaw;
    s32 aims;

    switch (self->mState) {
    case kIsHit:
    case kFalls:
    case kStandsUp:
    case kLies:
    case kLowIsHit:
    case kLowFalls:
    case 14:
    case kLowGoesOn:
    case kChooses:
    case kRuns:
    case kHides:
    case kHidden:
    case kLeftShot:
    case kRightShot:
    case kHighShot:
        aims = 0;
        break;
    default:
        aims = 1;
        break;
    }
    if (aims) {
        hand = self->mBody.mObject->mParts[6].mMatrix;
        MatrixGetPlace(&hand, &at);
        PSVEC4Subtract(&at, &self->mAim, &way);
        yaw = atanf(way.x / way.z);
        pitch = atanf(way.y / SqrtAbs(way.x * way.x + way.z * way.z));
        yaw = yaw - 2.0 * (PI * self->mControl.mRotation.y) / 4096.0;
        switch (self->mState) {
        case kLowAims:
        case kLowShoots:
            pitch += -0.002152;
            yaw += 0.000144;
            break;
        case kLeftComes:
        case kLeftAims:
        case kLeftShoots:
        case kLeftGoes:
            pitch += -0.00841f;
            yaw += -0.001622f;
            break;
        case kRightComes:
        case kRightAims:
        case kRightShoots:
        case kRightGoes:
            pitch += -0.004919f;
            yaw += -0.001482f;
            break;
        case kHighShoots:
        case kHighAims:
            pitch += 0.001299f;
            yaw += 0.002985f;
            break;
        }
        if (self->mAimsAtOther) {
            up = 0.001f;
            side = 0.01f;
        } else {
            up = 0.02f;
            side = 0.04f;
        }
        if (self->mAimsAtOther) {
            pitch += 0.002;
        } else {
            rise = up * self->mAimTime / WolfAimTime();
            sway = rise * sinf(PI / 60.0f * (self->mSwaySpeed / 4.0f) * self->mAimTime - self->mSwayShift);
            pitch += sway;
        }
        side = side * self->mAimTime / WolfAimTime();
        sway = side * sinf(PI / 60.0f * self->mAimTime);
        yaw += sway;
        self->mTurns[7].x = self->mTurns[12].x = self->mTurns[6].x = (s32)(4096.0f * pitch / PI / 2.0f) & 0xFFF;
        self->mTurns[1].y = (s32)(4096.0f * yaw / PI / 2.0f) & 0xFFF;
        BodyTurnBone(&self->mBody, &self->mTurns[6], 6);
        BodyTurnBone(&self->mBody, &self->mTurns[12], 12);
        BodyTurnBone(&self->mBody, &self->mTurns[7], 7);
        BodyTurnBone(&self->mBody, &self->mTurns[1], 1);
    }
}

static void WolfBleed(Wolf* self, s32 bone, s32 kind, Target* target) {
    ActorLink(self, fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, kind, 0));
}

/* where the shot comes from, and half the way to its goal */
static void WolfGetLine(Wolf* self, Vec4* muzzle, Vec4* middle) {
    Matrix hand = self->mBody.mObject->mParts[6].mMatrix;

    TransformSet(&hand);
    TransformMove(&sMuzzle);
    TransformGet(&hand);
    MatrixGetPlace(&hand, muzzle);
    middle->x = (self->mAim.x + muzzle->x) / 2.0f;
    middle->y = (self->mAim.y + muzzle->y) / 2.0f;
    middle->z = (self->mAim.z + muzzle->z) / 2.0f;
}

/* 1: something stands before the rifle */
static s32 WolfIsBlocked(Wolf* self) {
    Vec4 muzzle, middle;

    WolfGetLine(self, &muzzle, &middle);
    return fn_7F10B744(self->mControl.mMap, &muzzle, &middle, 0xF, 0x44, 0x44) != 0;
}

/* 1: something stands before what she aims at */
static s32 WolfGoalIsBlocked(Wolf* self) {
    Vec4 muzzle, middle;

    WolfGetLine(self, &muzzle, &middle);
    return fn_7F10B744(self->mControl.mMap, &self->mAim, &middle, 0xF, 0x44, 0x44) != 0;
}

static void WolfShoot(Wolf* self) {
    Matrix hand;
    Vec4 way;
    Vec4 angles;                    /* of the rifle, x: up, y: to the side */
    Vec4 forward = {0.0f, 1.0f, 0.0f, 0.0f};
    Vec4 direction;
    Vec4 at;
    f32 pitch, yaw;

    if (gSnakeStatus & 0x10000000200LL) {
        return;
    }
    WolfAim(self);
    if (self->mSnakeIsFar != 1) {
        if (WolfGoalIsBlocked(self) == 1 || WolfIsBlocked(self) == 1) {
            return;
        }
    }
    self->xe00_ = 0;
    self->mShots--;
    hand = self->mBody.mObject->mParts[6].mMatrix;
    fn_7F265960(&hand, 0, 1);
    TransformSet(&hand);
    TransformMove(&sMuzzle);
    TransformGet(&hand);
    if (self->mAimsAtOther == 1) {
        MatrixGetPlace(&hand, &at);
        PSVEC4Subtract(&at, &self->mAim, &way);
        yaw = atanf(way.x / way.z);
        pitch = atanf(way.y / SqrtAbs(way.x * way.x + way.z * way.z));
        MatrixApply(&hand, &forward, &direction);
        ((f32*)&angles)[1] = atanf(direction.x / direction.z);
        ((f32*)&angles)[0] = atanf(direction.y / SqrtAbs(direction.x * direction.x + direction.z * direction.z));
        MatrixTurnX(&hand, &hand, pitch - ((f32*)&angles)[0]);
        MatrixTurnY(&hand, &hand, yaw - ((f32*)&angles)[1]);
        hand.mRow[3].x = at.x;
        hand.mRow[3].y = at.y;
        hand.mRow[3].z = at.z;
    }
    if (self->mSnakeIsFar != 1) {
        if (self->mScene == 0) {
            fn_7F27727C(&hand, 0x4122, 1, 25, 5, 300000, 5500, 4);
        } else {
            fn_7F27727C(&hand, 0x4124, 1, 25, 5, 300000, 5500, 4);
        }
    } else {
        Vec4 place;
        Angles down;

        down.x = 0;
        down.y = 0;
        down.z = 0;
        if (gState->mLife != 0 && gPlayStopWait == 0) {
            place = lbl_80580B44->mPosition;
            self->x1370_ = 1;
            down.x = 0xC00;
            down.y = 0;
            down.z = 0;
            TransformMake(&place, &down);
            TransformGet(&hand);
            fn_7F27727C(&hand, 8, 1, 200, 2, 300000, 150, 9);
        }
    }
    MatrixGetPlace(&hand, &at);
    SoundPlayAt(0x1B, &at, 1);
    NoiseMake(10, &at, self->mControl.mMapBit);
    WolfClearTurns(self->mTurns, kWolfBones);
}

static void WolfCanBeHit(Wolf* self) {
    if (self->mSafeTime > 0) {
        return;
    }
    self->mTouch.mHit &= ~1LL;
    self->mWasHit = 0;
}

static s32 WolfAimDistance(Wolf* self, Vec4* from) {
    f32 x = from->x - self->mAim.x;
    f32 y = from->y - self->mAim.y;
    f32 z = from->z - self->mAim.z;

    return SqrtAbs(x * x + y * y + z * z);
}

static void WolfPlay(Wolf* self, s32 motion, s32 frames);

/* plays a motion to its end, then comes the state */
static void WolfPlayThen(Wolf* self, s32 motion, s32 state) {
    if (self->mMotion != motion) {
        WolfPlay(self, motion, 40);
    } else if (self->mBody.mMotion->mLayers->mFlags & kMotionEnds) {
        self->mState = state;
    }
}

static void WolfPlayNext(Wolf* self, s32 motion) {
    if (self->mBody.mMotion->mLayers->mFlags & kMotionEnds) {
        WolfPlay(self, motion, 40);
    }
}

static void WolfKeepPlaying(Wolf* self, s32 motion) {
    s32 frames;

    if (self->mMotion != motion) {
        frames = 40;
        if (self->mMotion == 11) {
            frames = 60;
        }
        WolfPlay(self, motion, frames);
    }
}

static void WolfPlayTwo(Wolf* self, s32 motion, s32 next, s32 state) {
    if (self->mMotion != motion) {
        WolfPlay(self, motion, 40);
    } else if (self->mBody.mMotion->mLayers->mFlags & kMotionEnds) {
        WolfPlay(self, next, 40);
        self->mState = state;
    }
}

static void WolfStartMusic(Wolf* self) {
    if (self->mMusic == 0 && self->mIsScene == 0) {
        self->mMusic = 1;
        if (gPlayStopWait == 0) {
            SoundCommandNow(0x1FFFF26);
            SoundCommandNow(0x1000002);
        }
    }
}

/* While Snake has his weapon 4 on her: after two seconds she speaks, then she goes to that state, but not from the two
 * that this is called with. */
static void WolfNotice(Wolf* self, s32 state) {
    if (WolfIsBlocked(self) == 1) {
        return;
    }
    if (self->mBody.mObject->x60_ != 0 && self->mNoticed == 0 && gState->mWeapon == 4) {
        self->mNoticed = 1;
        self->mNoticeTime = 150;
    }
    if (self->mBody.mObject->x60_ != 0 && self->mNoticeTime != 0) {
        self->mNoticeTime--;
        if (self->mNoticeTime == 30) {
            SoundPlay(32, 63, 0x69F);
            fn_7F219808(&self->mBody.mObject->mParts[12].mMatrix, 0);
        }
        if (self->mNoticeTime == 1) {
            if (self->mState != kLowAims && self->mState != kHighAims) {
                self->mState = state;
            }
            self->mNoticeTime = 0;
        }
    }
    if (self->mBody.mObject->x60_ == 0) {
        self->mNoticed = 0;
    }
}

/* mostly the one after the last in the same order */
static void WolfNextPlace(Wolf* self, s32 keepsYaw) {
    s32 step;
    s32 isFar = 0;

    if (self->mStays) {
        self->mStays = 0;
        return;
    }
    if (RandomUnsigned(4) == 0) {
        if (self->mBackwards == 1) {
            self->mBackwards = 0;
        }
        if (self->mBackwards == 0) {
            self->mBackwards = 1;
        }
    }
    if (self->mBackwards == 1) {
        step = -1;
        if (self->mPlace == 1 && self->mScene == 1 && self->mAim.x > 6400.0f) {
            step = 1;
            isFar = 1;
        }
    } else {
        step = 1;
    }
    self->mNextPlace = self->mPlace + step;
    if (self->mNextPlace > self->mPlaceCount - 1) {
        self->mNextPlace = self->mPlaceCount - 2;
        self->mBackwards = 1;
    }
    if (self->mNextPlace < 0) {
        self->mNextPlace = 1;
        self->mBackwards = 0;
    }
    if (isFar) {
        self->mNextPlace = 2;
        self->mBackwards = 0;
    }
    if (self->mPlaces[self->mNextPlace].x > self->mControl.mPosition.x) {
        if (!keepsYaw) {
            self->mControl.mTurn.y -= 0x400;
        }
    } else {
        if (!keepsYaw) {
            self->mControl.mTurn.y += 0x400;
        }
    }
    self->mPlace = self->mNextPlace;
}

static void WolfTurnToGoal(Wolf* self, s32 isStraight) {
    self->mControl.mTurn.y = YawOf((s32)(self->mGoal.x - self->mControl.mPosition.x),
                                   (s32)(self->mGoal.z - self->mControl.mPosition.z)) & 0xFFF;
    if (self->mPlaces[self->mNextPlace].x > self->mControl.mPosition.x) {
        if (!isStraight) {
            self->mControl.mTurn.y -= 0x400;
        }
    } else {
        if (!isStraight) {
            self->mControl.mTurn.y += 0x400;
        }
    }
}

/* On which side of what hides her she can see Snake: 0: neither, 1: the first, 2: the second, 3: both alike */
static s32 WolfFreeSide(Wolf* self) {
    Vec4 to;
    Vec4 from;
    Vec4 middle;
    s32 first, second;

    if (self->mScene == 0) {
        return 3;
    }
    from = self->mControl.mPosition;
    from.y += 1000.0f;
    middle.x = (s32)((self->mAim.x + from.x) / 2.0f);
    middle.y = (s32)((self->mAim.y + from.y) / 2.0f);
    middle.z = (s32)((self->mAim.z + from.z) / 2.0f);
    to = middle;
    for (first = 0; first < 4; first++) {
        if (fn_7F10B744(self->mControl.mMap, &from, &to, 0xF, 0x44, 0x44) == 0) {
            break;
        }
        to.x -= 125.0f;
        from.x -= 125.0f;
    }
    from = self->mControl.mPosition;
    from.y += 1000.0f;
    to = middle;
    for (second = 0; second < 4; second++) {
        if (fn_7F10B744(self->mControl.mMap, &from, &to, 0xF, 0x44, 0x44) == 0) {
            break;
        }
        to.x += 125.0f;
        from.x += 125.0f;
    }
    if (first == 4 || second == 4) {
        return 0;
    }
    if (first != 0 && first == second) {
        return 3;
    }
    if (first < second) {
        return 1;
    }
    return first > second ? 2 : 0;
}

static void WolfFight(Wolf* self) {
    Vec4 place;
    Vec4 angles;
    Vec4 way;
    Vec4 snake;
    Vec4 toAim;
    Angles turn;
    Vec4* other;
    s32 chance;
    f32 x, y, z;

    switch (self->mState) {
    case kChooses:
        self->mAim = gSnakePosition;
        if (self->mAimsAtOther == 1) {
            other = fn_7F37E8A4();
            if (other != NULL) {
                self->mAim = *other;
            }
        }
        WolfTouchWalks(self);
        self->xe04_ = RandomUnsigned(4);
        self->x1220_ = 0;
        LaserGunShow(self->mGear, 1);
        WolfClearTurns(self->mTurns, kWolfBones);
        self->mTime = 0;
        self->mWalked = 0;
        WolfNextPlace(self, 1);
        self->mState = kRuns;
        place = self->mPlaces[self->mPlace];
        x = place.x - self->mAim.x;
        y = place.y - self->mAim.y;
        z = place.z - self->mAim.z;
        WolfAngles(SqrtAbs(x * x + y * y + z * z), &self->mAim, &place, &angles);
        angles.x -= 1024.0f;
        turn.x = (s32)angles.x;
        turn.y = (s32)angles.y;
        turn.z = (s32)angles.z;
        TransformMake(&place, &turn);
        way = lbl_7F493220;
        way.z = lbl_7F471690;
        if (self->mPlace == 0 && self->mScene == 1) {
            way.z += -600.0f;
        }
        TransformPoints(&way, &way, 1);
        self->mGoal = way;
        /* on */
    case kRuns:
        WolfTurnToGoal(self, 1);
        x = self->mControl.mPosition.x - self->mGoal.x;
        if (x < 0.0f) {
            x = -x;
        }
        z = self->mControl.mPosition.z - self->mGoal.z;
        if (z < 0.0f) {
            z = -z;
        }
        if (x < 100.0f && z < 100.0f) {
            self->mStays = 0;
            if ((self->mScene == 1 && self->mGoal.x > -4000.0f && self->mGoal.x < 7000.0f)
                || (RandomUnsigned(16) == 0 && self->mPlaceKinds[self->mPlace] != 1)) {
                self->mState = kChooses;
                break;
            }
            self->mControl.mTurn = lbl_7F471694;
            self->mControl.mRotation = lbl_7F471694;
            switch (self->mPlaceKinds[self->mPlace]) {
            case 0:
                SoundPlay(32, 63, 9);
                WolfBeginAim(self, kLowSettles);
                WolfPlayTwo(self, 3, 0, kLowAims);
                break;
            case 1:
                SoundPlay(32, 63, 9);
                WolfBeginAim(self, kHighSettles);
                WolfKeepPlaying(self, 11);
                break;
            case 2:
                self->mWalked = 0;
                self->mState = kHides;
                WolfTouchHides(self);
                WolfKeepPlaying(self, 13);
                break;
            case 3:
                self->mState = kRests;
                break;
            }
        } else {
            WolfPlayThen(self, 25, kRuns);
        }
        break;
    case kRests:
        self->x1220_ = 1;
        LaserGunShow(self->mGear, 0);
        WolfPlayTwo(self, 3, 0, kResting);
        self->mTime = RandomUnsigned(32) + 300;
        break;
    case kResting:
        WolfKeepPlaying(self, 0);
        if (self->mTime-- <= 0) {
            self->mState = kRestEnds;
        }
        break;
    case kRestEnds:
        WolfPlayThen(self, 2, kChooses);
        break;
    case kHides:
        self->mState = kHidden;
        WolfTouchHides(self);
        PSVEC4Subtract(&self->mControl.mPosition, &self->mAim, &toAim);
        self->mControl.mTurn.y = (s32)(4096.0f * atanf(toAim.x / toAim.z) / PI / 2.0f) & 0xFFF;
        /* on */
    case kHidden:
        place = self->mPlaces[self->mPlace];
        snake = gSnakePosition;
        if (self->mAimsAtOther == 1) {
            other = fn_7F37E8A4();
            if (other != NULL) {
                snake = *other;
            }
        }
        x = place.x - snake.x;
        y = place.y - snake.y;
        z = place.z - snake.z;
        WolfAngles(SqrtAbs(x * x + y * y + z * z), &snake, &place, &angles);
        angles.x -= 1024.0f;
        turn.x = (s32)angles.x;
        turn.y = (s32)angles.y;
        turn.z = (s32)angles.z;
        TransformMake(&place, &turn);
        way = lbl_7F493220;
        way.z = -1000.0f;
        if (self->mPlace == 0 && self->mScene == 1) {
            way.z += -600.0f;
        }
        TransformPoints(&way, &way, 1);
        x = way.x - self->mControl.mPosition.x;
        y = way.y - self->mControl.mPosition.y;
        z = way.z - self->mControl.mPosition.z;
        SqrtAbs(x * x + y * y + z * z);         /* nobody looks at it */
        self->mControl.mPosition = way;
        self->mIsAiming = 0;
        chance = RandomUnsigned(1024);
        WolfSetAimTime(self);
        self->mSwayShift = RandomSigned(120);
        self->mSwaySpeed = RandomUnsigned(16);
        if (self->mWalked == 60) {
            if (RandomUnsigned(8) == 0) {
                self->mState = kChooses;
            }
            WolfKeepPlaying(self, 13);
            break;
        }
        if (chance <= 512 && self->mWalked >= 480) {
            self->mWalked = 0;
            self->mTime++;
            self->xdc8_ = 1;
            switch (WolfFreeSide(self)) {
            case 0:
                self->mState = kChooses;
                break;
            case 1:
                self->mState = kLeftComes;
                SoundPlay(32, 63, 9);
                WolfTouchWalks(self);
                break;
            case 2:
                self->mState = kRightComes;
                SoundPlay(32, 63, 9);
                WolfTouchWalks(self);
                break;
            case 3:
                if (RandomUnsigned(2) == 0) {
                    self->mState = kLeftComes;
                } else {
                    self->mState = kRightComes;
                }
                SoundPlay(32, 63, 9);
                WolfTouchWalks(self);
                break;
            }
        } else if (chance <= self->mTime) {
            self->mState = kChooses;
            WolfTouchWalks(self);
        }
        WolfKeepPlaying(self, 13);
        break;
    case kLeftComes:
        self->mIsAiming = 1;
        WolfPlayThen(self, 14, kLeftAims);
        break;
    case kLeftAims:
        WolfNotice(self, kChooses);
        if (self->mAimTime-- < 0) {
            self->mState = kLeftShoots;
        }
        WolfKeepPlaying(self, 15);
        break;
    case kLeftShoots:
        self->mIsAiming = 0;
        WolfShoot(self);
        self->mState = kLeftShot;
        WolfKeepPlaying(self, 16);
        break;
    case kLeftShot:
        WolfPlayThen(self, 16, kLeftGoes);
        break;
    case kLeftGoes:
        WolfPlayThen(self, 17, kHides);
        break;
    case kRightComes:
        self->mIsAiming = 1;
        WolfPlayThen(self, 18, kRightAims);
        break;
    case kRightAims:
        WolfNotice(self, kChooses);
        if (self->mAimTime-- < 0) {
            self->mState = kRightShoots;
        }
        WolfKeepPlaying(self, 19);
        break;
    case kRightShoots:
        self->mIsAiming = 0;
        WolfShoot(self);
        self->mState = kRightShot;
        WolfKeepPlaying(self, 20);
        break;
    case kRightShot:
        WolfPlayThen(self, 20, kRightGoes);
        break;
    case kRightGoes:
        WolfPlayThen(self, 21, kHides);
        break;
    case kLowSettles:
        self->mTime = 1;
        WolfPlayTwo(self, 3, 0, kLowAims);
        break;
    case kHighSettles:
        self->mTime = 1;
        WolfKeepPlaying(self, 11);
        WolfBeginAim(self, kHighBegins);
        break;
    case kLowAims:
        self->mSafeTime = -1;
        WolfTouchLow(self);
        self->mIsAiming = 1;
        WolfNotice(self, kLowLeaves);
        if (self->mAimTime-- < 0) {
            self->mState = kLowShoots;
            break;
        }
        WolfKeepPlaying(self, 0);
        break;
    case kHighBegins:
        WolfTouchHigh(self);
        if (WolfIsBlocked(self) == 0) {
            self->mAimTime = 60;
        }
        self->mState = kHighAims;
        /* on */
    case kHighAims:
        self->mIsAiming = 1;
        WolfNotice(self, kHighLeaves);
        if (self->mAimTime-- < 0) {
            self->mState = kHighShoots;
            break;
        }
        WolfKeepPlaying(self, 11);
        break;
    case kLowShoots:
        WolfPlayNext(self, 1);
        self->mIsAiming = 0;
        WolfShoot(self);
        if (self->mShots <= 0) {
            self->mShots = self->mClip;
            self->mState = kLowLoads;
            break;
        }
        if (RandomUnsigned(2) == 0) {
            self->mState = kLowLeaves;
            break;
        }
        self->mTime = 1;
        WolfBeginAim(self, kLowAims);
        break;
    case kHighShoots:
        WolfPlayNext(self, 12);
        self->mIsAiming = 0;
        WolfShoot(self);
        if (self->mShots <= 0) {
            self->mShots = self->mClip;
            self->mState = kHighLoads;
            break;
        }
        self->mState = kHighShot;
        break;
    case kHighShot:
        WolfPlayThen(self, 12, kHighLeaves);
        break;
    case kLowLoads:
        WolfPlayThen(self, 24, kLowAims);
        break;
    case kHighLoads:
        WolfPlayThen(self, 23, kHighBegins);
        break;
    case kLowLeaves:
        self->mIsAiming = 0;
        WolfPlayThen(self, 2, kChooses);
        break;
    case kHighLeaves:
        self->mIsAiming = 0;
        self->mState = kChooses;
        break;
    case kIsHit:
        if (self->mLife <= 0) {
            if (self->mMotion != 7) {
                WolfPlay(self, 7, 40);
                if (self->mScript != -1 && gState->mLife != 0 && gPlayStopWait == 0) {
                    ScriptCall(self->mScript, NULL);
                }
            } else if (self->mBody.mMotion->mLayers->mFlags & kMotionEnds) {
                WolfPlay(self, 6, 40);
                self->mTime = 180;
                self->mState = kLies;
            }
        } else {
            WolfPlayThen(self, 7, kChooses);
        }
        break;
    case kFalls:
        if (self->mMotion != 10) {
            WolfPlay(self, 10, 0);
        } else if (self->mBody.mMotion->mLayers->mFlags & kMotionEnds) {
            WolfPlay(self, 9, 0);
            self->mTime = 180;
            self->mState = kLies;
        }
        break;
    case kStandsUp:
        WolfPlayThen(self, 2, kChooses);
        break;
    case kLowIsHit:
        if (self->mLife <= 0) {
            if (self->mMotion != 6) {
                WolfPlay(self, 6, 40);
            } else if (self->mBody.mMotion->mLayers->mFlags & kMotionEnds) {
                WolfPlay(self, 6, 40);
                self->mTime = 180;
                self->mState = kLies;
            }
        } else if (RandomUnsigned(16) < 2) {
            WolfPlayThen(self, 6, kLowGoesOn);
        } else {
            WolfPlayThen(self, 6, kLowLeaves);
        }
        break;
    case kLowFalls:
        self->mTime = 180;
        WolfPlayTwo(self, 8, 9, kLies);
        break;
    case kLowGoesOn:
        self->mTime = 1;
        WolfBeginAim(self, kLowAims);
        WolfKeepPlaying(self, 0);
        break;
    case kLies:
        WolfPlayThen(self, 9, kLies);
        self->mIsDone = 1;
        if (self->mTime > 0) {
            self->mTime--;
            if (self->mScript != -1 && gState->mLife != 0 && gPlayStopWait == 0 && self->mScene != 1) {
                ScriptCall(self->mScript, NULL);
                if (self->mScene == 0) {
                    ActorEnd(self->mGear);
                    ActorEnd(self);
                }
            }
        }
        break;
    }
}

static void WolfPhase(Wolf* self) {
    switch (self->mPhase) {
    case 0:
        WolfFight(self);
        break;
    }
}

static void WolfSnakeStarts(void);
static s32 WolfSnakeMayGo(void);
static s32 WolfSnakeIsHeld(void);

void WolfThink(Wolf* self) {
    struct {                        /* one after the other in memory: the code can't tell them apart */
        Vec4 mPlace;
        Matrix mBone;
    } at;
    Target* touch;
    WolfPart* parts;
    Target* targets;
    s32 i;

    at.mBone = self->mBody.mObject->mParts[self->mTouchBone].mMatrix;
    touch = &self->mTouch;
    if (self->mScene == 0 && gState->mWeapon == 6) {
        touch->mFlags &= ~0x2250215;
        self->mSafeTime2 = 180;
    } else if (self->mSafeTime2 > 0) {
        self->mSafeTime2--;
    } else {
        self->mSafeTime2 = 0;
        if (self->mScene == 2) {
            touch->mFlags |= 0x2050015;
        } else {
            touch->mFlags |= 0x2250215;
        }
    }
    if (self->xdd0_ > 0) {
        self->xdd0_--;
    }
    if (gFrames % 15 == 0 && RandomUnsigned(2) == 0) {
        MatrixGetPlace(&SnakeActorPtr->mObject->mParts[2].mMatrix, &self->mAim);
        if (self->x1260_ == 2) {
            self->mAimsAtOther = 0;
            if (WolfGoalIsBlocked(self)) {
                Vec4* other = fn_7F37E8A4();

                if (other != NULL) {
                    self->mAimsAtOther = 1;
                    self->mAim = *other;
                    self->mAim.y -= 100.0f;
                }
            }
        }
    }
    self->mSnakeDistance = WolfAimDistance(self, &self->mControl.mPosition);
    if (gSnakePosition.z < self->mLine) {
        sHold = 6;
    }
    if (self->mLife > 0 && gSnakePosition.z < self->mLine && gState->mLife != 0 && gPlayStopWait == 0) {
        if (gState->mItem == 14 || gState->mItem == 15 || gState->mItem == 12 || gState->mItem == 13) {
            gState->mItem = 0;
        }
        if (gState->mWeapon == 16 || gState->mWeapon == 7) {
            gState->mWeapon = 0;
        }
        self->mSnakeIsFar = 1;
        self->mAimTime = 0;
        fn_7F28FF84(WolfSnakeStarts);
        fn_7F28FFA0(WolfSnakeMayGo);
        self->mTouch.mHit &= ~1LL;
        if (self->x1288_ == 0) {
            self->x1288_ = 1;
        }
        WolfShoot(self);
        if (self->x1288_ == 1) {
            self->x1288_ = 2;
        }
        switch (self->mBegan) {
        case 0:
            WolfStartMusic(self);
            self->mBegan = 1;
            break;
        case 1:
            WolfPhase(self);
            break;
        }
        WolfAim(self);
    } else if (self->mIsScene != 1 || self->mSceneHit != 0) {
        self->mSnakeIsFar = 0;
        fn_7F28FF84(NULL);
        fn_7F28FFA0(WolfSnakeIsHeld);
        switch (self->mBegan) {
        case 0:
            WolfStartMusic(self);
            self->mBegan = 1;
            break;
        case 1:
            WolfPhase(self);
            break;
        }
        if (self->mLife <= 0) {
            at.mPlace.x = 0.0f;
            at.mPlace.y = -10000.0f;
            at.mPlace.z = 0.0f;
            TargetSetPlace(touch, &at.mPlace, gCurrentMap);
            self->x1290_ = lbl_7F471694;
            return;
        }
        WolfAim(self);
    }
    if (gState->mWeapon == 16) {
        self->x1290_.x -= self->x1290_.x / 8;
        self->x1290_.y -= self->x1290_.y / 8;
        self->x1290_.z -= self->x1290_.z / 8;
        if (self->x1290_.x < 32 && self->x1290_.x > 0) {
            self->x1290_.x--;
        }
        if (self->x1290_.y < 32 && self->x1290_.y > 0) {
            self->x1290_.y--;
        }
        if (self->x1290_.z < 32 && self->x1290_.z > 0) {
            self->x1290_.z--;
        }
    } else {
        self->x1290_ = lbl_7F471694;
    }
    if (gState->mWeapon == 7) {
        at.mPlace.x = 0.0f;
        at.mPlace.y = -10000.0f;
        at.mPlace.z = 0.0f;
        TargetSetPlace(touch, &at.mPlace, gCurrentMap);
    } else {
        at.mPlace.x = self->mBody.mObject->mParts[0].mMatrix.mRow[3].x;
        at.mPlace.y = self->mBody.mObject->mParts[0].mMatrix.mRow[3].y + self->mTouchMove.y;
        at.mPlace.z = self->mBody.mObject->mParts[0].mMatrix.mRow[3].z;
        TargetSetPlace(touch, &at.mPlace, gCurrentMap);
    }
    touch->mPosition.x = at.mBone.mRow[3].x + self->mTouchMove.x;
    touch->mPosition.y = at.mBone.mRow[3].y + self->mTouchMove.y;
    touch->mPosition.z = at.mBone.mRow[3].z + self->mTouchMove.z;
    parts = self->mParts;
    targets = self->mTargets;
    for (i = 0; i < kWolfTargets; i++, targets++, parts++) {
        TargetSetMatrix(targets, parts->mMatrix, gCurrentMap);
    }
    WolfCanBeHit(self);
    self->xdd4_--;
    self->mWalked++;
    if (self->mSafeTime > 0) {
        self->mSafeTime--;
    }
}

void WolfHitFunc(Target* attack, Target* target, void* data) {
    WolfHit(attack, target, *(Wolf**)data);
}

void WolfHit(Target* attack, Target* target, Wolf* self) {
    s32 isBlow = 0;

    if (!(attack->mKind & 0xD2) || ((attack->mKind & 2) && FirstPersonFlag[0] != 1)) {
        TargetForget(target);
        WolfClearTurns(self->mTurns, kWolfBones);
        return;
    }
    if (!(target->mHit & 1) || self->mWasHit || self->mSafeTime2) {
        if (self->mIsScene != 1) {
            return;
        }
        if (self->mSceneHit) {
            return;
        }
    }
    self->mSceneHit = 1;
    switch (self->mState) {
    case kLowAims:
    case kLowShoots:
    case kLowLeaves:
    case kLowLoads:
        self->mSafeTime = 180;
        break;
    default:
        self->mSafeTime = 120;
        break;
    }
    self->mIsAiming = 0;
    if (attack->mKind & 2) {
        isBlow = 1;
    } else {
        WolfBleed(self, 6, 2, target);
    }
    if (isBlow) {
        s16 force = 5;

        if (&self->mTargets[0] == target) {
            force *= 3;
        }
        target->mDamage->x16_ -= force;
    } else {
        if (attack->mKind & 0xC0) {
            attack->mDamage->mForce = 5;
        } else if (&self->mTargets[0] == target) {
            attack->mDamage->mForce *= 3;
        }
        TargetHurt(attack, target);
    }
    TargetForget(target);
    WolfClearTurns(self->mTurns, kWolfBones);
    self->mWasHit = 1;
    self->mLife--;
    if (target->mDamage->mLife > 0 && target->mDamage->x16_ > 0) {
        if (self->mLife <= 0) {
            self->mLife = 1;
        }
    } else {
        if (self->mLife > 0) {
            self->mLife = 0;
        }
        if (target->mDamage->mLife <= 0) {
            gState->x16c_++;
        }
    }
    switch (self->mState) {
    case kLowAims:
    case kLowShoots:
    case kLowSettles:
    case kStandsUp:
    case kLowLoads:
        if (self->mLife <= 0 && self->mScene != 1) {
            if (gPlayStopWait == 0) {
                SoundCommandNow(0x1FFFF26);
                SoundCommandNow(0x1000005);
            }
            self->mState = kLowFalls;
            if (self->mIsScene == 0) {
                SoundPlay(32, 63, 0x69E);
            }
        } else {
            self->mState = kLowIsHit;
            if (RandomUnsigned(2)) {
                SoundPlay(32, 63, 0x69D);
            } else {
                SoundPlay(32, 63, 0x69D);
            }
        }
        break;
    default:
        if (self->mLife <= 0 && self->mScene != 1) {
            if (gPlayStopWait == 0) {
                SoundCommandNow(0x1FFFF26);
                SoundCommandNow(0x1000005);
            }
            self->mState = kFalls;
            if (self->mIsScene == 0) {
                SoundPlay(32, 63, 0x69E);
            }
        } else {
            if (RandomUnsigned(2)) {
                SoundPlay(32, 63, 0x69D);
            } else {
                SoundPlay(32, 63, 0x69D);
            }
            if (self->mScene == 1 && self->mState == kRuns) {
                self->mStays = 1;
            }
            self->mState = kIsHit;
        }
        break;
    }
}

void WolfThinkInit(Wolf* self) {
    if (self->mIsDone == 1) {
        WolfClearTurns(self->mTurns, kWolfBones);
        WolfPlayThen(self, 9, kLies);
        return;
    }
    self->mBegan = 0;
    self->x1220_ = 0;
    self->mWalked = 0;
    self->mTime = 0;
    self->mNoticed = 0;
    self->mNoticeTime = 0;
    self->xdc8_ = 0;
    self->mWasHit = 0;
    self->xdd0_ = 60;
    self->xe00_ = 0;
    self->mIsDone = 0;
    self->mMotion = 26;
    self->x1208_ = lbl_7F471694;
    self->mSnakeIsFar = 0;
    self->x1264_ = 0;
    self->x126c_ = 0;
    self->mIsAiming = 0;
    self->x1288_ = 0;
    self->mAimsAtOther = 0;
    self->x1244_ = 0;
    self->mMusic = 0;
    self->x1290_ = lbl_7F471694;
    self->mTouchMove = lbl_7F471694;
    self->mEndCamera = 0;
    self->mSafeTime = 0;
    self->mEndTask = 0;
    self->x1354_ = 0;
    self->mSafeTime2 = 0;
    self->mState = kChooses;
    WolfClearTurns(self->mTurns, kWolfBones);
    if (self->mScene == 2) {
        WolfKeepPlaying(self, 9);
    } else {
        WolfKeepPlaying(self, 0);
    }
    self->mPlace = RandomUnsigned(4096) % self->mPlaceCount;
    self->mNextPlace = self->mPlace + 1;
    if (self->mNextPlace >= self->mPlaceCount) {
        self->mNextPlace = self->mPlace - 1;
    }
    self->mControl.mPosition = self->mPlaces[self->mPlace];
    self->mControl.mPosition.z -= 500.0f;
    self->x1370_ = 0;
}

static void WolfPlay(Wolf* self, s32 motion, s32 frames) {
    self->mMotion = motion;
    fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFFF, frames);
    fn_7F110BF4(self->mBody.mMotion, 5.0f);
    self->mBody.mMotion->mLayers->mFlags |= 0x80000000;
}

/* Snake's actor calls these while he is beyond mLine: he is held where he was shot (a guess). */
static void WolfSnakeStarts(void) {
    sBefore = gSnakePosition.z;
}

static s32 WolfSnakeMayGo(void) {
    s32 mayGo = 1;

    if (sBefore - gSnakePosition.z > 400.0f) {
        mayGo = 0;
    }
    return mayGo;
}

/* and this one when he is back */
static s32 WolfSnakeIsHeld(void) {
    s32 isHeld = 1;

    if (sHold > 0 && --sHold <= 0) {
        isHeld = 0;
    }
    return isHeld;
}
