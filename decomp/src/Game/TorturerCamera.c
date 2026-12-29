#include "Engine/Message.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Torturer.h"
#include "Sdk/MTX.h"

/* The camera of the scene with the torture machine goes where messages tell it to. */

enum { kTorturerCameraName = 0xF02D84 };

/* The first word of a message */
enum {
    kCameraOn = 0,
    kCameraSpeeds = 1,              /* the eye's and the target's */
    kCameraPlaces = 2,              /* the target's and the eye's */
    kCameraOff = 3
};

enum { kMovedX = -5800, kMovedZ = 500 };       /* from the messages' places to the map's (a guess) */

static s32 sIsReady;                /* 80559458 */
static s32 sMessageCount;           /* 8055945C */
static Message* sMessages;          /* 80559460 */
static Vec4 sTargetGoal;            /* 80559464  w: how far it goes in a frame, below 0: at once */
static Vec4 sEyeGoal;               /* 80559474 */
static Vec4 sTarget;                /* 80559484 */
static Vec4 sEye;                   /* 80559494 */

static void TorturerCameraMove(void) {
    Vec4 way;
    Vec4 step;
    s32 speed;
    s32 length;
    Camera* shown;

    if (sIsReady == 0) {
        return;
    }
    speed = sEyeGoal.w;
    if (speed < 0) {
        sEye = sEyeGoal;
    } else {
        VecSubtract(&sEyeGoal, &sEye, &way);
        length = VecLength(&way);
        if (length > speed) {
            VecSetLength(&way, &step, length, speed);
            PSVEC4Add(&step, &sEye, &sEye);
        }
    }
    speed = sTargetGoal.w;
    if (speed < 0) {
        sTarget = sTargetGoal;
    } else {
        VecSubtract(&sTargetGoal, &sTarget, &way);
        length = VecLength(&way);
        if (length > speed) {
            VecSetLength(&way, &step, length, speed);
            PSVEC4Add(&step, &sTarget, &sTarget);
        }
    }
    gTorturer->mCamera->mTarget = sTarget;
    gTorturer->mCamera->mEye = sEye;
    shown = ViewCamera(gTorturer->mCamera->mView);
    if ((gTorturer->mCamera->mIsOn || shown == gTorturer->mCamera)
        && (gTorturer->mCamera->mPriority <= shown->mPriority
            || (gTorturer->mCamera->mPriority == shown->mPriority && gTorturer->mCamera->mStarted <= shown->mStarted))) {
        ViewChange(gTorturer->mCamera->mView);
    } else if (gCameraWork->mViews[gTorturer->mCamera->mView].mFlags & 0x1000) {
        ViewChange(gTorturer->mCamera->mView);
    }
}

static void TorturerCameraStart(void) {
    if (sIsReady == 0) {
        TorturerCameraMove();
        sIsReady = 1;
    }
}

void fn_7F0A2920(Torturer* self) {
    s32 i;
    Message* message;

    TorturerCameraMove();
    sMessageCount = MessagesFor(kTorturerCameraName, &sMessages);
    if (sMessageCount == 0) {
        return;
    }
    message = sMessages + sMessageCount - 1;
    for (i = sMessageCount; i > 0; i--, message--) {
        s32* words = message->mWords;
        s32 count = message->mWordCount;

        switch (words[0]) {
        case kCameraPlaces:
            if (count == 7) {
                sEyeGoal.x = words[4] + kMovedX;
                sEyeGoal.y = words[5];
                sEyeGoal.z = words[6] + kMovedZ;
                sTargetGoal.x = words[1] + kMovedX;
                sTargetGoal.y = words[2];
                sTargetGoal.z = words[3] + kMovedZ;
            }
            break;
        case kCameraSpeeds:
            if (count >= 3) {
                sEyeGoal.w = words[1];
                sTargetGoal.w = words[2];
            }
            break;
        case kCameraOn:
            TorturerCameraStart();
            gTorturer->mCamera->mIsOn = 1;
            break;
        case kCameraOff:
            gTorturer->mCamera->mIsOn = 0;
            break;
        }
    }
}
