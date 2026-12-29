#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A box on a wall that an explosion breaks. When a message starts it, flames shoot from it, sparks run along its cable, something at the
 * cable's end blows up, and the box smokes from then on. (Guess: what gives the electric floor before Baker's cell its power.) */

enum { kPathPoints = 31, kPathTurn = 26 };  /* from that point on the cable goes down */

enum {                                      /* PowerBoard.mTime */
    kTimeSparks = 120,
    kTimeArrived = 244,                     /* the sparks stay where they are */
    kTimeBlast = 360
};

typedef struct PowerBoard {
    ActorListEnd mActor;                    /* 0x000 */
    Control mControl;                       /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                             /* 0x1B0 */
    u8 x1dc_[4];
    Target mTarget;                         /* 0x1E0 */
    s32 mModel;                             /* 0x2A0  files' names */
    s32 mBrokenModel;                       /* 0x2A4 */
    s32 mIsBroken;                          /* 0x2A8 */
    s32 mName;                              /* 0x2AC */
    s32 mBrokenScript;                      /* 0x2B0  runs when it breaks */
    s32 mSparkScript;                       /* 0x2B4  runs with the place of each spark */
    Vec4 mSize;                             /* 0x2B8  half of it */
    s32 mIsOn;                              /* 0x2C8  the show goes on */
    s32 mTime;                              /* 0x2CC  frames of the show, or since the last smoke */
    s32 mSmokes;                            /* 0x2D0 */
    s32 mPoint;                             /* 0x2D4  of the cable: where the sparks are */
    s32 mSounded;                           /* 0x2D8 */
    u8 x2dc_[4];
} PowerBoard;
CHECK_OFFSETOF(PowerBoard, mTarget, 0x1E0);
CHECK_SIZEOF(PowerBoard, 0x2E0);

static const Vec4 kPath[kPathPoints] = {
    {-4700.0f, 2750.0f, -13150.0f, 0.0f}, {-4200.0f, 2950.0f, -13150.0f, 0.0f}, {-3500.0f, 2950.0f, -13150.0f, 0.0f},
    {-3200.0f, 3150.0f, -13200.0f, 0.0f}, {-3200.0f, 3150.0f, -12700.0f, 0.0f}, {-3200.0f, 3150.0f, -12100.0f, 0.0f},
    {-3200.0f, 3150.0f, -11500.0f, 0.0f}, {-3200.0f, 3150.0f, -10900.0f, 0.0f}, {-3200.0f, 3150.0f, -10300.0f, 0.0f},
    {-3200.0f, 3150.0f, -9700.0f, 0.0f},  {-3200.0f, 3150.0f, -9100.0f, 0.0f},  {-3200.0f, 3150.0f, -8600.0f, 0.0f},
    {-3200.0f, 3150.0f, -8600.0f, 0.0f},  {-2750.0f, 3150.0f, -8600.0f, 0.0f},  {-2300.0f, 3150.0f, -8600.0f, 0.0f},
    {-1850.0f, 3150.0f, -8600.0f, 0.0f},  {-1400.0f, 3150.0f, -8600.0f, 0.0f},  {-950.0f, 3150.0f, -8600.0f, 0.0f},
    {-650.0f, 3150.0f, -8050.0f, 0.0f},   {-650.0f, 3150.0f, -7500.0f, 0.0f},   {-650.0f, 3150.0f, -6950.0f, 0.0f},
    {-650.0f, 3150.0f, -6400.0f, 0.0f},   {-650.0f, 3150.0f, -5850.0f, 0.0f},   {-650.0f, 3150.0f, -5300.0f, 0.0f},
    {-650.0f, 3150.0f, -4750.0f, 0.0f},   {-650.0f, 3150.0f, -4250.0f, 0.0f},   {-350.0f, 3150.0f, -4250.0f, 0.0f},
    {-350.0f, 2600.0f, -4250.0f, 0.0f},   {-350.0f, 2000.0f, -4250.0f, 0.0f},   {-350.0f, 1400.0f, -4250.0f, 0.0f},
    {-350.0f, 850.0f, -4250.0f, 0.0f}};

/* Every four seconds a cloud at each of three places. */
static void PowerBoardSmoke(PowerBoard* self) {
    Vec4 first, second, third;
    Vec4 way;

    self->mTime++;
    first.x = self->mControl.mPosition.x - 1000.0f;
    first.y = self->mControl.mPosition.y + 200.0f;
    first.z = self->mControl.mPosition.z + 250.0f;
    first.w = 1.0f;
    second.x = first.x + ((s32)self->mSize.x * 2 - 468);
    second.y = first.y;
    second.z = first.z;
    second.w = 1.0f;
    third.x = first.x + ((s32)self->mSize.x * 2 - 936);
    third.y = first.y;
    third.z = first.z;
    third.w = 1.0f;
    way.x = 0.0f;
    way.y = 75.0f + 0.5f * (150.0f * Random01());
    way.z = 0.0f;
    way.w = 1.0f;
    if (self->mTime >= 240) {
        NewSmokeSpurt(&first, &way, 30);
        NewSmokeSpurt(&second, &way, 30);
        NewSmokeSpurt(&third, &way, 30);
        self->mTime = 0;
    }
}

static void PowerBoardShow(PowerBoard* self) {
    s32 isSparkTime;
    s32 isFlameTime;

    self->mTime++;
    isSparkTime = self->mTime % 4 == 0;
    isFlameTime = self->mTime % 15 == 0;
    if (self->mTime < kTimeSparks) {
        Vec4 at = {-5700.0f, 300.0f, -12300.0f, 1.0f};

        at.x += rand() % 2300;
        at.y += rand() % 1700;
        if (isFlameTime) {
            fn_7F205744(&at, 2);
        }
    }
    if (isSparkTime && self->mTime > kTimeSparks) {
        Angles from = {0, 0, 0, 1};
        Angles range = {0x800, 0x800, 0x800, 1};
        Vec4 color = {255.0f, 255.0f, 255.0f, 50.0f};
        Vec4 at = {0.0f, 0.0f, 0.0f, 1.0f};

        at.x = kPath[self->mPoint].x;
        at.y = kPath[self->mPoint].y;
        at.z = kPath[self->mPoint].z;
        at.w = 1.0f;
        if (self->mTime == kTimeSparks + 4) {
            SoundStartWith(0x8A9, 0x3F, NULL, 0x1C, 0);
        }
        if (self->mTime < kTimeArrived) {
            if (self->mPoint < kPathTurn) {
                from.x = 0xC00;
            } else {
                from.z = 0xC00;
            }
            self->mPoint++;
        } else {
            s32 aside = rand() % 500;

            from.z = 0xC00;
            at.y -= rand() % 1500;
            if (aside <= 200) {
                at.z += aside;
            } else {
                at.z -= aside - 200;
            }
        }
        if (self->mSparkScript != 0) {
            s32 values[3];
            ScriptArgs args;

            values[0] = at.x;
            values[1] = at.y;
            values[2] = at.z;
            args.mCount = 3;
            args.mValues = values;
            ScriptCall(self->mSparkScript, &args);
        }
        fn_7F1D49C8(36, &at, &from, &range, 1.0f, 32.0f, 1.0f, 2.0f, &color, 14);
    }
    if (self->mTime > kTimeBlast) {
        Vec4 at = {0.0f, 1500.0f, -4250.0f, 1.0f};

        fn_7F205744(&at, 2);
        SoundStartWith(0x8AA, 0x3F, NULL, 0x1C, 0);
    }
    if (self->mTime > kTimeBlast) {
        self->mIsOn = 0;
        self->mTime = 0;
        self->mPoint = 0;
        self->mSmokes = 1;
    }
}

static void PowerBoardMessages(PowerBoard* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);
    s32 i;

    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsOn = 1;
            self->mTime = 0;
            break;
        }
        message++;
    }
}

static void PowerBoardHit(Target* attack, Target* target, void* data) {
    PowerBoard* self = data;

    if (self->mIsBroken == 0 && (target->mHit & 1) && (attack->mFlags & 1) && (attack->mKind & 0x40)) {
        Body* body = &self->mBody;

        fn_7F042AAC(body);
        fn_7F04272C(body, self->mBrokenModel, 2);
        self->mIsBroken = 1;
        if (self->mBrokenScript != 0) {
            ScriptCall(self->mBrokenScript, NULL);
        }
    }
}

static void PowerBoardUpdate(PowerBoard* self) {
    PowerBoardMessages(self);
    TargetSetPlace(&self->mTarget, &self->mControl.mPosition, gCurrentMap);
    fn_7F023F7C(&self->mControl, 1, 1, 1);
    fn_7F023170(&self->mControl);
    fn_7F0427FC(&self->mBody);
    if (self->mIsOn == 1) {
        if (self->mSounded == 0) {
            SoundStartWith(0x8A7, 0x3F, NULL, 0x1C, 0);
            SoundStartWith(0x8A8, 0x3F, NULL, 0x1C, 0);
            self->mSounded = 1;
        }
        PowerBoardShow(self);
    }
    if (self->mSmokes == 1) {
        PowerBoardSmoke(self);
    }
}

static void PowerBoardEnd(PowerBoard* self) {
    TargetEnd(&self->mTarget);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
}

static void PowerBoardInitTarget(PowerBoard* self, s32 map) {
    Vec4 middle;
    Vec4 min;
    Target* target = &self->mTarget;

    min.x = self->mBody.mObject->mModel->mMax.x;
    min.y = self->mBody.mObject->mModel->mMax.y;
    min.z = self->mBody.mObject->mModel->mMax.z;
    min.w = 1.0f;
    self->mSize.x = self->mBody.mObject->mModel->mMin.x;
    self->mSize.y = self->mBody.mObject->mModel->mMin.y;
    self->mSize.z = self->mBody.mObject->mModel->mMin.z;
    self->mSize.w = 1.0f;
    PSVEC4Subtract(&min, &self->mSize, &self->mSize);
    PSVEC4Scale(&self->mSize, &self->mSize, 0.5f);
    middle.x = 0.0f;
    middle.y = self->mSize.y / 2.0f;
    middle.z = 0.0f;
    middle.w = 1.0f;
    TargetInit(target, 0x2000001, map, 2, &self->mSize, &middle);
    TargetSetFunc(target, PowerBoardHit, self);
    TargetAdd(target);
}

/* The options: p, d place and rotation, m the two models, b, s scripts */
static s32 PowerBoardInit(PowerBoard* self, s32 name, s32 map) {
    Body* body = &self->mBody;
    Control* control = &self->mControl;
    s32 values[4];

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mControl.mPosition.x = values[0];
        self->mControl.mPosition.y = values[1];
        self->mControl.mPosition.z = values[2];
    } else {
        return -1;
    }
    if (ScriptFind('d') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mControl.mRotation.x = self->mControl.mTurn.x = values[0];
        self->mControl.mRotation.y = self->mControl.mTurn.y = values[1];
        self->mControl.mRotation.z = self->mControl.mTurn.z = values[2];
    } else {
        return -1;
    }
    if (ScriptFind('m') == NULL) {
        return -1;
    }
    self->mModel = ScriptNextNumber();
    self->mBrokenModel = ScriptNextNumber();
    if (self->mIsBroken == 0) {
        fn_7F04272C(body, self->mModel, 2);
    } else {
        fn_7F04272C(body, self->mBrokenModel, 2);
    }
    fn_7F023E5C(control, body);
    self->mBrokenScript = ScriptNumber('b', 0);
    self->mSparkScript = ScriptNumber('s', 0);
    ControlPlace(control, &self->mControl.mPosition, &self->mControl.mRotation);
    PowerBoardInitTarget(self, map);
    self->mIsOn = 0;
    self->mTime = 0;
    self->mSmokes = 0;
    self->mPoint = 0;
    self->mSounded = 0;
    return 0;
}

void* NewPowerBoard(s32 name, s32 map) {
    PowerBoard* self = ActorNew(6, 0x2000, sizeof(PowerBoard), 0);

    if (self != NULL) {
        self->mName = name;
        ActorSetFuncs(self, (ActorFunc)PowerBoardUpdate, (ActorFunc)PowerBoardEnd);
        if (PowerBoardInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
