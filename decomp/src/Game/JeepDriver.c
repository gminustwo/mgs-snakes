#include "Engine/Ease.h"
#include "Engine/Light.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Jeep.h"
#include "Game/SoundPlace.h"

/* Who drives Snake's jeep: Meryl or Otacon. Sits on it, looks round at Snake, and does what gJeepChase.mDriver says. */

enum {                              /* its motions; what they show is a guess */
    kDriverMotionDrive = 0,
    kDriverMotionTurn = 1,          /* 1, 2 (stays so), 3: and back */
    kDriverMotionTurned = 2,
    kDriverMotionTurnBack = 3,
    kDriverMotionBrake = 7,         /* the same with 7, 8, 9 */
    kDriverMotionBraked = 8,
    kDriverMotionGo = 9,
    kDriverMotionStartle = 13
};

struct JeepDriver;
typedef void (*DriverFunc)(struct JeepDriver* self, s32 time);

typedef struct JeepDriver {
    ActorListEnd mActor;            /* 0x000  an actor's first fields */
    Control* mJeep;                 /* 0x020 */
    Matrix* mJeepMatrix;            /* 0x024 */
    u8 x28_[8];
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];
    Body mBody;                     /* 0x1C0 */
    Body mGlasses;                  /* 0x1EC  Otacon's (a guess). mObject NULL: none */
    u8 x218_[0xFC];
    Angles mHead;                   /* 0x314 */
    u8 x31c_[0x40];
    Lighting mLight;                /* 0x35C */
    s32 mName;                      /* 0x3DC */
    s32 mLook;                      /* 0x3E0  where mHead.y goes */
    u8 x3e4_[0xCC];
    DriverFunc mUpdate;             /* 0x4B0 */
    s32 x4b4_;
    s32 mTime;                      /* 0x4B8  of mUpdate */
    s32 x4bc_;
    s32 mMotion;                    /* 0x4C0 */
    s32 mOrders;                    /* 0x4C4  kDriverSits ... */
    u8 x4c8_[0x14];
    s16 mVoices[4];                 /* 0x4DC  startled, ?, looking round, ? */
    void* mHair;                    /* 0x4E4 */
    u8 x4e8_[8];
} JeepDriver;
CHECK_SIZEOF(JeepDriver, 0x4F0);
CHECK_OFFSETOF(JeepDriver, mLight, 0x35C);
CHECK_OFFSETOF(JeepDriver, mUpdate, 0x4B0);

enum { kNameMeryl = 0x45791, kNameOtacon = 0x721AF3 };

static Vec4 sSeatMeryl = {420.0f, 520.0f, -140.0f, 1.0f};
static Vec4 sSeatOtacon = {441.0f, 630.0f, -236.0f, 1.0f};
static Vec4 sGlasses = {-1.0f, 0.0f, 70.0f, 0.0f};

static void DriverObey(JeepDriver* self);
static s32 DriverNext(JeepDriver* self);
static void DriverIdle(JeepDriver* self, s32 time);
static void DriverLook(JeepDriver* self, s32 time);
static void DriverBrake(JeepDriver* self, s32 time);
static void DriverBraked(JeepDriver* self, s32 time);
static void DriverGo(JeepDriver* self, s32 time);
static void DriverTurn(JeepDriver* self, s32 time);
static void DriverTurned(JeepDriver* self, s32 time);
static void DriverTurnBack(JeepDriver* self, s32 time);
static void DriverStartle(JeepDriver* self, s32 time);
static void DriverRun(JeepDriver* self);
static void DriverSet(JeepDriver* self, DriverFunc update);
static void DriverMotion(JeepDriver* self, s32 motion, s32 frames);

static void JeepDriverUpdate(JeepDriver* self) {
    Object* object;
    Vec4* seat = gJeepChase.mIsOtacon ? &sSeatOtacon : &sSeatMeryl;
    Control* control;

    control = &self->mControl;
    DriverObey(self);
    fn_7F04291C(&self->mBody);
    self->mHead.y = EaseStep(self->mHead.y, self->mLook, 200);
    control->mTurn = gNoAngles;
    control->mRotation = control->mTurn;
    control->mPosition = *seat;
    fn_7F023170(control);
    TransformSet(self->mJeepMatrix);
    TransformMove(seat);
    fn_7F0429C4(&self->mBody);
    if (self->mGlasses.mObject != NULL) {
        TransformSet(&self->mBody.mObject->mParts[12].mMatrix);
        TransformMove(&sGlasses);
        TransformToObject(self->mGlasses.mObject);
    }
    object = self->mBody.mObject;
    control->mPosition.x = object->mMatrix.mRow[3].x;
    control->mPosition.y = object->mMatrix.mRow[3].y;
    control->mPosition.z = object->mMatrix.mRow[3].z;
    LightsAt(&self->mControl.mPosition, &self->mLight, &self->mBody.mObject->mLights);
    gJeepChase.mDriverHead[0] = self->mBody.mObject->mParts[12].mMatrix.mRow[3].x;
    gJeepChase.mDriverHead[1] = self->mBody.mObject->mParts[12].mMatrix.mRow[3].y;
    gJeepChase.mDriverHead[2] = self->mBody.mObject->mParts[12].mMatrix.mRow[3].z;
}

static s32 JeepDriverInit(JeepDriver* self, s32 name, s32 isOtacon) {
    Control* control = &self->mControl;
    Body* body;

    if (fn_7F022FB4(control, name, gCurrentMap, 0) < 0) {
        return -1;
    }
    control->mPosition = self->mJeep->mPosition;
    control->mRotation = self->mJeep->mRotation;
    body = &self->mBody;
    if (isOtacon == 0) {
        fn_7F04272C(body, 0xF13930, 0x1000122);
        self->mName = kNameMeryl;
        self->mVoices[0] = 0x78E;
        self->mVoices[1] = 0x78F;
        self->mVoices[2] = 0x790;
        self->mVoices[3] = 0x78E;
        self->mHair = fn_7F2FDAF0(0x3BF8E, 0x2916F0, 14, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 0x20, 1.5f);
        fn_7F042C2C(body, 1, 0xF06B6B, 0x20000);
        self->mGlasses.mObject = NULL;
    } else {
        fn_7F04272C(body, 0x6139B4, 0x1000122);
        self->mName = kNameOtacon;
        self->mVoices[0] = 0x791;
        self->mVoices[1] = 0x792;
        self->mVoices[2] = 0x793;
        self->mVoices[3] = 0x791;
        self->mHair = fn_7F2FDAF0(0xFBF96F, 0x29275E, 10, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 0x20, 1.6f);
        fn_7F042C2C(body, 1, 0x606BEF, 0x20000);
        fn_7F04272C(&self->mGlasses, 0xBCCEC, 0x12);
        fn_7F042B20(&self->mGlasses, &self->mLight);
        ObjectAttach(self->mBody.mObject, self->mGlasses.mObject);
    }
    fn_7F042B6C(body, &control->mStep);
    fn_7F042B20(body, &self->mLight);
    fn_7F042C94(body, 0, kDriverMotionDrive, 0, 0, 0);
    fn_7F04291C(&self->mBody);
    fn_7F023E5C(control, body);
    gJeepChase.mDriverBody = body;
    control->x40_ = 0;
    control->mFlags |= 1;
    return 0;
}

static void JeepDriverEnd(JeepDriver* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    if (self->mHair != NULL) {
        ActorEnd(self->mHair);
    }
    if (self->mGlasses.mObject != NULL) {
        ObjectDetach(self->mBody.mObject, self->mGlasses.mObject);
        fn_7F042AAC(&self->mGlasses);
    }
}

void* NewJeepDriver(Control* jeep, Matrix* matrix, s32 isOtacon) {
    JeepDriver* self = ActorNew(8, 0x2000, sizeof(JeepDriver), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)JeepDriverUpdate, (ActorFunc)JeepDriverEnd);
        self->mJeep = jeep;
        self->mJeepMatrix = matrix;
        if (JeepDriverInit(self, isOtacon ? kNameOtacon : kNameMeryl, isOtacon) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void DriverObey(JeepDriver* self) {
    self->mOrders = gJeepChase.mDriver;
    gJeepChase.mDriver &= ~0xFFFF;
    DriverRun(self);
}

/* Begins what it was told. 1: something */
static s32 DriverNext(JeepDriver* self) {
    s32 orders = self->mOrders;

    if (orders & kDriverStartles) {
        DriverSet(self, DriverStartle);
        return 1;
    }
    if (orders & kDriverSits) {
        DriverSet(self, DriverIdle);
        return 1;
    }
    if (orders & kDriverBrakes) {
        DriverSet(self, DriverBrake);
        return 1;
    }
    if (orders & kDriverTurns) {
        DriverSet(self, DriverTurn);
        return 1;
    }
    if (!(orders & kDriverDrives)) {
        DriverSet(self, DriverLook);
        return 1;
    }
    return 0;
}

static void DriverIdle(JeepDriver* self, s32 time) {
    if (time == 0) {
        DriverMotion(self, kDriverMotionDrive, 40);
    }
    if (DriverNext(self)) {
        return;
    }
}

/* While the jeep stands: its head follows Snake. */
static void DriverLook(JeepDriver* self, s32 time) {
    Vec4 way;
    s16 angles[4];
    s32 yaw;

    if (time == 0) {
        DriverMotion(self, kDriverMotionDrive, 40);
    }
    if ((gJeepChase.mSnake & 1) && RandomUnsigned(256) < 20 && !JeepChaseSpeaks()) {
        SoundPlayVolume(&self->mControl.mPosition, self->mVoices[2], 63);
    }
    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    FloatsToShorts((f32*)&way, angles);
    yaw = gSnakeControl->mRotation.y - self->mControl.mRotation.y - self->mJeep->mRotation.y;
    yaw &= 0xFFF;
    if (yaw & 0x800) {
        yaw -= 0x1000;
    }
    if (yaw < -0x400) {
        yaw = -0x400;
    }
    if (yaw > 0x400) {
        yaw = 0x400;
    }
    self->mLook = yaw;
    if (self->mOrders & kDriverDrives) {
        self->mLook = 0;
        if (!DriverNext(self)) {
            DriverSet(self, DriverIdle);
        }
    }
}

#define MOTION_ENDED(self) ((self)->mBody.mMotion->mLayers->mFlags & 4)

static void DriverBrake(JeepDriver* self, s32 time) {
    if (time == 0) {
        DriverMotion(self, kDriverMotionBrake, 40);
    }
    if (DriverNext(self)) {
        return;
    }
    if (MOTION_ENDED(self)) {
        DriverSet(self, DriverBraked);
    }
}

static void DriverBraked(JeepDriver* self, s32 time) {
    if (time == 0) {
        DriverMotion(self, kDriverMotionBraked, 0);
    }
    if (DriverNext(self)) {
        return;
    }
    if (!(self->mOrders & kDriverHolds)) {
        DriverSet(self, DriverGo);
    }
}

static void DriverGo(JeepDriver* self, s32 time) {
    if (time == 0) {
        DriverMotion(self, kDriverMotionGo, 40);
    }
    if (DriverNext(self)) {
        return;
    }
    if (MOTION_ENDED(self)) {
        DriverSet(self, DriverIdle);
    }
}

static void DriverTurn(JeepDriver* self, s32 time) {
    if (time == 0) {
        DriverMotion(self, kDriverMotionTurn, 40);
    }
    if (DriverNext(self)) {
        return;
    }
    if (MOTION_ENDED(self)) {
        DriverSet(self, DriverTurned);
    }
}

static void DriverTurned(JeepDriver* self, s32 time) {
    if (time == 0) {
        DriverMotion(self, kDriverMotionTurned, 0);
    }
    if (DriverNext(self)) {
        return;
    }
    if (!(self->mOrders & kDriverHolds)) {
        DriverSet(self, DriverTurnBack);
    }
}

static void DriverTurnBack(JeepDriver* self, s32 time) {
    if (time == 0) {
        DriverMotion(self, kDriverMotionTurnBack, 40);
    }
    if (DriverNext(self)) {
        return;
    }
    if (MOTION_ENDED(self)) {
        DriverSet(self, DriverIdle);
    }
}

static void DriverStartle(JeepDriver* self, s32 time) {
    if (time == 0) {
        DriverMotion(self, kDriverMotionStartle, 40);
        SoundPlayVolume(&self->mControl.mPosition, self->mVoices[0], 63);
    }
    if (MOTION_ENDED(self)) {
        DriverSet(self, DriverIdle);
    }
}

static void DriverRun(JeepDriver* self) {
    DriverFunc update = self->mUpdate;
    s32 time = self->mTime++;

    if (update == NULL) {
        update = self->mUpdate = DriverIdle;
        DriverMotion(self, kDriverMotionDrive, 40);
    }
    update(self, time);
}

static void DriverSet(JeepDriver* self, DriverFunc update) {
    self->mUpdate = update;
    self->mTime = 0;
    self->mControl.mTurn.x = self->mControl.mTurn.z = 0;
}

static void DriverMotion(JeepDriver* self, s32 motion, s32 frames) {
    self->mMotion = motion;
    fn_7F042C94(&self->mBody, 0, motion, 0, 0, frames);
}
