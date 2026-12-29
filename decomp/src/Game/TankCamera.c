#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/HudFlags.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/Tank.h"
#include "Game/TankCamera.h"
#include "Game/TrackDust.h"
#include "Runtime/String.h"

/* Films the fight with the tank: Snake from behind, and for a while what has just been hit. It has two cameras, one for the fight and one
   for such scenes. */

enum {                              /* TankCamera.mShows */
    kFight = 1,
    kFightFar = 2,                  /* Snake and the tank, when they are far apart */
    kTurret = 3,
    kHatch = 4,
    kHatchAgain = 5,                /* while Tank.mHatchTime runs */
    kTrack = 6,
    kArea1 = 7,                     /* Snake is in one of two places that have a view of their own */
    kArea2 = 8
};

typedef struct TankCamera {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    Angles mMin, mMax;              /* 0x20  where the camera may go, in kFight */
    Angles mFightAngles;            /* 0x30 */
    s32 mFightDistance;             /* 0x38 */
    Angles mFarMin, mFarMax;        /* 0x3C  in kFightFar */
    Angles mFarAngles;              /* 0x4C  not used */
    s32 mFarDistance;               /* 0x54 */
    s32 mNearMore;                  /* 0x58  so much farther away when the tank is near */
    s32 mNear;                      /* 0x5C */
    u32 mShows;                     /* 0x60 */
    Angles mAngles;                 /* 0x64  of a scene */
    Angles mTurn;                   /* 0x6C  added every frame */
    Angles mPlace;                  /* 0x74  what the scene shows: no angles, millimeters */
    u8 x7c_[0xC];
    s32 mDistance;                  /* 0x88 */
    u8 x8c_[4];
    s32 mAfter;                     /* 0x90  frames since a scene, counted down */
    s32 mFrames;                    /* 0x94 */
    u8 mLags;                       /* 0x98  follows only what is more than a meter away */
    u8 mEases;                      /* 0x99  0: goes there at once */
    Camera* mScene;                 /* 0x9C */
    Camera* mFight;                 /* 0xA0 */
} TankCamera;
CHECK_SIZEOF(TankCamera, 0xA4);

#define SNAKE_STANDS 0x0000020000000000LL           /* guesses */
#define SNAKE_SAFE 0x0002000000000000LL

enum { kPauseScene = 0x20000000, kHudScene = 0x33F, kPadScene = kPadOff | kPadOffByScript | kPadOffInPause };

extern TankCamera* gTankCamera;     /* 80557710 */


static void TankCameraUpdate(TankCamera* self);
static void TankCameraEnd(TankCamera* self);
static void ShowTurret(void);
static void ShowHatch(void);
static void ShowTrack(void);
static void ShowFightFar(void);
static void ShowFight(void);
static void CameraGo(Camera* camera, Vec4* eye, Vec4* target, s32 (*ease)(s32 from, s32 to));
static void Follow(Vec4* to, Vec4* from, Vec4* goal, Angles* min, Angles* max);
static void MatrixGetPose(Angles* place, Angles* angles, Matrix* matrix);

s32 TankCameraIsBusy(void) {
    if (gTankCamera == NULL) {
        return 0;
    }
    if (gTankCamera->mShows == kTrack) {
        return 1;
    }
    if (gTankCamera->mShows == kHatchAgain) {
        return 1;
    }
    return gTankCamera->mAfter > 30;
}

void* NewTankCamera(void) {
    TankCamera* self = ActorNew(0, 0x2000, sizeof(TankCamera), 0);
    char* at;

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)TankCameraUpdate, (ActorFunc)TankCameraEnd);
    if (ScriptFind('b')) {
        if ((at = ScriptMore()) != NULL) self->mMin.x = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mMin.y = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mMin.z = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mMax.x = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mMax.y = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mMax.z = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mFarMin.x = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mFarMin.y = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mFarMin.z = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mFarMax.x = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mFarMax.y = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mFarMax.z = ScriptValue(at);
    }
    if (ScriptFind('r')) {
        if ((at = ScriptMore()) != NULL) self->mFightAngles.x = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mFightAngles.y = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mFightAngles.z = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mFarAngles.x = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mFarAngles.y = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mFarAngles.z = ScriptValue(at);
    }
    if (ScriptFind('t')) {
        if ((at = ScriptMore()) != NULL) self->mFightDistance = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mFarDistance = ScriptValue(at);
        if ((at = ScriptMore()) != NULL) self->mNearMore = ScriptValue(at);
    }
    if (ScriptFind('o')) {
        if ((at = ScriptMore()) != NULL) self->mNear = ScriptValue(at);
    }
    self->mShows = kFight;
    gTankCamera = self;
    self->mScene = CameraNew(0xCDDA3A, 0, 1, 0);
    self->mFight = CameraNew(0x29D7BB, 0, 5, 0);
    return self;
}

void fn_7F02D178(s32 on) {
    Message message;
    s32 words[2];

    words[0] = on;
    message.mTo = 0xC8A28D;
    message.mWordCount = 2;
    message.mWords = words;
    words[1] = -1;
    MessageSend(&message);
}

/* The scene's camera takes over; Snake and the display wait. */
#define SCENE_BEGIN(status)                        \
    fn_7F02D178(0);                                \
    CameraSetKind(self->mScene, 1, 0x402);         \
    CameraSetDistance(self->mScene, 1000);         \
    CameraSetZoom(self->mScene, 2.0f);             \
    CameraSetBlend(self->mScene, 0, 0, 0, 0);      \
    self->mScene->mIsOn = 1;                       \
    self->mFight->mIsOn = 0;                       \
    gSnakeStatus |= (status);                      \
    gPads[0].mFlags |= kPadScene;                  \
    GameStatusSet(kPauseScene);                    \
    HudFlagsSet(kHudScene)

#define SCENE_OVER()                               \
    gPads[0].mFlags &= ~kPadScene;                 \
    gSnakeStatus &= ~SNAKE_STANDS;                 \
    GameStatusClear(kPauseScene);                  \
    HudFlagsClear(kHudScene)

/* It goes to its new place at once, or follows from where it is if it filmed the fight already. */
#define FIGHT_GOES(other)                          \
    if (self->mShows != (other)) {                 \
        self->mEases = 0;                          \
        gCameraFollowed[0] = gSnakePosition;       \
    } else {                                       \
        self->mEases = 1;                          \
    }

#define FIGHT_LAGS(other)                                           \
    if (self->mFight->mFramesIn != 0 || self->mShows != (other)) {  \
        self->mLags = 0;                                            \
    } else {                                                        \
        self->mLags = 1;                                            \
    }

static void TankCameraUpdate(TankCamera* self) {
    Vec4 pose;
    Vec4 eye, target;
    Angles place;
    s32 inArea = 0;

    if (gTank == NULL || gTank->mState == 6) {
        ActorEnd(self);
        return;
    }
    self->mFrames++;
    if (self->mShows != kTurret) {
        gTank->mParts[1]->mFlags &= ~0x3000;
        gTank->mParts[2]->mFlags &= ~0x3000;
    }
    if (gTank->xdf4_ == 2) {
        if (self->mShows != kTurret) {
            memset(&place, 0, sizeof(Angles));
            memset(&self->mAngles, 0, sizeof(Angles));
            MatrixGetPose(&place, &self->mAngles, &gTank->mBody.mObject->mParts[3].mMatrix);
            self->mAngles.x = gTank->mTurns[3].x;
            self->mAngles.y = gTank->mTurns[3].y;
            self->mAngles.z = gTank->mTurns[3].z;
            memset(&self->mTurn, 0, sizeof(Angles));
            memset(&self->mPlace, 0, sizeof(Angles));
            self->mFrames = 0;
            self->mLags = 0;
            self->mEases = 0;
            self->mAngles.x += 195;
            self->mAngles.y -= 400;
            self->mAngles.z = 0;
            self->mTurn.x = 0;
            self->mTurn.y = -1;
            self->mDistance = 4000;
            gTank->mParts[1]->mFlags |= 0x3000;
            gTank->mParts[2]->mFlags |= 0x3000;
            SCENE_BEGIN(SNAKE_STANDS);
            self->mScene->mFramesIn = 0xFFFF;
            fn_7F026B44(self->mScene->mView);
        } else {
            self->mEases = 1;
        }
        self->mShows = kTurret;
        ShowTurret();
    } else if (gTank->xdf4_ == 3) {
        if (self->mShows != kHatch) {
            MatrixGetPose(&place, &self->mAngles, &gTank->mBody.mObject->mParts[12].mMatrix);
            memset(&self->mTurn, 0, sizeof(Angles));
            memset(&self->mPlace, 0, sizeof(Angles));
            self->mFrames = 0;
            self->mLags = 0;
            self->mEases = 0;
            self->mAngles.x -= 142;
            self->mAngles.z = 0;
            self->mTurn.x = 1;
            self->mTurn.y = 3;
            self->mDistance = 3000;
            SCENE_BEGIN(SNAKE_STANDS);
            self->mScene->mBlendIn = ShowHatch;
            self->mScene->mFramesIn = 0xFFFF;
            fn_7F026B44(self->mScene->mView);
        } else {
            self->mEases = 1;
        }
        self->mShows = kHatch;
        ShowHatch();
    } else if (gTank->mHatchTime != 0) {
        if (self->mShows != kHatchAgain) {
            MatrixGetPose(&place, &self->mAngles, &gTank->mBody.mObject->mParts[12].mMatrix);
            memset(&self->mTurn, 0, sizeof(Angles));
            memset(&self->mPlace, 0, sizeof(Angles));
            self->mFrames = 0;
            self->mLags = 0;
            self->mEases = 0;
            self->mAngles.x -= 768;
            self->mAngles.y += 256;
            self->mAngles.z = 0;
            self->mTurn.x = 0;
            self->mTurn.y = 0;
            self->mDistance = 3000;
            SCENE_BEGIN(SNAKE_STANDS | SNAKE_SAFE);
            self->mScene->mBlendIn = ShowHatch;
            self->mScene->mFramesIn = 0xFFFF;
            fn_7F026B44(self->mScene->mView);
        } else {
            self->mEases = 1;
        }
        self->mShows = kHatchAgain;
        ShowHatch();
        gTank->mHatchTime--;
        if (gTank->mHatchTime <= 0) {
            gTank->mHatchTime = 0;
            self->mScene->mIsOn = 0;
            self->mFight->mIsOn = 1;
            fn_7F026B44(self->mFight->mView);
            fn_7F02D178(1);
            gPads[0].mFlags &= ~kPadScene;
            self->mAfter = 60;
            gSnakeStatus &= ~SNAKE_STANDS;
            GameStatusClear(kPauseScene);
            HudFlagsClear(kHudScene);
        }
    } else if (gTank->mTrackTime != 0) {
        if (self->mShows != kTrack) {
            if (gTank->mTrackSide == -1) {
                MatrixGetPose(&place, &self->mAngles, &gTank->mLeft[0].mObject->mMatrix);
            } else {
                MatrixGetPose(&place, &self->mAngles, &gTank->mRight[0].mObject->mMatrix);
            }
            memset(&self->mTurn, 0, sizeof(Angles));
            memset(&self->mPlace, 0, sizeof(Angles));
            self->mFrames = 0;
            self->mLags = 0;
            self->mEases = 0;
            self->mAngles.x -= 128;
            self->mAngles.y -= gTank->mTrackSide * 1024;
            self->mAngles.z = 0;
            self->mTurn.x = 0;
            self->mTurn.y = 0;
            self->mDistance = 4000;
            SCENE_BEGIN(SNAKE_STANDS | SNAKE_SAFE);
            self->mScene->mBlendIn = ShowHatch;
            self->mScene->mFramesIn = 0xFFFF;
            fn_7F026B44(self->mScene->mView);
        } else {
            self->mEases = 1;
        }
        self->mShows = kTrack;
        ShowTrack();
        gTank->mTrackTime--;
        if (gTank->mTrackTime <= 0) {
            gTank->mTrackTime = 0;
            self->mScene->mIsOn = 0;
            self->mFight->mIsOn = 1;
            fn_7F026B44(self->mFight->mView);
            fn_7F02D178(1);
            gPads[0].mFlags &= ~kPadScene;
            self->mAfter = 60;
            gSnakeStatus &= ~SNAKE_STANDS;
            GameStatusClear(kPauseScene);
            HudFlagsClear(kHudScene);
        }
    } else if (fn_7F173A00(gSnakeControl, 0x2EDB23)) {
        Angles angles = {950, 2049, 0, 1};
        s32 distance = EaseBy8(self->mFight->mDistance, 10285);

        if (self->mShows != kArea2) {
            SCENE_OVER();
            fn_7F02D178(1);
            self->mScene->mIsOn = 0;
            self->mFight->mIsOn = 1;
            FIGHT_GOES(kFight);
        } else {
            self->mEases = 1;
        }
        FIGHT_LAGS(kFight);
        self->mShows = kArea2;
        CameraSetDistance(self->mFight, distance);
        CameraSetBlend(self->mFight, 2, 2, 0, 0);
        CameraPlaceEye((Camera*)&pose, &gSnakePosition, &angles, &distance);
        CameraGo(gTankCamera->mFight, &pose, &gSnakePosition, EaseBy4);
    } else if (fn_7F173A00(gSnakeControl, 0x85EB0C)) {
        Vec4 eye = {6788.0f, 9765.0f, -17796.0f, 1.0f};
        Vec4 target = {6808.0f, 468.0f, -22193.0f, 1.0f};

        if (self->mShows != kArea1) {
            SCENE_OVER();
            fn_7F02D178(1);
            self->mScene->mIsOn = 0;
            self->mFight->mIsOn = 1;
            FIGHT_GOES(kFight);
        } else {
            self->mEases = 1;
        }
        FIGHT_LAGS(kFight);
        self->mShows = kArea1;
        CameraSetKind(self->mFight, 1, 0x402);
        CameraSetBlend(self->mFight, 1, 1, 0, 0);
        CameraGo(gTankCamera->mFight, &eye, &target, EaseBy4);
    } else {
        if (!fn_7F173A00(gSnakeControl, 0xC83684)) {
            inArea = -1;
        }
        CameraSetBlend(self->mFight, 0, 0, 0, 0);
        if (inArea < 0 && gTank->mDistance > gTank->mCameraDistance && gSnakePosition.z > gTank->mControl.mPosition.z
            && gSnakePosition.z < 13318.0f) {
            if (self->mShows != kFightFar) {
                fn_7F02D178(1);
                self->mFrames = 0;
                FIGHT_GOES(kFight);
                SCENE_OVER();
                self->mScene->mIsOn = 0;
                self->mFight->mIsOn = 1;
                CameraSetKind(self->mFight, 1, 0x402);
                CameraSetDistance(self->mFight, 1000);
                CameraSetZoom(self->mFight, 2.0f);
                fn_7F026B44(self->mFight->mView);
            } else {
                self->mEases = 1;
            }
            FIGHT_LAGS(kFight);
            self->mShows = kFightFar;
            ShowFightFar();
        } else {
            if (self->mShows != kFight) {
                fn_7F02D178(1);
                self->mFrames = 0;
                FIGHT_GOES(kFightFar);
                SCENE_OVER();
                CameraSetKind(self->mFight, 1, 0x402);
                CameraSetDistance(self->mFight, 1000);
                CameraSetZoom(self->mFight, 2.0f);
                CameraSetBlend(self->mFight, 0, 0, 0, 0);
                self->mScene->mIsOn = 0;
                self->mFight->mIsOn = 1;
                CameraSetBlend(self->mFight, 0, 0, 0, 0);
                self->mFight->mBlendIn = ShowFight;
                self->mFight->mFramesIn = 0xFFFF;
                fn_7F026B44(self->mFight->mView);
            } else {
                self->mEases = 1;
            }
            FIGHT_LAGS(kFightFar);
            self->mShows = kFight;
            ShowFight();
        }
    }
    if (self->mAfter > 0) {
        self->mAfter--;
        if (self->mAfter == 0) {
            gSnakeStatus &= ~SNAKE_SAFE;
        }
    }
    ViewChange(gTankCamera->mScene->mView);
    ViewChange(gTankCamera->mFight->mView);
}

static void TankCameraEnd(TankCamera* self) {
    gSnakeStatus &= ~SNAKE_SAFE;
    gTankCamera = NULL;
}

#define TURN_ON()                                      \
    gTankCamera->mAngles.x += gTankCamera->mTurn.x;    \
    gTankCamera->mAngles.y += gTankCamera->mTurn.y;    \
    gTankCamera->mAngles.z += gTankCamera->mTurn.z

/* The turret from ahead, wherever it turns. */
static void ShowTurret(void) {
    Vec4 eye, target;
    Vec4 offset;

    TransformMake(&lbl_7F493220, &gTankCamera->mAngles);
    offset = lbl_7F493220;
    offset.z = gTankCamera->mDistance;
    TransformPoints(&offset, &offset, 1);
    TransformSet(&gTank->mBody.mObject->mParts[3].mMatrix);
    TransformPoints(&offset, &offset, 1);
    offset.x -= gTank->mBody.mObject->mParts[3].mMatrix.mRow[3].x;
    offset.y -= gTank->mBody.mObject->mParts[3].mMatrix.mRow[3].y;
    offset.z -= gTank->mBody.mObject->mParts[3].mMatrix.mRow[3].z;
    gTankCamera->mPlace.x = gTank->mParts[6]->mMatrix.mRow[3].x;
    gTankCamera->mPlace.y = gTank->mParts[6]->mMatrix.mRow[3].y;
    gTankCamera->mPlace.z = gTank->mParts[6]->mMatrix.mRow[3].z;
    gTankCamera->mPlace.y += 500;
    eye.x = gTankCamera->mPlace.x + offset.x;
    eye.y = gTankCamera->mPlace.y + offset.y;
    eye.z = gTankCamera->mPlace.z + offset.z;
    target.x = gTankCamera->mPlace.x;
    target.y = gTankCamera->mPlace.y;
    target.z = gTankCamera->mPlace.z;
    CameraGo(gTankCamera->mScene, &eye, &target, EaseBy2);
    TURN_ON();
}

static void ShowHatch(void) {
    Vec4 eye, target;
    Vec4 offset;

    TransformMake(&lbl_7F493220, &gTankCamera->mAngles);
    offset = lbl_7F493220;
    offset.z = gTankCamera->mDistance;
    TransformPoints(&offset, &offset, 1);
    gTankCamera->mPlace.x = gTank->mParts[10]->mMatrix.mRow[3].x;
    gTankCamera->mPlace.y = gTank->mParts[10]->mMatrix.mRow[3].y;
    gTankCamera->mPlace.z = gTank->mParts[10]->mMatrix.mRow[3].z;
    gTankCamera->mPlace.y += 700.0f;
    eye.x = gTankCamera->mPlace.x + offset.x;
    eye.y = gTankCamera->mPlace.y + offset.y;
    eye.z = gTankCamera->mPlace.z + offset.z;
    target.x = gTankCamera->mPlace.x;
    target.y = gTankCamera->mPlace.y;
    target.z = gTankCamera->mPlace.z;
    CameraGo(gTankCamera->mScene, &eye, &target, EaseBy2);
    TURN_ON();
}

static void ShowTrack(void) {
    Vec4 eye, target;
    Vec4 offset;

    TransformMake(&lbl_7F493220, &gTankCamera->mAngles);
    offset = lbl_7F493220;
    offset.z = gTankCamera->mDistance;
    TransformPoints(&offset, &offset, 1);
    gTankCamera->mPlace.x = gTank->mTrackHit->x;
    gTankCamera->mPlace.y = 150.0f + gTank->mTrackHit->y;
    gTankCamera->mPlace.z = gTank->mTrackHit->z;
    eye.x = gTankCamera->mPlace.x + offset.x;
    eye.y = gTankCamera->mPlace.y + offset.y;
    eye.z = gTankCamera->mPlace.z + offset.z;
    target.x = gTankCamera->mPlace.x;
    target.y = gTankCamera->mPlace.y;
    target.z = gTankCamera->mPlace.z;
    CameraGo(gTankCamera->mScene, &eye, &target, EaseBy2);
    if (gTank->mTrackTime == 50) {
        ExplodeAt(&target);
    }
    TURN_ON();
}

/* Snake in front, the tank behind. */
static void ShowFightFar(void) {
    Vec4 eye, target;
    Vec4 offset;
    Angles angles = {-256, 0, 0, 0};

    TransformMake(&lbl_7F493220, &angles);
    offset = lbl_7F493220;
    offset.z = gTankCamera->mFarDistance;
    if (gTank->mDistance <= gTankCamera->mNear) {
        offset.z += gTankCamera->mNearMore;
    }
    TransformPoints(&offset, &offset, 1);
    eye.x = gSnakePosition.x + offset.x;
    eye.y = gSnakePosition.y + offset.y;
    eye.z = gSnakePosition.z + offset.z;
    Follow(&eye, &gTankCamera->mFight->mEye, &eye, &gTankCamera->mFarMin, &gTankCamera->mFarMax);
    target.x = (gSnakePosition.x + gTank->mControl.mPosition.x) / 2.0f;
    target.y = (gSnakePosition.y + gTank->mControl.mPosition.y) / 2.0f;
    target.z = (gSnakePosition.z + gTank->mControl.mPosition.z) / 2.0f;
    CameraGo(gTankCamera->mFight, &eye, &target, EaseBy16);
    if (gTankCamera->mFight->mTarget.z <= gTankCamera->mFight->mEye.z) {
        gTankCamera->mFight->mTarget.z -= 1.0f;
    }
}

static void ShowFight(void) {
    Vec4 eye, target;
    Vec4 offset;

    memset(&offset, 0, sizeof(Vec4));
    offset.z = gTankCamera->mFightDistance;
    if (gTank->mDistance <= gTankCamera->mNear) {
        Angles angles = {-768, 0, 0, 0};

        TransformMake(&lbl_7F493220, &angles);
        offset.z += gTankCamera->mNearMore;
    } else {
        TransformMake(&lbl_7F493220, &gTankCamera->mFightAngles);
    }
    TransformPoints(&offset, &offset, 1);
    eye.x = gSnakePosition.x + offset.x;
    eye.y = gSnakePosition.y + offset.y;
    eye.z = gSnakePosition.z + offset.z;
    Follow(&eye, &gTankCamera->mFight->mEye, &eye, &gTankCamera->mMin, &gTankCamera->mMax);
    target.x = gSnakePosition.x;
    target.y = gSnakePosition.y;
    target.z = gSnakePosition.z;
    Follow(&target, &gCameraFollowed[0], &target, &gTankCamera->mMin, &gTankCamera->mMax);
    target.x = eye.x;
    CameraGo(gTankCamera->mFight, &eye, &target, EaseBy8);
    if (gTankCamera->mFight->mTarget.z <= gTankCamera->mFight->mEye.z) {
        gTankCamera->mFight->mTarget.z -= 1.0f;
    }
}

#define AT_LEAST(x, low) (x) = (x) > (low) ? (x) : (low)
#define AT_MOST(x, high) (x) = (x) < (high) ? (x) : (high)

/* A step of the way there. */
static void CameraGo(Camera* camera, Vec4* eye, Vec4* target, s32 (*ease)(s32 from, s32 to)) {
    AT_LEAST(eye->x, gTankCamera->mMin.x);
    AT_MOST(eye->x, gTankCamera->mMax.x);
    AT_LEAST(eye->y, gTankCamera->mMin.y);
    AT_MOST(eye->y, gTankCamera->mMax.y);
    AT_LEAST(eye->z, gTankCamera->mMin.z);
    AT_MOST(eye->z, gTankCamera->mMax.z);
    AT_LEAST(target->x, gTankCamera->mMin.x);
    AT_MOST(target->x, gTankCamera->mMax.x);
    AT_LEAST(target->y, gTankCamera->mMin.y);
    AT_MOST(target->y, gTankCamera->mMax.y);
    AT_LEAST(target->z, gTankCamera->mMin.z);
    AT_MOST(target->z, gTankCamera->mMax.z);
    if (!gTankCamera->mEases) {
        camera->mEye.x = eye->x;
        camera->mEye.y = eye->y;
        camera->mEye.z = eye->z;
        camera->mTarget.x = target->x;
        camera->mTarget.y = target->y;
        camera->mTarget.z = target->z;
    }
    camera->mEye.x = ease(camera->mEye.x, eye->x);
    camera->mEye.y = ease(camera->mEye.y, eye->y);
    camera->mEye.z = ease(camera->mEye.z, eye->z);
    camera->mTarget.x = ease(camera->mTarget.x, target->x);
    camera->mTarget.y = ease(camera->mTarget.y, target->y);
    camera->mTarget.z = ease(camera->mTarget.z, target->z);
}

#define FOLLOW(at, goal)                                 \
    if (!gTankCamera->mLags) {                           \
        (at) += (goal) - (at);                           \
    } else if ((goal) - (at) > 1000.0f) {                \
        (at) += (goal) - (at) - 1000.0f;                 \
    } else if ((at) - (goal) > 1000.0f) {                \
        (at) += 1000.0f + ((goal) - (at));               \
    }

/* From one place to another, or only so far that it is a meter away; within the box. */
static void Follow(Vec4* to, Vec4* from, Vec4* goal, Angles* min, Angles* max) {
    Vec4 at;

    at.x = from->x;
    at.y = from->y;
    at.z = from->z;
    FOLLOW(at.x, goal->x);
    FOLLOW(at.y, goal->y);
    FOLLOW(at.z, goal->z);
    AT_LEAST(at.x, min->x);
    AT_MOST(at.x, max->x);
    AT_LEAST(at.y, min->y);
    AT_MOST(at.y, max->y);
    AT_LEAST(at.z, min->z);
    AT_MOST(at.z, max->z);
    *to = at;
}

/* Where a matrix puts things, and which way its z axis points. */
static void MatrixGetPose(Angles* place, Angles* angles, Matrix* matrix) {
    Matrix before;
    Vec4 origin, ahead;
    f32 x, y, z;

    TransformGet(&before);
    x = matrix->mRow[3].x;
    y = matrix->mRow[3].y;
    z = matrix->mRow[3].z;
    place->x = x;
    place->y = y;
    place->z = z;
    TransformSet(matrix);
    origin.x = 0.0f;
    origin.y = 0.0f;
    origin.z = 0.0f;
    ahead.x = 0.0f;
    ahead.y = 0.0f;
    ahead.z = 100.0f;
    TransformPoints(&origin, &origin, 1);
    TransformPoints(&ahead, &ahead, 1);
    ahead.x -= origin.x;
    ahead.y -= origin.y;
    ahead.z -= origin.z;
    angles->x = -YawOf(ahead.y, SqrtAbs(ahead.x * ahead.x + ahead.z * ahead.z));
    angles->y = YawOf(ahead.x, ahead.z);
    angles->z = 0;
    TransformSet(&before);
}
