#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/CameraWork.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/MovingWalls.h"
#include "Game/ObjectWalls.h"
#include "Game/PadVibration.h"
#include "Game/ScriptPlace.h"
#include "Game/Situation.h"
#include "Game/SnakeLook.h"
#include "Game/SnakeOrder.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/ZoneDoor.h"
#include "Sound/Voice.h"

/* An elevator: two doors that slide to one side, the wall that shuts the way while they are closed, and the panel where Snake chooses the
   floor, seen by a camera of its own. The script moves everything on with messages. */

enum { kDoors = 2 };

enum {                              /* Elevator.mState */
    kStateShut = 0,
    kStateOpens = 1,
    kStateShuts = 2,
    kStateOpen = 4,
    kStateRides = 8
};

enum {                              /* the messages */
    kCall = 0, kLeave = 1, kArrive = 2, kStandOpen = 3, kLeaveForGood = 4, kArriveQuietly = 5, kLeaveLoudly = 6
};

enum {                              /* what the lamps of its number are told */
    kLampOpen = 3, kLampShut = 5, kLampBlinks = 6
};

enum {                              /* sFlags */
    kStaysOpen = 1,
    kRides = 2,
    kArrives = 4,                   /* Snake is in it, and can't do anything (a guess) */
    kIsLoud = 8
};

typedef struct ElevatorDoor {
    Object* mObject;                /* 0x00 */
    f32 mWidth;                     /* 0x04  how far it goes */
    f32 mStep;                      /* 0x08  in a frame */
    s32 mAt;                        /* 0x0C  in steps, 0: shut */
    s32 mSteps;                     /* 0x10 */
    struct ObjectWalls* mWalls;     /* 0x14 */
} ElevatorDoor;
CHECK_SIZEOF(ElevatorDoor, 0x18);

typedef struct Elevator {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    ElevatorDoor mDoors[kDoors];    /* 0x20 */
    MovingWall* mWall;              /* 0x50  in the way while it is shut */
    s32 mName;                      /* 0x54  the messages' */
    u32 mBoxes[2];                  /* 0x58  the map's box that is its cabin; the second isn't used here */
    s32 mMap;                       /* 0x60  its bit */
    s32 mGrounds;                   /* 0x64 */
    s32 mState;                     /* 0x68 */
    s32 mTime;                      /* 0x6C */
    s32 mDelay;                     /* 0x70  frames until it comes */
    s32 mStay;                      /* 0x74  how long it stands open */
    s32 mComesScript;               /* 0x78 */
    s32 mOpenScript;                /* 0x7C */
    s32 mLeaveScript;               /* 0x80 */
    s32 mShutScript;                /* 0x84 */
    s32 mChosenScript;              /* 0x88  is told the floor */
    s32 mGuard;                     /* 0x8C  somebody else who may stand in it, 0: nobody */
    s32 mPanel;                     /* 0x90  a name that is told the floor chosen */
    s32 mLamps;                     /* 0x94  and one that is told what the elevator does */
    s32 mHasTwo;                    /* 0x98  two floors instead of three */
    s32 x9c_;
    ZoneDoor mZoneDoor;             /* 0xA0 */
    u16 mSound;                     /* 0xD0  while it rides */
    u8 xd2_[0xE];
} Elevator;
CHECK_SIZEOF(Elevator, 0xE0);
CHECK_OFFSETOF(Elevator, mZoneDoor, 0xA0);

static s32 sFloor;                  /* 805804A8  the one chosen on the panel, 0 to 2 */
static s32 sFlags;                  /* 805804AC */
static Elevator* sElevator;         /* 805804B0 */
static Camera* sCamera;             /* 805804B4  looks at the panel */
static SnakeOrder sOrder;           /* 805804B8 */
static s32 sYaw;                    /* 805804C8  the doors' */
static Vec4 sCameraTarget;          /* 805804CC */
static Vec4 sCameraEye;             /* 805804DC */
static s32 sFloorNow;               /* 805804EC */

static void ElevatorSoundScaled(s32 sound, f32 scale) {
    Vec4* at = (Vec4*)&sElevator->mDoors[0].mObject->mMatrix.mRow[3];

    if (SnakeStatus(0x200000000000LL, 0) != 0 || VecDistance(at, &ViewGet(0)->mTarget) > 8000.0f) {
        return;
    }
    SoundPlayScaled(sound, at, 0, scale);
}

static void ElevatorSound(s32 sound) {
    ElevatorSoundScaled(sound, 2.0f);
}

static void ElevatorSend(s32 to, s32 count, s32 word1, s32 word2, s32 word3) {
    Message message;
    s32 words[4];

    words[0] = word1;
    words[1] = word2;
    words[2] = word3;
    message.mTo = to;
    message.mWords = words;
    message.mWordCount = count;
    MessageSend(&message);
}

static void ElevatorTellLamps(Elevator* self, s32 what, s32 r5) {
    if (self->mLamps != 0) {
        ElevatorSend(self->mLamps, 2, what, r5, 0);
    }
}

static void WallUse(MovingWall* wall);
static void ElevatorOpenNow(Elevator* self);

static void ElevatorReadMessages(Elevator* self) {
    Message* message;
    s32 left;
    s32 kind;

    if ((left = MessagesFor(self->mName, &message)) == 0) {
        return;
    }
    while (--left >= 0) {
        kind = message->mWords[0];
        switch (kind) {
        case kCall:
            if (self->mState == kStateShut) {
                self->mTime = 0;
                self->mDelay = message->mWords[1];
                if (self->mDelay < 0) {
                    if (gFrames & 1) {
                        self->mDelay = 360;
                    } else if (gFrames & 2) {
                        self->mDelay = 600;
                    } else if (gFrames & 4) {
                        self->mDelay = 180;
                    } else {
                        self->mDelay = 0;
                    }
                }
                if (self->mDelay <= 0) {
                    self->mDelay = 49;
                }
                ElevatorTellLamps(self, kLampBlinks, -1);
            } else if (self->mState == kStateOpens) {
                self->mTime = 0;
                if (self->mDelay > 124) {
                    self->mDelay = 124;
                    ElevatorTellLamps(self, kLampBlinks, -1);
                }
            } else if (self->mState == kStateShuts) {
                self->mTime = 0;
                self->mDelay = 1;
            } else if (self->mState == kStateOpen) {
                self->mTime = self->mStay;
                ElevatorTellLamps(self, kLampOpen, -1);
                break;
            }
            self->mComesScript = message->mWords[2];
            self->mOpenScript = message->mWords[3];
            self->mState = kStateOpens;
            break;
        case kLeaveLoudly:
            sFlags |= kIsLoud;
        case kLeaveForGood:
            sFlags |= kRides;
        case kLeave:
            self->mLeaveScript = message->mWords[1];
            self->mShutScript = message->mWords[2];
            if (self->mLeaveScript > 0) {
                GameScriptCallInPlay(self->mLeaveScript, NULL);
            }
            WallUse(self->mWall);
            self->mState = kStateShuts;
            ElevatorSound(0xBF);
            ElevatorTellLamps(self, kLampBlinks, -1);
            break;
        case kArrive:
        case kArriveQuietly:
            sCamera->mIsOn = 1;
            sFlags |= kArrives;
            CameraSetBlend(sCamera, 0, 6, 0, 0);
            ViewChange(0);
            if (kind == kArriveQuietly) {
                ElevatorSound(0x5E8);
            } else {
                SoundCommandNow(0xFF0000FE);
            }
            NewTremble(12, 0);
            ElevatorTellLamps(self, kLampOpen, 0);
            if (gSnakeControl != NULL) {
                ElevatorSend(gSnakeControl->mName, 3, 0xF, 0x88DD18, -1);
            }
            break;
        case kStandOpen:
            sFlags |= kStaysOpen;
            ElevatorOpenNow(self);
            ElevatorTellLamps(self, kLampOpen, 0);
            break;
        }
        message++;
    }
}

static void WallUse(MovingWall* wall) {
    wall->mFlags = wall->mFlags = wall->mFlags & ~8;
}

/* 1: somebody is in it: an enemy, or with notOthers 0 also mGuard */
static s32 ElevatorHoldsEnemy(Elevator* self, s32 notOthers) {
    AimTarget* enemy;
    Control* control;

    for (enemy = AimTargetFirst(); enemy != NULL; enemy = enemy->mNext) {
        if (enemy->mFlags & 0x12 && !(enemy->mFlags & 8) && ControlInBoxes(enemy->mControl, self->mBoxes, 1, 0)) {
            return 1;
        }
    }
    if (notOthers == 1) {
        return 0;
    }
    if (self->mGuard != 0) {
        control = ControlFind(self->mGuard);
        if (control == NULL) {
            return 0;
        }
        if (MapBoxHolds(control->mMap, &control->mPosition, self->mBoxes[0])) {
            return 1;
        }
    }
    return 0;
}

static s32 ElevatorHoldsSnake(Elevator* self) {
    if (gSnakeControl == NULL) {
        return 0;
    }
    return ControlInBoxes(gSnakeControl, self->mBoxes, 1, 0) != 0;
}

static void ElevatorOpenNow(Elevator* self) {
    self->mDelay = 0;
    self->mDoors[0].mObject->mMatrix.mRow[3].x -= self->mDoors[0].mStep * (self->mDoors[0].mSteps - self->mDoors[0].mAt);
    fn_7F27F85C(self->mDoors[0].mWalls, &self->mDoors[0].mObject->mMatrix);
    self->mDoors[0].mAt = self->mDoors[0].mSteps;
    self->mDoors[1].mObject->mMatrix.mRow[3].x -= self->mDoors[1].mStep * (self->mDoors[1].mSteps - self->mDoors[1].mAt);
    fn_7F27F85C(self->mDoors[1].mWalls, &self->mDoors[1].mObject->mMatrix);
    self->mDoors[1].mAt = self->mDoors[1].mSteps;
    WallOff(self->mWall);
    self->mOpenScript = 0;
    self->mComesScript = 0;
    self->mTime = self->mStay;
    self->mState = kStateOpen;
    self->mZoneDoor.mFlags |= 4;
    self->mZoneDoor.mFlags &= ~1;
}

static void ElevatorOpens(Elevator* self) {
    s32 done = 0;

    if (self->mDelay > 0) {
        if (--self->mDelay == 0) {
            if (self->mComesScript > 0) {
                GameScriptCallInPlay(self->mComesScript, NULL);
            }
            ElevatorSound(0xBF);
            ElevatorTellLamps(self, kLampOpen, 0);
        } else if (self->mDelay == 48) {
            u8 voices[2] = {0x1F, 0x30};

            ElevatorSound(0x769);
            fn_80051548(voices, 2, 0, 0, 2, 60, 0, 7);
        } else if (self->mDelay == 123) {
            if (!(sFlags & kArrives)) {
                ElevatorSoundScaled(0xC7, 2.5f);
            }
        } else if (self->mDelay == 8) {
            if (!(sFlags & kArrives)) {
                ElevatorTellLamps(self, kLampOpen, 0);
                ElevatorSound(0xC4);
            }
        }
        return;
    }
    if (self->mDoors[0].mAt == self->mDoors[0].mSteps) {
        done |= 1;
    } else {
        self->mDoors[0].mAt++;
        self->mDoors[0].mObject->mMatrix.mRow[3].x -= self->mDoors[0].mStep;
        fn_7F27F85C(self->mDoors[0].mWalls, &self->mDoors[0].mObject->mMatrix);
    }
    if (self->mDoors[1].mAt == self->mDoors[1].mSteps) {
        done |= 2;
    } else {
        self->mDoors[1].mAt++;
        self->mDoors[1].mObject->mMatrix.mRow[3].x -= self->mDoors[1].mStep;
        fn_7F27F85C(self->mDoors[1].mWalls, &self->mDoors[1].mObject->mMatrix);
    }
    if (done == 3) {
        if (self->mOpenScript > 0) {
            GameScriptCallInPlay(self->mOpenScript, NULL);
        }
        WallOff(self->mWall);
        self->mOpenScript = 0;
        self->mComesScript = 0;
        self->mTime = self->mStay;
        self->mState = kStateOpen;
        ElevatorSound(0xDD);
        self->mZoneDoor.mFlags |= 4;
        self->mZoneDoor.mFlags &= ~1;
    }
}

static void ElevatorShuts(Elevator* self) {
    s32 done = 0;

    if (!(sFlags & kRides) && ((ElevatorHoldsSnake(self) && ElevatorHoldsEnemy(self, 1)) ||
                               (!ElevatorHoldsSnake(self) && ElevatorHoldsEnemy(self, 0)))) {
        self->mState = kStateOpens;
        sFlags &= ~kRides;
        self->mDelay = 0;
        ElevatorTellLamps(self, kLampOpen, 0);
        return;
    }
    if (self->mDoors[0].mAt == 0) {
        done |= 1;
    } else {
        self->mDoors[0].mAt--;
        self->mDoors[0].mObject->mMatrix.mRow[3].x += self->mDoors[0].mStep;
        fn_7F27F85C(self->mDoors[0].mWalls, &self->mDoors[0].mObject->mMatrix);
    }
    if (self->mDoors[1].mAt == 0) {
        done |= 2;
    } else {
        self->mDoors[1].mAt--;
        self->mDoors[1].mObject->mMatrix.mRow[3].x += self->mDoors[1].mStep;
        fn_7F27F85C(self->mDoors[1].mWalls, &self->mDoors[1].mObject->mMatrix);
    }
    if (done == 3) {
        ElevatorSound(0xC0);
        ElevatorTellLamps(self, kLampShut, 0);
        if (!(sFlags & kRides)) {
            if (self->mShutScript > 0) {
                GameScriptCallInPlay(self->mShutScript, NULL);
            }
            self->mShutScript = 0;
            self->mLeaveScript = 0;
            self->mTime = 0;
            self->mState = kStateShut;
        } else {
            self->mTime = 0;
            self->mState = kStateRides;
        }
        self->mZoneDoor.mFlags &= ~4;
        self->mZoneDoor.mFlags |= 1;
        if (ElevatorHoldsSnake(self)) {
            NewPadVibrationTimed(0x49445C, 0);
        }
    }
}

static void ElevatorIsOpen(Elevator* self) {
    if (!(sFlags & kStaysOpen) && !ElevatorHoldsEnemy(self, 0) && !ElevatorHoldsSnake(self)) {
        self->mTime--;
    } else {
        self->mTime = self->mStay;
    }
    if (self->mTime <= 60) {
        ElevatorTellLamps(self, kLampBlinks, -1);
    }
    if (self->mTime <= 0) {
        self->mTime = 0;
        self->mState = kStateShuts;
        ElevatorSound(0xBF);
        WallUse(self->mWall);
        self->mZoneDoor.mFlags &= ~4;
        self->mZoneDoor.mFlags |= 1;
    }
}

static void ElevatorRides(Elevator* self) {
    u8 voice;

    self->mTime++;
    if (self->mTime == 48) {
        if (sFlags & kIsLoud) {
            ElevatorSound(0x5E7);
        } else {
            voice = 0x1F;
            if (self->mSound == 0x18E) {
                voice = 0x30;
            }
            ElevatorSound(0x768);
            fn_800501FC(self->mSound, 90, NULL, 0, 0, 0, voice, 0, 0, 0);
        }
        NewTremble(12, 0);
        NewPadVibrationTimed(0x49445D, 0);
    } else if (self->mTime == 80) {
    } else if (self->mTime == 96) {
        if (self->mShutScript > 0) {
            GameScriptCallInPlay(self->mShutScript, NULL);
        }
        self->mShutScript = 0;
        self->mLeaveScript = 0;
    }
}

static void ElevatorUpdate(Elevator* self) {
    ElevatorReadMessages(self);
    if (self->mState == kStateOpens) {
        ElevatorOpens(self);
    } else if (self->mState == kStateShuts) {
        ElevatorShuts(self);
    } else if (self->mState == kStateOpen) {
        ElevatorIsOpen(self);
    } else if (self->mState == kStateRides) {
        ElevatorRides(self);
    }
}

static void ElevatorDoorEnd(ElevatorDoor* door) {
    ObjectHide(door->mObject);
    ObjectFree(door->mObject);
}

static void ElevatorEnd(Elevator* self) {
    ElevatorDoorEnd(&self->mDoors[0]);
    ElevatorDoorEnd(&self->mDoors[1]);
    ZoneDoorRemove(&self->mZoneDoor);
    fn_7F10C3F0(self->mWall);
    sElevator = NULL;
}

/* The option: model, place, yaw, how far it opens, in how many frames. */
static s32 ElevatorDoorInit(Elevator* self, ElevatorDoor* door, s32 maps, s32 grounds, char option, s32 floor) {
    Model* model;
    Vec4 at;
    Angles turn;

    ScriptFind(option);
    model = ResourceGet(ResourceId(ScriptNextNumber(), 'k'));
    if (model == NULL) {
        return -1;
    }
    door->mObject = ObjectNew(model, 0x19, 0);
    if (door->mObject == NULL) {
        return -1;
    }
    ObjectShow(door->mObject);
    ObjectUseTextures(door->mObject, maps);
    ScriptReadPlace(&at);
    turn.x = 0;
    turn.y = ScriptNextNumber();
    turn.z = 0;
    TransformMake(&at, &turn);
    TransformToObject(door->mObject);
    sYaw = turn.y;
    door->mWidth = ScriptNextNumber();
    door->mSteps = ScriptNextNumber();
    door->mStep = door->mWidth / door->mSteps;
    door->mAt = 0;
    door->mWalls = fn_7F27F838(grounds, door->mObject, floor | 0x2F0F530, 0x23F30, 1);
    return door->mWalls == NULL ? -1 : 0;
}

static s32 ElevatorInit(Elevator* self, s32 name, s32 map) {
    s16 yaw;
    s32 beside;                         /* from door to door: across the way through */
    s32 ends[2][4];
    Vec4 at;
    s32 places[2];
    s32 floor;
    s32 maps;
    MapZone* first;
    MapZone* second;
    s32 grounds, height;
    Vec4* pose;

    self->mName = name;
    floor = ScriptNumber('N', 0) << 28;
    if (ScriptFind('m')) {
        map = ScriptNextNumber();
    }
    maps = MapBitOfName(map);
    self->mMap = maps;
    grounds = MapsGrounds(maps);
    self->mGrounds = grounds;
    if (ElevatorDoorInit(self, &self->mDoors[0], maps, grounds, 'd', floor) < 0) {
        return -1;
    }
    if (ElevatorDoorInit(self, &self->mDoors[1], maps, grounds, 'O', floor) < 0) {
        return -1;
    }
    ScriptFind('w');
    ScriptNextVector(ends[0]);
    ScriptNextVector(ends[1]);
    height = ScriptNextNumber();
    ends[0][3] = ends[1][3] = height;
    self->mWall = fn_7F10C1C8(grounds, ends[0], ends[1], 0x201C0);
    yaw = sYaw;
    MatrixGetPlace(&self->mDoors[0].mObject->mMatrix, &at);
    beside = yaw - 0x400;
    PlacesBeside(&at, beside, 250, places);
    first = PlaceZoneAt(places[0]);
    second = PlaceZoneAt(places[1]);
    if (first != NULL) {
        first->mFlags |= 0x10;
    }
    if (second != NULL) {
        second->mFlags |= 0x10;
    }
    ZoneDoorSet(&self->mZoneDoor, places[0], places[1], &at, beside, 0x1001, 0);
    ZoneDoorAdd(&self->mZoneDoor);
    self->mStay = ScriptNumber('c', 10) * 60;
    ScriptFind('t');
    self->mBoxes[0] = ScriptNextNumber();
    self->mBoxes[1] = ScriptNextNumber();
    self->mChosenScript = ScriptNumber('p', 0);
    self->mGuard = ScriptNumber('n', 0);
    self->mPanel = ScriptNumber('L', 0);
    self->mLamps = ScriptNumber('M', 0);
    self->mHasTwo = ScriptNumber('Y', 0);
    self->mSound = ScriptNumber('s', 399);
    sCamera = CameraNew(NameHash("\xA5\xA8\xA5\xEC\xA5\xD9\xA1\xBC\xA5\xBF\xA5\xD1\xA5\xCD\xA5\xEB\xA5\xAB\xA5\xE1\xA5\xE9"), 0, 1, 0);
    CameraSetKind(sCamera, 4, 0x300);
    ScriptFind('A');
    ScriptReadPlace(&sCamera->mEye);
    ScriptReadPlace(&sCamera->mTarget);
    pose = &sCamera->mEye;              /* and mTarget behind it */
    sCameraEye = pose[0];
    sCameraTarget = pose[1];
    CameraGetPose(sCamera, &sCamera->mTarget, &sCamera->mAngles, &sCamera->mDistance);
    CameraSetZoom(sCamera, 2.0f);
    CameraSetBlend(sCamera, 5, 6, 0, 0);
    sCamera->mIsOn = 0;
    sFloorNow = sFloor = ScriptNumber('f', 0);
    self->mState = kStateShut;
    ElevatorTellLamps(self, kLampShut, 0);
    sFlags = 0;
    return 0;
}

/* Made from a script, by a table. */
void* NewElevator(s32 name, s32 map) {
    Elevator* self;

    sElevator = NULL;
    self = ActorNew(6, 0x2000, sizeof(Elevator), 0xFE);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ElevatorUpdate, (ActorFunc)ElevatorEnd);
        if (ElevatorInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sElevator = self;
    }
    return self;
}

static void PanelHit(SnakeActor* snake, Target* attack, Target* target);

/* Snake turns away from the panel. */
static void PanelLeave(SnakeActor* snake) {
    HudFlagsClear(3);
    SnakeEyesOff(snake);
    if (sCamera->mIsOn) {
        sCamera->mIsOn = 0;
        CameraSetBlend(sCamera, 5, 6, 0, 0);
        sCamera->mEye = sCameraEye;
        sCamera->mTarget = sCameraTarget;
        ViewChange(0);
        SituationFlagsClear(0x8000);
    }
    if (snake->mHitFunc == PanelHit) {
        snake->mHitFunc = NULL;
    }
    if (snake->xfb4_ != snake->xf80_) {
        fn_7F290F68(snake);
    }
    sFlags &= ~kArrives;
    if (sFloor != sFloorNow) {
        SnakeSendMessage(sElevator->mPanel, &sFloorNow, 1);
    }
}

/* The floor that was chosen, 3: he leaves, -1: nothing yet */
static s32 PanelRead(Elevator* self, u32 pressed, u32 released) {
    s32 last = (sElevator->mHasTwo == 0) + 1;

    if (pressed & kPadUp) {
        if (--sFloor < 0) {
            sFloor = last;
        }
        SoundPlay(0x20, 0x3F, 0xF8);
    } else if (pressed & kPadDown) {
        if (++sFloor > last) {
            sFloor = 0;
        }
        SoundPlay(0x20, 0x3F, 0xF8);
    }
    SnakeSendMessage(sElevator->mPanel, &sFloor, 1);
    if (pressed & kPadTriangle || released & kPadSquare) {
        return sFloor;
    }
    if (pressed & kPadCircle) {
        return 3;
    }
    return -1;
}

static void ScriptTell(s32 name, s32 value) {
    ScriptArgs args;
    s32 values[1];

    values[0] = value;
    if (name > 0) {
        args.mCount = 1;
        args.mValues = values;
        GameScriptCallInPlay(name, &args);
    }
}

/* Snake looks where the panel's camera does. */
#define SNAKE_LOOK(snake) \
    (snake)->mControl.mTurn.x = (snake)->mControl.mRotation.x = 0; \
    (snake)->mControl.mTurn.z = (snake)->mControl.mRotation.z = 0; \
    (snake)->mControl.mTurn.y = YawTo(&sCamera->mEye, &sCamera->mTarget); \
    (snake)->mControl.mRotation.y = (snake)->mControl.mTurn.y; \
    FirstPersonPitch[0].y = (snake)->mLook.y = (snake)->mLook.w = (snake)->mControl.mRotation.y; \
    FirstPersonPitch[0].x = 0

/* What Snake does at the panel. The left stick and the cross choose, the right stick looks round in the left one's place. */
static void PanelAct(SnakeActor* self, s32 time) {
    u8 up, down, left, right, x, y;
    u32 directions;
    s32 stick;
    s32 floor;

    if (time == 0) {
        sCamera->mIsOn = 1;
        ViewChange(0);
        SnakeSetMotion(self, lbl_805808DC->mMotions[0], 0, 6);
        SNAKE_LOOK(self);
        SnakeEyesOn(self);
        self->mBody.mObject->mFlags |= 0x1000;
        SnakeSharedClear(1);
        SituationFlagsSet(0x8000);
    }
    if (time == 10 && !(sFlags & kArrives)) {
        SoundPlay(0x20, 0x3F, 0x15);
    }
    SnakeOwnSet(0x235A);
    SnakeSharedSet(0x40000000);
    if (time < 10) {
        return;
    }
    if (self->xa70_ == 0 && (gState->x13e_ == 1 || GameStatus(8) || ElevatorHoldsEnemy(sElevator, 1))) {
        PanelLeave(self);
        SnakeBeginAct(self, lbl_7F485D9C[0]);
        return;
    }
    if (sFlags & kArrives) {
        if (sFloor != sFloorNow) {
            SnakeSendMessage(sElevator->mPanel, &sFloorNow, 1);
        }
        SNAKE_LOOK(self);
        if (time == 360) {
            ElevatorSound(0xC4);
        }
        if (time == 40) {
            NewPadVibrationTimed(0x49445E, 0);
        }
        return;
    }
    directions = self->mPad->mButtons & kPadDirections;
    stick = self->mPad->mSticks & 4;
    up = self->mPad->mPressures[2];
    down = self->mPad->mPressures[3];
    left = self->mPad->mPressures[1];
    right = self->mPad->mPressures[0];
    x = self->mPad->mLeftX;
    y = self->mPad->mLeftY;
    self->mPad->mButtons &= ~kPadDirections;
    self->mPad->mPressures[2] = 0;
    self->mPad->mPressures[3] = 0;
    self->mPad->mPressures[1] = 0;
    self->mPad->mPressures[0] = 0;
    self->mPad->mLeftX = self->mPad->mRightX;
    self->mPad->mLeftY = self->mPad->mRightY;
    self->mPad->mSticks &= ~4;
    if (self->mPad->mSticks & 2) {
        self->mPad->mSticks |= 4;
        if (self->mPad->mRightX < 0x7F) {
            self->mPad->mButtons |= kPadLeft;
        } else if (self->mPad->mRightX > 0x81) {
            self->mPad->mButtons |= kPadRight;
        }
        if (self->mPad->mRightY < 0x7F) {
            self->mPad->mButtons |= kPadUp;
        } else if (self->mPad->mRightY > 0x81) {
            self->mPad->mButtons |= kPadDown;
        }
    }
    lbl_7F4860CC[0] = lbl_7F4860C4[0] = 480;
    lbl_7F4860CC[1] = lbl_7F4860C4[1] = -480;
    fn_7F29E0A8(self);
    self->mPad->mButtons |= directions;
    self->mPad->mPressures[2] = up;
    self->mPad->mPressures[3] = down;
    self->mPad->mPressures[1] = left;
    self->mPad->mPressures[0] = right;
    self->mPad->mLeftX = x;
    self->mPad->mLeftY = y;
    self->mPad->mSticks &= ~4;
    self->mPad->mSticks |= stick;
    floor = PanelRead(sElevator, self->mPad->mPressed, self->mPad->mReleased);
    switch (floor) {
    case 0:
    case 1:
    case 2:
        self->mControl.mTurn.y = YawTo(&sCameraEye, &sCameraTarget);
        self->mControl.mRotation.y = self->mControl.mTurn.y;
        self->mLook.x = FirstPersonPitch[0].x = 0;
        FirstPersonPitch[0].y = self->mLook.y = self->mControl.mRotation.y;
        ScriptTell(sElevator->mChosenScript, floor);
        if (sFloorNow != sFloor) {
            SnakeSetUnhurt(self, 0);
            SnakeSharedSet(0x20000000000LL);
            WallUse(sElevator->mWall);
            self->xa70_ = 1;
        }
        break;
    case 3:
        PanelLeave(self);
        SnakeBeginAct(self, lbl_7F485D9C[0]);
        break;
    }
}

static void PanelHit(SnakeActor* snake, Target* attack, Target* target) {
    PanelLeave(snake);
}

/* The order 15 to Snake: 0x88DD18: to the panel, with the yaw (below 0: his own); anything else: away from it. -1: not now */
static s32 PanelOrder(SnakeActor* snake, Message* message, s32 count) {
    if (!(sFlags & kArrives) && !PlayHasStopped() && !GameStatus(0x78000000)) {
        SnakeSharedHas(0x1010240020FFFFFFLL);
    }
    if (message->mWords[1] == 0x88DD18) {
        if (gState->x13e_ == 1 || GameStatus(8) || ElevatorHoldsEnemy(sElevator, 1)) {
            return -1;
        }
        if (snake->xfb4_ != snake->xf80_) {
            return -1;
        }
        if (snake->mAct != PanelAct) {
            SnakeLeanReset(snake);
            SnakeLetGo(snake);
            fn_7F29E160();
            SnakeBeginUpperAct(snake, NULL);
            HudFlagsSet(3);
            snake->mHitFunc = PanelHit;
            SnakeBeginAct(snake, PanelAct);
            SnakeOwnSet(0x350);
            snake->mLook.y = snake->mControl.mTurn.y = snake->mControl.mRotation.y =
                message->mWords[2] < 0 ? snake->mControl.mRotation.y : message->mWords[2];
            sFloor = sFloorNow;
        } else {
            return -1;
        }
    } else {
        PanelLeave(snake);
        if (snake->mAct == PanelAct) {
            SnakeBeginAct(snake, lbl_7F485D9C[0]);
        }
    }
    return 1;
}

/* A script's command. */
s32 ElevatorPanelCommand(void) {
    SnakeOrderAdd(&sOrder, 15, PanelOrder, NULL);
    return 0;
}
