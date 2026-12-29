#include "Engine/Light.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Escort.h"
#include "Game/JeepGarage.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

/* Who drives the jeep out of the garage: Meryl or Otacon. An earlier form of Game/JeepDriver.c, which sits in the jeep of the chase. */

enum {                              /* its motions, as those of JeepDriver.c */
    kDriverMotionDrive = 0,
    kDriverMotionTurn = 1,          /* 1, 2 (stays so), 3: and back */
    kDriverMotionTurned = 2,
    kDriverMotionTurnBack = 3,
    kDriverMotionBrake = 7,         /* the same with 7, 8, 9 */
    kDriverMotionBraked = 8,
    kDriverMotionGo = 9,
    kDriverMotionStartle = 13
};

struct GarageDriver;
typedef void (*DriverFunc)(struct GarageDriver* self, s32 time);

typedef struct GarageDriver {
    ActorListEnd mActor;            /* 0x000  an actor's first fields */
    Control* mJeep;                 /* 0x020 */
    Matrix* mJeepMatrix;            /* 0x024 */
    u8 x28_[8];
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];
    Body mBody;                     /* 0x1C0 */
    Body mGlasses;                  /* 0x1EC  Otacon's (a guess). mObject NULL: none */
    u8 x218_[0x9C];
    Lighting mLight;                /* 0x2B4 */
    s32 mName;                      /* 0x334 */
    s32 mLook;                      /* 0x338  where Snake is; nothing turns there */
    u8 x33c_[0xC4];
    DriverFunc mUpdate;             /* 0x400 */
    s32 x404_;
    s32 mTime;                      /* 0x408  of mUpdate */
    s32 x40c_;
    s32 mMotion;                    /* 0x410 */
    s32 mOrders;                    /* 0x414  kDriverSits ... */
    u8 x418_[0x14];
    s16 mVoices[4];                 /* 0x42C  the first when startled */
    void* mHair;                    /* 0x434 */
    u8 x438_[8];
} GarageDriver;
CHECK_SIZEOF(GarageDriver, 0x440);
CHECK_OFFSETOF(GarageDriver, mLight, 0x2B4);
CHECK_OFFSETOF(GarageDriver, mUpdate, 0x400);

enum { kNameMeryl = 0x45791, kNameOtacon = 0x721AF3 };

static Vec4 sGlasses = {-1.0f, 0.0f, 70.0f, 0.0f};
static Vec4 sSeat;                  /* 80559660  from the jeep to the driver */


static void DriverRun(GarageDriver* self);
static void DriverIdle(GarageDriver* self, s32 time);
static void DriverLook(GarageDriver* self, s32 time);
static void DriverBrake(GarageDriver* self, s32 time);
static void DriverBraked(GarageDriver* self, s32 time);
static void DriverGo(GarageDriver* self, s32 time);
static void DriverTurn(GarageDriver* self, s32 time);
static void DriverTurned(GarageDriver* self, s32 time);
static void DriverTurnBack(GarageDriver* self, s32 time);
static void DriverStartle(GarageDriver* self, s32 time);
static void DriverSet(GarageDriver* self, DriverFunc update);
static void DriverMotion(GarageDriver* self, s32 motion, s32 frames);

static void DriverObey(GarageDriver* self) {
    self->mOrders = gGarageDriver;
    gGarageDriver &= ~0xFFFF;
    DriverRun(self);
}

/* Begins what it was told. 1: something */
static s32 DriverNext(GarageDriver* self) {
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
    if (orders & kDriverLooks) {
        DriverSet(self, DriverLook);
        return 1;
    }
    return 0;
}

static void DriverIdle(GarageDriver* self, s32 time) {
    if (time == 0) {
        DriverMotion(self, kDriverMotionDrive, 40);
    }
    if (DriverNext(self)) {
        return;
    }
}

/* Its head would follow Snake. */
static void DriverLook(GarageDriver* self, s32 time) {
    Vec4 way;
    s32 yaw;

    if (time == 0) {
        DriverMotion(self, kDriverMotionDrive, 40);
    }
    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    yaw = -YawOf(way.z, way.x) - self->mControl.mRotation.y;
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
    if (!(self->mOrders & kDriverLooks)) {
        DriverSet(self, DriverIdle);
        self->mLook = 0;
    }
}

#define MOTION_ENDED(self) ((self)->mBody.mMotion->mLayers->mFlags & 4)

static void DriverBrake(GarageDriver* self, s32 time) {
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

static void DriverBraked(GarageDriver* self, s32 time) {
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

static void DriverGo(GarageDriver* self, s32 time) {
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

static void DriverTurn(GarageDriver* self, s32 time) {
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

static void DriverTurned(GarageDriver* self, s32 time) {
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

static void DriverTurnBack(GarageDriver* self, s32 time) {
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

static void DriverStartle(GarageDriver* self, s32 time) {
    if (time == 0) {
        DriverMotion(self, kDriverMotionStartle, 40);
        SoundPlayVolume(&self->mControl.mPosition, self->mVoices[0], 100);
    }
    if (MOTION_ENDED(self)) {
        DriverSet(self, DriverIdle);
    }
}

static void DriverRun(GarageDriver* self) {
    DriverFunc update = self->mUpdate;
    s32 time = self->mTime++;

    if (update == NULL) {
        update = self->mUpdate = DriverIdle;
        DriverSet(self, DriverIdle);
    }
    update(self, time);
}

static void DriverSet(GarageDriver* self, DriverFunc update) {
    self->mUpdate = update;
    self->mTime = 0;
    self->mControl.mTurn.x = self->mControl.mTurn.z = 0;
}

static void DriverMotion(GarageDriver* self, s32 motion, s32 frames) {
    self->mMotion = motion;
    fn_7F042C94(&self->mBody, 0, motion, 0, 0, frames);
}

static void GarageDriverUpdate(GarageDriver* self) {
    Control* control = &self->mControl;
    Vec4 seat = sSeat;

    DriverObey(self);
    fn_7F04291C(&self->mBody);
    control->mTurn = gNoAngles;
    control->mRotation = control->mTurn;
    TransformMake(&lbl_7F493220, &self->mJeep->mRotation);
    TransformDirections(&seat, &seat, 1);
    seat.y *= -1.0f;
    control->mPosition = seat;
    TransformMake(&lbl_7F493220, &gNoAngles);
    TransformMake(&self->mJeep->mPosition, &self->mJeep->mRotation);
    TransformMove(&control->mPosition);
    TransformTurn(&control->mRotation);
    fn_7F0429C4(&self->mBody);
    if (self->mGlasses.mObject != NULL) {
        TransformSet(&self->mBody.mObject->mParts[12].mMatrix);
        TransformMove(&sGlasses);
        TransformToObject(self->mGlasses.mObject);
    }
    LightsAt((Vec4*)&self->mBody.mObject->mMatrix.mRow[3], &self->mLight, &self->mBody.mObject->mLights);
}

static s32 GarageDriverInit(GarageDriver* self, s32 name, s32 isOtacon) {
    Control* control = &self->mControl;
    Body* body;

    if (fn_7F022FB4(control, name, gCurrentMap, 0) < 0) {
        return -1;
    }
    control->mPosition = self->mJeep->mPosition;
    control->mRotation = self->mJeep->mRotation;
    PSVECSubtract(&control->mPosition, &lbl_805816FC, &sSeat);
    body = &self->mBody;
    if (isOtacon == 0) {
        fn_7F04272C(body, 0xF13930, 0x1000122);
        self->mName = kNameMeryl;
        self->mVoices[0] = 0x78E;
        self->mVoices[1] = 0x78F;
        self->mVoices[2] = 0x790;
        self->mVoices[3] = 0x78E;
        self->mHair = HairNew(0x3BF8E, 0x2916F0, 14, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.5f);
        fn_7F042C2C(body, 1, 0xF06B6B, 0x20000);
        self->mGlasses.mObject = NULL;
    } else {
        fn_7F04272C(body, 0x6139B4, 0x1000122);
        self->mName = kNameOtacon;
        self->mVoices[0] = 0x791;
        self->mVoices[1] = 0x792;
        self->mVoices[2] = 0x793;
        self->mVoices[3] = 0x791;
        self->mHair = HairNew(0xFBF96F, 0x29275E, 10, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.6f);
        fn_7F042C2C(body, 1, 0x606BEF, 0x20000);
        fn_7F04272C(&self->mGlasses, 0xBCCEC, 0x12);
        fn_7F042B20(&self->mGlasses, &self->mLight);
        ObjectAttach(self->mBody.mObject, self->mGlasses.mObject);
    }
    fn_7F042B20(body, &self->mLight);
    fn_7F042C94(body, 0, kDriverMotionDrive, 0, 0, 0);
    fn_7F04291C(&self->mBody);
    control->x40_ = -2;
    return 0;
}

static void GarageDriverEnd(GarageDriver* self) {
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

void* NewGarageDriver(Control* jeep, Matrix* matrix, s32 isOtacon) {
    GarageDriver* self = ActorNew(8, 0x2000, sizeof(GarageDriver), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GarageDriverUpdate, (ActorFunc)GarageDriverEnd);
        self->mJeep = jeep;
        self->mJeepMatrix = matrix;
        if (GarageDriverInit(self, 0x45793, isOtacon) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
