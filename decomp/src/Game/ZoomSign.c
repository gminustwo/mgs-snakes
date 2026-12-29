#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Game/BlurPlane.h"
#include "Game/ZoomCamera.h"

/* What the screen shows while somebody zooms (a guess: the scale). It appears when a camera's zoom changes and fades 16 frames later. */

enum { kSignName = 0x815EE4 };

typedef struct ZoomSign {
    Actor mActor;                   /* 0x00 */
    Camera* mCamera;                /* 0x30  NULL: the first view's */
    void* mSign;                    /* 0x34 */
    f32 mZoom;                      /* 0x38 */
    s32 mTime;                      /* 0x3C  up to 16 while the zoom changes, then down */
    u8 x40_[0x1C];
} ZoomSign;
CHECK_SIZEOF(ZoomSign, 0x5C);

static void ZoomSignSend(s32 to, s32* words, s32 count) {
    Message message;

    message.mTo = to;
    message.mWords = words;
    message.mWordCount = count;
    MessageSend(&message);
}

static void ZoomSignUpdate(ZoomSign* self) {
    Camera* camera;
    s32 words[6];

    if (gPause) {
        return;
    }
    camera = self->mCamera;
    if (camera == NULL) {
        camera = ViewCamera(0);
    }
    if (AbsF(self->mZoom - camera->mZoom) > 0.01f) {
        if (self->mTime < 0) {
            self->mTime = 0;
        }
        if (self->mTime < 16) {
            self->mTime++;
        }
    } else if (self->mTime > 0) {
        if (--self->mTime == 0) {
            words[0] = 0;
            ZoomSignSend(kSignName, words, 1);
        }
    }
    if (self->mTime != 0) {
        words[0] = 2;
        words[1] = 0;
        words[2] = 0;
        words[4] = 100000;
        if (self->mTime < 8) {
            words[5] = 255 - (8 - self->mTime) * 36;
            words[3] = 19300 - self->mTime * 2400;
        } else {
            words[5] = 255;
            words[3] = 4100;
        }
        words[5] = 255;             /* it doesn't fade after all */
        words[3] = 4100;
        ZoomSignSend(kSignName, words, 6);
    }
    self->mZoom = camera->mZoom;
}

static void ZoomSignEnd(ZoomSign* self) {
}

void* fn_7F280274(Camera* camera) {
    s32 words[2];
    ZoomSign* self = ActorNew(7, 0x2000, sizeof(ZoomSign), 0xC4);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ZoomSignUpdate, (ActorFunc)ZoomSignEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mCamera = camera;
        if (camera == NULL) {
            self->mZoom = 2.0f;
        } else {
            self->mZoom = camera->mZoom;
        }
        self->mTime = 0;
        self->mSign = fn_7F2D7E0C(kSignName, 2, 1000, 1000);
        if (self->mSign == NULL) {
            return NULL;
        }
        ActorLink(self, self->mSign);
        words[0] = 0;
        ZoomSignSend(kSignName, words, 1);
    }
    return self;
}
