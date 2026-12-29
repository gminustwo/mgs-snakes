#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Engine/ViewClear.h"
#include "Game/AimTarget.h"
#include "Game/Body.h"
#include "Game/Bullet.h"
#include "Game/Cartridges.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/Hanging.h"
#include "Game/HeadMarks.h"
#include "Game/HudFlags.h"
#include "Game/JeepChase.h"
#include "Game/LifeBar.h"
#include "Game/MerylAlly.h"
#include "Game/Ocelot.h"
#include "Game/OcelotGun.h"
#include "Game/Radar.h"
#include "Game/SoundPlace.h"
#include "Game/Spots.h"
#include "Game/Status.h"
#include "Game/StreamPlayer.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* The fight with Revolver Ocelot. He runs around the middle of the room, keeping away from Snake, shoots (off the walls as well) and has to
 * load his revolver after six shots. */

enum { kCorners = 8, kHitBoxes = 11, kBullets = 6, kLines = 12 };

/* Corners of the way around the room, two at each: the even and the odd ones of a pair lie next to each other. */
typedef struct Corner {
    s16 x, z;
} Corner;

/* What he does. */
enum {
    kOcelotAims = 0,
    kOcelotRuns = 1,
    kOcelotShoots = 2,
    kOcelotLoads = 3,
    kOcelotBeaten = 4,
    kOcelotLooks = 5,               /* a guess: while he speaks */
    kOcelotWaits = 6,
    kOcelotTurns = 7
};

/* His motions, named after where they are played. */
enum {
    kMotionStands = 0,
    kMotionStarts = 1,              /* he stands in it when the fight begins */
    kMotionDodges = 2,
    kMotionRuns = 3,
    kMotionShoots = 6,
    kMotionLoads = 8,
    kMotionStaggersA = 9,
    kMotionStaggersB = 10,
    kMotionChokes = 13,             /* a guess */
    kMotionTurns = 14,
    kMotionSways = 15               /* a guess */
};

/* Sounds of which one is chosen. */
enum {
    kSoundShells = 0x737,           /* the empty shells fall */
    kSoundShellsWet = 0x738         /* into water (a guess) */
};

typedef struct OcelotState {
    s32 mState;                     /* 0x00 */
    s32 mStep;                      /* 0x04 */
    s32 mBlocked;                   /* 0x08  he has said that he can't see Snake (a guess) */
    s32 mTime;                      /* 0x0C */
    u8 x10_[8];
    s32 mRunning;                   /* 0x18  shoots while he runs (a guess) */
} OcelotState;
CHECK_SIZEOF(OcelotState, 0x1C);

/* A shot that bounces off up to two walls: aimed at Snake's mirror image. */
typedef struct OcelotShot {
    s16 mPlace[4];                  /* 0x00 */
    s32 mWalls[4];                  /* 0x08 */
    s16 mWay[4];                    /* 0x18 */
    s32 mWallCount;                 /* 0x20 */
} OcelotShot;
CHECK_SIZEOF(OcelotShot, 0x24);

struct Ocelot;

/* One of the boxes that he is hit in. */
typedef struct OcelotPart {
    struct Ocelot* mSelf;           /* 0x0 */
    Matrix* mMatrix;                /* 0x4 */
    s32 mPart;                      /* 0x8  of the model */
} OcelotPart;

typedef struct HitBox {
    Vec4 mSize;                     /* 0x00  w: the part of the model */
    Vec4 mMiddle;                   /* 0x10 */
} HitBox;

typedef struct Ocelot {
    Actor mActor;                   /* 0x0000 */
    Pad* mPad;                      /* 0x0030 */
    u8 x34_[0xC];
    Control mControl;               /* 0x0040 */
    u8 x120_[0xB0];                 /* 0x0120  the rest of it */
    Body mBody;                     /* 0x01D0 */
    void* mHair;                    /* 0x01FC */
    u8 x200_[8];
    Angles mBend[8];                /* 0x0208  what bones are turned by: 0 his chest (bone 2), 1: 4, 2: 6, 5: 12, 6: 8, 7: 9 */
    u8 x248_[0x60];
    Angles mBendTo;                 /* 0x02A8  where mBend[5] goes */
    Lighting mLighting;              /* 0x02B0 */
    Target mTarget;                 /* 0x0330 */
    Target mTargets[kHitBoxes];     /* 0x03F0 */
    OcelotPart mParts[kHitBoxes];   /* 0x0C30 */
    u8 xcb4_[0xC];
    TargetDamage mDamage;           /* 0x0CC0 */
    Object* mShadow;                /* 0x0CE0 */
    u8 xce4_[0xC];
    Target mTouch;                  /* 0x0CF0  what hits those who come near */
    TargetDamage mTouchDamage;      /* 0x0DB0 */
    s32 xdd0_;                      /* 0x0DD0  for what fn_7F22D8A8 makes */
    AimTarget mAim;                 /* 0x0DD4 */
    RadarMark mMark;                /* 0x0DF4 */
    u8 xe18_[8];
    LifeBar mLifeBar;               /* 0x0E20 */
    u32 mVoice;                     /* 0x0E88 */
    u8 xe8c_[8];
    s32 mLifeLeft;                  /* 0x0E94  1024: all of it */
    u8 xe98_[4];
    DrawCall* mDrawCall;            /* 0x0E9C */
    TextureImage mBullet;           /* 0x0EA0 */
    Vec4 mPlace;                    /* 0x0ED4  where he was hit, or where he is to stand */
    s32 mAimTime;                   /* 0x0EE4 */
    s32 mBullets;                   /* 0x0EE8  in his revolver */
    s32 mLoaded;                    /* 0x0EEC  how many while he loads it */
    s32 mSinceShot;                 /* 0x0EF0  1 to 10 after one, 0 */
    s32 mIsLoading;                 /* 0x0EF4 */
    s32 mLastFrame;                 /* 0x0EF8  of the loading motion */
    s32 mIsRunning;                 /* 0x0EFC */
    s32 mHasArrived;                /* 0x0F00 */
    s32 mWantsToTurn;               /* 0x0F04 */
    s32 mIsHit;                     /* 0x0F08 */
    s32 mIsBack;                    /* 0x0F0C  for one frame: he can act again */
    s32 mStun;                      /* 0x0F10  frames */
    s32 mDodge;                     /* 0x0F14  frames */
    s32 mChaff;                     /* 0x0F18  frames of another stun */
    s32 mCorner;                    /* 0x0F1C  where he is */
    s32 mSnakeCorner;               /* 0x0F20 */
    s32 xf24_;
    s32 mSafe;                      /* 0x0F28  frames in which he can't be hit */
    s32 mTurnsBack;                 /* 0x0F2C  half a turn is left to be added */
    Matrix mGun;                    /* 0x0F30 */
    s32 mNod;                       /* 0x0F70  mBend[0].x goes there */
    s32 mTwist;                     /* 0x0F74  and .y */
    s32 mPitch;                     /* 0x0F78  mBend[1].y, [6].y and [7].y */
    s32 xf7c_;                      /* 0x0F7C  mBend[2].y */
    u8 xf80_[8];
    s32 mScript;                    /* 0x0F88  called when he is beaten */
    s32 mGunFlags;                  /* 0x0F8C  tells his revolver what he does */
    u8 xf90_[8];
    s32 mTalkedEnough;              /* 0x0F98 */
    s32 mTalks;                     /* 0x0F9C */
    u8 xfa0_[4];
    s32 mHasTalked;                 /* 0x0FA4 */
    OcelotState mState;             /* 0x0FA8 */
    OcelotShot mShot;               /* 0x0FC4 */
    s16 mGoal[4];                   /* 0x0FE8  x, 0, z */
    s32 mNextCorner;                /* 0x0FF0 */
    s32 mGoalCorner;                /* 0x0FF4 */
    s32 mRunTime;                   /* 0x0FF8 */
    s32 mMaxLife;                   /* 0x0FFC */
    s32 mNear;                      /* 0x1000 */
    s32 mNearRunning;               /* 0x1004 */
    s32 x1008_[3];
    s32 mName;                      /* 0x1014 */
    s32 mIsOn;                      /* 0x1018 */
    s32 mShotX101c;                 /* 0x101C  "b": given to a bullet */
    s32 mShotX1020;                 /* 0x1020  "s" */
    s32 mPause;                     /* 0x1024  frames before he aims again */
    s32 mShotFrame;                 /* 0x1028 */
    s32 mStunSafe;                  /* 0x102C  frames until he can be stunned again */
    s32 mTouchSafe;                 /* 0x1030 */
    s32 mSubtitle;                  /* 0x1034 */
    s32 mLineTexts[kLines];         /* 0x1038 */
    s32 mLineVoices[kLines];        /* 0x1068 */
    s32 mSeen;                      /* 0x1098  1: he has run from something on the ground */
    s8 x109c_;                      /* 0x109C  which lines he has said */
    s8 x109d_;                      /* 0x109D */
    s8 x109e_;                      /* 0x109E */
    s8 x109f_;                      /* 0x109F */
    s8 mTimesLoaded;                /* 0x10A0 */
    s8 mLoadLines;                  /* 0x10A1 */
    s8 x10a2_;                      /* 0x10A2 */
    s32 mHasOther;                  /* 0x10A4  "m" */
    void* x10a8_;
    s32 x10ac_;  
} Ocelot;
CHECK_OFFSETOF(Ocelot, mTarget, 0x330);
CHECK_OFFSETOF(Ocelot, mMark, 0xDF4);
CHECK_OFFSETOF(Ocelot, mState, 0xFA8);
CHECK_OFFSETOF(Ocelot, mShot, 0xFC4);
CHECK_OFFSETOF(Ocelot, mGoal, 0xFE8);
CHECK_OFFSETOF(Ocelot, mHasOther, 0x10A4);
CHECK_SIZEOF(Ocelot, 0x10B0);



static void OcelotShowLife(Ocelot* self);
static void OcelotShowSight(Ocelot* self);
static void OcelotMoveTargets(Ocelot* self);
static void OcelotEndStun(Ocelot* self);
static void OcelotBend(Ocelot* self);
static void OcelotSetState(OcelotState* state, s32 to);
static void OcelotAct(Ocelot* self);
static void OcelotBlink(Ocelot* self);
static void OcelotCountShot(Ocelot* self);
static void OcelotSteps(Ocelot* self);
static s32 OcelotSeesSpot(Ocelot* self);
static s32 OcelotMoveTouch(Ocelot* self);
static void OcelotTargetHit(Target* attack, Target* target, void* data);
static void OcelotPartHit(Target* attack, Target* target, void* data);
static void OcelotPlay(Ocelot* self, s32 layer, u64 bones, s32 number, s32 frames, f32 speed);
static void OcelotStopTalking(Ocelot* self);
static void OcelotSay(s32 sound, s32 force);
static void OcelotDrawBullets(Ocelot* self);
static s32 OcelotSees(Ocelot* self, s32 yaw);
static s32 OcelotCornerAt(s32 x, s32 z);
static s32 OcelotSnakeCorner(Ocelot* self);
static void OcelotChooseWalls(Ocelot* self, s32 twice);
static s32 OcelotAimAtWalls(Ocelot* self);
static s32 OcelotFollowWay(Ocelot* self);
static s32 OcelotRunAway(Ocelot* self);
static s32 OcelotRunClose(Ocelot* self);
static s32 OcelotRunToLoad(Ocelot* self);
static s32 OcelotIsHidden(Ocelot* self);
static void OcelotFire(Matrix* gun, s32 walls, Ocelot* self);
static void OcelotTalk(Ocelot* self, s32 line);
static s32 OcelotIsTalking(Ocelot* self);
static void OcelotHold(Ocelot* self, s32 layer);
static void OcelotGoOn(Ocelot* self, s32 layer);
static void OcelotStepWith(Ocelot* self, s32 layer);
static void OcelotMoveOnly(Ocelot* self, s32 layer, u64 bones);

static Ocelot* sOcelot;                     /* NULL: none */
static s32 sLegs;                           /* the numbers of his motion's layers */
static s32 sTurnLegs;
static s32 sLongest;                        /* sShotsAway's highest so far */
static s32 lbl_80557790;
static s32 lbl_80557794;
static s16* sWay;                           /* which corner he runs to, for each one Snake may be at */
static s16 sSnake[4];                       /* where Snake is */

static s32 sArms = 1;
static s32 sTurnArms = 1;
static Vec4 sMuzzle = {-25.0f, -325.0f, 100.0f, 0.0f};
static Vec4 sEye = {-225.38672f, 219.07471f, 781.40381f, 0.0f};
static Vec4 sSight[2] = {{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 15000.0f, 1.0f}};
static Corner sCorners[kCorners] = {
    {-600, 9500}, {750, 8650}, {1000, 3600}, {150, 2750}, {-4900, 2500}, {-5750, 3350}, {-6000, 8400}, {-5150, 9250}
};
static s32 lbl_7F470BC0 = 1;
static s32 sDodgeMotion = kMotionDodges;
static s32 sShotDistance = 5500;
static s32 sGunPart = 6;
static s32 sSlides = 1;

static HitBox sHitBoxes[kHitBoxes] = {
    {{96.0f, 140.0f, 96.0f, 12.0f}, {0.0f, 30.0f, 0.0f, 0.0f}},
    {{50.0f, 65.0f, 165.0f, 2.0f}, {100.0f, 100.0f, 0.0f, 0.0f}},
    {{45.0f, 175.0f, 65.0f, 4.0f}, {0.0f, -130.0f, 0.0f, 0.0f}},
    {{45.0f, 275.0f, 65.0f, 5.0f}, {0.0f, -160.0f, 0.0f, 0.0f}},
    {{45.0f, 175.0f, 65.0f, 8.0f}, {0.0f, -130.0f, 0.0f, 0.0f}},
    {{45.0f, 275.0f, 65.0f, 9.0f}, {0.0f, -160.0f, 0.0f, 0.0f}},
    {{85.0f, 250.0f, 100.0f, 13.0f}, {-10.0f, -200.0f, 0.0f, 0.0f}},
    {{85.0f, 275.0f, 120.0f, 14.0f}, {-20.0f, -250.0f, -20.0f, 0.0f}},
    {{85.0f, 250.0f, 100.0f, 17.0f}, {-10.0f, -200.0f, 0.0f, 0.0f}},
    {{85.0f, 275.0f, 120.0f, 18.0f}, {-20.0f, -250.0f, -20.0f, 0.0f}},
    {{210.0f, 350.0f, 150.0f, 1.0f}, {0.0f, 50.0f, 0.0f, 0.0f}}
};
static Vec4 sTouchSize = {200.0f, 200.0f, 200.0f, 0.0f};
static Vec4 sTouchPush = {0.0f, -100.0f, 100.0f, 0.0f};
static Vec4 sSize = {530.0f, 920.0f, 530.0f, 0.0f};
static Vec4 sMiddle = {0.0f, -195.0f, 0.0f, 0.0f};

static GXColor sGreen = {10, 130, 10, 255};
static GXColor sYellow = {255, 255, 10, 255};
static GXColor sGrey = {100, 100, 100, 255};

/* Walls that a shot bounces off, by where he and Snake are. */
static s16 sWalls[kCorners][2] = {{0, 3}, {2, 1}, {3, 1}, {0, 2}, {1, 2}, {3, 0}, {2, 0}, {1, 3}};
static s16 sSnakeWalls[kCorners] = {3, 1, 1, 2, 2, 0, 0, 3};
static s16 sOpposite[kCorners] = {5, 4, 7, 6, 1, 0, 3, 2};
/* The corners that he runs to. The first list of each pair, or the second if the way there would lead past Snake. */
static s16 sAwayA[kCorners] = {5, 4, 7, 6, 1, 0, 3, 2};
static s16 sAwayB[kCorners] = {5, 4, 7, 6, 1, 0, 3, 2};
static s16 sCloseA[kCorners] = {5, 4, 7, 6, 1, 0, 3, 2};
static s16 sCloseB[kCorners] = {5, 4, 7, 6, 1, 0, 3, 2};
static s16 sLoadA[kCorners] = {4, 5, 6, 7, 0, 1, 2, 3};
static s16 sLoadB[kCorners] = {4, 5, 6, 7, 0, 1, 2, 3};
static s16 sHidden[kCorners] = {0x60, 0x18, 0x81, 0x60, 0x06, 0x81, 0x18, 0x06};      /* bits of Snake's corners */

static void OcelotEmpty1(void) {
}

static void OcelotEmpty2(void) {
}

static void OcelotEmpty3(void) {
}

static void OcelotMessages(Ocelot* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 10:
            ActorEnd(self);
            break;
        case 0:
            fn_7F27E648(&self->mLifeBar);
            self->mBody.mObject->mFlags |= 3 * kObjectNotIn;
            fn_7F03C1CC(&self->mMark, 1);
            self->mIsOn = 0;
            break;
        case 1:
            fn_7F27E638(&self->mLifeBar);
            self->mBody.mObject->mFlags &= ~(3 * kObjectNotIn);
            fn_7F03C1BC(&self->mMark, 1);
            HudFlagsSet(4);
            self->mAim.mFlags &= ~1;
            self->mIsOn = 1;
            break;
        }
        message++;
    }
}

/* Keeps him out of the middle of the room. */
static void OcelotStayOutside(Ocelot* self) {
    s32 corner = OcelotCornerAt(self->mControl.mPosition.x, self->mControl.mPosition.z);

    if (corner == 0 || corner == 7) {
        if (self->mControl.mPosition.z < 8800.0f) {
            self->mControl.mPosition.z = 8800.0f;
        }
    }
    if (corner == 3 || corner == 4) {
        if (self->mControl.mPosition.z > 3200.0f) {
            self->mControl.mPosition.z = 3200.0f;
        }
    }
    if (corner == 1 || corner == 2) {
        if (self->mControl.mPosition.x < 300.0f) {
            self->mControl.mPosition.x = 300.0f;
        }
    }
    if (corner == 5 || corner == 6) {
        if (self->mControl.mPosition.x > -5300.0f) {
            self->mControl.mPosition.x = -5300.0f;
        }
    }
}

static void OcelotTurnBack(Ocelot* self) {
    if (self->mTurnsBack != 0) {
        self->mTurnsBack = 0;
        self->mControl.mRotation.y += 0x800;
        self->mControl.mRotation.y &= 0xFFF;
        self->mControl.mTurn.y = self->mControl.mRotation.y;
        self->mTurnsBack = 0;
    }
}

static void OcelotTurning(Ocelot* self) {
    if (self->mBody.mMotion->mLayers[sTurnLegs].mNumber == kMotionTurns && (self->mBody.mMotion->mLayers[sTurnLegs].mFlags & 1)) {
        self->mTurnsBack = 1;
        if (self->mIsRunning) {
            OcelotPlay(self, sLegs, 0xFFFFFF, kMotionRuns, 60, 0.0f);
            OcelotPlay(self, sTurnArms, 0xFFFFFF, kMotionRuns, 60, 0.0f);
            OcelotStepWith(self, sTurnArms);
            OcelotGoOn(self, sTurnArms);
            if (self->mIsLoading) {
                OcelotSetState(&self->mState, kOcelotLoads);
                if (self->mIsRunning) {
                    OcelotPlay(self, sLegs, 0x1FFE, kMotionLoads, 60, 0.0f);
                    OcelotStepWith(self, sTurnArms);
                    OcelotMoveOnly(self, sTurnArms, 0x1FE001);
                } else {
                    OcelotPlay(self, sLegs, 0xFFFFFF, kMotionLoads, 60, 0.0f);
                    OcelotStepWith(self, sLegs);
                    OcelotMoveOnly(self, sTurnArms, 0);
                }
                self->mShotFrame = -1;
                return;
            }
            OcelotSetState(&self->mState, kOcelotRuns);
        } else {
            OcelotSetState(&self->mState, kOcelotAims);
            OcelotPlay(self, sLegs, 0xFFFFFF, kMotionStands, 60, 0.0f);
            OcelotPlay(self, sTurnArms, 0xFFFFFF, kMotionStands, 60, 0.0f);
            OcelotStepWith(self, sTurnArms);
            OcelotGoOn(self, sTurnArms);
        }
        OcelotMoveOnly(self, sTurnArms ^ 1, 0);
    }
}

/* Lines for what the player does, one of each kind. */
static void OcelotComment(Ocelot* self) {
    if (!OcelotIsAlive()) {
        return;
    }
    if (self->x109d_ == 0 && lbl_805577A0 != 0 && sLongest < lbl_805577A0 && self->x109c_ != 0 && !OcelotIsTalking(self)) {
        OcelotTalk(self, 11);
        self->x109d_ = 1;
    } else {
        sLongest = lbl_805577A0;
    }
    if (self->x109e_ == 0 && (gGameStatus & 0x10) && !OcelotIsTalking(self)) {
        self->x109e_ = 1;
        OcelotTalk(self, 10);
    }
    if (lbl_8055779C > 3 && self->mTimesLoaded > 3 && self->x109f_ == 0 && !OcelotIsTalking(self)) {
        if (++self->x10a2_ > 30) {
            lbl_8055779C = 0;
            self->x109f_ = 1;
            OcelotTalk(self, 3);
        }
    }
    if (lbl_8055779C > 4 && self->mTimesLoaded > 5 && self->x109f_ == 1 && !OcelotIsTalking(self)) {
        self->x109f_ = 2;
        OcelotTalk(self, 4);
    }
}

static void OcelotUpdate(Ocelot* self) {
    if (self->mHasOther) {
        fn_7F07BB50(&self->x10a8_, &self->x10ac_, 0);
    }
    OcelotMessages(self);
    if (self->mIsOn) {
        sSnake[0] = lbl_80580A90.x;
        sSnake[2] = lbl_80580A90.z;
        sSnake[1] = lbl_80580A90.y;
        fn_7F04291C(&self->mBody);
        self->mControl.mHeight = self->mBody.mHeight;
        self->mControl.mStep.y = -32.0f;
        if (self->mControl.x30_ != 0 && self->mBody.mMotion->mLayers[0].mNumber != kMotionShoots && lbl_7F470BC0 != 0) {
            self->mControl.x30_ = 0;
        }
        fn_7F023170(&self->mControl);
        OcelotStayOutside(self);
        fn_7F0429C4(&self->mBody);
        OcelotMoveTargets(self);
        OcelotShowSight(self);
        OcelotShowLife(self);
        OcelotComment(self);
        OcelotAct(self);
        OcelotBend(self);
        OcelotBlink(self);
        OcelotTurnBack(self);
        LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
        OcelotCountShot(self);
        OcelotSteps(self);
    }
}

static void OcelotEnd(Ocelot* self) {
    RadarRemove(&self->mMark);
    fn_7F2F6F10(&self->mBody);
    if (self->mHair != NULL) {
        ActorEndIfAlive(self->mHair);
        self->mHair = NULL;
    }
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F27E1C0(&self->mLifeBar);
    AimTargetRemove(&self->mAim);
    TargetEnd(&self->mTarget);
    DrawCallHide(self->mDrawCall);
    DrawCallFree(self->mDrawCall);
    sOcelot = NULL;
}

static void OcelotShowLife(Ocelot* self) {
    self->mLifeBar.mLife = self->mTarget.mDamage->mLife;
    self->mLifeBar.mStamina = self->mTarget.mDamage->x16_;
}

static void OcelotShowSight(Ocelot* self) {
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 8128.0f,
                self->mIsLoading || self->mIsHit || self->mChaff ? 2 : self->mIsRunning || self->mState.mState == kOcelotLooks ? 3 : 1);
}

static void OcelotMoveTargets(Ocelot* self) {
    OcelotPart* part = self->mParts;
    Target* target = self->mTargets;
    s32 i;

    TargetSetPlace(&self->mTarget, &self->mControl.mPosition, gCurrentMap);
    for (i = 0; i < kHitBoxes; i++, target++, part++) {
        TargetSetMatrix(target, part->mMatrix, gCurrentMap);
    }
    OcelotMoveTouch(self);
}

/* Turns round on the spot. */
static void OcelotBeginTurn(Ocelot* self) {
    if (self->mBody.mMotion->mLayers[sTurnLegs].mNumber == kMotionTurns) {
        if (self->mState.mState != kOcelotTurns) {
            if (lbl_80557790 != 0) {
                return;
            }
        } else {
            return;
        }
    }
    if (self->mBody.mMotion->mLayers[sLegs].mNumber == kMotionLoads) {
        self->mShotFrame = self->mBody.mMotion->mLayers[sLegs].mFrame;
    } else {
        self->mShotFrame = -1;
    }
    OcelotSetState(&self->mState, kOcelotTurns);
    self->mIsRunning = 1;
    OcelotPlay(self, sTurnLegs, 0xFFFFFF, kMotionTurns, 40, 0.0f);
    OcelotStepWith(self, sTurnLegs);
    OcelotHold(self, sTurnLegs ^ 1);
    OcelotMoveOnly(self, sTurnLegs ^ 1, 0);
}

/* 1: he turns round first. */
static s32 OcelotRun(Ocelot* self) {
    s32 arms, legs;

    if (self->mWantsToTurn) {
        self->mWantsToTurn = 0;
        OcelotBeginTurn(self);
        return 1;
    }
    if (self->mIsRunning) {
        return 0;
    }
    self->mIsRunning = 1;
    if (self->mIsLoading) {
        arms = 0x1FE001;
        legs = 0x1FFE;
    } else {
        arms = 0xFFFFFF;
        legs = 0;
    }
    OcelotPlay(self, sArms, arms, kMotionRuns, 40, 0.0f);
    OcelotStepWith(self, sArms);
    OcelotMoveOnly(self, sLegs, legs);
    OcelotGoOn(self, sLegs);
    return 0;
}

static void OcelotStop(Ocelot* self) {
    self->mIsRunning = 0;
    OcelotPlay(self, sArms, 0, kMotionRuns, 40, 0.0f);
    OcelotHold(self, sArms);
    if (!self->mIsLoading) {
        OcelotPlay(self, sLegs, 0xFFFFFF, kMotionStands, 40, 0.0f);
    } else {
        OcelotMoveOnly(self, sLegs, 0xFFFFFF);
    }
    OcelotStepWith(self, sLegs);
}

static void OcelotStagger(Ocelot* self, s32 fromFront) {
    s32 which = Random() & 1;

    if (self->mBody.mMotion->mLayers[sArms].mNumber != kMotionStaggersA && self->mBody.mMotion->mLayers[sArms].mNumber != kMotionStaggersB) {
        OcelotPlay(self, sArms, 0xFFFFFF, which ? kMotionStaggersA : kMotionStaggersB, 40, 0.0f);
        OcelotStepWith(self, sArms);
        OcelotMoveOnly(self, sLegs, 0);
    }
    OcelotHold(self, sLegs);
}

static void OcelotRecover(Ocelot* self) {
    s32 arms, legs, other, moving;

    legs = 1;
    if (self->mIsRunning) {
        OcelotPlay(self, sArms, 0xFFE001, kMotionRuns, 40, 0.0f);
        OcelotStepWith(self, sArms);
        legs = 1;
    } else {
        OcelotPlay(self, sArms, 0, kMotionRuns, 40, 0.0f);
    }
    if (self->mIsLoading) {
        moving = self->mBody.mMotion->mLayers[0].mBones & 0x1FFE;
        arms = self->mBody.mMotion->mLayers[0].mBones;
        other = self->mBody.mMotion->mLayers[1].mBones;
        OcelotGoOn(self, sLegs);
        legs = 1;
        if (moving == 0 && self->mIsRunning) {
            OcelotMoveOnly(self, sLegs, 0x1FFE);
        } else if (arms == 0 && other == 0 && !self->mIsRunning) {
            OcelotMoveOnly(self, sLegs, 0xFFFFFF);
            OcelotStepWith(self, sLegs);
        }
    } else {
        OcelotPlay(self, sLegs, 0xFFFFFF, kMotionStands, 40, 0.0f);
        if (self->mState.mState == kOcelotAims) {
            OcelotStepWith(self, sLegs);
        }
    }
    if (legs && self->mState.mState == kOcelotTurns) {
        OcelotSetState(&self->mState, kOcelotAims);
    }
    if (self->mState.mState == kOcelotWaits) {
        self->mState.mStep = 180;
    }
}

static void OcelotPlayDodge(Ocelot* self) {
    if (sDodgeMotion != self->mBody.mMotion->mLayers[sArms].mNumber) {
        OcelotPlay(self, sArms, 0xFFFFFF, sDodgeMotion, 40, 0.0f);
        OcelotStepWith(self, sArms);
    }
    OcelotHold(self, sLegs);
}

static void OcelotEndDodge(Ocelot* self) {
    OcelotEndStun(self);
}

static void OcelotPlayStun(Ocelot* self) {
    if (self->mBody.mMotion->mLayers[sArms].mNumber != kMotionSways) {
        OcelotPlay(self, sArms, 0xFFFFFF, kMotionSways, 40, 0.0f);
        OcelotStepWith(self, sArms);
    }
    OcelotHold(self, sLegs);
}

static void OcelotEndStun(Ocelot* self) {
    if (self->mIsRunning) {
        OcelotPlay(self, sArms, 0xFFE001, kMotionRuns, 40, 0.0f);
        OcelotStepWith(self, sArms);
    } else {
        OcelotPlay(self, sArms, 0, kMotionRuns, 40, 0.0f);
    }
    if (self->mIsLoading) {
        OcelotGoOn(self, sLegs);
        if (!self->mIsRunning) {
            OcelotStepWith(self, sLegs);
        }
    } else {
        OcelotPlay(self, sLegs, 0xFFFFFF, kMotionStands, 40, 0.0f);
        if (!self->mIsRunning) {
            OcelotStepWith(self, sLegs);
        }
    }
    if (self->mState.mState == kOcelotWaits) {
        self->mState.mStep = 180;
    }
}

static void OcelotPlayChaff(Ocelot* self) {
    if (self->mBody.mMotion->mLayers[sArms].mNumber != kMotionChokes) {
        OcelotPlay(self, sArms, 0xFFFFFF, kMotionChokes, 40, 0.0f);
        OcelotStepWith(self, sArms);
    }
    OcelotHold(self, sLegs);
}

static void OcelotEndChaff(Ocelot* self) {
    if (self->mIsRunning) {
        OcelotPlay(self, sArms, 0xFFE001, kMotionRuns, 40, 0.0f);
        OcelotStepWith(self, sArms);
    } else {
        OcelotPlay(self, sArms, 0, kMotionRuns, 40, 0.0f);
    }
    if (self->mIsLoading) {
        OcelotGoOn(self, sLegs);
        if (!self->mIsRunning) {
            OcelotStepWith(self, sLegs);
        }
    } else {
        OcelotPlay(self, sLegs, 0xFFFFFF, kMotionStands, 40, 0.0f);
        if (!self->mIsRunning) {
            OcelotStepWith(self, sLegs);
        }
    }
}

static void OcelotStand(Ocelot* self) {
    OcelotPlay(self, sLegs, 0xFFFFFF, kMotionStands, 40, 0.0f);
    OcelotStepWith(self, sLegs);
}

static void OcelotBeginLoading(Ocelot* self) {
    self->mIsLoading = 1;
    self->mLastFrame = 0;
    self->mGunFlags |= 2;
    OcelotPlay(self, sLegs, 0xFFFFFF, kMotionLoads, 40, 0.0f);
    OcelotStepWith(self, sLegs);
    if (self->mIsRunning) {
        OcelotMoveOnly(self, sLegs, 0x1FFE);
        OcelotMoveOnly(self, sArms, 0x1FE001);
        OcelotStepWith(self, sArms);
    } else {
        OcelotMoveOnly(self, sArms, 0);
    }
}

static void OcelotEndLoading(Ocelot* self) {
    self->mIsLoading = 0;
    OcelotPlay(self, sLegs, 0xFFFFFF, kMotionStands, 40, 0.0f);
    if (self->mIsRunning) {
        OcelotMoveOnly(self, sLegs, 0);
        OcelotMoveOnly(self, sArms, 0xFFFFFF);
        OcelotStepWith(self, sArms);
    }
}

static void OcelotBend(Ocelot* self) {
    s32 pitch;

    self->mBend[0].y = EaseAngleBy4(self->mBend[0].y, self->mTwist);
    pitch = EaseAngleBy4(self->mBend[1].x, self->mPitch);
    self->mBend[1].x = pitch;
    self->mBend[2].y = EaseAngleBy4(self->mBend[2].y, self->xf7c_);
    self->mBend[6].x = pitch;
    self->mBend[7].x = pitch;
    self->mBend[5].x = EaseAngleBy4(self->mBend[5].x, self->mBendTo.x);
    self->mBend[0].x = EaseAngleBy4(self->mBend[0].x, self->mNod);
    BodyTurnBone(&self->mBody, &self->mBend[0], 2);
    BodyTurnBone(&self->mBody, &self->mBend[0], 2);
    BodyTurnBone(&self->mBody, &self->mBend[1], 4);
    BodyTurnBone(&self->mBody, &self->mBend[2], 6);
    BodyTurnBone(&self->mBody, &self->mBend[6], 8);
    BodyTurnBone(&self->mBody, &self->mBend[7], 9);
    BodyTurnBone(&self->mBody, &self->mBend[5], 12);
}

static void OcelotSetState(OcelotState* state, s32 to) {
    state->mState = to;
    state->mStep = 0;
}

#define FLAT_LENGTH(x, z) ((s32)SqrtAbs((x) * (x) + (z) * (z)))

static void OcelotAims(Ocelot* self, OcelotState* state) {
    s16 way[4];
    s16 at[4];
    s32 yaw, aim, arrived;

    PlaceToShorts(&self->mControl.mPosition.x, at);
    ShortsSubtract(sSnake, at, way);
    if (gPlayStopWait != 0) {
        self->mControl.mTurn.y = YawOf(way[0], way[2]);
        OcelotStand(self);
        return;
    }
    if (self->mBullets <= 0) {
        OcelotSetState(state, kOcelotLoads);
        OcelotBeginLoading(self);
        if (self->mTalkedEnough == 0 && self->mTalks < 3) {
            if (self->mHasTalked == 0) {
                if (!OcelotIsTalking(self)) {
                    OcelotTalk(self, 1);
                }
                self->mHasTalked = 1;
            }
        } else {
            OcelotSay(0x614, 0);
        }
        return;
    }
    if (ShortsLength(way) > self->mNear) {
        if (OcelotIsHidden(self)) {
            state->mTime++;
            self->mControl.mTurn.y = YawOf(way[0], way[2]);
            yaw = self->mControl.mTurn.y;
            if (self->mPause != 0) {
                return;
            }
            if (OcelotSees(self, yaw)) {
                if (state->mTime < 0) {
                    state->mTime = 0;
                }
                if (state->mTime < 5) {
                    return;
                }
                state->mTime = 0;
                aim = yaw;
                self->mShot.mWallCount = 0;
                *(Angles*)self->mShot.mWay = *(Angles*)way;
            } else {
                if (state->mTime < 5) {
                    return;
                }
                state->mTime = -60;
                if (state->mBlocked == 0) {
                    aim = yaw;
                    self->mShot.mWallCount = 0;
                    *(Angles*)self->mShot.mWay = *(Angles*)way;
                    if (!OcelotIsTalking(self)) {
                        state->mBlocked++;
                        OcelotTalk(self, 8);
                        OcelotSetState(state, kOcelotLooks);
                        return;
                    }
                } else {
                    self->mSnakeCorner = OcelotSnakeCorner(self);
                    OcelotChooseWalls(self, 1);
                    aim = OcelotAimAtWalls(self);
                    if ((rand() & 0x7F) < 8 && !OcelotIsTalking(self) && lbl_805577A4 > 5) {
                        self->x109c_ = 1;
                        OcelotTalk(self, 9);
                    }
                }
            }
            OcelotSetState(state, kOcelotShoots);
            self->mAimTime = 0;
            self->mControl.mTurn.y = yaw;
            self->mControl.x30_ = 1;
            self->mTwist = aim - yaw;
            OcelotPlay(self, sLegs, 0xFFFFFF, kMotionShoots, 40, 0.0f);
            OcelotStepWith(self, sLegs);
            OcelotGoOn(self, sLegs);
            OcelotMoveOnly(self, sArms, 0);
            self->mPitch = -YawOf(self->mShot.mWay[1], FLAT_LENGTH(self->mShot.mWay[0], self->mShot.mWay[2]));
            return;
        }
        arrived = OcelotRunAway(self);
    } else {
        arrived = OcelotRunAway(self);
        OcelotSay(0x613, 0);
    }
    OcelotSetState(state, kOcelotRuns);
    if (arrived == 0) {
        OcelotRun(self);
    }
}

static void OcelotRuns(Ocelot* self, OcelotState* state) {
    s16 way[4];
    s16 at[4];
    s32 distance, yaw;

    PlaceToShorts(&self->mControl.mPosition.x, at);
    ShortsSubtract(sSnake, at, way);
    distance = ShortsLength(way);
    if (self->mRunTime > 240) {
        self->mIsBack = 1;
        self->mPlace = self->mControl.mPosition;
    }
    if (self->mIsBack) {
        yaw = YawOf(way[0], way[2]);
        if (OcelotSees(self, yaw) && self->mBullets > 0 && (sShotDistance == 0 || distance > sShotDistance)) {
            self->mCorner = self->mGoalCorner;
            OcelotStop(self);
            self->mHasArrived = 0;
            self->mShot.mWallCount = 0;
            *(Angles*)self->mShot.mWay = *(Angles*)way;
            OcelotSetState(state, kOcelotShoots);
            self->mAimTime = 0;
            state->mTime = 0;
            self->mControl.mTurn.y = yaw;
            self->mControl.x30_ = 1;
            self->mTwist = 0;
            OcelotPlay(self, sLegs, 0xFFFFFF, kMotionShoots, 40, 0.0f);
            OcelotStepWith(self, sLegs);
            OcelotGoOn(self, sLegs);
            OcelotMoveOnly(self, sArms, 0);
            state->mRunning = 1;
            self->mPitch = -YawOf(self->mShot.mWay[1], FLAT_LENGTH(self->mShot.mWay[0], self->mShot.mWay[2]));
            return;
        }
        if (self->mBullets <= 0) {
            OcelotSetState(state, kOcelotLoads);
            OcelotBeginLoading(self);
            if (OcelotRunToLoad(self) == 0) {
                OcelotRun(self);
            }
            if (self->mTalkedEnough == 0 && self->mTalks < 3 && self->mHasTalked == 0) {
                if (!OcelotIsTalking(self)) {
                    OcelotTalk(self, 4);
                }
                self->mHasTalked = 1;
            }
            return;
        }
        if (OcelotRunAway(self) == 0) {
            OcelotRun(self);
        }
    }
    self->mHasArrived |= OcelotFollowWay(self);
    if (self->mHasArrived) {
        if (distance < self->mNearRunning) {
            if (OcelotRunClose(self) == 0) {
                OcelotRun(self);
            }
        } else {
            OcelotSetState(state, kOcelotAims);
            self->mCorner = self->mGoalCorner;
            OcelotStop(self);
            self->mHasArrived = 0;
        }
    }
}

static void OcelotShoots(Ocelot* self, OcelotState* state) {
    Matrix muzzle;
    s16 way[4];
    s16 at[4];
    s32 distance, yaw;

    PlaceToShorts(&self->mControl.mPosition.x, at);
    ShortsSubtract(sSnake, at, way);
    distance = FLAT_LENGTH(way[0], way[2]);
    yaw = YawOf(way[0], way[2]);
    if (self->mIsBack) {
        if (distance < 5000 || !OcelotSees(self, yaw) || self->mBullets <= 0) {
            if (OcelotRunToLoad(self) == 0) {
                if (OcelotRun(self) == 0) {
                    OcelotSetState(state, kOcelotRuns);
                }
            } else {
                OcelotSetState(state, kOcelotAims);
                OcelotStand(self);
                self->mTwist = 0;
                self->mPitch = 0;
            }
            return;
        }
        self->mShot.mWallCount = 0;
        *(Angles*)self->mShot.mWay = *(Angles*)way;
        OcelotSetState(state, kOcelotShoots);
        self->mAimTime = 0;
        state->mTime = 0;
        self->mControl.mTurn.y = yaw;
        self->mControl.x30_ = 1;
        self->mTwist = 0;
        OcelotPlay(self, sLegs, 0xFFFFFF, kMotionShoots, 40, 0.0f);
        OcelotStepWith(self, sLegs);
        OcelotGoOn(self, sLegs);
        OcelotMoveOnly(self, sArms, 0);
        self->mPitch = -YawOf(self->mShot.mWay[1], distance);
    }
    self->mAimTime++;
    switch (state->mStep) {
    case 0:
        if (state->mRunning) {
            self->mControl.mTurn.y = YawOf(way[0], way[2]);
        }
        if (self->mAimTime == 10) {
            self->mBend[7].x = self->mBend[6].x = self->mBend[1].x = self->mPitch;
            self->mBend[0].y = self->mTwist;
            OcelotPlay(self, sLegs, 0xFFFFFF, kMotionShoots, 0, 0.0f);
            OcelotStepWith(self, sLegs);
            OcelotGoOn(self, sLegs);
            OcelotMoveOnly(self, sArms, 0);
            state->mStep = 1;
        }
        break;
    case 1:
        self->mBullets--;
        self->mGun = self->mBody.mObject->mParts[sGunPart].mMatrix;
        TransformSet(&self->mGun);
        TransformMove(&sMuzzle);
        TransformGet(&muzzle);
        self->mGunFlags |= 5;
        OcelotFire(&muzzle, self->mShot.mWallCount, self);
        SoundPlayVolume(&self->mControl.mPosition, 0x620, 0x3F);
        self->mSinceShot = 1;
        state->mStep = 2;
        break;
    case 2:
        if (sSlides) {
            self->mControl.mPosition.x = EaseBy8(self->mControl.mPosition.x, self->mPlace.x);
            self->mControl.mPosition.z = EaseBy8(self->mControl.mPosition.z, self->mPlace.z);
        }
        if (self->mBody.mMotion->mLayers[sLegs].mFlags & 4) {
            if (!state->mRunning) {
                self->mPause = 35;
                OcelotSetState(state, kOcelotAims);
                OcelotStand(self);
                self->mTwist = 0;
                self->mPitch = 0;
            } else {
                OcelotSetState(state, kOcelotRuns);
                if (OcelotRunToLoad(self) == 0) {
                    OcelotRun(self);
                }
                state->mRunning = 0;
            }
        }
        break;
    }
}

static void OcelotLoads(Ocelot* self, OcelotState* state) {
    Matrix matrix;
    s16 way[4];
    s16 at[4];
    s16 snake[4];
    MotionLayer* layer;
    s32 frame, sound, line;

    PlaceToShorts(&self->mControl.mPosition.x, at);
    PlaceToShorts(&lbl_80580A90.x, snake);
    ShortsSubtract(snake, at, way);
    if (self->mIsBack) {
        if (self->mBullets == kBullets) {
            OcelotEndLoading(self);
            if (self->mIsRunning) {
                self->mHasArrived |= OcelotFollowWay(self);
                if (self->mHasArrived) {
                    self->mCorner = self->mGoalCorner;
                    OcelotStop(self);
                    self->mHasArrived = 0;
                } else {
                    OcelotSetState(state, kOcelotRuns);
                    return;
                }
            }
            OcelotSetState(state, kOcelotAims);
            return;
        }
        if (OcelotRunToLoad(self) == 0) {
            OcelotRun(self);
        }
    }
    if (self->mIsRunning) {
        self->mHasArrived |= OcelotFollowWay(self);
        if (self->mHasArrived) {
            self->mCorner = self->mGoalCorner;
            OcelotStop(self);
            self->mHasArrived = 0;
        }
    } else if (ShortsLength(way) < self->mNearRunning) {
        if (OcelotRunToLoad(self) == 0) {
            self->xdd0_ = 0x80008000;
            OcelotRun(self);
        }
    }
    layer = &self->mBody.mMotion->mLayers[sLegs];
    if (layer->mFlags & 4) {
        OcelotEndLoading(self);
        self->mTimesLoaded = self->mTimesLoaded >= 15 ? self->mTimesLoaded + 1 : 15;     /* the test is the wrong way round */
        if (self->mIsRunning) {
            self->mHasArrived |= OcelotFollowWay(self);
            if (self->mHasArrived) {
                self->mCorner = self->mGoalCorner;
                OcelotStop(self);
                self->mHasArrived = 0;
            } else {
                OcelotSetState(state, kOcelotRuns);
                return;
            }
        }
        OcelotSetState(state, kOcelotAims);
        return;
    }
    frame = layer->mFrame;
    sound = -1;
    if (self->mLastFrame != frame) {
        if (frame == 160) {
            sound = fn_7F03C214(&self->mControl, 0x768E91) ? kSoundShellsWet : kSoundShells;
            SoundPlayVolume(&self->mControl.mPosition, sound, 0x3F);
        }
        switch (frame) {
        case 37:
        case 56:
        case 74:
        case 94:
        case 113:
        case 130:
            sound = 0x622;
            break;
        case 129:
        case 131:
        case 132:
        case 133:
        case 134:
        case 135: {
            Vec4 at = {0.0f, -250.0f, 0.0f, 0.0f};

            TransformSet(&self->mBody.mObject->mParts[6].mMatrix);
            TransformMove(&at);
            TransformGet2(&matrix);
            fn_7F26EB38(&matrix, NULL, NULL);
            break;
        }
        case 160:
            sound = fn_7F03C214(&self->mControl, 0x768E91) ? kSoundShellsWet : kSoundShells;
            break;
        case 158:
        case 174:
        case 194:
        case 213:
        case 234:
        case 251:
            sound = 0x621;
            self->mLoaded++;
            self->mLoaded = self->mLoaded > kBullets ? kBullets : self->mLoaded;
            break;
        case 261:
            sound = 0x61F;
            break;
        case 318:
            sound = 0x60E;
            break;
        case 159:
        default:
            sound = -1;
            break;
        }
    } else {
        sound = -1;
    }
    self->mLastFrame = frame;
    if (sound != -1) {
        SoundPlayVolume(&self->mControl.mPosition, sound, 0x3F);
    }
    if (frame == 275) {
        if (self->mTalkedEnough == 0) {
            if (self->mHasTalked == 1) {
                if (!OcelotIsTalking(self)) {
                    line = rand() % 3 + 1;
                    if (self->mLoadLines == 0) {
                        self->mLoadLines = 1;
                        OcelotTalk(self, 2);
                    } else if (!(self->mLoadLines & line << 1)) {
                        s32 lines[3] = {5, 6, 7};

                        self->mLoadLines |= line << 1;
                        OcelotTalk(self, lines[line - 1]);
                    }
                }
                OcelotEmpty1();
                self->mHasTalked = 0;
            }
            if (++self->mTalks == 3) {
                self->mTalkedEnough = 1;
            }
        }
        self->mBullets = kBullets;
        self->mLoaded = 0;
    }
}

static void OcelotBeaten(Ocelot* self, OcelotState* state) {
    switch (state->mStep) {
    case 0:
        if (self->mIsRunning) {
            OcelotStop(self);
        }
        OcelotStand(self);
        if (self->mScript != 0 && gPlayStopWait == 0) {
            ScriptCall(self->mScript, NULL);
            self->mScript = 0;
        }
        state->mStep = 1;
        break;
    case 1:
        break;
    case 2:
        break;
    }
}

static void OcelotLooks(Ocelot* self, OcelotState* state) {
    s16 way[4];
    s16 at[4];
    s16 snake[4];

    PlaceToShorts(&self->mControl.mPosition.x, at);
    PlaceToShorts(&gSnakePosition.x, snake);
    ShortsSubtract(snake, at, way);
    self->mControl.mTurn.y = YawOf(way[0], way[2]);
    if (self->mIsBack) {
        if (OcelotRunToLoad(self) == 0) {
            if (OcelotRun(self) == 0) {
                OcelotSetState(state, kOcelotRuns);
            }
        } else {
            OcelotSetState(state, kOcelotAims);
            OcelotStand(self);
            self->mTwist = 0;
            self->mPitch = 0;
        }
        return;
    }
    if (self->mIsRunning) {
        self->mHasArrived |= OcelotFollowWay(self);
        if (self->mHasArrived) {
            self->mCorner = self->mGoalCorner;
            OcelotStop(self);
            self->mHasArrived = 0;
        }
    } else if (ShortsLength(way) < self->mNear) {
        if (OcelotRunClose(self) == 0) {
            OcelotRun(self);
        }
        return;
    }
    if (!fn_80051BB0(self->mVoice, 0, 0)) {
        self->mVoice = 0;
        if (self->mIsRunning) {
            OcelotSetState(state, kOcelotRuns);
        } else {
            OcelotSetState(state, kOcelotAims);
        }
    }
}

static void OcelotWaits(Ocelot* self, OcelotState* state) {
    if (++state->mStep > 180) {
        if (!OcelotIsTalking(self)) {
            OcelotTalk(self, 0);
        }
        OcelotSetState(&self->mState, kOcelotAims);
    }
}

/* -1: something has happened to him, he can't act. */
static s32 OcelotIsOut(Ocelot* self) {
    if (!self->mIsHit && !self->mChaff && !self->mStun && !(self->mSeen & 1) && OcelotSeesSpot(self)) {
        self->mDodge = 120;
        self->mSeen |= 1;
        OcelotStopTalking(self);
        OcelotSay(0x876, 1);
        self->mPlace = self->mControl.mPosition;
    }
    if (self->mIsHit) {
        if (self->mBody.mMotion->mLayers[sArms].mFlags & 4) {
            self->mSafe = 90;
            self->mIsHit = 0;
            self->mIsBack = 1;
            OcelotRecover(self);
            self->mTarget.mFlags &= ~0x15;
        }
        if (self->mStun) {
            if (--self->mStun == 0) {
                self->mIsBack = 1;
            }
        } else if (self->mChaff) {
            if (--self->mChaff == 0) {
                self->mIsBack = 1;
            }
        }
    } else if (self->mStun) {
        OcelotPlayStun(self);
        if (--self->mStun == 0) {
            OcelotEndStun(self);
            self->mIsBack = 1;
        }
    } else if (self->mChaff) {
        OcelotPlayChaff(self);
        if (--self->mChaff == 0) {
            OcelotEndChaff(self);
            self->mIsBack = 1;
        }
    } else if (self->mDodge) {
        OcelotPlayDodge(self);
        if (--self->mDodge == 0) {
            OcelotEndDodge(self);
            self->mIsBack = 1;
        }
    }
    if (self->mDodge) {
        self->mBendTo.x = 0x100;
        self->mNod = 0x100;
    } else {
        self->mBendTo.x = 0;
        self->mNod = 0;
    }
    if (self->mStun || self->mChaff || self->mIsHit || self->mDodge) {
        return -1;
    }
    return 0;
}

static s32 OcelotActs(Ocelot* self) {
    OcelotState* state = &self->mState;

    self->mPause = self->mPause <= 0 ? 0 : self->mPause - 1;
    self->mStunSafe = self->mStunSafe <= 0 ? 0 : self->mStunSafe - 1;
    self->mTouchSafe = self->mTouchSafe <= 0 ? 0 : self->mTouchSafe - 1;
    if (OcelotIsOut(self)) {
        return 0;
    }
    switch (state->mState) {
    case kOcelotAims:
        OcelotAims(self, state);
        break;
    case kOcelotRuns:
        OcelotRuns(self, state);
        break;
    case kOcelotShoots:
        OcelotShoots(self, state);
        break;
    case kOcelotLoads:
        OcelotLoads(self, state);
        break;
    case kOcelotBeaten:
        OcelotBeaten(self, state);
        break;
    case kOcelotLooks:
        OcelotLooks(self, state);
        break;
    case kOcelotWaits:
        OcelotWaits(self, state);
        break;
    case kOcelotTurns:
        OcelotTurning(self);
        break;
    }
    return 0;
}

static void OcelotAct(Ocelot* self) {
    OcelotActs(self);
    self->mIsBack = 0;
    if (gPlayStopWait < 0) {
        OcelotEmpty2();
        OcelotEmpty3();
    }
}

/* After he was hit. */
static void OcelotBlink(Ocelot* self) {
    if (self->mSafe > 1) {
        self->mSafe--;
        if (self->mSafe > 180) {
            self->mSafe = 90;
        }
        if ((self->mSafe & 0xF) >= 4) {
            self->mBody.mObject->mFlags &= ~(3 * kObjectNotIn);
            self->mGunFlags |= 0x20;
        }
    } else if (self->mSafe == 1) {
        self->mGunFlags |= 0x20;
        self->mBody.mObject->mFlags &= ~(3 * kObjectNotIn);
        self->mSafe--;
        self->mTarget.mFlags |= 0x15;
    }
    if (gPlayStopWait != 0) {
        self->mTarget.mFlags &= ~0x15;
    }
}

static void OcelotCountShot(Ocelot* self) {
    if (self->mSinceShot != 0) {
        if (self->mSinceShot < 10) {
            self->mSinceShot++;
        } else {
            self->mSinceShot = 0;
        }
    }
}

/* The sounds of his steps, which are others in water (a guess). */
static void OcelotSteps(Ocelot* self) {
    MotionLayer* layers = self->mBody.mMotion->mLayers;
    s32 legs = layers[0].mNumber;
    s32 arms = layers[1].mNumber;
    s32 frame = layers[0].mFrame;
    s32 armsFrame = layers[1].mFrame;
    s32 bones = layers[0].mBones;
    s32 armsBones = layers[1].mBones;

    if (legs == 14 && frame == 45 && (bones & 0xFFFFFF)) {
        if (fn_7F03C214(&self->mControl, 0x768E91)) {
            SoundPlayVolume(&self->mControl.mPosition, 0x644, 0x3F);
        }
        SoundPlayVolume(&self->mControl.mPosition, 0x4D2, 0x3F);
        SoundPlayVolume(&self->mControl.mPosition, 0x741, 0x3F);
    }
    if (arms == 3 && (armsBones & 0x1FE001) && (armsFrame == 25 || armsFrame == 46)) {
        if (fn_7F03C214(&self->mControl, 0x768E91)) {
            SoundPlayVolume(&self->mControl.mPosition, 0x644, 0x3F);
        }
        SoundPlayVolume(&self->mControl.mPosition, 0x4D0, 0x3F);
        SoundPlayVolume(&self->mControl.mPosition, 0x741, 0x3F);
    }
}

static void OcelotInitLifeBar(Ocelot* self) {
    LifeBar* bar = &self->mLifeBar;

    fn_7F27E314(bar, "OCELOT", 16, 180, 3, self->mMaxLife, self->mMaxLife, 0, 30, 10);
    fn_7F27E4C4(bar, 2);
    fn_7F27E598(bar, self->mMaxLife, self->mMaxLife, 0, 30);
    fn_7F27E0C8(bar);
}

static void OcelotInitControl(Control* control, s32 name, s32 script) {
    fn_7F022FB4(control, name, 0, 0);
    control->x38_[0] = 750.0f;
    control->mHeight = 1049.0f;
    fn_7F023F7C(control, 1200, 450, 500);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->x9c_ |= 0x20;
    control->mFlags |= 4;
    control->xb4_ |= 0x2000000;
    fn_7F024060(control, 4);
}

static void OcelotInitBody(Ocelot* self, Body* body, s32 name, Control* control, Lighting* light) {
    fn_7F04272C(body, name, 0x1000122);
    self->mShadow = ObjectNew(ResourceGet(ResourceId(0x1AD48E, 'k')), 0x20, 0);
    ObjectSetShadow(self->mBody.mObject, self->mShadow);
    fn_7F042B20(body, light);
    fn_7F042C2C(body, 2, 0x913A57, 0x20001);
    OcelotStepWith(sOcelot, 0);
    fn_7F042B6C(body, &control->mStep);
    OcelotPlay(sOcelot, sLegs, 0xFFFFFF, kMotionStarts, 40, 0.0f);
    OcelotPlay(sOcelot, sArms, 0, kMotionLoads, 40, 0.0f);
    OcelotHold(sOcelot, sArms);
    fn_7F023E5C(control, body);
    self->mHair = HairNew(0xC72CB4, 0xEF0941, 4, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x3ABD31, 1.3f);
}

static s32 OcelotPlaceControl(Control* control) {
    fn_7F023FB4(control, 750.0f, 100.0f + control->mPosition.y);
    fn_7F023EA8(control);
    return 0;
}

static s32 OcelotInitPlace(Ocelot* self) {
    self->mControl.mPosition.x = -500.0f;
    self->mControl.mPosition.y = 0.0f;
    self->mControl.mPosition.z = 10500.0f;
    self->mControl.mRotation.x = self->mControl.mTurn.x = 0;
    self->mControl.mRotation.y = self->mControl.mTurn.y = 0;
    self->mControl.mRotation.z = self->mControl.mTurn.z = 0;
    return 0;
}

static s32 OcelotInitMark(Ocelot* self) {
    RadarAdd(&self->mMark, &self->mControl.mPosition, 11, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mMark, 2000.0f, -1600.0f);
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 8128.0f, 1);
    fn_7F03C1CC(&self->mMark, 1);
    return 0;
}

/* Moves four things there (another actor's). */
void fn_7F03F67C(void** things, Matrix* matrix) {
    s32 place[4];
    s32 i;

    place[0] = matrix->mRow[3].x;
    place[1] = matrix->mRow[3].y;
    place[2] = matrix->mRow[3].z;
    for (i = 0; i < 4; i++) {
        fn_7F10BF44(things[i], (s32*)&lbl_7F493210, matrix);
        fn_7F10C154(things[i], place);
    }
}

/* Something lies in front of his feet that he has to step back from: he turns there. */
static s32 OcelotSeesSpot(Ocelot* self) {
    SpotList* spots = &gCommonSpots;
    Spot* next;
    s32 seen = 0;
    s32 distance;
    s32 yaw;
    Vec4 way;
    Spot* spot;
    Spot* first = spots->mFirst;

    if (first == NULL || (self->mSeen & 1)) {
        return 0;
    }
    next = first;
    while (next != NULL && !seen) {
        spot = next;
        next = next->mNext;
        if (spot->mValue & 0x20) {
            VecSubtract(&spot->mPosition, &self->mControl.mPosition, &way);
            way.y = 0.0f;
            distance = VecLength(&way);
            yaw = VecYaw(&way);
            if (distance < 700 && AngleBetween(self->mControl.mRotation.y, yaw) < 1300) {
                self->mControl.mTurn.y = YawOf(way.x, way.z);
                seen = 1;
            }
        }
    }
    return seen;
}

static s32 OcelotInitState(Ocelot* self, s32 name, s32 script) {
    OcelotInitPlace(self);
    if (ScriptFind('e') != NULL) {
        self->mScript = ScriptValue(ScriptMore());
    }
    self->mPad = gPads;
    self->mCorner = 5;
    self->mControl.mPosition.x = -6000.0f;
    self->mControl.mPosition.z = 2500.0f;
    self->mPlace = self->mControl.mPosition;
    self->mBullets = kBullets;
    self->mIsLoading = 0;
    self->mHasArrived = 0;
    self->mSnakeCorner = 0;
    self->xf24_ = 0;
    self->mSafe = 0;
    self->mSinceShot = 0;
    self->mGunFlags = 0x8000;
    self->mTalkedEnough = 0;
    self->mNear = 5000;
    self->mNearRunning = 5000;
    self->mMaxLife = ScriptNumber('h', 1024);
    self->x1008_[0] = 30;
    self->x1008_[1] = 30;
    self->x1008_[2] = 180;
    self->mShotX101c = ScriptNumber('b', 15);
    self->mShotX1020 = ScriptNumber('s', 325);
    ScriptReadLines('i', 'a', self->mLineTexts, self->mLineVoices, kLines);
    OcelotSetState(&self->mState, kOcelotWaits);
    sOcelot = self;
    lbl_805577A4 = 0;
    lbl_805577A0 = 0;
    self->mVoice = 0;
    self->mIsOn = 0;
    self->mShotFrame = -1;
    self->mHasOther = ScriptNumber('m', 0);
    return 0;
}

static void OcelotInitHoming(Ocelot* self) {
    AimTargetSet(&self->mAim, &self->mBody.mObject->mParts[2].mMatrix, &self->mBody, &self->mControl.mMap, &self->mControl, 2);
    AimTargetSetTarget(&self->mAim, &self->mTarget);
    AimTargetAdd(&self->mAim);
    self->mAim.mFlags |= 1;
}

static void OcelotInitGun(Ocelot* self) {
    ActorLink(self, NewOcelotGun(&self->mBody, &self->mBody.mObject->mParts[6].mMatrix, &self->mGunFlags, 0x938C48));
}

static void OcelotTouched(Target* attack, Target* target, void* data) {
    Ocelot* self = data;

    TargetForget(target);
    target->mHit &= ~0x80ULL;
    if (self->mTouchSafe == 0) {
        self->mTouchSafe = 350;
        self->mIsHit = 1;
        OcelotStagger(self, 1);
        self->mTarget.mFlags &= ~0x15;
        OcelotSay(0x619, 0);
    }
}

static s32 OcelotInitTouch(Ocelot* self) {
    Target* touch = &self->mTouch;
    Vec4 push;

    TargetInit(touch, 0x1000080, 0, 1, &sTouchSize, &lbl_7F493220);
    TargetSetKind(touch, 0x0000104000000000ULL);
    TargetSetMatrixPlace(touch, &self->mBody.mObject->mParts[2].mMatrix, gCurrentMap);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformDirections(&sTouchPush, &push, 1);
    TargetSetDamage(touch, &self->mTouchDamage, 0, 255, 0, 0, &push);
    TargetSetFunc(touch, OcelotTouched, self);
    return 1;
}

static s32 OcelotMoveTouch(Ocelot* self) {
    Target* touch = &self->mTouch;

    TargetSetMatrixPlace(touch, &self->mBody.mObject->mParts[2].mMatrix, gCurrentMap);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TargetAdd(touch);
    return 1;
}

static s32 OcelotInitTargets(Ocelot* self, s32 name, s32 map) {
    OcelotPart* part;
    Target* targets;
    HitBox* box = sHitBoxes;
    s32 i;
    Target* target = &self->mTarget;

    TargetInit(target, 0x2050015, map, 2, &sSize, &sMiddle);
    TargetSetDamage(target, &self->mDamage, 1, self->mMaxLife, self->mMaxLife, 0, &lbl_7F493220);
    TargetSetFunc(target, OcelotTargetHit, &self->mParts[10]);
    TargetAdd(target);
    targets = self->mTargets;
    part = self->mParts;
    TargetAddParts(target, targets, kHitBoxes, 0);
    for (i = 0; i < kHitBoxes; i++, targets++, box++, part++) {
        part->mMatrix = &self->mBody.mObject->mParts[(s32)box->mSize.w].mMatrix;
        part->mSelf = self;
        part->mPart = box->mSize.w;
        TargetInit(targets, 0x2014011, map, 2, &box->mSize, &box->mMiddle);
        TargetSetKind(targets, 0);
        TargetSetDamage(targets, &self->mDamage, 1, self->mMaxLife, self->mMaxLife, 0, &lbl_7F493220);
        TargetSetFunc(targets, OcelotPartHit, part);
    }
    OcelotInitTouch(self);
    return 0;
}

static void OcelotBleed(Ocelot* self, Target* target, s32 r5) {
    ActorLink(self, fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, r5, 0));
}

void fn_7F03FE14(Body* body, s32 part, Vec4* way, TargetDamage* damage) {
    Vec4 at;
    Vec4 direction;
    Angles angles;

    FindNearestVertex(&at, &direction, body->mObject, part, way);
    fn_7F174234(&direction, &angles);
    angles.x -= 0x400;
    fn_7F2F7610(0x26585C, 0, &angles, body, part, &at, 0x200, 4);
}

/* kinds of attacks: bits of Target.mKind, only as far as they are told apart here */
#define kAttackGas 0x0400000000000000ULL        /* he can't act for a while */
#define kAttackBullet 2ULL

/* 1: it did nothing else. */
static s32 OcelotHurt(Target* attack, Target* target, OcelotPart* part, s32 r6) {
    Ocelot* self = part->mSelf;
    s32 isBullet = 0;
    s32 life, front;

    if (attack->mKind & 0x0408032300068BFEULL) {
        if (attack->mKind & 0x0000030100000000ULL) {
            target->mDamage->x16_ -= 4;
        } else if (attack->mKind & 0x0000002000000000ULL) {
            target->mDamage->x16_ -= 4;
        } else if (attack->mKind & 0x0000000200000000ULL) {
            target->mDamage->x16_ -= 4;
        } else if (attack->mKind & 0x800) {
            self->mChaff = 120;
            OcelotSay(0x61A, 1);
            self->mPlace = self->mControl.mPosition;
            return 1;
        } else if (attack->mKind & kAttackGas) {
            if (self->mStunSafe == 0) {
                self->mStunSafe = 400;
                self->mStun = 180;
                self->mPlace = self->mControl.mPosition;
                attack->mDamage->x16_ = 0;
                OcelotSay(0x61A, 1);
            } else {
                return 1;
            }
        } else if (attack->mKind & 0x203E0) {
            attack->mDamage->mForce = self->mMaxLife >> 2;
            OcelotBleed(self, target, 0);
        } else if (attack->mKind & kAttackBullet) {
            isBullet = 1;
            fn_7F03FE14(&self->mBody, part->mPart, &target->x80_, attack->mDamage);
        } else {
            OcelotBleed(self, target, 0);
        }
        self->mIsHit = 1;
        if (isBullet) {
            if (part->mPart == 12) {
                target->mDamage->x16_ -= self->mMaxLife >> 2;
            }
            target->mDamage->x16_ -= 5;
        } else if (attack->mKind & kAttackGas) {
            attack->mDamage->mForce = 5;
            self->mIsHit = 0;
            TargetHurt(attack, target);
        } else {
            if (part->mPart == 12) {
                attack->mDamage->mForce = self->mMaxLife >> 2;
            }
            TargetHurt(attack, target);
        }
        if (gPlayStopWait != 0) {
            if (self->mTarget.mDamage->mLife <= 0) {
                self->mTarget.mDamage->mLife = 1;
            }
        }
        life = self->mTarget.mDamage->mLife;
        front = fn_7F17427C(&self->mControl.mPosition, &gSnakePosition);
        front = AngleBetween(self->mControl.mTurn.y, front) < 0x400;
        self->mLifeLeft = (life << 10) / self->mMaxLife;
        if (life > 0 && target->mDamage->x16_ > 0) {
            if (!(attack->mKind & kAttackGas)) {
                OcelotStagger(self, front);
                self->mTarget.mFlags &= ~0x15;
                OcelotStopTalking(self);
                OcelotSay(0x619, 1);
            }
        } else {
            if (life <= 0 && !(attack->mKind & kAttackGas)) {
                gState->x16c_++;
            }
            PadOff(0);
            self->mState.mState = kOcelotBeaten;
            self->mState.mStep = 0;
            OcelotStagger(self, front);
            self->mLifeLeft = 0;
            OcelotStopTalking(self);
            OcelotSay(0x618, 1);
        }
        self->mPlace = self->mControl.mPosition;
    }
    return 0;
}

static void OcelotTargetHit(Target* attack, Target* target, void* data) {
    OcelotPart* part = data;
    Ocelot* self = part->mSelf;

    if (self->mIsOn) {
        switch ((s64)(target->mHit & 0x81)) {
        case 0x01:
        case 0x81:
            TargetForget(target);
            if (!((gSnakeStatus & 1) || (gSnakeStatus & 0x0000040000000000ULL)) || (attack->mKind & kAttackGas) || (attack->mKind & 0x20BE0)) {
                OcelotHurt(attack, target, part, 1);
            }
            break;
        case 0x80:
            TargetForget(target);
            target->mHit &= ~0x80ULL;
            if (self->mTouchSafe == 0) {
                self->mTouchSafe = 350;
                self->mIsHit = 1;
                OcelotStagger(self, 1);
                self->mTarget.mFlags &= ~0x15;
                OcelotSay(0x619, 0);
            }
            break;
        }
    }
}

static void OcelotPartHit(Target* attack, Target* target, void* data) {
    OcelotPart* part = data;
    Ocelot* self = part->mSelf;

    if ((target->mHit & 1) && self->mIsOn) {
        TargetForget(target);
        if ((gSnakeStatus & 1) || (gSnakeStatus & 0x0000040000000000ULL)) {
            OcelotHurt(attack, target, part, 0);
        }
    }
}

static s32 OcelotInit(Ocelot* self, s32 name, s32 script) {
    Control* control = &self->mControl;

    OcelotInitControl(control, name, script);
    OcelotInitState(self, name, script);
    OcelotInitBody(self, &self->mBody, 0x938C32, control, &self->mLighting);
    OcelotInitTargets(self, name, script);
    OcelotInitGun(self);
    ActorLink(self, fn_7F22D8A8(&self->mBody.mObject->mParts[12].mMatrix, (u32*)&self->xdd0_, NULL, &self->mControl));
    OcelotInitHoming(self);
    OcelotPlaceControl(control);
    OcelotInitLifeBar(self);
    OcelotInitMark(self);
    self->mDrawCall = DrawCallNew(kDrawCallLast, 4, 240);
    DrawCallShow(self->mDrawCall);
    DrawCallSet(self->mDrawCall, (DrawCallFunc)OcelotDrawBullets, self);
    TextureFindImageIn(0x899C71, 0x285DE1, &self->mBullet);
    if (self->mHasOther) {
        fn_7F07B92C(&self->x10a8_, &self->x10ac_);
        PadWatchOther(1, 0);
    }
    return 0;
}

/* Tells his revolver when he stops aiming or loading before the end. */
static s32 OcelotGunMotionEnds(Ocelot* self, s32 layer, u64 bones, s32 number) {
    s32 before = self->mBody.mMotion->mLayers[0].mNumber;
    s32 flags = 0;

    if (before == 6 && number != 6 && bones != 0) {
        flags = self->mGunFlags |= 8;
    } else if (before == 8 && number != 6 && bones != 0) {
        flags = self->mGunFlags |= 8;
    }
    return flags;
}

/* bones: bits of those that move. speed 0: the usual one. */
static void OcelotPlay(Ocelot* self, s32 layer, u64 bones, s32 number, s32 frames, f32 speed) {
    OcelotGunMotionEnds(self, layer, bones, number);
    fn_7F042C94(&self->mBody, layer, number, 0, bones, frames);
    if (number == 14) {
        fn_7F110BF4(self->mBody.mMotion, 6.75f);
    } else {
        fn_7F110BF4(self->mBody.mMotion, 0.0f == speed ? 5.0f : speed);
    }
}

static void OcelotStopTalking(Ocelot* self) {
    fn_80050B54(self->mVoice, 3);
    StreamStop(self->mSubtitle);
}

/* A short sound of his voice. force: even while he speaks. */
static void OcelotSay(s32 sound, s32 force) {
    s32 isTalking = OcelotIsTalking(sOcelot);
    Ocelot* self = sOcelot;

    if (!isTalking || isTalking && force) {
        if (force) {
            OcelotStopTalking(self);
        }
        SoundStartWith(sound, 0x3F, &sOcelot->mControl.mPosition, 0, 0);
    }
}

/* The six bullets on the screen. */
static void OcelotDrawBullets(Ocelot* self) {
    GXColor* color;
    s32 count, x, i;

    if ((self->mLifeLeft != 0 || self->mScript != 0) && self != NULL && !PlayHasStopped() && self->mIsOn && !(gPause & 2)) {
        x = 205;
        if (self->mBullets != 0) {
            count = self->mBullets;
            color = &sYellow;
        } else {
            count = self->mLoaded;
            color = &sGreen;
        }
        if (TextureHasPalette(&self->mBullet.mTexture)) {
            GXLoadTlut(&self->mBullet.mPalette, 0);
        }
        for (i = count; i > 0; i--) {
            fn_7F2EAB18(&self->mBullet.mTexture, x << 4, 47 << 4, x + 12 << 4, 71 << 4, *color);
            x += 10;
        }
        color = &sGrey;
        for (; count < kBullets; count++) {
            fn_7F2EAB18(&self->mBullet.mTexture, x << 4, 47 << 4, x + 12 << 4, 71 << 4, *color);
            x += 10;
        }
    }
}

/* 1: nothing stands between his revolver and Snake if he turns that way. */
static s32 OcelotSees(Ocelot* self, s32 yaw) {
    Angles angles;
    Vec4 line[2];
    Vec4 snake;
    Vec4 way;
    s32 distance, seen;

    angles.x = angles.z = 0;
    angles.y = yaw + 14;
    TransformMake(&self->mControl.mPosition, &angles);
    TransformMove(&sEye);
    TransformPoints(sSight, line, 2);
    fn_7F10B744(self->mControl.mMap, &line[0], &line[1], 0x10F, ~0x40000, ~0x40000);
    fn_7F10B7C4(&line[1]);
    ShortsToPlace(sSnake, &snake.x);
    VecSubtract(&snake, &line[0], &way);
    distance = VecLength(&way);
    VecSubtract(&line[1], &line[0], &line[0]);
    seen = VecLength(&line[0]);
    if (seen >= distance) {
        return 1;
    }
    return 0;
}

/* 0 to 7, around the middle of the room. */
static s32 OcelotCornerAt(s32 x, s32 z) {
    s32 dx = x + 2500;
    s32 dz = z - 6000;
    s32 across = dx > 0 ? dx : -dx;
    s32 isSteep = across <= (dz > 0 ? dz : -dz);

    if (dx > 0) {
        if (dz > 0) {
            return 1 - isSteep;
        }
        return isSteep + 2;
    }
    if (dz > 0) {
        return isSteep + 6;
    }
    return 5 - isSteep;
}

static s32 OcelotSnakeCorner(Ocelot* self) {
    return OcelotCornerAt(lbl_80580A90.x, lbl_80580A90.z);
}

/* once: only off one wall. */
static void OcelotChooseWalls(Ocelot* self, s32 twice) {
    s32 corner, snake, first, second;

    self->mShot.mWallCount = 0;
    corner = self->mCorner;
    snake = self->mSnakeCorner;
    first = sSnakeWalls[snake];
    if (snake == sOpposite[corner]) {
        self->mShot.mWallCount = 1;
        self->mShot.mWalls[0] = first;
        return;
    }
    second = sWalls[corner][0];
    if (first == second) {
        second = sWalls[corner][1];
    }
    if (twice == 0) {
        self->mShot.mWallCount = 1;
        self->mShot.mWalls[0] = second;
        return;
    }
    self->mShot.mWallCount = 2;
    self->mShot.mWalls[0] = first;
    self->mShot.mWalls[1] = second;
}

/* A place as a mirror on that wall shows it. */
static void OcelotMirror(s16* place, s32 wall) {
    switch (wall) {
    case 0:
        place[0] = -15000 - place[0];
        break;
    case 1:
        place[0] = 5000 - place[0];
        break;
    case 2:
        place[2] = 2000 - place[2];
        break;
    case 3:
        place[2] = 22000 - place[2];
        break;
    }
}

static s32 OcelotAimAtMirrors(Ocelot* self) {
    s16 at[4];
    OcelotShot* shot = &self->mShot;
    s16* way;
    s32 count;
    s32* wall = shot->mWalls;

    way = shot->mWay;
    *(Angles*)shot->mPlace = *(Angles*)sSnake;
    for (count = shot->mWallCount; count > 0; count--) {
        OcelotMirror(shot->mPlace, *wall++);
    }
    PlaceToShorts(&self->mControl.mPosition.x, at);
    ShortsSubtract(shot->mPlace, at, way);
    return YawOf(way[0], way[2]) & 0xFFF;
}

static s32 OcelotAimAtWalls(Ocelot* self) {
    return OcelotAimAtMirrors(self);
}

/* The next corner on the way around, not past Snake. */
static s32 OcelotCornerTo(s32 from, s32 to) {
    s32 snake = (OcelotCornerAt(lbl_80580A90.x, lbl_80580A90.z) - from) & 7;

    if (snake < 2 || snake > 5) {
        if (snake < 4) {
            return (from - 1) & 7;
        }
        return (from + 1) & 7;
    }
    return ((to - from) & 7) < 4 ? (from + 1) & 7 : (from - 1) & 7;
}

/* How far he still has to turn. */
#define TURN_LEFT(self) (((self)->mControl.mRotation.y & 0xFFF) - ((self)->mControl.mTurn.y & 0xFFF))
#define ABSOLUTE(a) ((a) < 0 ? -(a) : (a))

static s32 OcelotSnakeDistance(void) {
    s16 at[4];
    s16 way[4];
    s32 distance = -1;

    if (sOcelot != NULL) {
        PlaceToShorts(&sOcelot->mControl.mPosition.x, at);
        ShortsSubtract(sSnake, at, way);
        distance = ShortsLength(way);
    }
    return distance;
}

/* This function and the next one don't match: the game has a nop in the two empty else branches of the last test here and of the one for
 * a turn there, and neither function is optimized as others are (way is stored though nobody reads it). A leftover of inline assembly,
 * it seems. */

/* -1: he is there already. */
static s32 OcelotRunFrom(Ocelot* self, s32 goal) {
    s16 way[4];
    s32 from = self->mCorner;
    s32 next, x, z, dx, dz, length, distance, turn;

    if (from == goal) {
        return -1;
    }
    self->mRunTime = 0;
    self->mGoalCorner = goal;
    next = OcelotCornerTo(from, goal);
    if (from >> 1 != next >> 1) {
        self->mNextCorner = next;
    } else {
        x = sCorners[from].x - self->mControl.mPosition.x;
        z = sCorners[from].z - self->mControl.mPosition.z;
        self->mControl.mTurn.y = YawOf(x, z) & 0xFFF;
        length = FLAT_LENGTH(x, z);
        dx = sCorners[from].x - self->mControl.mPosition.x;
        dz = sCorners[from].z - self->mControl.mPosition.z;
        distance = FLAT_LENGTH(dx, dz);         /* the same once more */
        if (length < 1000 || distance < 1800) {
            self->mNextCorner = next;
        } else {
            self->mNextCorner = from;
        }
    }
    self->mGoal[0] = sCorners[self->mNextCorner].x;
    self->mGoal[2] = sCorners[self->mNextCorner].z;
    dx = self->mGoal[0] - self->mControl.mPosition.x;
    dz = self->mGoal[2] - self->mControl.mPosition.z;
    way[0] = dx;
    way[0] = 0;                     /* meant for way[1] */
    way[2] = dz;
    self->mControl.mTurn.y = YawOf(dx, dz) & 0xFFF;
    self->mControl.x30_ = lbl_80557794;
    turn = ABSOLUTE(TURN_LEFT(self));
    if (turn > 0x600 && turn < 0xA00) {
        if (OcelotSnakeDistance() < 3500) {
            self->mControl.mTurn.y = self->mControl.mRotation.y;
            self->mWantsToTurn = 1;
        }
    }
    return 0;
}

/* -1: he has arrived. */
static s32 OcelotFollowWay(Ocelot* self) {
    s16 way[4];
    s32 x, z, turn, corner;

    if (self->mHasArrived) {
        return -1;
    }
    x = self->mGoal[0] - self->mControl.mPosition.x;
    z = self->mGoal[2] - self->mControl.mPosition.z;
    way[1] = 0;
    way[0] = x;
    way[2] = z;
    if (FLAT_LENGTH(x, z) < 300) {
        self->mGoalCorner = sWay[OcelotCornerAt(lbl_80580A90.x, lbl_80580A90.z)];
        corner = self->mNextCorner;
        if (self->mGoalCorner == corner) {
            self->mPlace.x = sCorners[corner].x;
            self->mPlace.z = sCorners[corner].z;
            return -1;
        }
        corner = OcelotCornerTo(corner, self->mGoalCorner);
        self->mNextCorner = corner;
        self->mGoal[0] = sCorners[corner].x;
        self->mGoal[2] = sCorners[corner].z;
        x = self->mGoal[0] - self->mControl.mPosition.x;
        z = self->mGoal[2] - self->mControl.mPosition.z;
    }
    self->mControl.mTurn.y = YawOf(x, z) & 0xFFF;
    if (FLAT_LENGTH(x, z) < 2000) {
        self->mControl.mRotation.y = EaseBy2(self->mControl.mRotation.y, self->mControl.mTurn.y);
    } else {
        turn = ABSOLUTE(TURN_LEFT(self));
        if (turn > 0x600 && turn < 0xA00) {
            if (OcelotSnakeDistance() < 3500) {
                self->mControl.mTurn.y = self->mControl.mRotation.y;
                self->mWantsToTurn = 1;
                OcelotRun(self);
            }
        }
    }
    if (self->mIsLoading == 0) {
        self->mRunTime++;
    } else {
        self->mRunTime = 0;
    }
    return 0;
}

/* -1: he can stay. */
static s32 OcelotRunBy(Ocelot* self, s16* way, s16* other) {
    s32 corner = OcelotCornerAt(self->mControl.mPosition.x, self->mControl.mPosition.z);
    s32 snake = OcelotCornerAt(lbl_80580A90.x, lbl_80580A90.z);
    s32 goal = way[snake];
    s32 isBehind;

    sWay = way;
    isBehind = ((snake - corner) & 7) >= 4;
    if (goal == corner) {
        self->mPlace.x = sCorners[corner].x;
        self->mPlace.z = sCorners[corner].z;
        return -1;
    }
    if (((goal - corner) & 7) < 4) {
        if (isBehind == 0) {
            goal = other[snake];
            sWay = other;
        }
    } else {
        if (isBehind == 1) {
            goal = other[snake];
            sWay = other;
        }
    }
    self->mCorner = corner;
    return OcelotRunFrom(self, goal);
}

static s32 OcelotRunAway(Ocelot* self) {
    return OcelotRunBy(self, sAwayA, sAwayB);
}

static s32 OcelotRunClose(Ocelot* self) {
    return OcelotRunBy(self, sCloseA, sCloseB);
}

static s32 OcelotRunToLoad(Ocelot* self) {
    return OcelotRunBy(self, sLoadA, sLoadB);
}

/* -1: from where he is he can shoot at Snake, off the walls at least (a guess). */
static s32 OcelotIsHidden(Ocelot* self) {
    s32 corner = OcelotCornerAt(self->mControl.mPosition.x, self->mControl.mPosition.z);
    s32 snake = OcelotCornerAt(lbl_80580A90.x, lbl_80580A90.z);

    return 1 << snake & sHidden[corner] ? -1 : 0;
}

void* NewOcelot(s32 name, s32 script) {
    Ocelot* self = ActorNew(5, 0x2000, sizeof(Ocelot), 0);

    if (self != NULL) {
        self->mName = name;
        ActorSetFuncs(self, (ActorFunc)OcelotUpdate, (ActorFunc)OcelotEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (OcelotInit(self, name, script) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void OcelotFire(Matrix* gun, s32 walls, Ocelot* self) {
    fn_7F09104C(gun, walls, self != NULL ? self->mShotX101c : 1, self != NULL ? self->mShotX1020 : 300);
}

/* 0: Ocelot is there, but beaten. */
s32 OcelotIsAlive(void) {
    if (sOcelot != NULL && sOcelot->mState.mState == kOcelotBeaten) {
        return 0;
    }
    return 1;
}

static void OcelotTalk(Ocelot* self, s32 line) {
    self->mVoice = fn_800501FC(self->mLineVoices[line] & 0xFFFF, 0x64, &self->mControl.mPosition, 0, 0, 0, 0xB, 0, 0, 0x20);
    if (self->mVoice != 0) {
        self->mSubtitle = StreamPlayVoice(self->mLineTexts[line], 0, 0x10);
    }
}

static s32 OcelotIsTalking(Ocelot* self) {
    if (fn_80051BB0(self->mVoice, 0, 0)
        || fn_80051BB0(0, fn_8004F994(0x614, 0, NULL, 0, 0), 0)
        || fn_80051BB0(0, fn_8004F994(0x613, 0, NULL, 0, 0), 0)
        || fn_80051BB0(0, fn_8004F994(0x61A, 0, NULL, 0, 0), 0)
        || fn_80051BB0(0, fn_8004F994(0x619, 0, NULL, 0, 0), 0)
        || fn_80051BB0(0, fn_8004F994(0x618, 0, NULL, 0, 0), 0)) {
        return 1;
    }
    return 0;
}

/* A layer of his motion: stands still, goes on. */
static void OcelotHold(Ocelot* self, s32 layer) {
    self->mBody.mMotion->mLayers[layer].mFlags |= 2;
}

static void OcelotGoOn(Ocelot* self, s32 layer) {
    self->mBody.mMotion->mLayers[layer].mFlags &= ~2;
}

/* That layer's steps move him. */
static void OcelotStepWith(Ocelot* self, s32 layer) {
    self->mBody.mMotion->mStepLayer = layer;
}

static void OcelotMoveOnly(Ocelot* self, s32 layer, u64 bones) {
    self->mBody.mMotion->mLayers[layer].mBones = bones;
}

void fn_7F041A9C(RadarMark* mark, s32 direction, s32 width, f32 length, s32 color) {
    mark->mAngle = direction;
    mark->mWidth = width;
    mark->xa_ = color;
    mark->mLength = length;
}
