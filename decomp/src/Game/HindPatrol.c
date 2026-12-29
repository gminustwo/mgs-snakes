#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Hind.h"
#include "Game/HindBoss.h"
#include "Game/Radar.h"
#include "Game/SoundPlace.h"
#include "Game/Tank.h"
#include "Sound/Playing.h"

/* The Hind that flies along the map's patrols, stops at their points, turns to where the next one is and shoots: ahead, sweeping along a line,
 * or at Snake. Messages choose the patrol. */

#ifdef __MWERKS__
#define ABS(x) __abs(x)
#else
#define ABS(x) __builtin_abs(x)
#endif

enum { kHindPatrols = 9, kHindPoints = 32 };

/* A point of a patrol. What to do there, from the lowest bit on: speed / 16 (5 bits, 0: as before), aim (3), shooting (2), the next patrol (3,
 * 0: the one after this). */
typedef struct HindPoint {
    f32 x, y, z;                    /* 0x0 */
    s16 mCommand;                   /* 0xC */
} HindPoint;
CHECK_SIZEOF(HindPoint, 0x10);

#define POINT_SPEED(point) (((point)->mCommand & 0x1F) * 16)
#define POINT_AIM(point) (((point)->mCommand >> 5) & 7)
#define POINT_SHOOTS(point) (((point)->mCommand >> 8) & 3)
#define POINT_NEXT(point) (((point)->mCommand >> 10) & 7)

enum {                              /* HindPatrol.mFlags */
    kHindLevel = 1,                 /* keeps its gun as high as Snake, whatever the points' heights are */
    kHindHoldsFire = 2,
    kHindAlarmed = 4,               /* flies its other patrol and hears no more messages */
    kHindAims8 = 8,
    kHindStops = 0x10,              /* it stops between two patrols */
    kHindIsStopped = 0x20,
    kHindRaises = 0x40,             /* the aim goes up or down on the way */
    kHindFacesSnake = 0x80,
    kHindToldHeights = 0x100,       /* mSweepFrom and mSweepTo are to be used */
    kHindMayShoot = 0x200
};

enum { kAimAhead = 0, kAimSweeps = 1, kAimAlongX = 2, kAimAlongZ = 3 };

typedef struct HindPatrol {
    struct Actor* mNext;            /* 0x0000  an Actor's first fields */
    u8 mActor[0x1C];
    Control mControl;               /* 0x0020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x01B0 */
    Lighting mLighting;             /* 0x01DC */
    s32 x25c_;                      /* 0x025C  0 */
    s32 mShotTime;                  /* 0x0260  frames */
    s32 mName;                      /* 0x0264 */
    s32 mFlags;                     /* 0x0268 */
    u16 mShoots;                    /* 0x026C */
    u16 mShotBefore;                /* 0x026E */
    u16 mAim;                       /* 0x0270  0xFFFF: at nothing */
    Vec4 mTarget;                   /* 0x0274 */
    Vec4 mGunPlace;                 /* 0x0284  seen from the Hind */
    s16 mSweepFrom, mSweepTo;       /* 0x0294  heights, from a message */
    s16 mSweepFall;                 /* 0x0298  a frame */
    s16 x29a_;
    s16 mStopState;                 /* 0x029C  0: turns to the first point, 1: waits, 2: turns to the second one */
    s16 mIsBegun;                   /* 0x029E  that state */
    s16 mHeight;                    /* 0x02A0 */
    s16 mSweepSpeed;                /* 0x02A2 */
    f32 mSpeed;                     /* 0x02A4 */
    s16 mTilt;                      /* 0x02A8  in turns */
    s16 mRotorSpeed, mTailSpeed;    /* 0x02AA  a frame, 4096 a turn */
    s16 mSweep[3];                  /* 0x02AE  x from, x to, z */
    s16 x2b4_[2];
    Vec4 mMuzzle;                   /* 0x02B8 */
    u32 mRotorSound;                /* 0x02C8  see Sound/Playing.h */
    u32 mGunSound;                  /* 0x02CC */
    s32 mGunSoundTime;              /* 0x02D0 */
    u16 mPatrolCount;               /* 0x02D4 */
    u16 mPointCounts[kHindPatrols];                 /* 0x02D6 */
    HindPoint mPoints[kHindPatrols][kHindPoints];   /* 0x02E8 */
    HindPoint* mPoint;              /* 0x14E8  where it is or goes to */
    u16 mPatrol;                    /* 0x14EC */
    u16 mPointNumber;               /* 0x14EE  from 1 on */
    s32 mIsThere;                   /* 0x14F0 */
    s32 mAlarmPatrol;               /* 0x14F4 */
    s32 mScript;                    /* 0x14F8  -1: none; not used here */
    HindThing* mThing;              /* 0x14FC  or NULL */
    u8 x1500_[0x14];
    s32 mStopTime;                  /* 0x1514  while it is stopped: frames, */
    s32 mBobPeriod;                 /* 0x1518 */
    s32 mPitchPeriod;               /* 0x151C */
    s32 mRollPeriod;                /* 0x1520 */
    s32 mBob;                       /* 0x1524  and how far it goes */
    s32 mPitch;                     /* 0x1528 */
    s32 mRoll;                      /* 0x152C */
    s32 mStoppedFor;                /* 0x1530 */
    s32 mUsualPitch;                /* 0x1534 */
    s32 mYawGoal;                   /* 0x1538 */
    s32 mRollNow;                   /* 0x153C */
    Vec4 mStepGoal;                 /* 0x1540 */
    u8 x1550_[8];
    s16 mSoundDelay;                /* 0x1558  frames until mSound */
    s16 mSound;                     /* 0x155A */
    Vec4 mAimAt;                    /* 0x155C */
    f32 mGunScale;                  /* 0x156C  for HindGunAim, as the next ones */
    f32 mGunR6;                     /* 0x1570 */
    f32 mGunSpeed;                  /* 0x1574 */
    f32 mGunR9;                     /* 0x1578 */
    RadarMark mMark;                /* 0x157C */
    Angles mTurns[kHindBones];      /* 0x15A0 */
    Vec4 mBoneAngles[kHindBones];   /* 0x16E8 */
    u8 x1978_[8];
} HindPatrol;
CHECK_OFFSETOF(HindPatrol, mPoints, 0x2E8);
CHECK_OFFSETOF(HindPatrol, mStopTime, 0x1514);
CHECK_OFFSETOF(HindPatrol, mMark, 0x157C);
CHECK_SIZEOF(HindPatrol, 0x1980);

static s32 HindHas(HindPatrol* self, s32 flags);
static void HindClear(HindPatrol* self, s32 flags);
static void HindSet(HindPatrol* self, s32 flags);
static void HindNextPoint(HindPatrol* self);
static s32 HindIsAtEnd(HindPatrol* self);

/* A step to a value. 1: it is there. */
static s32 ShortStep(s16* value, s32 to, s32 step) {
    s32 way = to - *value;

    if (way < -step) {
        *value -= step;
    } else if (way > step) {
        *value += step;
    } else {
        *value = to;
        return 1;
    }
    return 0;
}

static s32 FloatStep(f32* value, f32 to, f32 step) {
    f32 way = to - *value;

    if (way < -step) {
        *value -= step;
    } else if (way > step) {
        *value += step;
    } else {
        *value = to;
        return 1;
    }
    return 0;
}

static void HindTurnRotors(HindPatrol* self) {
    self->mTurns[1].y = (self->mTurns[1].y + self->mRotorSpeed) & 0xFFF;
    self->mTurns[2].x = (self->mTurns[2].x + self->mTailSpeed) & 0xFFF;
}

static void HindSoundLater(HindPatrol* self) {
    if (self->mSoundDelay > 0) {
        if (--self->mSoundDelay == 0) {
            SoundPlayAt(self->mSound, &self->mControl.mPosition, 1);
        }
    }
}

static void HindNothing(HindPatrol* self) {
}

/* What the point says about shooting. */
static void HindDoShooting(HindPatrol* self) {
    s32 shoots = POINT_SHOOTS(self->mPoint);

    if (shoots == 3) {
        ActorEnd(self);
    } else if (shoots == 1) {
        if (!HindHas(self, kHindHoldsFire) && HindHas(self, kHindMayShoot)) {
            self->mShoots = 0;
            self->mAim = 0xFFFF;
            self->mShotTime = 0;
        } else {
            self->mShoots = 1;
            self->mAim = POINT_AIM(self->mPoint);
            if (!HindHas(self, kHindMayShoot)) {
                self->mAim = kAimAhead;
            }
        }
    } else if (shoots == 2) {
        self->mShoots = 0;
        self->mAim = 0xFFFF;
        self->mShotTime = 0;
    }
}

static s32 HindHas(HindPatrol* self, s32 flags) {
    return (self->mFlags & flags) != 0;
}

/* Number: from 1 on. */
static void HindBeginPatrol(HindPatrol* self, s32 number) {
    s32 speed;

    number--;
    self->mPatrol = number;
    self->mPointNumber = 1;
    self->mPoint = self->mPoints[number];
    speed = POINT_SPEED(self->mPoint);
    if (speed) {
        self->mSpeed = speed;
    }
    if (HindHas(self, kHindStops)) {
        HindSet(self, kHindIsStopped);
        self->mStoppedFor = 0;
        self->mIsBegun = 0;
        self->mStopState = 0;
        self->mHeight = self->mControl.mPosition.y;
    }
    HindClear(self, kHindFacesSnake);
    if (POINT_AIM(self->mPoint) == 4) {
        HindSet(self, kHindFacesSnake);
    }
}

static void HindClear(HindPatrol* self, s32 flags) {
    self->mFlags &= ~flags;
}

static void HindSet(HindPatrol* self, s32 flags) {
    self->mFlags |= flags;
}

static void HindNextPatrol(HindPatrol* self) {
    s32 next = POINT_NEXT(self->mPoint);

    if (next == 0) {
        next = self->mPatrol + 1;
    }
    HindBeginPatrol(self, next);
}

/* Towards the point. */
static void HindFly(HindPatrol* self) {
    Vec4 way;
    Vec4 at;
    Vec4 to;
    Vec4 step;
    f32 length;
    f32 turn;
    f32 yaw;

    self->mIsThere = 0;
    at = self->mControl.mPosition;
    to.x = self->mPoint->x;
    to.y = self->mPoint->y;
    to.z = self->mPoint->z;
    to.w = 1.0f;
    if (HindHas(self, kHindLevel)) {
        at.y = to.y = 0.0f;
    }
    PSVEC4Subtract(&to, &at, &way);
    length = VecLength(&way);
    if (length < self->mSpeed) {
        self->mIsThere = 1;
    }
    yaw = VecYaw(&way);
    turn = AngleWay(self->mControl.mTurn.y, yaw);
    if (turn < -24.0f) {
        turn = -24.0f;
    } else if (turn > 24.0f) {
        turn = 24.0f;
    }
    self->mControl.mTurn.y = self->mControl.mTurn.y + turn;
    self->mControl.x30_ = 15;
    VecSetLength(&way, &step, length, self->mSpeed);
    length = self->mSpeed / 8.0f;
    FloatStep(&self->mControl.mStep.x, step.x, length);
    FloatStep(&self->mControl.mStep.z, step.z, length);
    if (HindHas(self, kHindLevel)) {
        f32 up = gSnakePosition.y - (self->mControl.mPosition.y + self->mGunPlace.y);

        if (up < -128.0f) {
            up = -128.0f;
        }
        if (up > 128.0f) {
            up = 128.0f;
        }
        self->mControl.mStep.y = up;
    } else {
        self->mControl.mStep.y = 0.0f;
    }
}

/* It leans over while it turns. */
static void HindLean(HindPatrol* self) {
    s32 way = AngleWay(self->mControl.mTurn.y, self->mControl.mRotation.y);

    if (way == 0) {
        if (self->mRollNow < -4) {
            self->mRollNow += 4;
        } else if (self->mRollNow > 4) {
            self->mRollNow -= 4;
        } else {
            self->mRollNow = 0;
        }
    } else if (way > 0) {
        way = self->mTilt - self->mRollNow;
        if (way < -16) {
            self->mRollNow -= 16;
        } else if (way > 16) {
            self->mRollNow += 16;
        } else {
            self->mRollNow += way;
        }
    } else {
        way = -(self->mTilt + self->mRollNow);
        if (way < -16) {
            self->mRollNow -= 16;
        } else if (way > 16) {
            self->mRollNow += 16;
        } else {
            self->mRollNow += way;
        }
    }
    self->mControl.mTurn.z += self->mRollNow;
}

static void HindSway(HindPatrol* self) {
    s32 time = gFrames % 64;
    s32 angle = time * 64;
    s32 sine = AngleSin(angle);
    s32 up = (sine - AngleSin((time - 1) * 64)) * 512 / 4096;

    self->mControl.mStep.y += up;
    self->mControl.mTurn.x = self->mUsualPitch + AngleSin(angle) * 48 / 4096;
    self->mControl.mTurn.z = AngleSin(angle) * 80 / 4096;
}

/* It stands in the air: turns to the first point, waits, turns to the second one, goes on. */
static void HindStop(HindPatrol* self) {
    Vec4* step = &self->mControl.mStep;
    Angles* turn = &self->mControl.mTurn;
    Vec4 way;
    Vec4 at;
    Vec4 to;
    s32 turned, part, time, stopped, swing;

    if (self->mStopState > 0) {
        time = gFrames % self->mRollPeriod;
        part = 4096 / self->mRollPeriod;
        turn->z = self->mRoll * AngleSin(part * time) / 4096;
    }
    if (self->mStopState < 2) {
        s32 sine;

        part = 4096 / self->mBobPeriod;
        time = gFrames % self->mBobPeriod;
        sine = AngleSin(part * time);
        step->y = self->mBob * (sine - AngleSin(part * (time - 1))) / 4096;
    }
    switch (self->mStopState) {
    case 0:
        if (self->mIsBegun == 0) {
            to = gSnakePosition;
            at = self->mControl.mPosition;
            if (HindHas(self, kHindLevel)) {
                at.y = to.y = 0.0f;
            } else {
                to.x = self->mPoint[1].x;
                to.y = self->mPoint[1].y;
                to.z = self->mPoint[1].z;
                to.z = 1.0f;                                    /* the game's mistake: w was meant */
            }
            PSVEC4Subtract(&to, &at, &way);
            self->mYawGoal = turn->y + AngleWay(turn->y, VecYaw(&way));
            VecSetLength(&way, &self->mStepGoal, VecLength(&way), self->mSpeed);
            self->mIsBegun = 1;
        }
        stopped = 0;
        stopped += FloatStep(&step->x, 0.0f, self->mSpeed / 8.0f);
        stopped += FloatStep(&step->z, 0.0f, self->mSpeed / 8.0f);
        stopped += ShortStep(&turn->x, 0, 8);
        stopped += ShortStep(&turn->y, self->mYawGoal, 24);
        stopped += ShortStep(&turn->z, 0, 8);
        if (stopped == 5) {
            self->mStopState++;
            self->mIsBegun = 0;
        }
        break;
    case 1:
        if (self->mIsBegun == 0) {
            HindDoShooting(self);
            self->mIsBegun++;
        }
        if (++self->mStoppedFor == self->mStopTime) {
            self->mStoppedFor = 0;
            self->mStopState++;
            self->mIsBegun = 0;
        }
        time = gFrames % self->mPitchPeriod;
        part = 4096 / self->mPitchPeriod;
        swing = self->mPitch * AngleSin(part * time) / 4096;
        turn->x = swing + self->mUsualPitch;
        break;
    case 2:
        if (self->mIsBegun == 0) {
            to.x = self->mPoint[1].x;
            to.y = self->mPoint[1].y;
            to.z = self->mPoint[1].z;
            to.w = 1.0f;
            at = self->mControl.mPosition;
            if (HindHas(self, kHindLevel)) {
                at.y = to.y = 0.0f;
            }
            PSVEC4Subtract(&to, &at, &way);
            self->mYawGoal = turn->y + AngleWay(turn->y, VecYaw(&way));
            VecSetLength(&way, &self->mStepGoal, VecLength(&way), self->mSpeed);
            self->mIsBegun = 1;
        }
        turned = 0;
        turned += ShortStep(&turn->x, self->mUsualPitch, 8);
        turned += ShortStep(&turn->y, self->mYawGoal, 16);
        if (turned == 2) {
            HindNextPoint(self);
            HindClear(self, kHindIsStopped);
            HindHas(self, kHindMayShoot);
            HindSet(self, kHindMayShoot);
        }
        break;
    }
    if (HindHas(self, kHindLevel)) {
        f32 up = gSnakePosition.y - (self->mHeight + self->mGunPlace.y);

        if (up < -128.0f) {
            up = -128.0f;
        }
        if (up > 128.0f) {
            up = 128.0f;
        }
        step->y += up;
        self->mHeight = self->mHeight + up;
    }
}

static void HindNextPoint(HindPatrol* self) {
    s32 speed;

    self->mPoint++;
    self->mPointNumber++;
    self->mControl.x30_ = 15;
    speed = POINT_SPEED(self->mPoint);
    if (speed) {
        self->mSpeed = speed;
    }
    HindClear(self, kHindFacesSnake);
    if (POINT_AIM(self->mPoint) == 4) {
        HindSet(self, kHindFacesSnake);
    }
}

/* To where Snake is along z; x counts as 0. */
static void HindFaceSnake(HindPatrol* self) {
    Vec4 way;
    Vec4 to;

    if (HindHas(self, kHindFacesSnake)) {
        to = gSnakePosition;
        to.x = 0.0f;
        PSVEC4Subtract(&to, &self->mControl.mPosition, &way);
        self->mControl.mTurn.y = VecYaw(&way);
    }
}

/* It isn't drawn where the tower hides it (a guess). */
static void HindHide(HindPatrol* self) {
    if (self->mControl.mPosition.z < -14000.0f && self->mControl.mPosition.x > -4000.0f && self->mControl.mPosition.x < 3000.0f) {
        self->mBody.mObject->mFlags |= 0x3000;
    } else {
        self->mBody.mObject->mFlags &= ~0x3000;
    }
}

/* 1: shoot or not, 2: keep to Snake's height or not, 3: another patrol, 4: heights for the next sweep. */
static void HindMessages(HindPatrol* self) {
    Message* message;
    s32 count;

    if (!HindHas(self, kHindAlarmed)) {
        if (gState->mWeapon == 0x80) {
            self->mShoots = 0;
            HindBeginPatrol(self, self->mAlarmPatrol);
            HindSet(self, kHindAlarmed);
        } else {
            count = MessagesFor(self->mName, &message);
            while (count-- > 0) {
                if (message->mWords[0] == 1) {
                    if (message->mWords[1] == 0) {
                        HindClear(self, kHindHoldsFire);
                    } else {
                        HindSet(self, kHindHoldsFire);
                    }
                } else if (message->mWords[0] == 2) {
                    if (message->mWords[1] == 0) {
                        HindClear(self, kHindStops | kHindLevel);
                    } else {
                        HindSet(self, kHindLevel);
                    }
                } else if (message->mWords[0] == 3) {
                    s32 number = message->mWords[1];

                    if (number < 0 && number >= self->mPatrolCount) {       /* never: the game's mistake */
                        continue;
                    }
                    self->mShoots = 0;
                    HindBeginPatrol(self, number);
                } else if (message->mWords[0] == 4) {
                    self->mSweepFrom = message->mWords[1];
                    self->mSweepTo = message->mWords[2];
                    HindSet(self, kHindToldHeights);
                }
                message++;
            }
        }
    }
}

/* Chooses mTarget. Time: how long it has been shooting. */
static void HindChooseTarget(HindPatrol* self, s32 time) {
    Vec4 at;

    switch (self->mAim) {
    case kAimAhead:
        HindClear(self, kHindAims8);
        at = lbl_7F493220;
        at.z = 30000.0f;
        TransformPoints(&at, &self->mTarget, 1);
        break;
    case kAimSweeps:
        if (time == 0) {
            HindClear(self, kHindAims8);
            if ((self->mControl.mRotation.y & 0xFFF) < 0x800) {
                self->mSweepSpeed = 160;
                self->mTarget.x = self->mSweep[0];
            } else {
                self->mSweepSpeed = -160;
                self->mTarget.x = self->mSweep[1];
            }
            HindClear(self, kHindRaises);
            if (HindHas(self, kHindToldHeights)) {
                s32 fall, length;

                self->mTarget.y = self->mSweepFrom;
                fall = self->mSweepTo - self->mSweepFrom;
                if (fall != 0) {
                    HindSet(self, kHindRaises);
                    length = ABS(self->mSweep[1] - self->mSweep[0]);
                    self->mSweepFall = -fall / (length / 160);
                }
            } else {
                self->mTarget.y = gSnakePosition.y;
                self->mTarget.y -= 450.0f;
            }
            self->mTarget.z = self->mSweep[2];
            if ((gFrames & 1) && !HindHas(self, kHindToldHeights)) {
                s32 way;

                HindSet(self, kHindRaises);
                way = self->mTarget.x - gSnakePosition.x;
                way = ABS(way);
                self->mTarget.y += way / 160 * 64;
                self->mSweepFall = 64;
            }
            HindClear(self, kHindToldHeights);
        } else {
            if (HindHas(self, kHindRaises)) {
                self->mTarget.y -= self->mSweepFall;
            }
            self->mTarget.x += self->mSweepSpeed;
        }
        break;
    case kAimAlongX:
        if (time == 0) {
            HindSet(self, kHindAims8);
            at = gSnakePosition;
            at.y = gSnakeControl->mGround - 2000.0f;
            if ((s32)(gSnakePosition.z - self->mControl.mPosition.z) > 0) {
                at.z -= 2400.0f;
            } else {
                at.z += 2400.0f;
            }
            at.x -= 4.0f * self->mControl.mStep.x;
            self->mTarget = at;
        } else {
            self->mTarget.x += self->mControl.mStep.x / 2.0f;
        }
        break;
    case kAimAlongZ:
        if (time == 0) {
            HindSet(self, kHindAims8);
            at = gSnakePosition;
            at.y = gSnakeControl->mGround - 2000.0f;
            if ((s32)(gSnakePosition.x - self->mControl.mPosition.x) > 0) {
                at.x -= 2400.0f;
            } else {
                at.x += 2400.0f;
            }
            at.z -= 4.0f * self->mControl.mStep.z;
            self->mTarget = at;
        } else {
            self->mTarget.z += self->mControl.mStep.z / 2.0f;
        }
        break;
    }
}

s32 HindGunAim(Body* body, Control* control, Vec4* target, Angles* turns, f32 scale, f32 r6, f32 speed, f32 r9, s32 isShooting, Vec4* muzzle,
               s32 yawBone, s32 pitchBone, s32 spread) {
    Matrix before;
    Matrix from;
    Mtx turn;
    Mtx matrix;
    Vec4 pitchPlace;
    Vec4 yawPlace;
    Vec4 barrel;
    Vec4 base;
    Vec4 pivot;
    Vec4 gun;
    Vec4 wayTo;
    Vec4 wayPitch;
    Vec4 wayYaw;
    Vec axis;
    Vec4 quaternion;
    Vec place;
    Vec down = {0.0f, -1.0f, 0.0f};
    Vec way = {0.0f, -1.0f, 0.0f};
    Vec offset = {0.0f, -1573.0f, -200.0f};
    Vec4 none;
    s32 canReach = 1;
    s32 yaw, toYaw, pitch, toPitch;
    s32 wide;
    f32 length, along;

    PSVECScale(&body->mObject->mParts[yawBone].mModel->x20_, &yawPlace, scale);
    PSVECScale(&body->mObject->mParts[pitchBone].mModel->x20_, &pitchPlace, scale);
    barrel = lbl_7F493220;
    barrel.z = body->mObject->mParts[pitchBone].mModel->mMax.z - body->mObject->mParts[pitchBone].mModel->mMin.z;
    PSVECScale(&barrel, &barrel, scale);
    TransformMake(&control->mPosition, &control->mTurn);
    TransformMove(&yawPlace);
    TransformGet(&before);
    TransformPoints(&lbl_7F493220, &base, 1);
    way.x = target->x - base.x;
    way.y = target->y - base.y;
    way.z = target->z - base.z;
    PSVECNormalize(&way, &way);
    PSVECCrossProduct(&down, &way, &axis);
    length = PSVECMag(&axis);
    PSVECNormalize(&axis, &axis);
    along = PSVECDotProduct(&down, &way);
    fn_7F115048(&axis, &quaternion, Atan2F(length, along));
    PSMTXQuat(turn, &quaternion);
    PSMTXTrans(matrix, base.x, base.y, base.z);
    PSMTXConcat(matrix, turn, matrix);
    PSVECScale(&offset, &offset, scale);
    PSMTXMultVec(matrix, &offset, &place);
    gun = *(Vec4*)&place;
    PSVECSubtract(&gun, &base, &wayYaw);
    PSVECSubtract(target, &base, &wayTo);
    yaw = YawOf(wayYaw.x, wayYaw.z);
    toYaw = YawOf(wayTo.x, wayTo.z);
    yaw = AngleNormal(yaw - control->mTurn.y);
    toYaw = AngleNormal(toYaw - control->mTurn.y);
    TransformSet(&before);
    TransformMove(&pitchPlace);
    TransformPoints(&lbl_7F493220, &pivot, 1);
    PSVECSubtract(&gun, &pivot, &wayPitch);
    PSVECSubtract(target, &pivot, &wayTo);
    pitch = -YawOf(wayPitch.y, sqrtf(wayPitch.x * wayPitch.x + wayPitch.z * wayPitch.z));
    toPitch = -YawOf(wayTo.y, sqrtf(wayTo.x * wayTo.x + wayTo.z * wayTo.z));
    pitch = AngleNormal(pitch - control->mTurn.x);
    toPitch = AngleNormal(toPitch - control->mTurn.x);
    if (toPitch > 0x200) {
        toPitch = 0x200;
        canReach = 0;
    } else if (toPitch < -0x200) {
        toPitch = -0x200;
        canReach = 0;
    }
    if (toYaw > 0x200) {
        toYaw = 0x200;
        canReach = 0;
    } else if (toYaw < -0x200) {
        toYaw = -0x200;
        canReach = 0;
    }
    turns[yawBone].y = EaseAngleBy2(yaw, toYaw);
    turns[pitchBone].x = EaseAngleBy2(pitch, toPitch);
    if (isShooting && canReach) {
        switch (gState->mDifficulty) {
        case 10:
        case 20:
        default:
            wide = spread;
            break;
        case 30:
            wide = spread * 3 / 2;
            break;
        case 40:
            wide = spread * 3 / 2;
            break;
        case 50:
            wide = spread * 2;
            break;
        }
        PSMTXTrans(matrix, place.x, place.y, place.z);
        PSMTXConcat(matrix, turn, matrix);
        fn_7F114E84(matrix, &from);
        fn_7F27727C(&from, 0x452F, 1, (u32)r6, wide, (u32)(30.0f * speed), (u32)r9, 62);
        none = lbl_7F493220;
        fn_7F266570(&from, &none, scale);
        if (muzzle != NULL) {
            *muzzle = gun;
        }
        return 0;
    }
    return 1;
}

static void HindShoot(HindPatrol* self, s32 time) {
    HindChooseTarget(self, time);
    self->mAimAt = self->mTarget;
    HindGunAim(&self->mBody, &self->mControl, &self->mAimAt, self->mTurns, self->mGunScale, self->mGunR6,
               100.0f * self->mGunSpeed, self->mGunR9, gFrames & 1, &self->mMuzzle, 3, 4, 8);
}

static void HindGoOn(HindPatrol* self) {
    HindFly(self);
    if (self->mIsThere) {
        HindDoShooting(self);
        if (HindIsAtEnd(self)) {
            HindNextPatrol(self);
        } else {
            HindNextPoint(self);
        }
    }
}

static s32 HindIsAtEnd(HindPatrol* self) {
    return self->mPointNumber == self->mPointCounts[self->mPatrol];
}

static void HindAct(HindPatrol* self) {
    HindHide(self);
    HindMessages(self);
    if (HindHas(self, kHindIsStopped)) {
        HindStop(self);
    } else {
        HindGoOn(self);
        HindSway(self);
        HindLean(self);
    }
    HindFaceSnake(self);
    if (self->mThing != NULL) {
        self->mThing->mFlags |= 0x10000;
    }
    if (self->mShoots == 1) {
        u8 volume;
        s32 level;

        HindShoot(self, self->mShotTime++);
        volume = VolumeByDistance(&self->mControl.mPosition, 20, 99, 15000, 32000);
        if (self->mGunSound == 0) {
            self->mGunSound = fn_80050158(fn_8004F994(0x7EE, 0, NULL, 0, 0), 0, &self->mControl.mPosition, 0x25, 0, 0);
        }
        level = fn_80052050(volume);
        fn_800506B8(self->mGunSound, level, 2);
        self->mGunSoundTime = 10;
    }
    self->mShotBefore = self->mShoots;
    HindSoundLater(self);
    self->mGunSoundTime--;
    if (self->mGunSoundTime > 0) {
        self->mGunSoundTime--;
        if (self->mGunSoundTime == 0) {
            fn_80051688(self->mGunSound, 7, 0, 0);
            self->mGunSound = 0;
        }
    }
}

void HindBoneAngles(Vec4* to, const Angles* from, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        to[i].x = 2.0f * (3.1415927f * from[i].x) / 4096.0f;
        to[i].y = 2.0f * (3.1415927f * from[i].y) / 4096.0f;
        to[i].z = 2.0f * (3.1415927f * from[i].z) / 4096.0f;
    }
}

static void HindPatrolUpdate(HindPatrol* self) {
    Control* control;
    Body* body;
    u8 volume = VolumeByDistance(&self->mControl.mPosition, 50, 99, 15000, 60000);
    s32 level;

    if (self->mRotorSound == 0) {
        self->mRotorSound = fn_80050158(fn_8004F994(0x7F3, 0, NULL, 0, 0), 0, &self->mControl.mPosition, 2, 0, 0);
    }
    level = fn_80052050(volume);
    fn_800506B8(self->mRotorSound, level, 2);
    fn_800510DC(self->mRotorSound, &self->mControl.mPosition);
    self->mMark.mAngle = self->mControl.mRotation.y;
    control = &self->mControl;
    body = &self->mBody;
    fn_7F023170(control);
    self->mControl.mPosition.y += self->mControl.mStep.y;
    fn_7F0427FC(body);
    LightsAt(&control->mPosition, &self->mLighting, &body->mObject->mLights);
    HindTurnRotors(self);
    HindNothing(self);
    HindAct(self);
    HindBoneAngles(self->mBoneAngles, self->mTurns, kHindBones);
}

static void HindPatrolEnd(HindPatrol* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    RadarRemove(&self->mMark);
    if (self->mRotorSound != 0) {
        fn_80051688(self->mRotorSound, 7, 0, 0);
    }
    if (self->mGunSound != 0) {
        fn_80051688(self->mRotorSound, 7, 0, 0);        /* the game's mistake: the gun's was meant */
    }
}

static s32 HindReadPatrol(Patrol* patrol, u16* count, HindPoint* to) {
    s32 left = *count = patrol->mCount;
    PatrolPoint* from = patrol->mPoints;

    while (--left >= 0) {
        to->x = from->x;
        to->y = from->y;
        to->z = from->z;
        to->mCommand = from->mCommand;
        from++;
        to++;
    }
    return 0;
}

static s32 HindReadPatrols(HindPatrol* self) {
    MapWays* ways = gMaps->mWays;
    Patrol* patrol = ways->mPatrols;
    u16* counts = self->mPointCounts;
    s32 count = ways->mPatrolCount;
    s32 i;
    s32 number;
    s32 height;

    self->mPatrolCount = count;
    for (i = 0; i < count; i++, patrol++, counts++) {
        if (HindReadPatrol(patrol, counts, self->mPoints[i]) < 0) {
            return -1;
        }
    }
    self->mSpeed = 16.0f;
    if (ScriptFind('r') == NULL) {
        return -1;
    }
    number = ScriptValue(ScriptMore());
    HindBeginPatrol(self, number);
    height = self->mControl.mPosition.y;
    self->mControl.mPosition.x = self->mPoint->x;
    self->mControl.mPosition.y = height;
    self->mControl.mPosition.z = self->mPoint->z;
    HindClear(self, kHindIsStopped);
    self->mIsThere = 0;
    return 0;
}

static s32 HindReady(HindPatrol* self) {
    return 0;
}

/* The seven numbers from mStopTime on. */
static void HindReadStops(HindPatrol* self) {
    if (ScriptFind('h') != NULL) {
        s32 i = 0;
        s32* to = &self->mStopTime;
        char* at;

        for (;;) {
            at = ScriptMore();
            if (at == NULL || i == 7) {
                break;
            }
            *to = ScriptValue(at);
            to++;
            i++;
        }
        HindSet(self, kHindStops);
    }
}

static s32 sUnread = 0x60;          /* a number by difficulty; nobody reads it */
static Vec4 sGunPlace = {0.0f, -1440.0f, 2980.0f, 0.0f};

static s32 HindPatrolInit(HindPatrol* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body;
    char* at;

    self->mName = name;
    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    if (ScriptFind('p') != NULL) {
        ScriptFloats3(ScriptMore(), &control->mPosition.x);
    }
    if (ScriptFind('d') != NULL) {
        ScriptShorts(ScriptMore(), &control->mRotation.x);
    }
    control->mTurn = control->mRotation;
    fn_7F024060(control, 1);
    fn_7F023FEC(control);
    fn_7F023F7C(control, 0, -2, -2);
    at = ScriptFind('m');
    if (at == NULL) {
        return -1;
    }
    body = &self->mBody;
    fn_7F04272C(body, ScriptValue(at), 0x102);
    fn_7F042C1C(body, self->mBoneAngles);
    fn_7F042B20(body, &self->mLighting);
    self->mShoots = 0;
    self->mAim = 0xFFFF;
    self->mAim = 1;
    self->mTarget = lbl_7F493220;
    self->mFlags = 0;
    self->x25c_ = 0;
    self->mShotTime = 0;
    self->mIsBegun = 0;
    self->mStopState = 0;
    self->mSweepSpeed = 0;
    self->mHeight = 0;
    RadarAdd(&self->mMark, &self->mControl.mPosition, 0x11, map);
    self->mMark.xa_ = 2;
    if (ScriptFind('w') != NULL) {
        self->mRotorSpeed = ScriptValue(ScriptMore());
        self->mTailSpeed = ScriptValue(ScriptMore());
    } else {
        self->mRotorSpeed = 0;
        self->mTailSpeed = 0;
    }
    if (ScriptFind('s') != NULL && ScriptValue(ScriptMore()) != 0) {
        HindSet(self, kHindLevel);
    }
    if (ScriptFind('x') != NULL) {
        control->mTurn.x = ScriptValue(ScriptMore());
        self->mUsualPitch = control->mTurn.x;
    }
    if (ScriptFind('z') != NULL) {
        self->mTilt = ScriptValue(ScriptMore());
    }
    at = ScriptFind('b');
    if (at != NULL) {
        ScriptShorts(at, self->mSweep);
    } else {
        *(Angles*)self->mSweep = gNoAngles;
    }
    at = ScriptFind('e');
    if (at != NULL) {
        self->mScript = ScriptValue(at);
    } else {
        self->mScript = -1;
    }
    if (ScriptFind('g') != NULL) {
        ScriptShorts(ScriptMore(), (s16*)&self->mGunPlace);     /* the game's mistake: they are floats */
    } else {
        self->mGunPlace = sGunPlace;
    }
    if (ScriptFind('a') != NULL) {
        self->mAlarmPatrol = ScriptValue(ScriptMore());
    } else {
        self->mAlarmPatrol = 0;
    }
    if (HindReadPatrols(self) < 0) {
        return -1;
    }
    if (HindReady(self) < 0) {
        return -1;
    }
    HindReadStops(self);
    if (ScriptFind('y') != NULL) {
        s32 i;
        s32 before = gState->mDifficulty / 10 - 1;

        for (i = 0; i < before; i++) {
            ScriptNextNumber();
        }
        sUnread = ScriptNextNumber();
    }
    self->mGunScale = 1.0f;
    self->mGunR6 = 40.0f;
    self->mGunSpeed = 300.0f;
    self->mGunR9 = 512.0f;
    return 0;
}

void* NewHindPatrol(s32 name, s32 map) {
    HindPatrol* self = ActorNew(6, 0x2000, sizeof(HindPatrol), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)HindPatrolUpdate, (ActorFunc)HindPatrolEnd);
    if (HindPatrolInit(self, name, map) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
