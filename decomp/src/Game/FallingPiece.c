#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/FallingPiece.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/SnakeReset.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* A small piece that falls off something, like a grenade's pin: it bounces, slides and stays. Much of it is as in Game/Grenade.c. */

enum {                              /* FallingPiece.mFlags */
    kPieceBounces = 1,              /* off mNormal */
    kPieceOnSlope = 2,
    kPieceLies = 8,
    kPieceCarried = 0x20,           /* something may still move the place where it lies */
    kPieceEndsDone = 0x100          /* its ends no longer look for walls */
};

enum { kPieceFlies = 0, kPieceSlides = 1 };      /* FallingPiece.mState */

typedef struct FallingPiece {
    ActorListEnd mActor;            /* 0x000 */
    Control mControl;               /* 0x020 */
    Body mBody;                     /* 0x100 */
    Matrix mStart;                  /* 0x12C */
    Lighting mLighting;             /* 0x16C */
    s32 mMaps;                      /* 0x1EC */
    Vec4 mMiddle;                   /* 0x1F0  of the model */
    Vec4 mSlide;                    /* 0x200  down a slope */
    Vec4 mStepBefore;               /* 0x210 */
    Vec4 mNormal;                   /* 0x220 */
    s16 mSpin;                      /* 0x230 */
    s16 mWait;                      /* 0x232  counts up to 0; nobody else looks at it */
    s16 mBounces;                   /* 0x234 */
    s16 mFlags;                     /* 0x236 */
    void* x238_;                    /* 0x238  NULL; in a Grenade it is what it hit */
    Angles mTurn;                   /* 0x23C */
    f32 mBelow;                     /* 0x244  how far its ends are from its middle, */
    f32 mAbove;                     /* 0x248  0: they don't touch anything */
    u8 x24c_[4];
    s32 mState;                     /* 0x250 */
    s16 mYaw;                       /* 0x254  the way it slides */
    s16 mFallTime;                  /* 0x256  frames without ground */
    s16 mPitch;                     /* 0x258  as it lies on the ground */
    s16 mStartYaw;                  /* 0x25A */
    u8 x25c_[4];
    s32 mOptions;                   /* 0x260  kPiece... of Game/FallingPiece.h */
    s32 mTime;                      /* 0x264  since it is on the ground */
    u8 x268_[8];
} FallingPiece;
CHECK_SIZEOF(FallingPiece, 0x270);
CHECK_OFFSETOF(FallingPiece, mSpin, 0x230);

static void PieceGoAlong(FallingPiece* self) {
    Vec4 place;

    if ((self->mFlags & kPieceCarried) && (self->mFlags & kPieceLies)) {
        if (fn_7F2BBB00(&place, self->mControl.mMap, &self->mControl.mPosition, 0, 0)) {
            self->mControl.mPosition = place;
        } else {
            self->mFlags &= ~kPieceCarried;
        }
    }
}

/* Moves it and places its model. -1: it is gone. */
static s32 PieceMove(FallingPiece* self) {
    ControlWall wall1;
    ControlWall wall2;
    Vec4 place;
    Vec4 at;
    Vec4 offset;
    Vec4 push;
    Vec4 end;
    Vec4 hit;
    Vec4 away1;
    Vec4 away2;
    s32 touches = 0;                /* 1, 2: its lower end a wall, a floor; 4, 8: its upper end */

    if (!(self->mFlags & kPieceLies) || (self->mFlags & kPieceCarried)) {
        if (!(self->mFlags & kPieceEndsDone) && self->mBelow > 0.1f && self->mAbove > 0.1f) {
            end.x = 0.0f;
            end.y = -self->mBelow;
            end.z = 0.0f;
            TransformMake(&self->mControl.mPosition, &self->mTurn);
            TransformPoints(&end, &end, 1);
            if (fn_7F10B744(gAllGrounds, &self->mControl.mPosition, &end, 0xF, 0x84, 0x84)) {
                fn_7F10B7C4(&hit);
                fn_7F10B784(&wall1, NULL);
                PSVEC4Subtract(&hit, &end, &away1);
                if (fn_7F10B7E4() == 1) {
                    touches |= 1;
                } else {
                    touches |= 2;
                }
            }
            end.x = 0.0f;
            end.y = self->mAbove;
            end.z = 0.0f;
            TransformMake(&self->mControl.mPosition, &self->mTurn);
            TransformPoints(&end, &end, 1);
            if (fn_7F10B744(gAllGrounds, &self->mControl.mPosition, &end, 0xF, 0x80, 0x80)) {
                fn_7F10B7C4(&hit);
                fn_7F10B784(&wall2, NULL);
                PSVEC4Subtract(&hit, &end, &away2);
                if (fn_7F10B7E4() == 1) {
                    touches |= 4;
                } else {
                    touches |= 8;
                }
            }
            if (touches) {
                if (touches & 3) {
                    if (touches & 1) {
                        self->mControl.mStep.x = 0.0f;
                        self->mControl.mStep.z = 0.0f;
                        away1.y = 0.0f;
                    } else {
                        self->mControl.mStep.y *= -0.25f;
                        away1.x = away1.z = 0.0f;
                    }
                    push = away1;
                    PSVEC4Add(&self->mControl.mStep, &away1, &self->mControl.mStep);
                } else if (touches & 0xC) {
                    if (touches & 4) {
                        self->mControl.mStep.x = 0.0f;
                        self->mControl.mStep.z = 0.0f;
                        away2.y = 0.0f;
                    } else {
                        self->mControl.mStep.y *= -0.25f;
                        away2.x = away2.z = 0.0f;
                    }
                    push = away2;
                    PSVEC4Add(&self->mControl.mStep, &away2, &self->mControl.mStep);
                }
                if ((touches & 0xA) && self->mBounces >= 4) {
                    self->mControl.mStep.y = 0.0f;
                }
            }
        }
        fn_7F023170(&self->mControl);
        if (touches) {
            self->mControl.mStep.x /= 1.5f;
            self->mControl.mStep.z /= 1.5f;
        }
        if (touches & 0xA) {
            self->mSpin *= -1;
            self->mControl.mStep.y -= push.y;
            if (self->mControl.mStep.y > 0.0f && self->mControl.mStep.y < 9.0f) {
                if (++self->mBounces >= 4) {
                    self->mFlags |= kPieceEndsDone;
                }
            }
        }
    }
    PieceGoAlong(self);
    if (ControlIsNowhere(&self->mControl)) {
        return -1;
    }
    if ((!(self->mFlags & kPieceLies) || (self->mFlags & kPieceCarried)) &&
        MapBoxHolds(gShownGrounds, &self->mControl.mPosition, 0x5AF774)) {
        return -1;
    }
    MatrixGetPlace(&self->mBody.mObject->mMatrix, &place);
    TransformMake(&place, &self->mTurn);
    TransformGet2(&self->mBody.mObject->mMatrix);
    TransformDirections(&self->mMiddle, &offset, 1);
    PSVEC4Subtract(&self->mControl.mPosition, &offset, &at);
    MatrixSetPlace(&at, &self->mBody.mObject->mMatrix);
    if (!(self->mFlags & kPieceLies)) {
        LightsAt(&at, &self->mLighting, NULL);
    }
    return 0;
}

/* On a slope it slides down, two millimeters a frame faster each time, and lies as the ground does. */
static void PieceSlide(FallingPiece* self) {
    Vec4 normal;
    Vec4 step;
    Vec4 ahead;
    Vec4 way;
    Angles angles;
    f32 height;
    s32 pitch;
    f32 length;

    normal.x = self->mControl.mFloor->mNormalX;
    normal.y = self->mControl.mFloor->mNormalY;
    normal.z = self->mControl.mFloor->mNormalZ;
    self->mNormal = normal;
    pitch = VecPitch(&normal) & 0xFFF;
    if (AngleBetween(pitch, 0x400) > 0x80 && AngleBetween(pitch, -0x400) > 0x80) {
        self->mFlags |= kPieceOnSlope;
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
        angles.x = 0;
        angles.y = self->mTurn.y;
        angles.z = 0;
        TransformMake(&self->mControl.mPosition, &angles);
        ahead.x = ahead.y = 0.0f;
        ahead.z = 250.0f;
        TransformPoints(&ahead, &ahead, 1);
        fn_7F1070C0(&height, &ahead, self->mControl.mFloor);
        way.x = height - self->mControl.mGround;
        way.z = 250.0f;
        pitch = -VecYaw(&way);
        if (pitch < -0x800) {
            pitch += 0x1000;
        }
        self->mPitch = pitch - 0x400;
    } else {
        self->mFlags &= ~kPieceOnSlope;
        self->mControl.mStep.y = 0.0f;
        self->mSlide = lbl_7F493220;
        self->mPitch = -0x400;
    }
}

/* It touches a wall or the ground: finds the normal, and lets it slide after the third time. */
static void PieceTouch(FallingPiece* self) {
    Vec4 normal;
    Vec4 at;
    s32 what;

    if (self->mControl.mWallCount == 0) {
        return;
    }
    what = fn_7F10B7E4();
    fn_7F10B7C4(&at);
    if (what == 1) {
        normal.x = self->mControl.mFloor->z1 - self->mControl.mFloor->z0;
        normal.y = 0.0f;
        normal.z = self->mControl.mFloor->x0 - self->mControl.mFloor->x1;
        self->mNormal = normal;
        self->mFlags |= kPieceBounces;
        return;
    }
    self->mFlags |= kPieceBounces;
    if (at.y < self->mControl.mPosition.y) {
        self->mBounces++;
        if (self->mBounces >= 4) {
            self->mState = kPieceSlides;
            self->mFallTime = 0;
            if (self->mOptions & kPieceKeepsFlag) {
                self->mControl.mFlags &= ~2;
            } else {
                self->mControl.mFlags &= ~0x102;
            }
            PieceSlide(self);
            return;
        }
    }
    normal.x = self->mControl.mFloor->mNormalX;
    normal.y = self->mControl.mFloor->mNormalY;
    normal.z = self->mControl.mFloor->mNormalZ;
    self->mNormal = normal;
}

static void FallingPieceUpdate(FallingPiece* self) {
    Vec4 way;
    Vec4 before;
    Vec4 moved;

    MapSetCurrent(gAllMaps);
    if (self->mWait < 0) {
        self->mWait++;
    }
    switch (self->mState) {
    case 2:                         /* on a part of the tank in Grenade.c, not here */
        break;
    case kPieceFlies:
        if (self->mFlags & kPieceBounces) {
            MirrorDirection(&self->mNormal, &self->mStepBefore, &way);
            way.y *= 0.5f;
            way.x /= 3.0f;
            way.z /= 3.0f;
            self->mControl.mStep = way;
            self->mSpin *= -1;
            self->mFlags &= ~kPieceBounces;
        }
        self->mStepBefore = self->mControl.mStep;
        before = self->mControl.mPosition;
        self->mTurn.x += self->mSpin;
        self->mTurn.y += self->mSpin;
        if (PieceMove(self) < 0) {
            ActorEnd(self);
            return;
        }
        PieceTouch(self);
        self->mControl.mStep.y -= 9.0f;
        break;
    case kPieceSlides:
        before = self->mControl.mPosition;
        if (self->mOptions & kPieceEnds) {
            if (++self->mTime >= 120) {
                ActorEnd(self);
                return;
            }
        }
        if (PieceMove(self) < 0) {
            ActorEnd(self);
            return;
        }
        if (!(self->mFlags & kPieceLies) && (self->mControl.mOnGround & 1)) {
            PieceSlide(self);
        }
        PSVEC4Subtract(&self->mControl.mPosition, &before, &moved);
        if (!(self->mFlags & kPieceOnSlope)) {
            self->mControl.mStep.x /= 1.5f;
            self->mControl.mStep.z /= 1.5f;
        }
        if (AbsF(moved.x) > 0.1f || AbsF(moved.z) > 0.1f) {
            self->mYaw = VecYaw(&moved) + 0x400;
        }
        if (!(self->mOptions & kPieceKeepsPitch)) {
            self->mTurn.x = EaseAngleBy4(self->mTurn.x & 0xFFF, self->mPitch);
        }
        moved.x = self->mControl.mStep.x;
        moved.y = 0.0f;
        moved.z = self->mControl.mStep.z;
        VecLength(&moved);
        if (!(self->mFlags & kPieceLies)) {
            if (self->mControl.mOnGround & 1) {
                self->mControl.mStep.y = 0.0f;
                self->mFallTime = 0;
            } else if (++self->mFallTime >= 16) {
                self->mState = kPieceFlies;
                self->mBounces = 0;
                self->mFlags &= ~kPieceOnSlope;
                self->mControl.mFlags |= 0x102;
            }
            if (self->mControl.mHeight < 8.0f) {
                self->mControl.mStep.y -= 4.0f;
            } else {
                self->mControl.mStep.y -= self->mControl.mHeight - 8.0f;
            }
            if (AbsF(self->mControl.mStep.x) < 1.0f && AbsF(self->mControl.mStep.z) < 1.0f) {
                self->mControl.mStep = lbl_7F493220;
                self->mFlags |= kPieceCarried | kPieceLies;
            } else if (self->mControl.mWallCount != 0) {
                self->mControl.mStep = lbl_7F493220;
                self->mFlags |= kPieceCarried | kPieceLies;
            }
        }
        break;
    }
}

static void FallingPieceEnd(FallingPiece* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
}

static s32 PieceInitControl(FallingPiece* self, const Matrix* at, const Vec4* velocity, s32 name, s32 height) {
    Control* control = &self->mControl;
    Vec4 place;
    Vec4 offset;

    /* the pins and levers of grenades and others */
    if (name == 0x516723 || name == 0x5ABA57 || name == 0x516B23 || name == 0x6ABA57 || name == 0x116839 || name == 0x5F1157 ||
        name == 0x666AFB || name == 0xA7002E || name == 0x666B3B || name == 0xA8002E || name == 0xC26B0C || name == 0xA7459E) {
        if (fn_7F022FB4(control, 0, gAllMaps, 0) < 0) {
            return -1;
        }
    } else {
        if (fn_7F022FB4(control, name, gAllMaps, 0) < 0) {
            return -1;
        }
    }
    MatrixGetPlace(at, &place);
    TransformSet((Matrix*)at);
    TransformDirections(&self->mMiddle, &offset, 1);
    control->mStep = *velocity;
    control->mStep.x *= 0.25f;
    control->mStep.z *= 0.25f;
    PSVEC4Add(&place, &offset, &control->mPosition);
    fn_7F023F7C(control, height, 80, 80);
    control->x9c_ = 0x84;
    control->xb4_ = 0x84;
    control->mFlags |= 0x102;
    return 0;
}

static s32 FallingPieceInit(FallingPiece* self, const Matrix* at, const Vec4* velocity, s32 name, s32 options, s32 height) {
    Vec4 way;

    if (PieceInitControl(self, at, velocity, name, height) < 0) {
        return -1;
    }
    fn_7F04272C(&self->mBody, name, 0x32);
    if (self->mBody.mObject == NULL) {
        return -1;
    }
    fn_7F023E5C(&self->mControl, &self->mBody);
    if (options & kPieceFirstView) {
        self->mBody.mObject->mFlags |= 3 * kObjectNotIn;
        self->mBody.mObject->mFlags &= ~kObjectNotIn;
    }
    fn_7F042B20(&self->mBody, &self->mLighting);
    LightsAt(&self->mControl.mPosition, &self->mLighting, NULL);
    self->mBody.mTextureSet = gAllMaps;
    self->mBody.mObject->mMatrix = *at;
    ObjectUseTextures(self->mBody.mObject, gAllMaps);
    self->x238_ = NULL;
    self->mState = kPieceFlies;
    self->mSpin = 12;
    if (!(options & kPieceUpright)) {
        way.x = 0.0f;
        way.y = 0.0f;
        way.z = 100.0f;
    } else {
        way.x = 0.0f;
        way.y = -100.0f;
        way.z = 0.0f;
    }
    TransformSet((Matrix*)at);
    TransformDirections(&way, &way, 1);
    VecToAngles(&way, &self->mTurn);
    if (!(options & kPieceLevel)) {
        self->mTurn.x -= 0x400;
        self->mPitch = -0x400;
    }
    self->mStartYaw = self->mTurn.y;
    return 0;
}

void* fn_7F27AEFC(const Matrix* at, const Vec4* middle, const Vec4* velocity, s32 name, s32 options, s32 height, f32 below, f32 above) {
    FallingPiece* self = ActorNew(8, 0x2000, sizeof(FallingPiece), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FallingPieceUpdate, (ActorFunc)FallingPieceEnd);
        if (middle != NULL) {
            self->mMiddle = *middle;
        }
        if (FallingPieceInit(self, at, velocity, name, options, height) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mMaps = gAllMaps;
        self->mStart = *at;
        self->mBelow = below;
        self->mAbove = above;
        self->mOptions = options;
    }
    return self;
}
