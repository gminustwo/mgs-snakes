#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/Camera.h"
#include "Game/CameraWork.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HeadSign.h"
#include "Game/HudFlags.h"
#include "Game/Items.h"
#include "Game/Map.h"
#include "Game/Motion.h"
#include "Game/MovingWalls.h"
#include "Game/ObjectWalls.h"
#include "Game/PadVibration.h"
#include "Game/ShadowGround.h"
#include "Game/Situation.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"
#include "Game/SnakeOrder.h"
#include "Game/SnakeWork.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Game/VibrationControl.h"
#include "Game/Walls.h"
#include "Game/ZoneDoor.h"
#include "Sdk/MTX.h"

/* Lockers. Snake opens and shuts them, hides in one and looks out through its slits, or puts a body into it. Hits dent the door until it
 * falls out. Cubicles in a toilet are the same with other sounds. Many of the meanings are guesses. */

enum {                              /* Locker.mFlags */
    kLockerIsShut = 1,
    kLockerIsOpen = 2,
    kLockerStates = 3,              /* neither: the door moves */
    kLockerHasBody = 0x20,
    kLockerByMessage = 0x200,       /* how it was told to move, */
    kLockerByOther = 0x400,
    kLockerHeld = 0x800,            /* Snake gets out: its walls stay as they are */
    kLockerDoorFell = 0x2000,
    kLockerIsLocked = 0x4000,       /* a guess */
    kLockerIsUsed = 0x8000,         /* a body is put into it */
    kLockerHasPoster = 0x10000,
    kLockerPushed = 0x20000,        /* Snake pushes the door shut */
    kLockerWide = 0x40000,          /* a guess */
    kLockerAtOnce = 0x80000,        /* the motion begins at its end, */
    kLockerFallAtOnce = 0x100000,   /* that of the falling door too */
    kLockerQuiet = 0x200000,        /* its door is askew without a sound */
    kLockerNewBody = 0x400000       /* who lies there has to be found */
};

enum {                              /* Locker.mOptions, option 'f' */
    kLockerHasNumber = 1,           /* a guess */
    kLockerHasSecond = 4,           /* another object that moves with it */
    kLockerUnlocks = 8,             /* when the door falls */
    kLockerIsCubicle = 0x1000
};

enum { kBodyIsHidden = 0x40000 };   /* TargetTouch.xc_ */
enum { kDoorIsShut = 1, kDoorIsOpen = 4 };      /* ZoneDoor.mFlags, guesses */
enum { kPartCount = 0x144 };

typedef struct Poster {
    Vec4 mFrom, mTo;                /* 0x00  its ends, seen from the locker */
    MovingWall* mWalls[2];          /* 0x20  the whole, and a part of it that is something special */
} Poster;
CHECK_SIZEOF(Poster, 0x28);

typedef struct Locker {
    Body mBody;                     /* 0x000 */
    Matrix mNumberAt;               /* 0x02C */
    Matrix mStart;                  /* 0x06C  the door's */
    Vec4 mStep;                     /* 0x0AC  mBody.mStep */
    Vec4 mPosition;                 /* 0x0BC  its middle */
    Vec4 mShiftGoal;                /* 0x0CC  option 'W': how far the fallen door slips, */
    Vec4 mShift;                    /* 0x0DC  and has done so */
    s32 xec_;
    Target mTarget;                 /* 0x0F0  the door */
    Target mAttack;                 /* 0x1B0 */
    TargetDamage mDamage;           /* 0x270  mAttack's */
    s32 mName;                      /* 0x290 */
    s32 mFlags;                     /* 0x294 */
    s32 mState;                     /* 0x298  4: it begins to move, 5: it does */
    s32 mMotion;                    /* 0x29C */
    s32 x2a0_;
    s32 mFunction;                  /* 0x2A4  option 'o': the script's function that is told, */
    s32 mCode;                      /* 0x2A8  or 'e': its code */
    s32 mBy;                        /* 0x2AC  who moves it, 0: nobody */
    s16 mYaw;                       /* 0x2B0 */
    s16 x2b2_;
    s32 x2b4_, x2b8_;               /* 0x2B4  option 'c' */
    s32 x2bc_;
    void* mNumber;                  /* 0x2C0  an actor at mNumberAt, or NULL */
    MovingWall* mWall;              /* 0x2C4  the door's front, */
    struct ObjectWalls* mWalls;     /* 0x2C8  its sides */
    s32 x2cc_;
    Target mWallTarget;             /* 0x2D0  what belongs to them */
    s32 mGoal;                      /* 0x390  kLockerIsShut or kLockerIsOpen: what it will be */
    Object* mBox;                   /* 0x394  option 'b': something that lies in it, or NULL, */
    MovingWall* mBoxWalls[2];       /* 0x398  its walls */
    Angles mTurn;                   /* 0x3A0  the door's, askew or fallen, */
    Angles mTurnGoal;               /* 0x3A8  and at last, option 'd' */
    void* mBoxFloor;                /* 0x3B0 */
    s32 mIsAskew;                   /* 0x3B4 */
    s32 mDents;                     /* 0x3B8  0 to 3: it falls */
    s32 mHurt;                      /* 0x3BC  5, 10, 15: the next of mDents */
    s32 mOptions;                   /* 0x3C0 */
    s32 mFall;                      /* 0x3C4  how far its fall is, 0 to 2 */
    s32 mPlaces[2];                 /* 0x3C8  before it and behind it */
    ZoneDoor mDoor;                 /* 0x3D0 */
    MovingWall* mFront;             /* 0x400  where the shut door is */
    MovingWall* mSide;              /* 0x404 */
    MovingWall* mOpenWall;          /* 0x408  where the open one is */
    s32 mFloorLevel;                /* 0x40C  option 'F' */
    void* mFloor;                   /* 0x410  the door that fell, or NULL */
    TargetTouch* mHidden;           /* 0x414  whose body is in it, or NULL */
    Poster* mPoster;                /* 0x418  or NULL */
    Body mSecond;                   /* 0x41C */
    struct MotionSounds* mSounds;   /* 0x448  its motion's, taken away while it moves at once */
    s32 mWords[5];                  /* 0x44C  a message of its own, see LockerOrder, */
    s32 mWordsFor;                  /* 0x460  mName: there is one */
    s32 mAttackFrame;               /* 0x464  gFrames of the last attack */
    s32 x468_[2];
} Locker;
CHECK_SIZEOF(Locker, 0x470);
CHECK_OFFSETOF(Locker, mName, 0x290);
CHECK_OFFSETOF(Locker, mWallTarget, 0x2D0);
CHECK_OFFSETOF(Locker, mDoor, 0x3D0);
CHECK_OFFSETOF(Locker, mSecond, 0x41C);

typedef struct Lockers {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    u16 mCount;                     /* 0x20 */
    u16 mMost;                      /* 0x22  option 'n' */
    Locker* mLockers;               /* 0x24 */
    ScriptArgs mArgs;               /* 0x28  what LockerReport tells: */
    s32 mPhase;                     /* 0x30  1: it begins to move, 0: it has done so; with a body the other way round (a guess) */
    s32 mWho;                       /* 0x34  name of who did it, 0: nobody */
    s32 mWhat;                      /* 0x38  0: opens, 1: shuts, 2, 3: the same by another, 4: the shut door fell, 5: a body is put in, 6: a knock,
                                             7: the door fell, 8: the stage ends, 9: a dent */
    s32 mName;                      /* 0x3C  and the locker */
    s32 x40_[4];
    SnakeOrder mChance;             /* 0x50 */
    SnakeTrigger mBodyChance;       /* 0x60 */
} Lockers;
CHECK_SIZEOF(Lockers, 0x68);

typedef struct LockerPair {
    s32 mLeft, mRight;              /* 0x0  names */
} LockerPair;

/* Where Snake stands to use it. */
typedef struct LockerWay {
    s32 x0_[2];
    s16 mYaw;                       /* 0x8 */
    s16 mRange;                     /* 0xA */
    f32 mX, mZ;                     /* 0xC */
} LockerWay;
CHECK_SIZEOF(LockerWay, 0x14);

static s32 sSnakeMotions;           /* 805805E0 */
static s32 sPairCount;              /* 805805E4 */
static Locker* sNextLocker;         /* 805805E8 */
static s32 sMotions;                /* 805805EC */
static Locker* sBodyLocker;         /* 805805F0  where he puts a body, */
static s32 sBodyMotion;             /* 805805F4  his motion, */
static s32 sBodyDoorMotion;         /* 805805F8  and the door's */
static s32 sHeartTime;              /* 805805FC  gFrames of the last heartbeat */
static Locker* sLocker;             /* 80580600  the one that he uses */
static LockerPair sPairs[4];        /* 80580604 */
static LockerWay sWay;              /* 80580624 */
static Lockers* sLockers;           /* 80580638 */

/* Seen from a locker: where Snake stands before it, in it, and before it when he comes backwards */
static Vec4 sPlaces[4] = {
    {-500.0f, 0.0f, 950.0f, 0.0f}, {-500.0f, 0.0f, -300.0f, 0.0f}, {-450.1f, 0.0f, 303.0f, 0.0f}, {-490.0f, 0.0f, 100.0f, 0.0f}
};

/* How far he leans to the sides */
static Vec4 sLeanRight = {96.0f, 0.0f, 24.0f, 0.0f};
static Vec4 sLeanLeft = {-96.0f, 0.0f, 24.0f, 0.0f};
static u8 sHeartbeat[4] = {3, 8, 0, 0};     /* for NewPadVibration */

/* and where he stands with a body */
static Vec4 sBodyPlaces[2] = {{-443.0f, 0.0f, -177.0f, 0.0f}, {-443.0f, 0.0f, -208.0f, 0.0f}};

static Locker* LockerFind(s32 name);
static void SnakeInLocker(SnakeActor* snake, s32 time);
static void SnakeGetsOut(SnakeActor* snake, s32 time);
static void SnakeIsFound(SnakeActor* snake, s32 time);
static void SnakeToNextLocker(SnakeActor* snake, s32 time);

static Locker* LockerBeside(s32 name, s32 side) {
    s32 i;
    LockerPair* pair;
    Locker* found;

    if (sPairCount == 0) {
        return NULL;
    }
    found = NULL;
    for (i = 0, pair = sPairs; i < sPairCount; i++, pair++) {
        if (pair->mLeft == name && side == 1) {
            found = LockerFind(pair->mRight);
        } else if (pair->mRight == name && side == 0) {
            found = LockerFind(pair->mLeft);
        }
        if (found != NULL && !(found->mFlags & kLockerIsShut)) {
            found = NULL;
        }
    }
    return found;
}

static s32 AnglesAreEqual(Angles* a, Angles* b) {
    if (a->x == b->x && a->y == b->y && a->z == b->z) {
        return 1;
    }
    return 0;
}

static void LockerOrder(Locker* self, s32 what, s32 by, s32 isOther, s32 motion, s32 r8) {
    self->mWords[0] = what;
    self->mWords[1] = by;
    self->mWords[2] = isOther;
    self->mWords[3] = motion;
    self->mWords[4] = r8;
    self->mWordsFor = self->mName;
}

/* r4 isn't used. isAlways: also while a stage is about to be loaded */
static void LockerReport(Locker* self, s32 r4, s32 isAlways) {
    Lockers* lockers = sLockers;

    lockers->mArgs.mCount = 4;
    lockers->mArgs.mValues[3] = self->mName;
    if (isAlways == 0) {
        if (self->mFunction != 0) {
            GameScriptCallInPlay(self->mFunction, &lockers->mArgs);
        } else if (self->mCode != 0) {
            GameScriptRunInPlay((char*)self->mCode, &lockers->mArgs);
        }
    } else {
        if (self->mFunction != 0) {
            GameScriptCall(self->mFunction, &lockers->mArgs);
        } else if (self->mCode != 0) {
            GameScriptRun((char*)self->mCode, &lockers->mArgs);
        }
    }
}

static void LockerShake(Locker* self, Angles* goal) {
    Matrix matrix;
    Matrix start;
    s32 i;

    EaseAnglesBy2(&self->mTurn, goal, 3);
    TransformMake(&lbl_7F493220, &self->mTurn);
    TransformGet2(&matrix);
    start = self->mStart;
    for (i = 0; i < self->mBody.mObject->mModel->mSkeleton; i++) {
        PSMTX44Concat(&matrix, &start, &self->mBody.mObject->mParts[i].mMatrix);
    }
    fn_7F27F85C(self->mWalls, &self->mBody.mObject->mParts[0].mMatrix);
    ObjectMakeBox(self->mBody.mObject);
}

static s32 LockerDoorIsBlocked(Locker* self) {
    if (ZoneUserAt(self->mPlaces[0], 0, 0xE) != NULL) {
        return 1;
    }
    return ZoneUserAt(self->mPlaces[1], 0, 0xE) != NULL;
}

static s32 LockerDoorIsBlockedBut(Locker* self, Control* but) {
    if (ZoneUserAtBut(self->mPlaces[0], 0, 0xE, but) != NULL) {
        return 1;
    }
    return ZoneUserAtBut(self->mPlaces[1], 0, 0xE, but) != NULL;
}

static s32 LockerIsRefused(Locker* self) {
    return 0;
}

static void LockerFindBody(Locker* self) {
    Vec4 at;
    AimTarget* aim;

    at = self->mPosition;
    if (self->mOptions & kLockerIsCubicle) {
        Vec4 behind = {0.0f, 0.0f, -750.0f, 0.0f};
        Angles turn;

        turn = (Angles){0, self->mYaw, 0, 0};
        TransformMake(&at, &turn);
        TransformPoints(&behind, &at, 1);
    }
    for (aim = AimTargetFirst(); aim != NULL; aim = aim->mNext) {
        if (aim->mFlags & 0x12 && !(aim->mFlags & 8) && aim->mTarget->mTouch->xc_ & kBodyIsHidden) {
            if (AbsF(aim->mMatrix->mRow[3].y - at.y) < 2000.0f) {
                at.y = aim->mMatrix->mRow[3].y;
                if (VecDistance(&at, &aim->mMatrix->mRow[3]) < 200.0f) {
                    self->mHidden = aim->mTarget->mTouch;
                    self->mFlags |= kLockerHasBody;
                    break;
                }
            }
        }
    }
    if (self->mHidden == NULL) {
        self->mFlags &= ~kLockerHasBody;
    }
}

static void LockerAttack(Locker* self, s32 kind) {
    Vec4 size = {300.0f, 1000.0f, 250.0f, 0.0f};
    Vec4 push = {0.0f, 0.0f, 48.0f, 0.0f};
    Vec4 at = {0.0f, 1100.0f, 500.0f, 0.0f};
    Target* attack;

    if (self->mAttackFrame == gFrames) {
        return;
    }
    if (!(self->mFlags & kLockerDoorFell)) {
        Vec4 way;
        s32 turned;

        way.x = -10.0f;
        way.y = 0.0f;
        way.z = 0.0f;
        TransformSet(&self->mBody.mObject->mParts[0].mMatrix);
        TransformDirections(&way, &way, 1);
        turned = AngleBetween(VecYaw(&way), self->mYaw);
        if (turned < 0x20 || turned > 0x300) {
            return;
        }
    } else {
        size.z = 1000.0f;
        at.z = 750.0f;
    }
    attack = &self->mAttack;
    TargetInit(attack, 0x1004000, 0, kind, &size, &lbl_7F493220);
    TargetSetKind(attack, 0x40100000000000LL);
    {
        Angles turn;

        turn.z = 0;
        turn.x = 0;
        turn.y = self->mYaw;
        TransformMake(&self->mPosition, &turn);
    }
    TransformDirections(&push, &push, 1);
    TransformPoints(&at, &at, 1);
    TargetSetDamage(attack, &self->mDamage, 3, 0xFF, 0xA, 0, &push);
    TargetSetPlace(attack, &at, gCurrentMap | gTextureSet);
    TargetAdd(attack);
    self->mAttackFrame = gFrames;
}

/* A wall with the flag 8 is no wall. That these return the locker is a guess: the code leaves its register alone. */
static Locker* LockerWallAddFlags(Locker* self, s32 flags) {
    self->mWall->mFlags |= flags;
    return self;
}

static Locker* LockerWallClearFlags(Locker* self, s32 flags) {
    self->mWall->mFlags &= ~flags;
    return self;
}

static Locker* LockerFrontOn(Locker* self) {
    self->mFront->mFlags &= ~8;
    return self;
}

static Locker* LockerFrontOff(Locker* self) {
    if (self->mFlags & kLockerIsLocked) {
        self->mFront->mFlags |= 8;
    } else {
        self->mFront->mFlags |= 0x18;
    }
    return self;
}

static Locker* LockerSideOn(Locker* self) {
    self->mSide->mFlags &= ~8;
    return self;
}

static Locker* LockerSideOff(Locker* self) {
    self->mSide->mFlags |= 8;
    return self;
}

static void LockerWallOff(Locker* self) {
    LockerWallAddFlags(self, 8);
}

static s32 GroundLevel(s32 level) {
    return level << 28;
}

static void LockerMakeFloor(Locker* self) {
    Vec4 corners[4];
    ModelPart* part;
    s32 grounds;

    if (self->mFloor != NULL) {
        return;
    }
    {
        f32 x1, y1, z1, x0, y0, z0;

        part = self->mBody.mObject->mModel->mLevel->mParts;
        x1 = part->mMax.x;
        y1 = part->mMax.y;
        z1 = part->mMax.z;
        x0 = part->mMin.x;
        y0 = part->mMin.y;
        z0 = part->mMin.z;
        if (!(self->mFlags & kLockerIsLocked)) {
            corners[0].x = x0;
            corners[0].y = y0;
            corners[0].z = z0;
            corners[1].x = x0;
            corners[1].y = y1;
            corners[1].z = z0;
            corners[2].x = x1;
            corners[2].y = y1;
            corners[2].z = z0;
            corners[3].x = x1;
            corners[3].y = y0;
            corners[3].z = z0;
        } else {
            corners[0].x = x0;
            corners[0].y = y0;
            corners[0].z = z1;
            corners[1].x = x0;
            corners[1].y = y1;
            corners[1].z = z1;
            corners[2].x = x1;
            corners[2].y = y1;
            corners[2].z = z1;
            corners[3].x = x1;
            corners[3].y = y0;
            corners[3].z = z1;
        }
    }
    TransformSet(&self->mBody.mObject->mParts[0].mMatrix);
    TransformPoints(corners, corners, 4);
    grounds = MapsGrounds(MapsAt(self->mBody.mTextureSet, &self->mBody.mObject->mMatrix.mRow[3]));
    if (!(self->mFlags & kLockerIsLocked)) {
        corners[0].y += 150.0f;
        corners[1].y += 150.0f;
        if (fn_7F106A30(grounds, &corners[0], 0xF, 0) & 1) {
            f32 heights[2];

            fn_7F106FC0(heights);
            corners[1].y = corners[2].y = corners[3].y = corners[0].y = (s32)heights[0] + 1;
        } else if (fn_7F106A30(grounds, &corners[1], 0xF, 0) & 1) {
            f32 heights[2];

            fn_7F106FC0(heights);
            corners[1].y = corners[2].y = corners[3].y = corners[0].y = (s32)heights[0] + 1;
        } else {
            corners[1].y = corners[2].y = corners[3].y = corners[0].y = corners[0].y - 150.0f;
        }
        self->mFloor = FloorNewAt(grounds, &corners[0].x, 4, GroundLevel(self->mFloorLevel) | 0x1000);
    } else {
        self->mFloor = FloorNewAt(grounds, &corners[0].x, 4, GroundLevel(self->mFloorLevel) | 0x1030);
    }
}

static void LockerFall(Locker* self) {
    Vec4 at;
    f32 before[4];
    s32 isAtOnce = self->mFlags & kLockerFallAtOnce;

    switch (self->mFall) {
    case 0:
        self->mBody.mMotion->mLayers[0].mFlags &= ~2;
        if (self->mFlags & kLockerIsLocked && self->mOptions & kLockerUnlocks) {
            self->mFlags &= ~kLockerIsLocked;
        }
        if (isAtOnce) {
            self->mBody.mMotion->mSounds = NULL;
        }
        if (self->mFlags & kLockerIsLocked) {
            fn_7F042C94(&self->mBody, 0, 12, 0, 0xFFFFF, 0);
            LockerFrontOn(self);
        } else {
            fn_7F042C94(&self->mBody, 0, 11, 0, 0xFFFFF, 0);
            LockerFrontOff(self);
        }
        if (isAtOnce) {
            fn_7F110BF4(self->mBody.mMotion, self->mBody.mMotion->mLayers[0].mLength - 10.0f);
            self->mShift = self->mShiftGoal;
        }
        LockerSideOff(self);
        self->mTurn.x = self->mTurn.z = 0;
        self->mTurn.y = self->mYaw;
        if (self->mFlags & kLockerIsOpen) {
            self->mTurn.y += 0x400;
        }
        if (self->mFlags & kLockerIsLocked) {
            self->mDoor.mFlags = 0x49;
        } else {
            self->mDoor.mFlags = 0x4C;
        }
        LockerWallOff(self);
        WallOff(self->mOpenWall);
        TargetEnd(&self->mTarget);
        if (self->mFlags & kLockerHasBody && self->mHidden != NULL) {
            self->mHidden->xc_ &= ~kBodyIsHidden;
        }
        self->mFlags &= ~kLockerHasBody;
        if (self->mFlags & kLockerIsShut) {
            sLockers->mPhase = 0;
            sLockers->mWho = 0;
            sLockers->mWhat = 4;
            LockerReport(self, 3, 0);
        }
        sLockers->mPhase = 0;
        sLockers->mWho = 0;
        sLockers->mWhat = 7;
        LockerReport(self, 3, 0);
        self->mFall = 1;
        break;
    case 1: {
        Angles turn;
        s32 frame;
        s32 surface;

        turn = (Angles){0, self->mYaw, 0, 0};
        TransformMake(&self->mBody.mObject->mMatrix.mRow[3], &turn);
        TransformGet2(&self->mBody.mObject->mMatrix);
        fn_7F04291C(&self->mBody);
        frame = self->mBody.mMotion->mLayers[0].mTime / 5.0f;
        MatrixGetPlace(&self->mBody.mObject->mMatrix, &at);
        at.x += self->mBody.mStep->x;
        at.z += self->mBody.mStep->z;
        at.y = self->mStart.mRow[3].y;
        if (isAtOnce) {
            self->mTurn = self->mTurnGoal;
            at.x += self->mShift.x;
            at.z += self->mShift.z;
            self->mShift = lbl_7F493220;
        } else if (self->mFlags & kLockerIsOpen || frame > 100) {
            *(Vec4*)before = self->mShift;
            EaseFAllBy16(&self->mShift, &self->mShiftGoal, 3);
            at.x += self->mShift.x - before[0];
            at.z += self->mShift.z - before[2];
            EaseAnglesStep(&self->mTurn, &self->mTurnGoal, 3, 12);
        }
        surface = -1;
        if (self->mOptions & kLockerIsCubicle) {
            surface = 1;
        }
        MotionSetSounds(self->mBody.mMotion, self->mBody.mTextureSet, 0, -1, surface);
        TransformMake(&at, &self->mTurn);
        fn_7F0429C4(&self->mBody);
        ActorEndIfAlive(self->mWalls);
        self->mWalls = NULL;
        if (!isAtOnce && !(self->mFlags & kLockerIsLocked)) {
            f32 time = self->mBody.mMotion->mLayers[0].mTime;

            if (time > 450.0f && time < 650.0f) {
                LockerAttack(self, 3);
            }
        }
        if (self->mBody.mMotion->mLayers[0].mFlags & 1) {
            if (!(self->mFlags & kLockerIsLocked)) {
                LockerFrontOff(self);
            }
            self->mBody.mMotion->mLayers[0].mFlags |= 2;
            self->mFall = 2;
        }
        break;
    }
    case 2:
        MatrixGetPlace(&self->mBody.mObject->mMatrix, &at);
        at.y = self->mStart.mRow[3].y;
        *(Vec4*)before = self->mShift;
        EaseFAllBy16(&self->mShift, &self->mShiftGoal, 3);
        at.x += self->mShift.x - before[0];
        at.z += self->mShift.z - before[2];
        EaseAnglesStep(&self->mTurn, &self->mTurnGoal, 3, 12);
        TransformMake(&at, &self->mTurn);
        fn_7F0429C4(&self->mBody);
        LockerMakeFloor(self);
        break;
    }
    ObjectMakeBox(self->mBody.mObject);
}

/* Target.mFunc of the door. */
static void LockerHit(Target* attack, Target* target, void* data) {
    Vec4 at;
    Locker* self;
    u64 kind;
    s32 dents;

    if (!(target->mHit & 1)) {
        target->mKind = 0;
        return;
    }
    self = data;
    if (self->mFlags & (kLockerDoorFell | kLockerIsUsed)) {
        target->mKind = 0;
        return;
    }
    if (!(self->mFlags & kLockerStates)) {
        target->mKind = 0;
        return;
    }
    MatrixApply(&target->mMatrix, &target->mOffset, &at);
    PSVEC4Add(&target->mPosition, &at, &at);
    kind = attack->mKind;
    if (kind & 0x800000) {
        VibrationControlClearFlags(&lbl_80580B64->mVibration, 0x2000);
    }
    if (target != &self->mTarget && kind & 0x800000004801CLL) {
        self->mHurt++;
    } else if (target == &self->mTarget && kind & 0x40303000203E0LL) {
        if (fn_7F10B744(gAllGrounds, &attack->mPosition, &at, 0x85, 0x40, 0x40)) {
            target->mKind = 0;
            return;
        }
        if (VecDistance(&attack->mPosition, &at) < 1600.0f) {
            if (kind & 0x30100000000LL) {
                self->mHurt++;
            } else if (kind & 0x200000000LL) {
                self->mHurt += 5;
            } else {
                self->mHurt += 20;
            }
            if (kind & 0x30300000000LL) {
                if (self->mOptions & kLockerIsCubicle) {
                    SoundPlayAt(0x576, &self->mPosition, 1);
                } else {
                    SoundPlayAt(0x84, &self->mPosition, 1);
                }
                NoiseMake(6, &self->mPosition, lbl_80580AA8);
                if (kind & 0x200000000LL) {
                    if (SnakeStance() == 6) {
                        NewPadVibrationTimed(NameHash("rai_punch_03"), 0);
                        self->mHurt += 5;
                    } else if (kind & 0x10000000) {
                        NewPadVibrationTimed(NameHash("rai_kick_01"), 0);
                        self->mHurt -= 2;
                    } else {
                        NewPadVibrationTimed(NameHash("rai_kick_02"), 0);
                    }
                } else if (gWeaponFlags[SnakeStance()] & 0x40000) {
                    NewPadVibrationTimed(NameHash("rai_punch_02"), 0);
                    self->mHurt++;
                } else {
                    NewPadVibrationTimed(NameHash("rai_punch_01"), 0);
                }
            }
        }
    }
    dents = self->mDents;
    if (self->mHurt >= 15) {
        self->mDents = 3;
    } else if (self->mHurt >= 10) {
        self->mDents = 2;
    } else if (self->mHurt >= 5) {
        self->mDents = 1;
    }
    if (self->mDents != dents) {
        sLockers->mPhase = 0;
        sLockers->mWho = 0;
        sLockers->mWhat = 9;
        LockerReport(self, 3, 0);
        self->mIsAskew = 0;
    }
    if (self->mDents >= 3 && self->mFlags & kLockerStates) {
        self->mFlags |= kLockerDoorFell;
    }
    TargetForget(target);
}

static s32 RoundTo5(s32 x) {
    return (x + (x < 0 ? -2 : 2)) / 5 * 5;
}

static void WallRound(MovingWall* wall) {
    s32 ends[2][4];

    ends[0][0] = RoundTo5(wall->mFrom[0]);
    ends[0][1] = RoundTo5(wall->mFrom[1]);
    ends[0][2] = RoundTo5(wall->mFrom[2]);
    ends[0][3] = RoundTo5(wall->mFrom[3]);
    ends[1][0] = RoundTo5(wall->mTo[0]);
    ends[1][1] = RoundTo5(wall->mTo[1]);
    ends[1][2] = RoundTo5(wall->mTo[2]);
    ends[1][3] = RoundTo5(wall->mTo[3]);
    fn_7F10BB20(wall, ends[0], ends[1]);
}

static void LockerMoveWalls(Locker* self) {
    s32 middle[4];
    Matrix* matrix = &self->mBody.mObject->mParts[0].mMatrix;

    middle[0] = self->mBody.mObject->mParts[0].mMatrix.mRow[3].x;
    middle[1] = self->mBody.mObject->mParts[0].mMatrix.mRow[3].y;
    middle[2] = self->mBody.mObject->mParts[0].mMatrix.mRow[3].z;
    fn_7F10BF44(self->mWall, middle, matrix);
    fn_7F27F85C(self->mWalls, matrix);
    if (self->mPoster != NULL) {
        fn_7F10BF44(self->mPoster->mWalls[0], middle, matrix);
        fn_7F10BF44(self->mPoster->mWalls[1], middle, matrix);
    }
    WallRound(self->mWall);
}

static s32 LockerIsPushed(Locker* self) {
    if (!(self->mFlags & kLockerIsOpen)) {
        return 0;
    }
    if (lbl_80580B64 != NULL && SnakeStatus(0x40, 0) != 0 && lbl_80580B64->mControl.mWallCount != 0 &&
        lbl_80580B64->mControl.mWallFlags[0] & kMovingThing && !LockerDoorIsBlocked(self)) {
        ControlWall* touched = lbl_80580B64->mControl.mWalls;
        MovingWall* wall = self->mWall;

        if (AbsF(touched->x0 - wall->mFrom[0]) < 0.1f && AbsF(touched->z0 - wall->mFrom[2]) < 0.1f &&
            AbsF(touched->y0 - wall->mFrom[1]) < 0.1f && AbsF(touched->mNormalX - wall->mFrom[3]) < 0.1f &&
            AbsF(touched->x1 - wall->mTo[0]) < 0.1f && AbsF(touched->z1 - wall->mTo[2]) < 0.1f &&
            AbsF(touched->y1 - wall->mTo[1]) < 0.1f && AbsF(touched->mNormalZ - wall->mTo[3]) < 0.1f) {
            Vec4 from = lbl_80580B64->mControl.mPosition;
            Vec4 to;
            Vec4 middle;
            Vec4 inside = {-450.0f, 0.0f, -250.0f, 0.0f};

            TransformSet(&self->mBody.mObject->mMatrix);
            TransformPoints(&inside, &to, 1);
            to.y = from.y;
            if (fn_7F10B764(touched, &from, &to)) {
                MatrixGetPlace(&self->mBody.mObject->mMatrix, &middle);
                return 1;
            }
        }
    }
    return 0;
}

/* Words: 0, 1, 3 or 8 (what to do), who does it, how, the motion, unused. */
static s32 LockerReadOrders(Locker* self) {
    Message own;
    Message* message;
    s32 count;
    s32* words = self->mWords;

    if (words[5] == self->mName) {
        words[5] = 0;
        message = &own;
        own.mWords = words;
        own.mWordCount = 5;
        count = 1;
    } else {
        count = MessagesFor(self->mName, &message);
    }
    if (count == 0) {
        return 0;
    }
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 8:
            if (self->mFlags & kLockerIsShut) {
                self->mGoal = kLockerIsShut;
                goto begin;
            }
            break;
        case 0:
            if (self->mFlags & kLockerIsShut) {
                self->mGoal = kLockerIsOpen;
                goto begin;
            }
            break;
        case 3:
            if (self->mFlags & kLockerIsOpen) {
                self->mGoal = kLockerIsShut;
                goto begin;
            }
            break;
        case 1:
            if (self->mFlags & kLockerIsOpen) {
                self->mGoal = kLockerIsShut;
            begin:
                self->mBy = message->mWords[1];
                self->mFlags &= ~(kLockerByMessage | kLockerByOther);
                if (message->mWords[2] == 0) {
                    self->mFlags |= kLockerByMessage;
                } else {
                    self->mFlags |= kLockerByOther;
                }
                self->mMotion = message->mWords[3];
                self->mState = 4;
            }
            break;
        }
        message++;
    }
    return 1;
}

static void ObjectSpreadPart(Object* object) {
    s32 i;

    for (i = 0; i < object->mPartCount; i++) {
        object->mParts[i].mMatrix = object->mParts[0].mMatrix;
    }
}

static void LockersUpdate(void) {
    Locker* self;
    s32 i;

    for (i = 0; i < sLockers->mCount; i++) {
        self = &sLockers->mLockers[i];
        if (self->mFlags & kLockerNewBody) {
            LockerFindBody(self);
            self->mFlags &= ~kLockerNewBody;
        }
        if (self->mFlags & kLockerDoorFell) {
            self->mState = 0;
        } else {
            if (LockerIsPushed(self)) {
                self->mGoal = kLockerIsShut;
                self->mMotion = 3;
                self->mState = 4;
                self->mFlags &= ~kLockerByOther;
                self->mFlags |= kLockerPushed | kLockerByMessage;
                self->mBy = gSnakeControl->mName;
            } else if (!LockerReadOrders(self)) {
                goto move;
            }
            switch (self->mState) {
            case 0:
                break;
            case 5:
                break;
            case 4: {
                s32 flags = self->mFlags;

                self->mState = 5;
                self->mBody.mMotion->mLayers[0].mFlags &= ~2;
                fn_7F042C94(&self->mBody, 0, self->mMotion, 0, 0xFFFFF, 0);
                if (self->mFlags & kLockerAtOnce) {
                    self->mFlags &= ~kLockerAtOnce;
                    fn_7F042C94(&self->mBody, 0, self->mMotion, self->mBody.mMotion->mLayers[0].mLength - 5.0f, 0xFFFFF, 0);
                    self->mBody.mMotion->x24_ = 0;
                }
                fn_7F110BF4(self->mBody.mMotion, 5.0f);
                self->mFlags &= ~kLockerStates;
                self->x2a0_ = 0;
                sLockers->mPhase = 1;
                sLockers->mWho = self->mBy;
                if (self->mFlags & kLockerByOther) {
                    if (self->mGoal == kLockerIsOpen) {
                        sLockers->mWhat = 2;
                    } else {
                        sLockers->mWhat = 3;
                    }
                } else {
                    if (self->mGoal == kLockerIsOpen) {
                        sLockers->mWhat = 0;
                    } else {
                        sLockers->mWhat = 1;
                    }
                }
                if (!(self->mFlags & kLockerIsLocked)) {
                    self->mDoor.mFlags = 0x42;
                }
                LockerFrontOn(self);
                LockerSideOn(self);
                LockerReport(self, 3, 0);
                if (!(flags & kLockerPushed)) {
                    LockerWallAddFlags(self, 0x10);
                } else {
                    self->mFront->mFlags &= ~0x10;
                }
                self->mFlags &= ~kLockerPushed;
                break;
            }
            }
        }
    move:
        MapSetCurrent(self->mBody.mTextureSet);
        ObjectUseTextures(self->mBody.mObject, gCurrentMap);
        if (self->mState == 5) {
            s32 surface;

            if (!(self->mFlags & (kLockerDoorFell | kLockerIsLocked))) {
                Vec4 way;
                s32 turned;

                way.x = -10.0f;
                way.y = 0.0f;
                way.z = 0.0f;
                TransformSet(&self->mBody.mObject->mParts[0].mMatrix);
                TransformDirections(&way, &way, 1);
                turned = AngleBetween(VecYaw(&way), self->mYaw);
                if (turned < 0x20 || turned > 0x300) {
                    if (!(self->mFlags & kLockerHeld)) {
                        if (!LockerDoorIsBlocked(self)) {
                            LockerWallClearFlags(self, 0x10020);
                        } else {
                            LockerWallAddFlags(self, 0x20);
                        }
                    }
                    if (self->mFlags & kLockerWide && turned < 0x20) {
                        LockerWallAddFlags(self, 0x10020);
                    }
                    if (!(self->mFlags & kLockerByOther) && self->mGoal == kLockerIsOpen && turned < 0x3C8) {
                        if (self->mFlags & kLockerHasBody && self->mHidden != NULL) {
                            self->mHidden->xc_ &= ~kBodyIsHidden;
                        }
                        self->mFlags &= ~kLockerHasBody;
                    }
                    if (!(self->mFlags & kLockerByOther) && self->mBy == 0 && self->mGoal == kLockerIsOpen) {
                        if (turned > 0x300) {
                            self->mFront->mFlags &= ~0x10;
                        } else if (turned < 0x20) {
                            self->mFront->mFlags |= 0x10;
                        }
                    }
                } else {
                    if (self->mBy == 0) {
                        LockerAttack(self, 1);
                    }
                    LockerWallAddFlags(self, 0x10020);
                }
            }
            fn_7F04291C(&self->mBody);
            surface = -1;
            if (self->mOptions & kLockerIsCubicle) {
                surface = 1;
            }
            MotionSetSounds(self->mBody.mMotion, self->mBody.mTextureSet, 0, -1, surface);
            TransformSet(&self->mBody.mObject->mMatrix);
            fn_7F0429C4(&self->mBody);
            LockerMoveWalls(self);
            if (self->mBody.mMotion->mLayers[0].mFlags & 1) {
                self->mBody.mMotion->mLayers[0].mFlags |= 2;
                if (self->mFlags & kLockerHeld) {
                    self->mFlags &= ~kLockerHeld;
                } else {
                    LockerFrontOff(self);
                }
                LockerWallClearFlags(self, 0x10030);
                if (self->mFlags & kLockerWide && self->mGoal == kLockerIsOpen) {
                    LockerWallAddFlags(self, 0x10030);
                }
                self->mState = 0;
                self->mFlags |= self->mGoal;
                sLockers->mPhase = 0;
                LockerReport(self, 3, 0);
                if (self->mGoal == kLockerIsOpen) {
                    if (self->mFlags & kLockerWide) {
                        LockerSideOff(self);
                    } else {
                        LockerSideOn(self);
                    }
                } else {
                    LockerSideOff(self);
                }
                if (!(self->mFlags & kLockerIsLocked)) {
                    if (self->mGoal == kLockerIsOpen) {
                        self->mDoor.mFlags = 0x44;
                    } else {
                        self->mDoor.mFlags = 0x41;
                    }
                }
            }
            self->mIsAskew = 0;
            self->mStart = self->mBody.mObject->mParts[0].mMatrix;
            if (self->mDents != 0) {
                LockerShake(self, &gNoAngles);
            }
            ObjectMakeBox(self->mBody.mObject);
        } else if (self->mFlags & kLockerDoorFell) {
            LockerFall(self);
        } else if (self->mDents != 0) {
            Angles askew = {0, 0x30, 8, 0};

            askew.z *= self->mDents;
            if (self->mIsAskew == 0) {
                LockerShake(self, &askew);
            }
            if (AnglesAreEqual(&self->mTurn, &askew)) {
                if (self->mIsAskew == 0) {
                    if (!(self->mFlags & kLockerQuiet)) {
                        if (self->mOptions & kLockerIsCubicle) {
                            SoundPlayAt(0x573, &self->mPosition, 1);
                        } else {
                            SoundPlayAt(0x7F, &self->mPosition, 1);
                        }
                    }
                    self->mFlags &= ~kLockerQuiet;
                }
                self->mIsAskew = 1;
            }
        }
        if (self->mNumber != NULL) {
            Vec4 by = lbl_7F493220;

            by.z = 2.0f;
            TransformSet(&self->mBody.mObject->mParts[0].mMatrix);
            TransformMove(&by);
            TransformGet2(&self->mNumberAt);
        }
        if (!(self->mFlags & kLockerDoorFell)) {
            Vec4 shutSize = {450.0f, 1000.0f, 100.0f, 0.0f};
            Vec4 shutOffset = {-450.0f, 1100.0f, 100.0f, 0.0f};
            Vec4 openSize = {450.0f, 1000.0f, 100.0f, 0.0f};
            Vec4 openOffset = {-450.0f, 1100.0f, 0.0f, 0.0f};
            Target* target = &self->mTarget;

            if (self->mFlags & kLockerIsShut) {
                target->mOffset = shutOffset;
                TargetSetSize(target, &shutSize);
            } else {
                target->mOffset = openOffset;
                TargetSetSize(target, &openSize);
            }
            TargetSetMatrix(target, &self->mBody.mObject->mParts[0].mMatrix, gCurrentMap);
        }
        if (!(self->mFlags & kLockerDoorFell) && self->mFlags & kLockerHasPoster && lbl_80580B64 != NULL &&
            SnakeOwnHas(0x1000000000LL) && lbl_80580884.mFlags & kMovingThing) {
            MapSetCurrent(self->mBody.mTextureSet);
            if (lbl_80580884.mMoving == self->mPoster->mWalls[0]) {
                SoundPlayAt(0x81, &self->mPosition, 1);
            } else if (lbl_80580884.mMoving == self->mPoster->mWalls[1]) {
                Matrix* part;

                SoundPlay(0x20, 0x3F, 0x53);
                NoiseMake(0xB, &self->mPosition, gCurrentMap);
                part = &SnakeActorPtr->mObject->mParts[lbl_80580880].mMatrix;
                fn_7F219808(part, 0);
                fn_7F219808(part, 0x4000);
            }
        }
        ObjectSpreadPart(self->mBody.mObject);
    }
}

static void LockersEnd(void) {
    s32 i;
    Locker* self;

    if (sLockers->mLockers == NULL) {
        return;
    }
    for (i = 0; i < sLockers->mCount; i++) {
        self = &sLockers->mLockers[i];
        self->mBody.mMotion->mSounds = self->mSounds;
        fn_7F042AAC(&self->mBody);
        fn_7F10C3F0(self->mWall);
        fn_7F10C3F0(self->mFront);
        fn_7F10C3F0(self->mSide);
        fn_7F10C3F0(self->mOpenWall);
        fn_7F10D51C(self->mFloor);
        if (self->mWalls != NULL) {
            ActorEndIfAlive(self->mWalls);
        }
        if (self->mBox != NULL) {
            ObjectHide(self->mBox);
            ObjectFree(self->mBox);
            fn_7F10C3F0(self->mBoxWalls[0]);
            fn_7F10C3F0(self->mBoxWalls[1]);
            fn_7F10D51C(self->mBoxFloor);
        }
        if (self->mNumber != NULL) {
            ActorEnd(self->mNumber);
        }
        if (self->mPoster != NULL) {
            fn_7F10C3F0(self->mPoster->mWalls[0]);
            fn_7F10C3F0(self->mPoster->mWalls[1]);
            MemoryFreeLater(self->mPoster);
        }
        if (self->mOptions & kLockerHasSecond) {
            fn_7F042AAC(&self->mSecond);
        }
        TargetEnd(&self->mTarget);
        sLockers->mPhase = 0;
        sLockers->mWho = 0;
        sLockers->mWhat = 8;
        self->mFlags |= self->mHurt << 24;
        LockerReport(self, 3, 1);
    }
    MemoryFreeLater(sLockers->mLockers);
}

static s32 LockerAsk(s32 r3, s32 motion, s32 what, void* data) {
    Locker* self = data;

    if (self->mWordsFor == self->mName) {
        return 0;
    }
    self->mWords[0] = what;
    self->mWords[1] = 0;
    self->mWords[2] = 0;
    self->mWords[3] = motion;
    self->mWords[4] = 0;
    self->mWordsFor = self->mName;
    return 1;
}

/* To the nearest multiple of 5. */
#define ROUND5(x) (((s32)(x) + ((s32)(x) < 0 ? -2 : 2)) / 5 * 5)

static Locker* LockerNew(s32 name, s32 map) {
    s32 corners[4][4];
    s32 ends[2][4];
    Vec4 side[2];
    Vec4 open[2];
    s32 message[5];
    Ints4 words;
    s32 options;
    Vec4 position, max, min;
    Angles angles;
    s32 places[2];
    s32 zone;
    Locker* self;
    s32 grounds, model;
    s32 isKept;
    s32 level, flags, now, i;

    isKept = 0;
    options = 0;
    if (ScriptFind('f') != NULL) {
        options = ScriptNextNumber();
    }
    self = &sLockers->mLockers[sLockers->mCount];
    self->mName = name;
    self->mOptions = options;
    model = ScriptNumber('k', 0);
    fn_7F04272C(&self->mBody, model, 0x29);
    if (options & kLockerHasSecond) {
        fn_7F04272C(&self->mSecond, model, 0x2000090);
        fn_7F042B74(&self->mSecond, &self->mBody, 0);
        self->mSecond.mObject->mShadowGroup = ScriptNumber('l', 0);
    }
    fn_7F042C2C(&self->mBody, 1, sMotions, 0x20000);
    fn_7F042B6C(&self->mBody, &self->mStep);
    fn_7F042C94(&self->mBody, 0, 0, 0, 0xFFFFF, 0);
    self->mBody.mMotion->mLayers[0].mFlags |= 2;
    self->mSounds = self->mBody.mMotion->mSounds;
    if (ScriptFind('r') == NULL) {
        words = lbl_7F493210;
    } else {
        ScriptNextVector(&words.x);
    }
    angles.x = words.x;
    angles.y = words.y;
    angles.z = words.z;
    if (ScriptFind('p') == NULL) {
        words = lbl_7F493210;
    } else {
        ScriptNextVector(&words.x);
    }
    IntsToFloats(&words.x, &position.x, 3);
    TransformMake(&position, &angles);
    TransformToObject(self->mBody.mObject);
    for (i = 0; i < self->mBody.mObject->mPartCount; i++) {
        TransformGet2(&self->mBody.mObject->mParts[i].mMatrix);
    }
    TransformGet2(&self->mStart);
    self->mYaw = angles.y;
    if (ScriptFind('d') == NULL) {
        self->mTurnGoal.x = angles.x;
        self->mTurnGoal.y = angles.y;
        self->mTurnGoal.z = angles.z;
    } else {
        ScriptNextVector(&words.x);
        self->mTurnGoal.x = words.x;
        self->mTurnGoal.y = words.y;
        self->mTurnGoal.z = words.z;
    }
    if (ScriptFind('W') == NULL) {
        self->mShiftGoal = lbl_7F493220;
    } else {
        ScriptNextVector(&words.x);
        self->mShiftGoal.x = words.x;
        self->mShiftGoal.y = words.y;
        self->mShiftGoal.z = words.z;
    }
    self->mShift = lbl_7F493220;
    PlacesBeside(&position, angles.y - 0x400, 250, places);
    ZoneDoorSet(&self->mDoor, places[0], places[1], &position, angles.y - 0x400, 0x41, 0);
    ZoneDoorAdd(&self->mDoor);
    ZoneDoorSetFunc(self, &self->mDoor, LockerAsk);
    self->mPlaces[0] = places[0];
    self->mPlaces[1] = places[1];
    grounds = MapsGrounds(map);
    grounds = fn_7F103FC0(grounds, &position, &zone);
    ObjectUseTextures(self->mBody.mObject, map);
    self->mBody.mTextureSet = map;
    level = GroundLevel(ScriptNumber('N', 0));

    /* The walls: behind the open door, where it is open, the door's front, its sides, and once more where it is shut. */
    max.x = 0.5f + self->mBody.mObject->mModel->mLevel->mParts->mMax.x;
    max.y = self->mBody.mObject->mModel->mLevel->mParts->mMax.y;
    max.z = self->mBody.mObject->mModel->mLevel->mParts->mMax.z;
    min.x = self->mBody.mObject->mModel->mLevel->mParts->mMin.x - 0.5f;
    min.y = self->mBody.mObject->mModel->mLevel->mParts->mMin.y;
    min.z = self->mBody.mObject->mModel->mLevel->mParts->mMin.z;
    max.x = ROUND5(max.x);
    max.y = ROUND5(max.y);
    max.z = ROUND5(max.z);
    min.x = ROUND5(min.x);
    min.y = ROUND5(min.y);
    min.z = ROUND5(min.z);
    max.x += 50.0f;
    min.x -= 50.0f;
    min.y -= 200.0f;
    side[0].x = max.x;
    side[0].y = min.y;
    side[0].z = max.z;
    side[1].x = max.x - 50.0f;
    side[1].y = min.y;
    side[1].z = max.z;
    TransformSet(&self->mBody.mObject->mParts[0].mMatrix);
    TransformPoints(side, side, 2);
    FloatsToInts(&side[0].x, ends[0], 8);
    ends[0][3] = ends[1][3] = 2200;
    self->mSide = fn_7F10C1C8(grounds, ends[0], ends[1], 0x100);
    LockerSideOff(self);
    open[0].x = max.x;
    open[0].y = min.y;
    open[0].z = max.z - 500.0f;
    open[1].x = max.x - 50.0f;
    open[1].y = min.y;
    open[1].z = max.z - 50.0f;
    TransformSet(&self->mBody.mObject->mParts[0].mMatrix);
    TransformPoints(open, open, 2);
    FloatsToInts(&open[0].x, ends[0], 8);
    ends[0][3] = ends[1][3] = 2200;
    self->mOpenWall = fn_7F10C1C8(grounds, ends[0], ends[1], 0xF2FFC0);
    PSVEC4Add(&max, &position, &max);
    PSVEC4Add(&min, &position, &min);
    ends[0][3] = ends[1][3] = 2200;
    ends[0][0] = min.x;
    ends[0][1] = min.y;
    ends[0][2] = max.z - 50.0f;
    ends[1][0] = max.x;
    ends[1][1] = min.y;
    ends[1][2] = max.z - 50.0f;
    ends[0][2] = max.z;
    ends[1][2] = max.z;
    self->mWall = fn_7F10C1C8(grounds, ends[0], ends[1], level | 0x31C0);
    WallSetFlags(self->mWall, self->mWall->mFlags & ~0x800);
    ends[0][0] = min.x;
    ends[0][1] = min.y;
    ends[0][2] = max.z - 50.0f;
    ends[1][0] = min.x;
    ends[1][1] = min.y;
    ends[1][2] = max.z;
    ends[0][0] = (ends[0][0] + 2) / 5 * 5;
    ends[0][2] = (ends[0][2] + 2) / 5 * 5;
    ends[1][0] = (ends[1][0] + 2) / 5 * 5;
    ends[1][2] = (ends[1][2] + 2) / 5 * 5;
    self->mWalls = fn_7F27F838(grounds, self->mBody.mObject, level | 0x3134, level | 0x21D30, 1);
    fn_7F27F87C(self->mWalls, &self->mWallTarget);
    LockerMoveWalls(self);
    self->mFront = fn_7F10C1C8(grounds, self->mWall->mFrom, self->mWall->mTo, 0xF2FFD0);
    LockerFrontOff(self);
    TargetInit(&self->mWallTarget, 0x2001041, 0, 3, &lbl_7F493220, &lbl_7F493220);
    TargetSetSide((Target*)self->mWall, (s32)&self->mWallTarget, 0);
    TargetSetFunc(&self->mWallTarget, LockerHit, self);
    {
        Vec4 size = {450.0f, 1000.0f, 200.0f, 0.0f};
        Vec4 offset = {-450.0f, 1100.0f, 0.0f, 0.0f};
        Target* target = &self->mTarget;

        TargetInit(target, 0x2005001, 0, 3, &size, &offset);
        TargetSetMatrix(target, &self->mBody.mObject->mParts[0].mMatrix, gCurrentMap);
        TargetSetFunc(target, LockerHit, self);
        TargetAdd(target);
    }

    /* 's': its flags, 'A': what they were when it ended last (LockerReport) */
    flags = ScriptNumber('s', 1);
    if (!(flags & kLockerStates)) {
        flags |= kLockerIsShut;
    }
    now = ScriptNumber('A', flags);
    if (now == 0) {
        now = flags;
    }
    now &= 0xFF000000 | kLockerDoorFell | kLockerHasBody | kLockerStates;
    if (now & kLockerDoorFell) {
        flags &= ~kLockerStates;
        now &= ~kLockerHasBody;
        flags |= kLockerFallAtOnce | kLockerDoorFell;
    } else if (now & kLockerIsShut && flags & kLockerIsOpen) {
        flags &= ~kLockerIsOpen;
        flags |= kLockerIsShut;
    } else if (now & kLockerIsOpen && flags & kLockerIsShut) {
        flags &= ~kLockerIsShut;
        now &= ~kLockerHasBody;
        flags |= kLockerIsOpen;
    }
    if (flags & kLockerHasBody) {
        isKept = 1;
    } else if (now & kLockerHasBody && !(flags & kLockerHasBody)) {
        flags |= kLockerNewBody | kLockerHasBody;
    } else if (!(now & kLockerHasBody) && flags & kLockerHasBody) {
        flags &= ~kLockerHasBody;
    }
    self->mHurt = (u32)now >> 24;
    if (self->mHurt >= 15) {
        self->mDents = 3;
    } else if (self->mHurt >= 10) {
        self->mDents = 2;
    } else if (self->mHurt >= 5) {
        self->mDents = 1;
    }
    if (self->mDents > 0) {
        flags |= kLockerQuiet;
    }
    if (!isKept) {
        flags |= kLockerNewBody;
    }
    self->mFlags = flags;
    if (!(self->mFlags & kLockerStates)) {
        self->mFlags |= kLockerIsShut;
    }
    if (self->mFlags & kLockerIsOpen) {
        message[0] = 0;
        message[4] = 0;
        message[2] = 0;
        message[1] = 0;
        message[3] = 0;
        SnakeSendMessage(self->mName, message, 5);
        self->mFlags &= ~kLockerIsOpen;
        self->mFlags |= kLockerAtOnce | kLockerIsShut;
    }
    if (self->mFlags & kLockerIsLocked) {
        self->mDoor.mFlags |= 8;
        self->mFront->mFlags &= ~0x10;
    }
    if (ScriptFind('e') != NULL) {
        self->mCode = ScriptNextNumber();
    }
    if (ScriptFind('o') != NULL) {
        self->mFunction = ScriptNextNumber();
    }
    if (ScriptFind('c') != NULL) {
        self->x2b4_ = ScriptNextNumber();
        self->x2b8_ = ScriptNextNumber();
    } else {
        self->x2b4_ = 0x79;
        self->x2b8_ = 0x77;
    }
    self->mNumber = NULL;
    if (options & kLockerHasNumber) {
        s32 number = ScriptNumber('n', 0);

        self->mNumberAt = self->mBody.mObject->mParts[0].mMatrix;
        self->mNumber = NewShadowGroundOld(number, &self->mNumberAt, model);
    }
    self->mPosition.x = -450.0f;
    self->mPosition.y = 0.0f;
    self->mPosition.z = -250.0f;
    TransformSet(&self->mBody.mObject->mMatrix);
    TransformPoints(&self->mPosition, &self->mPosition, 1);
    self->mHidden = NULL;
    if (self->mFlags & kLockerHasPoster) {
        Poster* poster;
        Vec4* at = &self->mBody.mObject->mMatrix.mRow[3];

        poster = GV_AllocMemory(sizeof(Poster));
        self->mPoster = poster;
        MemClear(poster, sizeof(Poster));
        if (poster == NULL) {
            self->mFlags &= ~kLockerHasPoster;
        } else {
            Vec4 a, b;
            s32 from[4], to[4];

            ScriptFind('g');
            ScriptNextVector(&words.x);
            words.z -= 80;
            IntsToFloats(&words.x, &poster->mFrom.x, 3);
            ScriptNextVector(&words.x);
            words.z -= 80;
            IntsToFloats(&words.x, &poster->mTo.x, 3);
            ScriptNextVector(&words.x);
            IntsToFloats(&words.x, &a.x, 3);
            ScriptNextVector(&words.x);
            IntsToFloats(&words.x, &b.x, 3);
            a.z -= 80.0f;
            b.z -= 80.0f;
            PSVEC4Add(&a, at, &a);
            PSVEC4Add(&b, at, &b);
            from[0] = a.x;
            from[1] = a.y;
            from[2] = a.z;
            from[3] = b.y - a.y;
            to[0] = b.x;
            to[1] = a.y;
            to[2] = b.z;
            to[3] = from[3];
            poster->mWalls[0] = fn_7F10C1C8(grounds, from, to, 0xF1FFF0);
            ScriptNextVector(&words.x);
            IntsToFloats(&words.x, &a.x, 3);
            ScriptNextVector(&words.x);
            IntsToFloats(&words.x, &b.x, 3);
            a.z -= 80.0f;
            b.z -= 80.0f;
            PSVEC4Add(&a, at, &a);
            PSVEC4Add(&b, at, &b);
            from[0] = a.x;
            from[1] = a.y;
            from[2] = a.z;
            from[3] = b.y - a.y;
            to[0] = b.x;
            to[1] = a.y;
            to[2] = b.z;
            to[3] = from[3];
            poster->mWalls[1] = fn_7F10C1C8(grounds, from, to, 0xF1FFF0);
            LockerMoveWalls(self);
        }
    } else {
        self->mPoster = NULL;
    }
    if (ScriptFind('b') != NULL) {
        Vec4 inside = {-450.0f, 0.0f, -250.0f, 0.0f};
        s32 middle[4];
        Object* box;

        box = self->mBox = ObjectNew(ResourceGet(ResourceId(ScriptNextNumber(), 'k')), 0x11, 0);
        TransformSet(&self->mBody.mObject->mMatrix);
        TransformMove(&inside);
        TransformGet2(&box->mMatrix);
        ObjectUseTextures(box, map);
        ObjectShow(box);
        FloatsToInts(&position.x, middle, 3);
        max.x = box->mModel->mLevel->mParts->mMax.x;
        max.y = box->mModel->mLevel->mParts->mMax.y;
        max.z = box->mModel->mLevel->mParts->mMax.z;
        min.x = box->mModel->mLevel->mParts->mMin.x;
        min.y = box->mModel->mLevel->mParts->mMin.y;
        min.z = box->mModel->mLevel->mParts->mMin.z;
        TransformSet(&box->mMatrix);
        TransformPoints(&max, &max, 1);
        TransformPoints(&min, &min, 1);
        ends[0][0] = min.x;
        ends[0][1] = min.y;
        ends[0][2] = min.z;
        ends[1][0] = min.x;
        ends[1][1] = min.y;
        ends[1][2] = max.z;
        ends[0][3] = ends[1][3] = max.y - min.y;
        self->mBoxWalls[0] = fn_7F10C1C8(grounds, ends[0], ends[1], 0);
        ends[0][0] = max.x;
        ends[0][1] = min.y;
        ends[0][2] = min.z;
        ends[1][0] = max.x;
        ends[1][1] = min.y;
        ends[1][2] = max.z;
        self->mBoxWalls[1] = fn_7F10C1C8(grounds, ends[0], ends[1], 0);
        min.y += 200.0f;
        corners[0][0] = min.x;
        corners[0][1] = min.y;
        corners[0][2] = min.z;
        corners[1][0] = min.x;
        corners[1][1] = min.y;
        corners[1][2] = max.z;
        corners[2][0] = max.x;
        corners[2][1] = min.y;
        corners[2][2] = max.z;
        corners[3][0] = max.x;
        corners[3][1] = min.y;
        corners[3][2] = min.z;
        self->mBoxFloor = fn_7F10D22C(grounds, corners[0], corners[1], corners[2], corners[3], 4, 0);
    }
    self->mFloorLevel = ScriptNumber('F', 0);
    sLockers->mCount++;
    return self;
}

static Locker* LockerFind(s32 name) {
    s32 i;
    Locker* self;

    for (i = 0; i < sLockers->mCount; i++) {
        self = &sLockers->mLockers[i];
        if (self->mName == name) {
            return self;
        }
    }
    return NULL;
}

static void SnakeStands(SnakeActor* snake) {
    SnakeOwnSet(0x80);
    lbl_805808D8->mYaw = -1;
    lbl_805808D8->x14_ = 0;
    SnakeSharedClear(0x2080);
    snake->mControl.mFlags &= ~0x103;
    SnakeEndUnhurt(snake);
    snake->xf40_ = 0;
    SnakeBeginAct(snake, lbl_7F485D9C[0]);
}

static void SnakeOpens(SnakeActor* snake, s32 time) {
    SnakeOwnSet(0x302);
    SnakeSharedSet(0x40000000);
    if (time == 0) {
        Vec4 at;

        if (snake->xa70_ == 0) {
            SnakeSetMotion(snake, 0, 0, 6);
            snake->mControl.mTurn.y = sWay.mYaw;
            snake->mControl.mRotation.y = sWay.mYaw;
        } else {
            SnakeSetMotion(snake, 0xE, 0, 6);
            snake->mControl.mTurn.y = sWay.mYaw + 0x800;
            snake->mControl.mRotation.y = sWay.mYaw + 0x800;
        }
        snake->xa70_ = 0;
        at.x = sWay.mX;
        at.z = sWay.mZ;
        at.y = snake->mControl.mPosition.y;
        fn_7F297054(snake, &snake->mControl, &at);
        ControlSetPosition(&snake->mControl, &at);
        if (sLocker->mFlags & kLockerHasBody) {
            snake->xa70_ = 1;
        }
    }
    LockerAttack(sLocker, 2);
    switch (snake->xa70_) {
    case 0:
        if (snake->mBody.mMotion->mLayers[0].mFlags & 4) {
            SnakeStands(snake);
        }
        break;
    case 1:
        if (snake->xa74_ == 0 && SnakeMotionPart(snake) > 0.8f) {
            SnakeSetMotion(snake, 7, 0, 6);
            snake->xa74_ = 1;
        }
        if (snake->mBody.mMotion->mLayers[0].mFlags & 4 && snake->mLowMotion == 7) {
            SnakeStands(snake);
        }
        break;
    }
}

static void SnakeCloses(SnakeActor* snake, s32 time) {
    SnakeOwnSet(0x302);
    SnakeSharedSet(0x40000000);
    if (time == 0) {
        Vec4 at;

        SnakeSetMotion(snake, 1, 0, 6);
        at.x = sWay.mX;
        at.z = sWay.mZ;
        at.y = snake->mControl.mPosition.y;
        fn_7F297054(snake, &snake->mControl, &at);
        ControlSetPosition(&snake->mControl, &at);
        snake->mControl.mTurn.y = sWay.mYaw;
        snake->mControl.mRotation.y = sWay.mYaw;
    }
    LockerAttack(sLocker, 2);
    if (snake->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeStands(snake);
    }
}

static void SnakeGetsIn(SnakeActor* snake, s32 time) {
    s32 frame = snake->xa4c_;

    SnakeOwnSet(0x322);
    SnakeSharedSet(0x40000000);
    if (time == 0) {
        Vec4 at;

        SnakeSetMotion(snake, 3, 0, 0);
        at.x = sWay.mX;
        at.z = sWay.mZ;
        at.y = snake->mControl.mPosition.y;
        fn_7F297054(snake, &snake->mControl, &at);
        ControlSetPosition(&snake->mControl, &at);
        SnakeEyesOff(snake);
        SnakeLeanReset(snake);
        snake->mControl.mFlags |= 3;
    }
    LockerAttack(sLocker, 2);
    SnakeFindGround(snake);
    if (frame > 0x34 && !(sLocker->mOptions & kLockerIsCubicle)) {
        snake->mBody.mObject->mFlags |= 0x3000;
    }
    if (snake->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeBeginAct(snake, SnakeInLocker);
    }
}

/* 1: he looks at the poster on the inside of the door. */
static s32 LockerSeesPoster(Locker* self, Vec4* eye, Angles* look, s32 yaw) {
    ControlWall wall;
    Vec4 to = {0.0f, 0.0f, 1000.0f, 0.0f};
    Vec4 a, b;
    Poster* poster;

    if (!(self->mFlags & kLockerHasPoster)) {
        return 0;
    }
    if (AngleBetween(self->mYaw, yaw) > 0x1E0) {
        return 0;
    }
    poster = self->mPoster;
    TransformSet(&self->mBody.mObject->mMatrix);
    TransformPoints(&poster->mFrom, &a, 1);
    TransformPoints(&poster->mTo, &b, 1);
    wall.mFlags = 0;
    wall.mMoving = NULL;
    wall.mIsFloor = 0;
    wall.x0 = a.x;
    wall.y0 = a.y;
    wall.z0 = a.z;
    wall.mNormalX = b.y - a.y;
    wall.x1 = b.x;
    wall.y1 = a.y;
    wall.z1 = b.z;
    wall.mNormalZ = b.y - a.y;
    TransformMake(eye, look);
    TransformPoints(&to, &to, 1);
    return fn_7F10B764(&wall, eye, &to) != 0;
}

/* He looks out through the slits: with the C stick close to them, with L and R to the sides, with both over a cubicle's door. */
static void SnakeInLocker(SnakeActor* snake, s32 time) {
    Locker* locker = sLocker;

    SnakeOwnSet(0x302);
    SnakeOwnSet(0x20000000);
    SnakeSharedSet(0x0020004040000080LL);
    if (!(locker->mOptions & kLockerIsCubicle)) {
        snake->mBody.mObject->mFlags |= 0x3000;
    }
    if (time == 0) {
        snake->xf40_ = 0;
        SnakeSetMotion(snake, 8, 0, 0);
        snake->mControl.mFlags &= ~2;
        SnakeEyesOn(snake);
        snake->xa90_ = 0;
        snake->xa92_ = 0;
        sHeartTime = 0;
        snake->xa94_ = 0;
        snake->xa80_ = 0;
        SnakeSharedClear(0x2000);
    }
    if (snake->mPad->mPressed & 0x40) {
        snake->xf40_ = snake->xf40_ == 0;
        SoundPlayAt(8, &gSnakePosition, 1);
    }
    if (snake->mPad->mPressed & 0x20) {
        if (locker->mOptions & kLockerIsCubicle) {
            SoundPlayAt(0x570, &snake->mControl.mPosition, 0);
        } else {
            SoundPlayAt(0x7B, &snake->mControl.mPosition, 0);
        }
        NoiseMake(6, &snake->mControl.mPosition, locker->mBody.mTextureSet);
        sLockers->mPhase = 1;
        sLockers->mWho = snake->mControl.mName;
        sLockers->mWhat = 6;
        LockerReport(locker, 3, 0);
    }
    if (SnakeSharedHas(1)) {
        Vec4 inside = {-450.0f, 0.0f, -450.0f, 0.0f};
        f32 eye[4];
        f32 at[4];
        Vec4 ahead = {0.0f, 0.0f, 296.0f, 0.0f};
        Vec4 shown;
        Angles look;
        s32 height;
        u32 side = snake->mPad->mButtons & 3;

        SnakeOwnSet(0x2008);
        lbl_7F4860CC[0] = 0x140;
        lbl_7F4860CC[1] = -0x140;
        TransformSet(&locker->mBody.mObject->mMatrix);
        TransformPoints(&inside, &snake->mEye, 1);
        if (locker->mOptions & kLockerIsCubicle) {
            if (snake->xf40_ == 0) {
                lbl_7F4860C4[0] = 0x280;
                height = 0x62C;
            } else {
                lbl_7F4860C4[0] = 0x40;
                height = 0x96;
            }
        } else {
            height = snake->xf40_ == 0 ? 1580.0f : 1000.0f;
            lbl_7F4860C4[0] = 0x280;
            lbl_7F4860C4[1] = -0x280;
        }
        snake->mEye.y = snake->mControl.mGround + height;
        *(Vec4*)eye = snake->mEye;
        *(Vec4*)at = *(Vec4*)eye;
        if (snake->xa90_ == 0) {
            snake->mHoldAt = *(Vec4*)eye;
            snake->xa90_ = 1;
        }
        if (snake->mPad->mButtons & 0x10000) {
            if (snake->mPad->mButtons & 3) {
                look.x = 0;
                look.y = snake->mControl.mRotation.y;
                look.z = 0;
            } else {
                look.x = snake->mLook.x;
                look.y = snake->mLook.y;
                look.z = 0;
            }
            TransformMake(&snake->mEye, &look);
            TransformPoints(&ahead, (Vec4*)at, 1);
            if (snake->xa80_ == 0 && snake->mPad->mPressures[14] > 0x80) {
                snake->xa74_ = 1;
            }
            if (snake->xa74_ == 0 && snake->xa80_ == 0) {
                EaseFAllBy16(&snake->mHoldAt, (Vec4*)at, 3);
            } else {
                snake->mHoldAt = *(Vec4*)at;
            }
            snake->mEye = snake->mHoldAt;
        } else {
            if (snake->xa70_ > 0) {
                snake->mLook.x = 0;
                snake->mLook.y = snake->mControl.mRotation.y;
            }
            snake->mHoldAt = snake->mEye;
        }
        if (side != 0) {
            Vec4 up = {0.0f, 64.0f, 0.0f, 0.0f};
            Vec4 to;
            Vec4 by;
            f32 part;
            s32 most;
            Pad* pad;

            if (snake->xf40_ == 0 && locker->mOptions & kLockerIsCubicle) {
                up.y = 780.0f;
            }
            pad = snake->mPad;
            TransformMake((Vec4*)at, &snake->mControl.mRotation);
            switch ((s32)side) {
            case 2:
                TransformPoints(&sLeanRight, &to, 1);
                part = pad->mPressures[11] / 255.0f;
                snake->mLook.x = 0;
                snake->mLook.y = snake->mControl.mRotation.y + (s32)(-400.0f * part);
                snake->xa70_ = 1;
                break;
            case 1:
                TransformPoints(&sLeanLeft, &to, 1);
                part = pad->mPressures[10] / 255.0f;
                snake->mLook.x = 0;
                snake->mLook.y = snake->mControl.mRotation.y + (s32)(400.0f * part);
                snake->xa70_ = 1;
                break;
            default:
                TransformPoints(&up, &to, 1);
                most = (u8)(pad->mPressures[11] > pad->mPressures[10] ? pad->mPressures[11] : pad->mPressures[10]);
                part = most / 255.0f;
                if (locker->mOptions & kLockerIsCubicle) {
                    lbl_7F4860CC[0] = 0x140;
                    lbl_7F4860CC[1] = -0x140;
                    lbl_7F4860C4[0] = 0x280;
                    lbl_7F4860C4[1] = -0x280;
                } else {
                    snake->mLook.x = 0;
                    snake->mLook.x = (s32)(240.0f * part);
                    snake->xa70_ = 1;
                }
                break;
            }
            PSVEC4Subtract(&to, (Vec4*)at, &by);
            PSVEC4Scale(&by, &by, part);
            PSVEC4Add(&snake->mEye, &by, &snake->mEye);
        }
        if (side == 0 || side == 3) {
            if (!(snake->mPad->mButtons & 0x10000)) {
                if (snake->mPad->mPressed & 0x8000) {
                    sNextLocker = LockerBeside(sLocker->mName, 1);
                    if (sNextLocker != NULL) {
                        SnakeBeginAct(snake, SnakeToNextLocker);
                        snake->xa70_ = 1;
                        return;
                    }
                }
                if (snake->mPad->mPressed & 0x2000) {
                    sNextLocker = LockerBeside(sLocker->mName, 0);
                    if (sNextLocker != NULL) {
                        SnakeBeginAct(snake, SnakeToNextLocker);
                        snake->xa70_ = 0;
                        return;
                    }
                }
            }
            if (snake->xa70_ == 1) {
                FirstPersonPitch[0].x = 0;
                snake->mLook.x = 0;
                snake->mLook.y = snake->mControl.mRotation.y;
                snake->xa70_ = 0;
            }
            if (snake->mPad->mButtons & 0x10000) {
                lbl_7F4860D4 = 4;
                lbl_7F4860D8 = 8;
            }
            fn_7F29E0A8(snake);
        }
        if (snake->mPad->mButtons & 0x10000) {
            f32 distance;

            look.x = snake->mLook.x;
            look.y = snake->mLook.y;
            look.z = 0;
            shown = ViewGet(snake->mView)->mEye;
            distance = VecDistance(&shown, (Vec4*)eye);
            if (snake->xa80_ == 0 && distance > 260.0f) {
                snake->xa80_ = 1;
                if (LockerSeesPoster(locker, &snake->mEye, &look, snake->mLook.y)) {
                    if (snake->mLook.x < 0x280) {
                        SoundPlayAt(0x22C, &snake->mControl.mPosition, 0);
                    }
                } else if (snake->mLook.x < 0x280) {
                    if (!(locker->mOptions & kLockerIsCubicle) || snake->xf40_ != 1) {
                        if (snake->xa74_ == 1) {
                            if (locker->mOptions & kLockerIsCubicle) {
                                SoundPlayAt(0x570, &snake->mControl.mPosition, 0);
                            } else {
                                SoundPlayAt(0x7B, &snake->mControl.mPosition, 0);
                            }
                            NoiseMake(6, &snake->mControl.mPosition, locker->mBody.mTextureSet);
                        }
                    }
                }
            }
        } else {
            look.x = snake->mLook.x;
            look.y = snake->mLook.y;
            look.z = 0;
            if (snake->xa80_ != 0) {
                if (LockerSeesPoster(locker, &snake->mEye, &look, snake->mLook.y)) {
                    if (snake->mLook.x < 0x280) {
                        SoundPlayAt(0x22D, &snake->mControl.mPosition, 0);
                    }
                }
            }
            snake->xa80_ = 0;
            snake->xa74_ = 0;
        }
    }

    /* His heart, the faster the nearer the next enemy is */
    if (snake->mItem != 0x19) {
        f32 distance = SnakeNearestTarget();
        s32 wait;

        if (distance > 4000.0f) {
            if (gState->x13e_ == 0) {
                wait = -1;
            } else {
                wait = 60;
            }
        } else {
            wait = (s32)(30.0f * (distance - 4000.0f) / 3000.0f) + 60;
            if (wait < 30) {
                wait = 30;
            }
        }
        if (wait > 0 && gFrames - sHeartTime > wait) {
            sHeartbeat[0] = (60 - wait) / 10 + 3;
            SoundPlayAt(0xA, &snake->mControl.mPosition, 1);
            sHeartTime = gFrames;
            snake->xa94_ = 2;
        }
        if (snake->xa94_ > 0) {
            if (--snake->xa94_ <= 0) {
                NewPadVibration(sHeartbeat, 1);
                snake->xa94_ = 0;
            }
        }
    }
    SnakeOwnSet(0x400000);
    lbl_80580A90.y = snake->mEye.y;
    if (locker->mOptions & kLockerIsCubicle && snake->xf40_ == 0 && snake->mPad->mPressures[10] != 0 &&
        snake->mPad->mPressures[11] != 0 && (snake->mPad->mPressures[10] > 0x8C || snake->mPad->mPressures[11] > 0x8C)) {
        if (gGameStatus & 2) {      /* the same both times */
            lbl_80580A90.y = 750.0f + snake->mBody.mObject->mParts[12].mMatrix.mRow[3].y;
        } else {
            lbl_80580A90.y = 750.0f + snake->mBody.mObject->mParts[12].mMatrix.mRow[3].y;
        }
    }
    if (snake->mPad->mPressed & 0x10 && locker->mFlags & kLockerIsShut && locker->mWordsFor == 0) {
        SnakeOwnSet(2);
        SnakeSetUnhurt(snake, 0);
        SnakeSharedSet(0x2000);
        SnakeBeginAct(snake, SnakeGetsOut);
        LockerOrder(locker, 0, snake->mControl.mName, 1, 2, 0);
    } else if (!(sLocker->mDoor.mFlags & kDoorIsShut)) {
        SnakeOwnSet(2);
        SnakeBeginAct(snake, SnakeIsFound);
    }
}

static void SnakeGetsOut(SnakeActor* snake, s32 time) {
    s32 frame = snake->xa4c_;

    SnakeOwnSet(0x322);
    SnakeSharedSet(0x40000000);
    if (time == 0) {
        Vec4 at;

        snake->xf40_ = 0;
        at.x = sWay.mX;
        at.z = sWay.mZ;
        at.y = snake->mControl.mPosition.y;
        fn_7F297054(snake, &snake->mControl, &at);
        ControlSetPosition(&snake->mControl, &at);
        SnakeSetMotion(snake, 2, 0, 0);
        snake->mControl.mFlags |= 3;
        sLocker->mFlags |= kLockerHeld;
        SnakeEyesOff(snake);
    }
    LockerAttack(sLocker, 2);
    SnakeFindGround(snake);
    switch (snake->xa70_) {
    case 0:
        if (!(sLocker->mOptions & kLockerIsCubicle)) {
            if (frame < 7) {
                snake->mBody.mObject->mFlags |= 0x3000;
            } else {
                snake->mBody.mObject->mFlags &= ~0x3000;
            }
        } else {
            if (frame < 3) {
                snake->mBody.mObject->mFlags |= 0x3000;
            } else {
                snake->mBody.mObject->mFlags &= ~0x3000;
            }
        }
        if (snake->mBody.mMotion->mLayers[0].mFlags & 4) {
            SnakeSetMotion(snake, 4, 0, 0);
            LockerOrder(sLocker, 1, snake->mControl.mName, 0, 4, 0);
            snake->mControl.mTurn.y += 0x800;
            snake->mControl.mRotation.y = snake->mControl.mTurn.y;
            snake->xa70_++;
        }
        break;
    case 1:
        if (snake->mBody.mMotion->mLayers[0].mFlags & 4) {
            SnakeStands(snake);
            SnakeOwnSet(0x10000100000LL);
        }
        break;
    }
}

static void SnakeIsFound(SnakeActor* snake, s32 time) {
    SnakeOwnSet(0x302);
    if (time == 0) {
        snake->xf40_ = 0;
        SnakeSetUnhurt(snake, 0);
        SnakeEyesOff(snake);
    }
    if (sLocker->mDoor.mFlags & kDoorIsOpen) {
        SnakeEndUnhurt(snake);
        snake->mBody.mObject->mFlags &= ~0x3000;
        SnakeStands(snake);
    }
}

static void SnakeTriesDoor(SnakeActor* snake, s32 time) {
    SnakeOwnSet(0x302);
    SnakeSharedSet(0x40000000);
    if (time == 0) {
        Vec4 at;

        if (snake->xa70_ == 0) {
            SnakeSetMotion(snake, 6, 0, 6);
            snake->mControl.mTurn.y = sWay.mYaw;
            snake->mControl.mRotation.y = sWay.mYaw;
        } else {
            SnakeSetMotion(snake, 0xF, 0, 6);
            snake->mControl.mTurn.y = sWay.mYaw + 0x79C;
            snake->mControl.mRotation.y = sWay.mYaw + 0x79C;
        }
        at.x = sWay.mX;
        at.z = sWay.mZ;
        at.y = snake->mControl.mPosition.y;
        fn_7F297054(snake, &snake->mControl, &at);
        ControlSetPosition(&snake->mControl, &at);
    }
    if (snake->mBody.mMotion->mLayers[0].mFlags & 4 || snake->mPad->mPressed & 0x40) {
        SnakeStands(snake);
    }
}

/* xa70_: 1: to the right one, 0: to the left. */
static void SnakeToNextLocker(SnakeActor* snake, s32 time) {
    Locker* locker = sLocker;
    Locker* next = sNextLocker;
    Vec4 from;
    Vec4 at;

    SnakeOwnSet(0x302);
    SnakeSharedSet(0x0020004040000080LL);
    if (!(locker->mOptions & kLockerIsCubicle)) {
        snake->mBody.mObject->mFlags |= 0x3000;
    }
    if (time == 0) {
        snake->xf40_ = 0;
        snake->mLook.x = 0;
        if (snake->xa70_ == 0) {
            SnakeSetMotion(snake, 9, 0, 6);
        } else {
            SnakeSetMotion(snake, 0xA, 0, 6);
        }
        snake->mControl.mFlags &= ~2;
        snake->mControl.mFlags |= 1;
        SnakeEyesOn(snake);
    }
    TransformSet(&next->mBody.mObject->mMatrix);
    TransformPoints(&sPlaces[1], &at, 1);
    snake->mEye.y = 1580.0f + snake->mControl.mGround;
    from = snake->mControl.mPosition;
    at.y = from.y;
    if (VecDistance(&from, &at) < 128.0f || time > 900) {
        ControlSetPosition(&snake->mControl, &at);
        snake->mControl.mFlags &= ~1;
        sLocker = sNextLocker;
        sWay.mX = at.x;
        sWay.mZ = at.z;
        SnakeSetMotion(snake, 8, 0, 6);
        SnakeBeginAct(snake, SnakeInLocker);
    } else if (!(sLocker->mDoor.mFlags & kDoorIsShut)) {
        ControlSetPosition(&snake->mControl, &at);
        snake->mControl.mFlags &= ~1;
        sLocker = sNextLocker;
        sWay.mX = at.x;
        sWay.mZ = at.z;
        SnakeSetMotion(snake, 8, 0, 6);
        SnakeBeginAct(snake, SnakeInLocker);
    } else if (!(sNextLocker->mDoor.mFlags & kDoorIsShut)) {
        ControlSetPosition(&snake->mControl, &at);
        snake->mControl.mFlags &= ~1;
        sLocker = sNextLocker;
        sWay.mX = at.x;
        sWay.mZ = at.z;
        SnakeSetMotion(snake, 8, 0, 6);
        SnakeBeginAct(snake, SnakeIsFound);
    }
}

static s32 SnakeCanUseLocker(SnakeActor* snake, Message* message, s32 count, s32 yaw, s32 range, s32 flags, s32 wordsFor) {
    if (SnakeSharedHas(0xD6B2) || (SnakeSharedHas(0x2000) && !SnakeOwnHas(0x10000000000000LL)) || SnakeWeaponFlags(snake) & 0x60 ||
        SnakeItemFlags(snake) & 0x2C) {
        return -1;
    }
    if (SnakeOwnHas(0x21000)) {
        return -1;
    }
    if (snake->mHeld != NULL) {
        return -1;
    }
    if (!(flags & kLockerStates)) {
        return -1;
    }
    if (flags & kLockerDoorFell) {
        return -1;
    }
    if (wordsFor != 0) {
        return -1;
    }
    if (flags & kLockerIsOpen && (LockerDoorIsBlocked(sLocker) || LockerIsRefused(sLocker))) {
        return -1;
    }
    if (AngleBetween(snake->mControl.mRotation.y, yaw) > range || AngleBetween(snake->mControl.mTurn.y, yaw) > range) {
        return -1;
    }
    if (SnakeSharedHas(0x40) && flags & kLockerIsShut && !(snake->mPad->mPressed & 0x10)) {
        return -1;
    }
    return 1;
}

/* Words: 5, the locker, ?, the way he has to look, how far he may be off. */
static s32 SnakeUsesLocker(SnakeActor* snake, Message* message, s32 count) {
    Vec4 at;
    s32 yaw, range;
    s32 flags, wordsFor;
    s32 isBackwards = 0;

    sLocker = LockerFind(message->mWords[1]);
    flags = sLocker->mFlags;
    wordsFor = sLocker->mWordsFor;
    yaw = message->mWords[3];
    sWay.mYaw = yaw;
    range = message->mWords[4];
    sWay.mRange = range;
    if (SnakeSharedHas(0x40)) {
        yaw += 0x800;
    }
    if (SnakeCanUseLocker(snake, message, count, yaw, range, flags, wordsFor) <= 0) {
        return -1;
    }
    if (lbl_805809AC != 0) {
        return 1;
    }
    TransformSet(&sLocker->mBody.mObject->mMatrix);
    if (SnakeSharedHas(0x40)) {
        if (flags & kLockerIsOpen) {
            TransformPoints(&sPlaces[1], &at, 1);
            sWay.mX = at.x;
            sWay.mZ = at.z;
            SnakeBeginAct(snake, SnakeGetsIn);
            LockerOrder(sLocker, 1, snake->mControl.mName, 1, 3, 0);
            snake->mControl.mRotation.y = yaw;
            snake->mControl.mTurn.y = yaw;
            goto begin;
        }
        if (!(flags & kLockerIsShut)) {
            goto begin;
        }
        SnakeLeanReset(snake);
        isBackwards = 1;
    }
    TransformPoints(&sPlaces[0], &at, 1);
    sWay.mX = at.x;
    sWay.mZ = at.z;
    if (flags & kLockerIsShut) {
        if (flags & kLockerIsLocked) {
            Vec4 by;

            by.x = 0.0f;
            by.y = 0.0f;
            by.z = -20.0f;
            TransformDirections(&by, &by, 0);       /* 0: nothing is turned */
            sWay.mX += by.x;
            sWay.mZ += by.z;
            SnakeBeginAct(snake, SnakeTriesDoor);
            if (isBackwards) {
                TransformPoints(&sPlaces[3], &at, 1);
                sWay.mX = at.x;
                sWay.mZ = at.z;
                snake->xa70_ = 1;
                LockerOrder(sLocker, 8, snake->mControl.mName, 0, 0xE, 0);
            } else {
                snake->xa70_ = 0;
                LockerOrder(sLocker, 8, snake->mControl.mName, 0, 6, 0);
            }
        } else {
            SnakeBeginAct(snake, SnakeOpens);
            if (isBackwards) {
                LockerOrder(sLocker, 0, snake->mControl.mName, 0, 0xD, 0);
                TransformPoints(&sPlaces[2], &at, 1);
                sWay.mX = at.x;
                sWay.mZ = at.z;
                snake->xa70_ = 1;
            } else {
                LockerOrder(sLocker, 0, snake->mControl.mName, 0, 0, 0);
                snake->xa70_ = 0;
            }
        }
    } else {
        SnakeBeginAct(snake, SnakeCloses);
        LockerOrder(sLocker, 1, snake->mControl.mName, 0, 1, 0);
    }
    snake->mControl.mRotation.y = yaw;
    snake->mControl.mTurn.y = yaw;
begin:
    SnakeLetGo(snake);
    if (gState->x15c4_ == 0) {
        SnakeSetUnhurt(snake, 0);
    }
    SnakeBeginUpperAct(snake, NULL);
    fn_7F29E160();
    SnakeOwnSet(0x300);
    SnakeSharedSet(0x2000);
    SnakeSetMotionFile(snake, sSnakeMotions);
    return 1;
}

static void SnakeStuffsBody(SnakeActor* snake, s32 time) {
    Locker* locker;

    SnakeOwnSet(0x5A00322);
    SnakeSharedSet(0x6000000);
    HudFlagsSet(3);
    locker = sBodyLocker;
    if (time == 0) {
        f32 at[4];

        TransformSet(&locker->mBody.mObject->mMatrix);
        if (sBodyMotion == 0xB) {
            *(Vec4*)at = sBodyPlaces[0];
        } else {
            *(Vec4*)at = sBodyPlaces[1];
        }
        TransformPoints((Vec4*)at, (Vec4*)at, 1);
        at[1] = 200.0f + locker->mPosition.y + snake->mBody.mHeight;
        fn_7F297054(snake, &snake->mControl, (Vec4*)at);
        ControlSetPosition(&snake->mControl, (Vec4*)at);
        SnakeSetMotionFile(snake, sSnakeMotions);
        SnakeSetMotion(snake, sBodyMotion, 0, 6);
        snake->mControl.mTurn.y = snake->mControl.mRotation.y = locker->mYaw;
        SnakeEyesOff(snake);
        SnakeSharedSet(0x2000);
        snake->mControl.mFlags |= 0x102;
        sLockers->mPhase = 0;
        sLockers->mWho = snake->mControl.mName;
        sLockers->mWhat = 5;
        LockerReport(locker, 3, 0);
    }
    snake->mControl.mStep.y = 0.0f;
    if (snake->mBody.mMotion->mLayers[0].mFlags & 4) {
        fn_7F290F68(snake);
        snake->mControl.mFlags &= ~0x102;
        HudFlagsClear(3);
        SnakeSharedClear(0x2000);
        SnakeEndUnhurt(snake);
        locker->mFlags &= ~kLockerIsUsed;
        sLockers->mPhase = 1;
        sLockers->mWho = snake->mControl.mName;
        sLockers->mWhat = 5;
        LockerReport(locker, 3, 0);
        SnakeBeginAct(snake, lbl_7F485D9C[0]);
        SnakeOwnSet(0x100000);
    }
}

/* The open one that he stands before. */
static Locker* LockerForBody(Vec4* at, Angles* angles, Control* but) {
    Vec4 before = {0.0f, 0.0f, 150.0f, 0.0f};
    Vec4 place;
    Angles turn;
    s32 i;
    Locker* self = NULL;
    s32 yaw;

    for (i = 0; i < sLockers->mCount; i++) {
        self = &sLockers->mLockers[i];
        if (self->mFlags & kLockerDoorFell) {
            continue;
        }
        if (!(self->mFlags & kLockerIsOpen)) {
            continue;
        }
        if (AbsF(at->y - self->mPosition.y) > 2000.0f) {
            continue;
        }
        turn.x = 0;
        turn.y = self->mYaw;
        turn.z = 0;
        TransformMake(&self->mPosition, &turn);
        TransformPoints(&before, &place, 1);
        if (AbsF(at->x - place.x) > 100.0f) {
            continue;
        }
        if (AbsF(at->z - place.z) > 100.0f) {
            continue;
        }
        yaw = YawTo(&self->mPosition, at);
        if (AngleBetween(angles->y, self->mYaw) > 0x400) {
            continue;
        }
        if (AngleBetween(yaw, self->mYaw) > 0x100) {
            continue;
        }
        if (!LockerDoorIsBlockedBut(self, but)) {
            break;
        }
    }
    if (i == sLockers->mCount) {
        return NULL;
    }
    return self;
}

static s32 SnakeHidesBody(SnakeActor* snake) {
    TargetTouch* held;
    Locker* locker;

    if (SnakeSharedHas(0xA200) || !SnakeSharedHas(0x20000)) {
        return 0;
    }
    held = (TargetTouch*)snake->mHeld;
    if (held == NULL || snake->x87c_ & 1) {
        return 0;
    }
    if (((Control*)held->x0_)->mMode & 0x10) {
        return 0;
    }
    locker = LockerForBody(&snake->mControl.mPosition, &snake->mControl.mRotation, (Control*)held->x0_);
    if (locker == NULL) {
        return 0;
    }
    sBodyLocker = locker;
    locker->mFlags |= kLockerHasBody;
    locker->mHidden = (TargetTouch*)snake->mHeld;
    locker->mHidden->xc_ |= kBodyIsHidden;
    SnakeLetGo(snake);
    locker->mHidden->xc_ &= ~1;
    SnakeSetUnhurt(snake, 0);
    if (locker->mHidden->xc_ & 0x10) {
        sBodyMotion = 0xB;
        sBodyDoorMotion = 8;
    } else if (locker->mHidden->xc_ & 4) {
        sBodyMotion = 0xC;
        sBodyDoorMotion = 9;
    } else {
        sBodyMotion = 0xD;
        sBodyDoorMotion = 0xA;
    }
    locker = sLocker;
    sLocker = sBodyLocker;
    LockerOrder(sBodyLocker, 3, snake->mControl.mName, 0, sBodyDoorMotion, 0);
    sLocker = locker;
    SnakeBeginUpperAct(snake, NULL);
    SnakeBeginAct(snake, SnakeStuffsBody);
    return 1;
}

s32 LockerMotionsCommand(void) {
    sMotions = ScriptNumber('m', 0);
    return 1;
}

static void LockersFrame(void* self) {
    LockersUpdate();
}

static void LockersFree(void* self) {
    LockersEnd();
}

static s32 LockersInit(Lockers* self) {
    s32 size;

    sLockers->mLockers = NULL;
    sLockers->mCount = 0;
    if (ScriptFind('n') == NULL) {
        return -1;
    }
    sLockers->mMost = ScriptNextNumber();
    size = sLockers->mMost * sizeof(Locker);
    sLockers->mLockers = GV_AllocMemory(size);
    if (sLockers->mLockers == NULL) {
        return -1;
    }
    MemClear(sLockers->mLockers, size);
    self->mArgs.mValues = &self->mPhase;
    return 0;
}

void* NewLockers(s32 name, s32 map) {
    Lockers* self;

    self = sLockers = ActorNew(8, 0x2000, sizeof(Lockers), 0);
    if (self != NULL) {
        ActorSetFuncs(self, LockersFrame, LockersFree);
        if (LockersInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    SnakeOrderAdd(&self->mChance, 5, SnakeUsesLocker, NULL);
    SnakeTriggerAdd(&self->mBodyChance, SnakeHidesBody);
    sPairCount = 0;
    return self;
}

s32 LockerStateCommand(void) {
    Locker* self = LockerFind(ScriptNumber('n', 0));

    if (self != NULL) {
        return self->mFlags;
    }
    return -1;
}

s32 LockerSnakeCommand(void) {
    sSnakeMotions = ScriptNumber('m', 0);
    return 1;
}

/* Not an actor of its own. */
void* NewLocker(s32 name, s32 map) {
    return LockerNew(name, map);
}
