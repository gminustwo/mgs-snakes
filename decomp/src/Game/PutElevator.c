#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/AimTarget.h"
#include "Game/Body.h"
#include "Game/BoxWatch.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/ElevatorFence.h"
#include "Game/ElevatorShades.h"
#include "Game/FortElevatorButton.h"
#include "Game/FortPutMotion.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/PutElevator.h"
#include "Game/PutTools.h"
#include "Game/SoundPlace.h"
#include "Game/Walls.h"
#include "Game/ZoneDoor.h"

/* An open elevator between two maps ("fort elevator" in its neighbors' messages): a platform with walls on three sides that carries Snake
   and whatever stands on it. A stage shows one of its ends. It starts when Snake is in it and nobody else, when a button is pressed, or
   when the script says so. "Put" is the game's own word: its messages call the constructor NewPutElevator. */

enum { kSides = 3, kThingsMost = 10 };

enum {                              /* PutElevator.mFlags */
    kAtTop = 2,                     /* the stage has the upper end */
    kGoesUp = 0x10,
    kGoesDown = 0x20,
    kThingsStand = 0x40,            /* the things on it don't move by themselves */
    kDoorOpens = 0x80,
    kDoorShuts = 0x100,
    kDoorIsDone = 0x200,            /* the last step of either */
    kHoldsSnake = 0x400,
    kIsArriving = 0x800,            /* that sound was heard */
    kIsLocked = 0x1000,             /* option 'v'; nothing here looks at it */
    kSnakeIsNear = 0x2000           /* within its sides, however high; the same */
};

enum {                              /* what the button is told: where it goes, or how it looks */
    kButtonUp = 0, kButtonDown = 1, kButtonBlue = 2
};

enum { kOpen = 0, kShut = 1 };      /* the door's motions */

enum {
    kSoundArrives = 0x2AC, kSoundRides = 0x2B0, kSoundStarts = 0x2B1, kSoundSlows = 0x2B2
};

#define kDoorName 0x4F0E9F
#define kButtonName 0x63F90A
#define kDoorWidth 1500.0f
#define kDoorStep 25
#define kWallHeight 1800.0f

/* Something that rides on it. */
typedef struct ElevatorThing {
    Control mControl;               /* 0x000 */
    BoxWatch mWatch;                /* 0x0E0 */
    u8 x188_[8];
    Body mBody;                     /* 0x190 */
    Vec4 mOffset;                   /* 0x1BC  its place on the platform */
    Vec4 mStep;                     /* 0x1CC  its motion's */
    Angles mTurn;                   /* 0x1DC */
    u8 x1e4_[0xC];
} ElevatorThing;
CHECK_SIZEOF(ElevatorThing, 0x1F0);

typedef struct PutElevator {
    Actor mActor;                   /* 0x00 */
    Vec4 mTop;                      /* 0x30 */
    Vec4 mBottom;                   /* 0x40 */
    f32 mSpeed;                     /* 0x50  up */
    Object* mObject;                /* 0x54 */
    Vec4 mHalf;                     /* 0x58  half its size */
    Vec4 mCenter;                   /* 0x68  in the model */
    ElevatorThing* mThings;         /* 0x78 */
    s32 mThingCount;                /* 0x7C */
    s32 mLeaveScript;               /* 0x80  or 0 */
    s32 mArriveScript;              /* 0x84 */
    s32 mBoxes[2];                  /* 0x88  the map's boxes: that of the platform, and where nobody else may be */
    MovingWall* mWalls[kSides];     /* 0x90 */
    MovingWall* mDoorLeft;          /* 0x9C */
    MovingWall* mDoorRight;         /* 0xA0 */
    MovingFloor* mFloor;            /* 0xA4 */
    u8 xa8_[8];
    ZoneDoor mZoneDoor;             /* 0xB0 */
    s32 mTimer;                     /* 0xE0  4 when it starts; only counted down */
    s32 mWait;                      /* 0xE4  frames between its stop and the door */
    s32 mFlags;                     /* 0xE8 */
    s32 mName;                      /* 0xEC  the messages' */
} PutElevator;
CHECK_SIZEOF(PutElevator, 0xF0);
CHECK_OFFSETOF(PutElevator, mZoneDoor, 0xB0);

static PutElevator* sElevator;      /* 80581638 */

/* Where things are at one end. */
typedef struct ElevatorEnd {
    Vec4 mDoor;                     /* 0x00 */
    Vec4 mButtonOn, mButtonOff;     /* 0x10 */
    Vec4 mWay;                      /* 0x30  for the guards: between two zones */
} ElevatorEnd;

static ElevatorEnd sBottom = {
    {1025.0f, 0.0f, -27050.0f, 1.0f}, {3264.0f, 1263.0f, -26530.0f, 1.0f}, {3564.0f, 1263.0f, -26530.0f, 1.0f}, {3864.0f, 1263.0f, -26530.0f, 1.0f}
};
static ElevatorEnd sTop = {
    {0.0f, -1050.0f, 0.0f, 1.0f}, {1747.0f, 541.0f, -9930.0f, 1.0f}, {1747.0f, 441.0f, -9930.0f, 1.0f}, {0.0f, 5000.0f, -10000.0f, 1.0f}
};
static Angles sTurned = {0, 0x800, 0, 0};       /* the other half of the door */

s32 fn_7F3445C0(void) {
    return sElevator != NULL ? sElevator->mFlags & kHoldsSnake : 0;
}

static void PutElevatorCorners(PutElevator* self, s32 (*corners)[4]) {
    s32 i = 4;
    Vec4 at;

    while (--i >= 0) {
        at.x = i & 2 ? 200.0f + (self->mCenter.x + self->mHalf.x) : self->mCenter.x - self->mHalf.x - 200.0f;
        at.y = self->mCenter.y + self->mHalf.y - 1010.0f;
        if (i == 1 || i == 2) {
            at.z = 200.0f + (self->mCenter.z + self->mHalf.z);
        } else {
            at.z = self->mCenter.z - self->mHalf.z - 200.0f;
        }
        at.w = 1.0f;
        MatrixApply(&self->mObject->mMatrix, &at, &at);
        Vec4ToInts(corners[i], (f32*)&at);
    }
}

static void PutElevatorFindSnake(PutElevator* self) {
    Vec4 at;

    MatrixApply(&self->mObject->mMatrix, &self->mCenter, &at);
    if (at.x + self->mHalf.x > gSnakeControl->mPosition.x && at.x - self->mHalf.x < gSnakeControl->mPosition.x &&
        at.z + self->mHalf.z > gSnakeControl->mPosition.z && at.z - self->mHalf.z < gSnakeControl->mPosition.z) {
        self->mFlags |= kSnakeIsNear;
    } else {
        self->mFlags &= ~kSnakeIsNear;
    }
}

static s32 PutElevatorLookForSnake(PutElevator* self) {
    if (self->mBoxes[0] != 0) {
        if (ControlInBoxes(gSnakeControl, (u32*)&self->mBoxes[0], 1, 0)) {
            self->mFlags |= kHoldsSnake;
        } else {
            self->mFlags &= ~kHoldsSnake;
        }
    }
    return 0;
}

static s32 PutElevatorIsFree(PutElevator* self) {
    AimTarget* target;

    if (gState->x13e_ == 1) {
        return 0;
    }
    for (target = AimTargetFirst(); target != NULL; target = target->mNext) {
        if (target->mFlags & 2 || target->mFlags & 0x10) {
            if (ControlInBoxes(target->mControl, (u32*)&self->mBoxes[1], 1, 0)) {
                return 0;
            }
        }
    }
    return 1;
}

/* Halfway between the platform and the camera. */
static void PutElevatorSound(PutElevator* self, s32 sound) {
    Vec4 at;
    Vec4 other;
    Vec4* eye;

    Vec4FromInts(&at, self->mFloor->mPoints[0]);
    Vec4FromInts(&other, self->mFloor->mPoints[2]);
    PSVEC4Add(&at, &other, &at);
    PSVEC4Scale(&at, &at, 0.5f);
    eye = &ViewGet(0)->mEye;
    PSVEC4Add(&at, eye, &at);
    PSVEC4Scale(&at, &at, 0.5f);
    SoundPlayAt(sound, &at, 0);
}

static void PutElevatorButtonBlue(PutElevator* self) {
    Message message;
    s32 word = kButtonBlue;

    if (!(self->mFlags & kAtTop)) {
        message.mWords = &word;
        message.mWordCount = 1;
        message.mTo = kButtonName;
        MessageSend(&message);
    }
}

static void PutElevatorButtonUp(PutElevator* self) {
    Message message;
    s32 word = kButtonUp;

    if (!(self->mFlags & kAtTop)) {
        message.mWords = &word;
        message.mWordCount = 1;
        message.mTo = kButtonName;
        MessageSend(&message);
    }
}

static void PutElevatorButtonDown(PutElevator* self) {
    Message message;
    s32 word = kButtonDown;

    if (!(self->mFlags & kAtTop)) {
        message.mWords = &word;
        message.mWordCount = 1;
        message.mTo = kButtonName;
        MessageSend(&message);
    }
}

static void PutElevatorOpen(PutElevator* self) {
    Message message;
    s32 words[3] = {0, kOpen, 0};        /* for the fence, which has no motions, the first word counts (a guess) */

    if (!(self->mFlags & kAtTop)) {
        words[0] = 3;               /* plays a motion */
    }
    message.mWords = words;
    message.mWordCount = 3;
    message.mTo = kDoorName;
    MessageSend(&message);
    self->mFlags |= kDoorOpens;
}

static void PutElevatorShut(PutElevator* self) {
    Message message;
    s32 words[3] = {1, kShut, 0};

    if (self->mLeaveScript != 0) {
        ScriptCall(self->mLeaveScript, NULL);
    }
    if (!(self->mFlags & kAtTop)) {
        if (sElevator->mObject->mMatrix.mRow[3].y == sElevator->mBottom.y) {
            PutElevatorButtonUp(self);
        } else {
            PutElevatorButtonDown(self);
        }
    }
    if (!(self->mFlags & kAtTop)) {
        words[0] = 3;               /* plays a motion */
    }
    self->mZoneDoor.mFlags &= ~4;
    self->mZoneDoor.mFlags |= 1;
    message.mWords = words;
    message.mWordCount = 3;
    message.mTo = kDoorName;
    MessageSend(&message);
    self->mFlags |= kDoorShuts;
}

/* 32768 is half a turn here. */
static void PutElevatorPlace(Matrix* to, Vec4* place, Angles* angles) {
    MatrixTurnY(&kIdentity, to, 3.1415927f * angles->y / 32768.0f);
    MatrixTurnX(to, to, 3.1415927f * angles->x / 32768.0f);
    MatrixTurnZ(to, to, 3.1415927f * angles->z / 32768.0f);
    *(Vec*)&to->mRow[3] = *(Vec*)place;
}

static void PutElevatorLeaveBottom(PutElevator* self) {
    if (!(self->mFlags & kAtTop) && self->mObject->mMatrix.mRow[3].y == self->mBottom.y) {
        PutElevatorShut(self);
    } else if (self->mObject->mMatrix.mRow[3].y == self->mBottom.y) {
        sElevator->mFlags |= kGoesUp;
        sElevator->mFlags &= ~kGoesDown;
        PutElevatorButtonUp(self);
    }
}

static void PutElevatorLeaveTop(PutElevator* self) {
    if (self->mFlags & kAtTop && self->mObject->mMatrix.mRow[3].y == self->mTop.y) {
        PutElevatorShut(self);
    } else if (self->mObject->mMatrix.mRow[3].y == self->mTop.y) {
        sElevator->mFlags |= kGoesDown;
        sElevator->mFlags &= ~kGoesUp;
        PutElevatorButtonDown(self);
    }
}

static void PutElevatorStop(PutElevator* self) {
    self->mSpeed = 0.0f;
    self->mFlags &= kSnakeIsNear | kIsLocked | kAtTop | 1;
    self->mWait = 10;
    if (self->mArriveScript != 0) {
        ScriptCall(self->mArriveScript, NULL);
    }
}

static void PutElevatorMove(PutElevator* self) {
    self->mObject->mMatrix.mRow[3].y += self->mSpeed;
    if (gState->x108_ % 14 == 0) {
        PutElevatorSound(self, kSoundRides);
    }
}

/* Its walls and its floor go with it. */
static void PutElevatorMoveWalls(PutElevator* self, f32 by) {
    s32 corners[4][4];
    Ints4 step;
    s32 i;

    step = (Ints4){0, (s32)by, 0, 0};
    i = kSides;
    while (--i >= 0) {
        fn_7F10C154(self->mWalls[i], (s32*)&step);
    }
    PutElevatorCorners(self, corners);
    fn_7F10CA3C(self->mFloor, corners[0], corners[1], corners[2], corners[3]);
}

static void PutElevatorMoveDoor(PutElevator* self) {
    ElevatorEnd* end;

    if (self->mFlags & kDoorOpens) {
        if (self->mFlags & kDoorIsDone) {
            self->mZoneDoor.mFlags |= 4;
            self->mZoneDoor.mFlags &= ~1;
            self->mFlags &= ~(kDoorIsDone | kDoorOpens);
            end = self->mFlags & kAtTop ? &sTop : &sBottom;
            self->mDoorLeft->mFrom[0] = self->mDoorLeft->mTo[0] = (s32)(end->mDoor.x - kDoorWidth);
            self->mDoorRight->mTo[0] = self->mDoorRight->mFrom[0] = (s32)(kDoorWidth + end->mDoor.x);
        } else {
            self->mDoorLeft->mTo[0] -= kDoorStep;
            self->mDoorRight->mFrom[0] += kDoorStep;
        }
        fn_7F10BB20(self->mDoorLeft, self->mDoorLeft->mFrom, self->mDoorLeft->mTo);
        fn_7F10BB20(self->mDoorRight, self->mDoorRight->mFrom, self->mDoorRight->mTo);
    } else if (self->mFlags & kDoorShuts) {
        if (self->mFlags & kDoorIsDone) {
            self->mFlags &= ~(kDoorIsDone | kDoorShuts);
            end = self->mFlags & kAtTop ? &sTop : &sBottom;
            self->mDoorLeft->mFrom[0] = (s32)(end->mDoor.x - kDoorWidth);
            self->mDoorLeft->mTo[0] = (s32)end->mDoor.x;
            self->mDoorRight->mTo[0] = (s32)(kDoorWidth + end->mDoor.x);
            self->mDoorRight->mFrom[0] = (s32)end->mDoor.x;
        } else {
            self->mDoorLeft->mTo[0] += kDoorStep;
            self->mDoorRight->mFrom[0] -= kDoorStep;
        }
        fn_7F10BB20(self->mDoorLeft, self->mDoorLeft->mFrom, self->mDoorLeft->mTo);
        fn_7F10BB20(self->mDoorRight, self->mDoorRight->mFrom, self->mDoorRight->mTo);
    }
}

static void PutElevatorMoveThings(PutElevator* self);
static void PutElevatorReadMessages(PutElevator* self);

static void PutElevatorUpdate(PutElevator* self) {
    Object* object;
    s32 isHere;

    if (PlayHasStopped()) {
        return;
    }
    PutElevatorReadMessages(self);
    PutElevatorLookForSnake(self);
    PutElevatorFindSnake(self);
    if (self->mTimer > 0) {
        self->mTimer--;
    }
    if (self->mWait > 0 && --self->mWait == 0) {
        object = self->mObject;
        PutElevatorSound(self, kSoundArrives);
        isHere = self->mFlags & kAtTop ? object->mMatrix.mRow[3].y == self->mTop.y : object->mMatrix.mRow[3].y == self->mBottom.y;
        if (isHere) {
            PutElevatorOpen(self);
        } else {
            PutElevatorButtonBlue(self);
        }
    }
    if (!(self->mFlags & (kDoorShuts | kDoorOpens | kGoesDown | kGoesUp)) && self->mFlags & kHoldsSnake && PutElevatorIsFree(self)) {
        if (self->mFlags & kAtTop) {
            PutElevatorLeaveTop(self);
        } else {
            PutElevatorLeaveBottom(self);
        }
    }
    if (self->mFlags & kGoesDown) {
        if (self->mObject->mMatrix.mRow[3].y > 180.0f + self->mBottom.y) {
            self->mSpeed -= 1.0f;
        } else {
            self->mSpeed += 0.33f;
        }
        self->mSpeed = self->mSpeed < -22.0f ? -22.0f : self->mSpeed > -1.0f ? -1.0f : self->mSpeed;
        PutElevatorMove(self);
        if (self->mObject->mMatrix.mRow[3].y < 200.0f + self->mBottom.y && !(self->mFlags & kIsArriving)) {
            PutElevatorSound(self, kSoundSlows);
            self->mFlags |= kIsArriving;
        }
        if (self->mObject->mMatrix.mRow[3].y < self->mBottom.y) {
            self->mObject->mMatrix.mRow[3].y = self->mBottom.y;
            PutElevatorStop(self);
        }
        PutElevatorMoveWalls(self, self->mSpeed);
    } else if (self->mFlags & kGoesUp) {
        if (self->mObject->mMatrix.mRow[3].y < self->mTop.y - 500.0f) {
            self->mSpeed += 1.0f;
        } else {
            self->mSpeed -= 1.0f;
        }
        self->mSpeed = self->mSpeed > 22.0f ? 22.0f : self->mSpeed < 1.0f ? 1.0f : self->mSpeed;
        PutElevatorMove(self);
        if (self->mObject->mMatrix.mRow[3].y > self->mTop.y - 300.0f && !(self->mFlags & kIsArriving)) {
            PutElevatorSound(self, kSoundSlows);
            self->mFlags |= kIsArriving;
        }
        if (self->mObject->mMatrix.mRow[3].y > self->mTop.y) {
            self->mObject->mMatrix.mRow[3].y = self->mTop.y;
            PutElevatorStop(self);
        }
        PutElevatorMoveWalls(self, self->mSpeed);
    } else {
        PutElevatorMoveDoor(self);
    }
    if (self->mFlags & (kGoesDown | kGoesUp) || !(self->mFlags & kThingsStand)) {
        PutElevatorMoveThings(self);
    }
}

static void PutElevatorMoveThings(PutElevator* self) {
    Vec4 at;
    s32 i;
    Matrix* matrix = &self->mObject->mMatrix;
    ElevatorThing* thing = self->mThings;

    i = self->mThingCount;
    while (--i >= 0) {
        if (!(self->mFlags & kThingsStand)) {
            fn_7F04291C(&thing->mBody);
        }
        PSVEC4Add(&thing->mOffset, &thing->mStep, &thing->mOffset);
        at = thing->mOffset;
        if (!(self->mFlags & kThingsStand)) {
            at.y += thing->mBody.mMotion->mHeight;
        }
        at.w = 0.0f;
        TransformSet(matrix);
        TransformMove(&at);
        TransformTurn(&thing->mTurn);
        fn_7F0429C4(&thing->mBody);
        thing++;
    }
}

static void PutElevatorReadMessages(PutElevator* self) {
    Message* message;
    s32 i;
    s32 isHere;

    for (i = MessagesFor(self->mName, &message); i > 0; i--, message++) {
        switch (message->mWords[0]) {
        case 0:
            PutElevatorSound(self, kSoundStarts);
            sElevator->mTimer = 4;
            self->mFlags &= ~kIsArriving;
            self->mFlags |= kGoesDown;
            self->mFlags &= ~kGoesUp;
            break;
        case 1:
            PutElevatorSound(self, kSoundStarts);
            sElevator->mTimer = 4;
            self->mFlags &= ~kIsArriving;
            self->mFlags |= kGoesUp;
            self->mFlags &= ~kGoesDown;
            break;
        case 2:
            self->mFlags |= kThingsStand;
            break;
        case 3:
            self->mFlags &= ~kThingsStand;
            break;
        case 4:
            PutElevatorLeaveTop(self);
            break;
        case 5:
            PutElevatorLeaveBottom(self);
            break;
        case 6:
            isHere = self->mFlags & kAtTop ? self->mObject->mMatrix.mRow[3].y == self->mTop.y
                                           : self->mObject->mMatrix.mRow[3].y == self->mBottom.y;
            if (isHere) {
                PutElevatorShut(self);
            } else if (self->mObject->mMatrix.mRow[3].y == self->mTop.y) {
                self->mFlags &= ~kIsArriving;
                sElevator->mFlags |= kGoesDown;
                sElevator->mFlags &= ~kGoesUp;
                PutElevatorButtonDown(self);
            } else {
                self->mFlags &= ~kIsArriving;
                sElevator->mFlags |= kGoesUp;
                sElevator->mFlags &= ~kGoesDown;
                PutElevatorButtonUp(self);
            }
            break;
        case 7:
            self->mZoneDoor.mFlags |= 4;
            self->mZoneDoor.mFlags &= ~1;
            break;
        case 8:
            self->mFlags |= kIsLocked;
            break;
        case 9:
            self->mFlags &= ~kIsLocked;
            break;
        case 10:
            PutElevatorShut(self);
            break;
        case 11:
            self->mObject->mFlags &= ~(kObjectNotIn | kObjectNotIn << 1);
            break;
        case 12:
            self->mObject->mFlags |= kObjectNotIn | kObjectNotIn << 1;
            break;
        }
    }
}

static void PutElevatorEnd(PutElevator* self) {
    s32 i;

    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
    if (self->mThings != NULL) {
        i = self->mThingCount;
        while (--i >= 0) {
            fn_7F023E10(&self->mThings[i].mControl);
            fn_7F042AAC(&self->mThings[i].mBody);
        }
        GV_FreeMemory(self->mThings);
    }
    i = kSides + 2;                 /* and the door */
    while (--i >= 0) {
        if (self->mWalls[i] != NULL) {
            fn_7F10C3F0(self->mWalls[i]);
        }
    }
    if (self->mFloor != NULL) {
        fn_7F10D51C(self->mFloor);
    }
    ZoneDoorRemove(&self->mZoneDoor);
    sElevator = NULL;
}

/* 0: they are made. Nothing else ever comes back. */
static s32 PutElevatorInitWalls(PutElevator* self, Object* object, s32 map) {
    s32 ends[4][4];
    Vec4 high;
    Vec4 low;
    Vec4 at;
    s32 i;
    s32 grounds;
    ElevatorEnd* end;

    high = (Vec4){object->mModel->mMax.x, object->mModel->mMax.y, object->mModel->mMax.z, 0.0f};
    low = (Vec4){object->mModel->mMin.x, object->mModel->mMin.y, object->mModel->mMin.z, 0.0f};
    PSVEC4Subtract(&high, &low, &self->mHalf);
    PSVEC4Scale(&self->mHalf, &self->mHalf, 0.5f);
    self->mHalf.w = 0.0f;
    PSVEC4Add(&high, &low, &self->mCenter);
    PSVEC4Scale(&self->mCenter, &self->mCenter, 0.5f);
    self->mCenter.x += object->mModel->mCenter.x;
    self->mCenter.y += object->mModel->mCenter.y;
    self->mCenter.z += object->mModel->mCenter.z;
    self->mCenter.w = 1.0f;
    grounds = MapsGrounds(map);
    i = kSides;
    while (--i >= 0) {
        at.x = self->mCenter.x + (i != 0 ? -self->mHalf.x : self->mHalf.x);
        at.y = self->mCenter.y + self->mHalf.y;
        at.z = self->mCenter.z + (i > 1 ? -self->mHalf.z : self->mHalf.z);
        at.w = 1.0f;
        MatrixApply(&object->mMatrix, &at, &at);
        at.w = kWallHeight;
        Vec4ToInts(ends[0], (f32*)&at);
        at.x = self->mCenter.x + (i & 1 ? -self->mHalf.x : self->mHalf.x);
        at.y = self->mCenter.y + self->mHalf.y;
        at.z = self->mCenter.z - self->mHalf.z;
        at.w = 1.0f;
        MatrixApply(&object->mMatrix, &at, &at);
        at.w = kWallHeight;
        Vec4ToInts(ends[1], (f32*)&at);
        self->mWalls[i] = fn_7F10C1C8(grounds, ends[0], ends[1], 0x231C0);
        self->mWalls[i]->mFlags &= ~0x800;
    }
    PutElevatorCorners(self, ends);
    self->mFloor = fn_7F10D22C(grounds, ends[0], ends[1], ends[2], ends[3], 4, 0x3D00);

    end = self->mFlags & kAtTop ? &sTop : &sBottom;
    at = end->mDoor;
    at.w = kWallHeight;
    Vec4ToInts(ends[0], (f32*)&at);
    Vec4ToInts(ends[1], (f32*)&at);
    ends[1][0] -= 1500;
    self->mDoorLeft = fn_7F10C1C8(grounds, ends[0], ends[1], 0x1200);
    ends[0][0] *= -1;
    ends[1][0] *= -1;
    self->mDoorRight = fn_7F10C1C8(grounds, ends[0], ends[1], 0x1200);
    if (self->mFlags & kAtTop) {
        self->mDoorLeft->mFlags |= 0x30000008;
        self->mDoorRight->mFlags |= 0x30000008;
    } else {
        self->mDoorLeft->mFlags |= 0x42000000;
        self->mDoorRight->mFlags |= 0x42000000;
        self->mDoorLeft->mFlags &= ~0x800;
        self->mDoorRight->mFlags &= ~0x800;
    }
    return 0;
}

static void PutElevatorInitZoneDoor(PutElevator* self) {
    s32 places[2];
    MapZone* zone1;
    MapZone* zone2;
    Vec4* way;

    way = self->mFlags & kAtTop ? &sTop.mWay : &sBottom.mWay;
    PlacesBeside(way, 0x400, 250, places);
    zone1 = PlaceZoneAt(places[0]);
    zone2 = PlaceZoneAt(places[1]);
    if (zone1 != NULL) {
        zone1->mFlags |= 0x10;
    }
    if (zone2 != NULL) {
        zone2->mFlags |= 0x10;
    }
    ZoneDoorSet(&self->mZoneDoor, places[0], places[1], way, 0x400, 0x1001, 0);
    ZoneDoorAdd(&self->mZoneDoor);
}

/* A button was pressed, or the door has done what it was told (a guess). 0: it is open, 1: it is shut. */
static void PutElevatorDoorDone(s32 number) {
    sElevator->mFlags &= ~(kGoesDown | kGoesUp);
    if (sElevator->mFlags & (kDoorShuts | kDoorOpens)) {
        sElevator->mFlags |= kDoorIsDone;
    }
    switch (number) {
    case 0:
        PutElevatorButtonBlue(sElevator);
        break;
    case 1:
        PutElevatorSound(sElevator, kSoundStarts);
        sElevator->mTimer = 4;
        sElevator->mFlags &= ~kIsArriving;
        if (sElevator->mObject->mMatrix.mRow[3].y == sElevator->mBottom.y) {
            sElevator->mFlags |= kGoesUp;
        } else {
            sElevator->mFlags |= kGoesDown;
        }
        break;
    }
}

/* place: its own, unless way says that it is on its way (0: it stands, above 0: it goes up). The last seven are the things on it. */
static s32 PutElevatorInit(PutElevator* self, s32 name, s32 map, s32 flags, s32* scripts, s32* boxes, s32 model, Vec4* top, Vec4* bottom,
                           Vec4* place, Angles* angles, s32 way, s32* names, s32* models, s32* motions, Vec4* offsets, Angles* turns,
                           s32* controls, s32 count) {
    Model* file;
    ElevatorThing* thing;
    Body* body;
    ElevatorEnd* end;
    s32 k;
    s32 i, number, isAtTop;

    self->mName = name;
    self->mFlags = flags;
    file = ResourceGet(ResourceId(model, 'k'));
    if (file == NULL) {
        return Complain("No Elevator Model<%d> : NewPutElevator\n", model);
    }
    if ((self->mObject = ObjectNew(file, 0x12, 0)) == NULL) {
        return Complain("Cannot make OBJS(maybe no memory) : NewPutElevator");
    }
    ObjectShow(self->mObject);
    angles->x <<= 4;
    angles->y <<= 4;
    angles->z <<= 4;
    self->mTop = *top;
    self->mBottom = *bottom;
    if (way == 0) {
        place = self->mFlags & 0x80 ? (self->mFlags & kAtTop ? &self->mTop : &self->mBottom)
                                    : (self->mFlags & kAtTop ? &self->mBottom : &self->mTop);
    } else if (way > 0) {
        self->mFlags |= kGoesUp;
    } else {
        self->mFlags |= kGoesDown;
    }
    PutElevatorPlace(&self->mObject->mMatrix, place, angles);
    self->mSpeed = 0.0f;
    if (PutElevatorInitWalls(self, self->mObject, map) != 0) {
        return Complain("Cannot Make HZX Segment :NewPutElevator\n");
    }
    self->mThingCount = count;
    if ((self->mThings = GV_AllocMemory(count * sizeof(ElevatorThing))) == NULL) {
        return Complain("No memory for alloc work->objs : NewPutElevator\n");
    }
    i = count;
    while (--i >= 0) {
        self->mThings[i].mBody.mMotion = NULL;
        self->mThings[i].mBody.mObject = NULL;
        self->mThings[i].mBody.mShadow = NULL;
        self->mThings[i].mOffset.w = 0.0f;
    }
    i = count;
    while (--i >= 0) {
        thing = &self->mThings[i];
        body = &thing->mBody;
        fn_7F022FB4(&thing->mControl, controls[i], map, 0);
        fn_7F023E5C(&thing->mControl, body);
        fn_7F04272C(body, models[i], 0x22);
        *(Vec*)&thing->mOffset = *(Vec*)&offsets[i];
        thing->mTurn.x = turns[i].x;
        thing->mTurn.y = turns[i].y;
        thing->mTurn.z = turns[i].z;
        if (motions[i] != 0) {
            fn_7F042C2C(body, 0, motions[i], 0x20000);
            fn_7F042B6C(body, &thing->mStep);
            fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
        }
        if (names[i] != 0) {
            BodyNothing(body, names[i], 0);
            body->mObject->mFlags |= kObjectNotIn | kObjectNotIn << 1;
        }
        TransformMake(&thing->mOffset, &gNoAngles);
        fn_7F0429C4(body);
    }
    for (k = 0; k < 2; k++) {
        self->mBoxes[k] = boxes[k];
    }
    for (k = 0; k < 2; k++) {
        (&self->mLeaveScript)[k] = scripts[k];
    }
    PutElevatorInitZoneDoor(self);
    isAtTop = self->mFlags & kAtTop;
    end = isAtTop ? &sTop : &sBottom;
    if (isAtTop) {
        NewPutElevatorFence(kDoorName, map, &lbl_7F493220, &end->mDoor, &gNoAngles, flags, PutElevatorDoorDone);
        fn_7F3444BC(&self->mObject->mMatrix, &self->mTop);
    } else {
        number = ((self->mFlags >> 7) & 1) + 2;
        NewFortPutMotion(kDoorName, map, 0xA87BF8, 0, 0x9FF48A, number, &end->mDoor, &gNoAngles, kPutEnded, PutElevatorDoorDone);
        NewFortPutMotion(kDoorName, map, 0xA87BF8, 0, 0x9FF48A, number, &end->mDoor, &sTurned, kPutEnded, NULL);
        NewFortElevatorButton(kButtonName, &end->mButtonOn, &end->mButtonOff,
                              self->mFlags & 0x80 ? (self->mFlags & kAtTop ? 1 : 0) : (self->mFlags & kAtTop ? 0 : 1));
    }
    return 0;
}

static s32 PutElevatorRead(PutElevator* self, s32 name, s32 map) {
    Vec4 offsets[kThingsMost];
    Angles turns[kThingsMost];
    s32 names[kThingsMost];
    s32 models[kThingsMost];
    s32 motions[kThingsMost];
    s32 controls[kThingsMost];
    s32 numbers[4];
    Vec4 top;
    Vec4 bottom;
    Vec4 place;
    Angles angles;
    s32 scripts[2];
    s32 boxes[2];
    s32 count = 0;
    s32 i;                          /* also the option's letter */
    s32 flags, way;

    while ((i = ScriptNextOption()) != 0) {
        switch (i) {
        case 'k':
            if (count >= kThingsMost) {
                return Complain("Too many objects on the Elevator : NewPutElevator\n");
            }
            models[count] = ScriptNextNumber();
            names[count] = 0;
            motions[count] = 0;
            break;
        case 'e':
            names[count] = ScriptNextNumber();
            break;
        case 'm':
            motions[count] = ScriptNextNumber();
            break;
        case 'n':
            controls[count] = ScriptNextNumber();
            break;
        case 'r':
            ScriptShorts(ScriptMore(), (s16*)&turns[count]);
            break;
        case 'p':
            ScriptInts(ScriptMore(), numbers);
            IntsToVec4(numbers, &offsets[count++]);
            break;
        }
    }
    flags = ScriptNumber('f', 0);
    if (ScriptFind('T') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        IntsToVec4(numbers, &top);
    }
    if (ScriptFind('B') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        IntsToVec4(numbers, &bottom);
    }
    if (ScriptFind('P') != NULL) {
        ScriptInts(ScriptMore(), numbers);
        IntsToVec4(numbers, &place);
    }
    if (ScriptFind('R') != NULL) {
        ScriptShorts(ScriptMore(), (s16*)&angles);
    }
    if (ScriptFind('v') != NULL) {
        self->mFlags |= kIsLocked;              /* PutElevatorInit writes over it */
    }
    way = ScriptNumber('D', 0);
    if (ScriptFind('O') != NULL) {
        for (i = 0; i < 2; i++) {
            scripts[i] = ScriptMore() != NULL ? ScriptNextNumber() : 0;
        }
    }
    for (; i < 2; i++) {
        scripts[i] = 0;
    }
    if (ScriptFind('t') != NULL) {
        for (i = 0; i < 2; i++) {
            boxes[i] = ScriptMore() != NULL ? ScriptNextNumber() : 0;
        }
    }
    for (; i < 2; i++) {            /* never: i is 2 by now, with or without the option */
        boxes[i] = 0;
    }
    return PutElevatorInit(self, name, map, flags, scripts, boxes, ScriptNumber('M', NameHash("")), &top, &bottom, &place, &angles, way,
                           names, models, motions, offsets, turns, controls, count) < 0 ? -1 : 0;
}

void* NewPutElevator(s32 name, s32 map) {
    if (sElevator != NULL) {
        return NULL;
    }
    sElevator = ActorNew(6, 0x2000, sizeof(PutElevator), 0);
    if (sElevator != NULL) {
        ActorSetFuncs(sElevator, (ActorFunc)PutElevatorUpdate, (ActorFunc)PutElevatorEnd);
        sElevator->mActor.mFlags |= 0x80;
        sElevator->mActor.mSibling = NULL;
        sElevator->mActor.mOwner = NULL;
        sElevator->mActor.mChild = NULL;
        sElevator->mActor.mMessage = ActorDefaultMessage;
        if (PutElevatorRead(sElevator, name, map) < 0) {
            ActorEnd(sElevator);
            return NULL;
        }
    }
    return sElevator;
}
