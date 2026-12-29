#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/FallingFloor.h"
#include "Game/ActorTable.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/GameTask.h"
#include "Game/Map.h"
#include "Game/MovingWalls.h"
#include "Game/ScriptPlace.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Game/Walls.h"

/* A plate in the floor that sinks a little when somebody stands on it and falls after a while. It turns over on its way down. */

#define kNoGround -1000000.0f

enum { kTrapFloors = 16 };

typedef struct FallingPlate {
    Vec4 mCenter;                   /* 0x000  without what the turning moves it by */
    Target mAttack;                 /* 0x010 */
    TargetDamage mDamage;           /* 0x0D0 */
    Body* mBody;                    /* 0x0F0  these three: TrapFloor's */
    Vec4* mPosition;                /* 0x0F4 */
    Angles* mRotation;              /* 0x0F8 */
    s32 mPhase;                     /* 0x0FC */
    s32 mTime;                      /* 0x100  in this phase */
    s32 mAngle;                     /* 0x104 */
    s32 mCount;                     /* 0x108  frames near the wanted angle; in the last phase the corner that it lies on */
    s32 mShake;                     /* 0x10C  -32 to 32 and back */
    s32 mShakeStep;                 /* 0x110 */
    f32 mGround;                    /* 0x114  how high the ground is below its lowest corner, kNoGround: there is none */
    s32 mTotalTime;                 /* 0x118 */
    s32 x11c_;
} FallingPlate;
CHECK_SIZEOF(FallingPlate, 0x120);

enum { kPlateTips = 0, kPlateLeans = 1, kPlateFalls = 2, kPlateTurnsOver = 3, kPlateLies = 4 };     /* mPhase */

typedef struct TrapFloor {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    s32 x5c_;
    Target mTarget;                 /* 0x060 */
    Vec4 mStart;                    /* 0x120 */
    Vec4 mStop;                     /* 0x130  only y counts: it doesn't sink below that */
    Vec4 mPosition;                 /* 0x140 */
    u8 x150_[0x10];
    MovingFloor* mFloor;            /* 0x160 */
    Angles mRotation;               /* 0x164 */
    s32 mState;                     /* 0x16C */
    s32 mTime;                      /* 0x170 */
    s32 mFrames;                    /* 0x174  how long it holds */
    s32 mName;                      /* 0x178 */
    s32 mSnakeCall;                 /* 0x17C  a function of the script: Snake falls with it, */
    s32 mBreakCall;                 /* 0x180  and it gives way */
    s32 mNumber;                    /* 0x184 */
    s32 mTouchTime;                 /* 0x188  how long Snake's body has touched it while he hangs or the like (a guess) */
    s32 mKind;                      /* 0x18C  0 to 7 */
    FallingPlate mPlate;            /* 0x190 */
    s32 mZone;                      /* 0x2B0  the name of a zone that counts in place of the floor, -1: none */
    Target* mTargetPtr;             /* 0x2B4  mTarget */
    u8 mTargetIsMoved;              /* 0x2B8 */
} TrapFloor;
CHECK_SIZEOF(TrapFloor, 0x2C0);
CHECK_OFFSETOF(TrapFloor, mPlate, 0x190);

enum { kTrapWaits = 0, kTrapSinks = 1, kTrapFalls = 2 };        /* TrapFloor.mState */

/* A script's option of three numbers; 0: it isn't there */

static TrapFloor* sTrapFloors[kTrapFloors];
extern s32 lbl_805803D0;            /* how many of sTrapFloors are used */

#define SIGNED_ANGLE(a) ((a) & 0x800 ? (s32)((u32)(a) | ~0xFFFLL) : (a) & 0xFFF)
#define RADIANS(a) (3.1415927f * (a) / 2048.0f)

static void PlateTransform(Vec4* position, const Angles* rotation) {
    Matrix matrix;
    f32 x;
    f32 z;
    s32 y;

    z = RADIANS(SIGNED_ANGLE(rotation->z));
    x = RADIANS(SIGNED_ANGLE(rotation->x));
    y = SIGNED_ANGLE(rotation->y);
    PSMTX44Identity(&matrix);
    MatrixTurnX(&matrix, &matrix, x);
    MatrixTurnY(&matrix, &matrix, RADIANS(y));
    MatrixTurnZ(&matrix, &matrix, z);
    matrix.mRow[3].x = position->x;
    matrix.mRow[3].y = position->y;
    matrix.mRow[3].z = position->z;
    TransformSet(&matrix);
}

static s32 PlateShake(FallingPlate* plate) {
    plate->mShake += plate->mShakeStep;
    if (plate->mShake >= 32 || plate->mShake <= -32) {
        plate->mShakeStep *= -1;
    }
    return plate->mShake;
}

static void PlateUpdate(FallingPlate* plate) {
    s32 phase, lowest;
    s32 isDown = 0;
    s32 shake, highest, i;
    f32 low, high;
    Vec4 corners[4];
    Vec4 turned[4];
    Vec4 moved;

    phase = plate->mPhase;
    switch (phase) {
    case kPlateTips:
    case kPlateLeans:
    case kPlateFalls:
    case kPlateTurnsOver: {
        Model* model;

        if (phase == kPlateTips) {
            plate->mAngle = EaseAngleStep(plate->mAngle, 0x400, 0x20);
            plate->mRotation->x = plate->mAngle + PlateShake(plate) * 8;
        } else if (phase == kPlateLeans) {
            plate->mAngle = EaseAngleStep(plate->mAngle, 0x100, 12);
            plate->mRotation->z = plate->mAngle + PlateShake(plate) * 8;
        } else if (phase == kPlateFalls) {
            if (AbsF(plate->mGround - kNoGround) < 1.0f || plate->mGround < lbl_80556DEC) {
                shake = PlateShake(plate);
                plate->mRotation->x += shake * Random() & 1;
                plate->mRotation->y += shake * Random() & 1;
                plate->mRotation->z += shake * Random() & 1;
            }
        } else if (phase == kPlateTurnsOver) {
            plate->mRotation->x = EaseStep(plate->mRotation->x, 0x800, 0x30);
            plate->mRotation->z = EaseAngleStep(plate->mRotation->z, 0, 0x18);
        }
        model = plate->mBody->mObject->mModel;
        corners[0].x = model->mMin.x;
        corners[0].y = model->mMax.y;
        corners[0].z = model->mMin.z;
        corners[1].x = model->mMax.x;
        corners[1].y = model->mMax.y;
        corners[1].z = model->mMin.z;
        corners[2].x = model->mMin.x;
        corners[2].y = model->mMax.y;
        corners[2].z = model->mMax.z;
        corners[3].x = model->mMax.x;
        corners[3].y = model->mMax.y;
        corners[3].z = model->mMax.z;
        PlateTransform(&lbl_7F493220, plate->mRotation);
        TransformPoints(corners, turned, 4);
        high = turned[0].y;
        highest = 0;
        low = turned[0].y;
        lowest = 0;
        for (i = 1; i < 4; i++) {
            if (turned[i].y > high) {
                high = turned[i].y;
                highest = i;
            }
            if (turned[i].y < low) {
                low = turned[i].y;
                lowest = i;
            }
        }
        if (phase != kPlateTurnsOver) {
            PSVEC4Subtract(&turned[highest], &corners[highest], &moved);
        } else {
            lowest = plate->mCount;
            low = turned[lowest].y;
            PSVEC4Subtract(&turned[lowest], &corners[lowest], &moved);
        }
        if (phase == kPlateFalls) {
            plate->mCenter.y -= 16.0f * plate->mTime;
            if (low + (plate->mCenter.y - moved.y) <= plate->mGround) {
                isDown = 1;
                plate->mCenter.y = 25.0f + (plate->mGround + moved.y - low);
            }
        }
        PSVEC4Subtract(&plate->mCenter, &moved, plate->mPosition);
        if (phase == kPlateTips || phase == kPlateLeans) {
            plate->mPosition->y -= 25.0f;
        }
        PlateTransform(plate->mPosition, plate->mRotation);
        TransformToObject(plate->mBody->mObject);
        plate->mTime++;
        if (phase == kPlateTips) {
            if (AngleBetween(plate->mAngle, 0x400) < 4) {
                if (++plate->mCount > 32) {
                    plate->mPhase++;
                    plate->mAngle = 0;
                    plate->mCount = 0;
                    plate->mTime = 0;
                }
            }
        } else if (phase == kPlateLeans) {
            if (AngleBetween(plate->mAngle, 0x100) < 4) {
                if (++plate->mCount > 32) {
                    Vec4* corner;

                    plate->mPhase++;
                    plate->mAngle = 0;
                    plate->mCount = 0;
                    plate->mTime = 0;
                    corner = &turned[lowest];
                    PSVEC4Add(corner, plate->mPosition, corner);
                    if (fn_7F106A30(gAllGrounds, corner, 1, 0) & 1) {
                        plate->mGround = fn_7F106FDC();
                    } else {
                        plate->mGround = kNoGround;
                    }
                }
            }
        } else if (phase == kPlateFalls) {
            if (isDown == 1) {
                Vec4* corner = &corners[lowest];

                plate->mPhase++;
                plate->mAngle = 0;
                plate->mCount = lowest;
                plate->mTime = 0;
                PSVEC4Subtract(&turned[lowest], corner, corner);
                PSVEC4Add(plate->mPosition, corner, &plate->mCenter);
            }
        } else if (phase == kPlateTurnsOver) {
            if (AngleBetween(plate->mRotation->x, 0x800) < 4) {
                plate->mPhase++;
                plate->mAngle = 0;
                plate->mCount = 0;
                plate->mTime = 0;
            }
        }
        break;
    }
    case kPlateLies:
        break;
    }
    plate->mTotalTime++;
    if (plate->mTotalTime > 100 && plate->mTotalTime < 130) {
        Vec4 size = {500.0f, 500.0f, 500.0f, 0.0f};
        Vec4 push = {128.0f, 0.0f, 0.0f, 0.0f};
        Vec4 offset = {0.0f, -1500.0f, 0.0f, 0.0f};
        Target* target = &plate->mAttack;

        TargetInit(target, 0x1000000, 0, 3, &size, &offset);
        TargetSetDamage(target, &plate->mDamage, 4, 255, 10, 0, &push);
        TargetSetKind(target, 0x40100000000000LL);
        TargetSetPlace(target, plate->mPosition, gTextureSet);
        TargetAdd(target);
    }
}

/* Snake falls with it */
static void TrapCallSnake(TrapFloor* self) {
    if (self->mSnakeCall > 0) {
        gState->x1b60_++;
        GameScriptCallInPlay(self->mSnakeCall, NULL);
    }
}

static void TrapCallBreak(TrapFloor* self) {
    if (self->mBreakCall > 0) {
        GameScriptCallInPlay(self->mBreakCall, NULL);
    }
}

/* how high its lowest part is */
static f32 ObjectLowest(Object* object) {
    f32 low = 1000000.0f;
    s32 i;

    for (i = 0; i < object->mPartCount; i++) {
        if (object->mParts[i].mMatrix.mRow[3].y < low) {
            low = object->mParts[i].mMatrix.mRow[3].y;
        }
    }
    return low;
}

/* Who stands on it: 0 nobody, 1 Snake, 2 somebody else */
static s32 TrapWhoIsOn(TrapFloor* self) {
    Control* control;
    s32 i;
    s32 who = 0;
    s32 touches = 0;

    for (i = 0; i < gControlCount; i++) {
        control = gControls[i];
        if ((control->mMode & 4) && !(control->mFlags & 2) && (control->mOnGround & 1)) {
            ControlWall* floor = control->mFloor;
            s32 isHere;

            if (self->mZone != -1) {
                isHere = fn_7F03C214(control, self->mZone);
            } else {
                isHere = floor->mMoving == self->mFloor;
            }
            if (floor != NULL && (floor->mFlags & kMovingThing) && isHere) {
                if (i == 0) {
                    if (SnakeStatus(0x10000000000000LL, 0)) {
                        f32 ground = control->mGround;

                        if (ObjectLowest(control->mBody->mObject) < 25.0f + ground) {
                            touches = 1;
                            if (++self->mTouchTime > 8) {
                                who = 1;
                                break;
                            }
                        }
                    } else {
                        who = 1;
                        break;
                    }
                } else {
                    who = 2;
                    break;
                }
            }
        }
    }
    if (!touches) {
        self->mTouchTime = 0;
    }
    return who;
}

/* An explosion breaks it. */
static void TrapTargetFunc(Target* attack, Target* target, void* data) {
    TrapFloor* self = data;

    if (attack->mKind & 0x203E0) {
        if (self->mState != kTrapFalls) {
            ActorSendToChildren(self, 2, self->mFrames);
            TrapCallBreak(self);
            self->mState = kTrapFalls;
            self->mTime = 0;
            TargetHide(target);
        }
    }
    TargetForget(target);
}

static void TrapReadMessages(TrapFloor* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    while (--count >= 0) {
        if (message->mWords[0] == 0 && self->mState != kTrapFalls) {
            if (TrapWhoIsOn(self) == 1) {
                TrapCallSnake(self);
            }
            self->mState = kTrapFalls;
            self->mTime = 0;
            ActorSendToChildren(self, 4, self->mKind);
            TrapCallBreak(self);
            return;
        }
        message++;
    }
}

static void TrapSink(TrapFloor* self, s32 who) {
    if (self->mTargetIsMoved == 0 && self->mZone != -1) {
        f32 way = (self->mFloor->mMax[0] - self->mFloor->mMin[0]) / 4;

        if (self->mKind == 7) {
            self->mTargetPtr->mPosition.x += way;
        }
        if (self->mKind == 4) {
            self->mTargetPtr->mPosition.x -= way;
        }
        self->mTargetIsMoved = 1;
    }
    if (self->mState == kTrapWaits) {
        if (who != 0) {
            self->mState = kTrapSinks;
            ActorSendToChildren(self, 2, self->mFrames);
            TrapCallBreak(self);
            self->mStop.y = -50.0f;
            self->mPosition.y -= 50.0f;
            TransformMake(&self->mPosition, &self->mRotation);
            TransformToObject(self->mBody.mObject);
            if (who == 2) {
                self->mTime = self->mFrames;
            }
        }
    } else {
        if (who == 2) {
            self->mTime = self->mFrames;
        }
        self->mTime++;
        self->mStop.y -= 0.5f;
        if (self->mPosition.y >= self->mStop.y) {
            self->mPosition.y -= 0.5f;
        }
        TransformMake(&self->mPosition, &self->mRotation);
        TransformToObject(self->mBody.mObject);
        if (self->mTime >= self->mFrames) {
            if (who == 1) {
                TrapCallSnake(self);
            }
            self->mState = kTrapFalls;
            self->mTime = 0;
        }
    }
}

static void TrapFall(TrapFloor* self) {
    self->mTime++;
    TargetHide(&self->mTarget);
    if (self->mTime == 60) {
        WallSetFlags((MovingWall*)self->mFloor, self->mFloor->mFlags | 0x20127C0);    /* a floor begins like a wall */
    }
    if (self->mTime == 6) {
        WallSetFlags((MovingWall*)self->mFloor, self->mFloor->mFlags | 0x480);
        FloorTellRiders(self->mFloor, 0x2000);
    }
    if (TrapWhoIsOn(self) == 1) {
        TrapCallSnake(self);
    }
    if (self->mTime < 240) {
        PlateUpdate(&self->mPlate);
    }
}

static void TrapFloorUpdate(TrapFloor* self) {
    s32 who;

    TrapReadMessages(self);
    switch (self->mState) {
    case kTrapWaits:
    case kTrapSinks:
        who = TrapWhoIsOn(self);
        TrapSink(self, who);
        break;
    case kTrapFalls:
        TrapFall(self);
        break;
    }
}

static void TrapFloorEnd(TrapFloor* self) {
    self->mBody.mObject->mFlags |= 1;
    fn_7F042AAC(&self->mBody);
    TargetEnd(&self->mTarget);
    fn_7F10D51C(self->mFloor);
    lbl_805803D0--;
}

/* The options: A its map, p and r its place, m its model and a texture for its pieces, f how long it holds, R and L functions of the script,
 * h the floor's corners, N its kinds (a guess), s 1: it has fallen already, T its kind, P for its pieces, c a zone. O isn't used. */
static s32 TrapFloorInit(TrapFloor* self, s32 name, s32 map) {
    s32 corners[4][4];
    Vec4 position;
    Vec4 size;
    Angles rotation;
    s32 model;
    s32 texture;
    s32 number;
    s32 count;
    s32* at;
    FallingPlate* plate;
    Target* target;

    self->mName = name;
    if (ScriptFind('A') != NULL) {
        map = MapBitOfName(ScriptNextNumber());
    }
    ScriptOptionPlace('p', &position);
    ScriptOptionAngles('r', &rotation);
    self->mPosition = position;
    self->mStart = position;
    self->mStop = position;
    self->mRotation = rotation;
    if (ScriptFind('m') == NULL) {
        return -1;
    }
    model = ScriptNextNumber();
    if (ScriptMore() != NULL) {
        texture = ScriptNextNumber();
    } else {
        texture = 0;
    }
    ScriptNumber('O', 0);
    self->mFrames = ScriptNumber('f', 0);
    self->mSnakeCall = ScriptNumber('R', 0);
    self->mBreakCall = ScriptNumber('L', 0);
    fn_7F04272C(&self->mBody, model, 0x119);
    TransformMake(&position, &rotation);
    MapSetCurrent(map);
    fn_7F0427FC(&self->mBody);
    self->mBody.mObject->mFlags |= 3 * kObjectNotIn;
    ScriptFind('h');
    at = corners[0];
    count = 0;
    while (ScriptMore() != NULL) {
        at[0] = ScriptNextNumber();
        at[1] = ScriptNextNumber();
        at[2] = ScriptNextNumber();
        count++;
        at += 4;
    }
    number = ScriptNumber('N', 0);
    self->mFloor = fn_7F10D22C(MapsGrounds(map), corners[0], corners[1], corners[2], corners[3], count, number << 28 | 0x21800);
    self->mPlate.mBody = &self->mBody;
    self->mPlate.mPosition = &self->mPosition;
    self->mPlate.mRotation = &self->mRotation;
    self->mPlate.mPhase = kPlateTips;
    self->mPlate.mTime = 0;
    self->mPlate.mCount = 0;
    self->mPlate.mAngle = 0;
    self->mPlate.mCenter = *self->mPlate.mPosition;
    self->mPlate.mShakeStep = 1;
    size.x = (self->mFloor->mMax[0] - self->mFloor->mMin[0]) / 2;
    size.y = 25.0f;
    size.z = (self->mFloor->mMax[2] - self->mFloor->mMin[2]) / 2;
    target = &self->mTarget;
    TargetInit(target, 0x2001001, 0, 3, &size, &lbl_7F493220);
    TargetSetMatrixPlace(target, &self->mBody.mObject->mMatrix, gCurrentMap);
    TargetSetFunc(target, TrapTargetFunc, self);
    TargetAdd(target);
    target->mPosition.y += 5.0f;
    self->mTargetPtr = target;
    self->mTargetIsMoved = 0;
    if (ScriptNumber('s', 0) > 0) {
        self->mState = kTrapFalls;
        self->mTime = 240;
        TargetHide(target);
        self->mBody.mObject->mFlags |= 3 * kObjectNotIn;
        WallSetFlags((MovingWall*)self->mFloor, self->mFloor->mFlags | 0x20127C0);
    } else {
        self->mState = kTrapWaits;
    }
    self->mKind = ScriptNumber('T', -1);
    if (self->mKind < 0 || self->mKind > 7) {
        self->mKind = Random() & 7;
    }
    if (self->mState == kTrapWaits) {
        ActorLink(self, NewFallingFloor(model, texture, &self->mPosition, &self->mRotation));
        ActorSendToChildren(self, 10, ScriptNumber('P', 0));
        ActorSendToChildren(self, 11, self->mKind);
    }
    self->mZone = ScriptNumber('c', -1);
    self->mNumber = lbl_805803D0;
    sTrapFloors[self->mNumber] = self;
    lbl_805803D0++;
    return 0;
}

void* NewTrapFloor(s32 name, s32 where) {
    TrapFloor* self = ActorNew(8, 0x2000, sizeof(TrapFloor), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)TrapFloorUpdate, (ActorFunc)TrapFloorEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (TrapFloorInit(self, name, where) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
