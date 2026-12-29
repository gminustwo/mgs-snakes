#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/ObjectDraw.h"
#include "Engine/ViewClear.h"
#include "Game/Monitor.h"
#include "Sdk/GX.h"

/* When a monitor changes to another camera: the picture is drawn once more over itself, stretched up and down, and shrinks back. */

typedef struct MonitorSwitch {
    Actor mActor;                   /* 0x00 */
    DrawCall* mDraw;                /* 0x30 */
    s32 mShrinks;                   /* 0x34 */
    s32 mTopMost;                   /* 0x38  pixels beyond the edge of the screen */
    s32 mTop;                       /* 0x3C */
    s32 x40_;                       /* 0x40 */
    s32 mBottomMost;                /* 0x44 */
    s32 mBottom;                    /* 0x48 */
    s32 x4c_;                       /* 0x4C */
    s32 mSpeed;                     /* 0x50 */
    GXColor mColor;                 /* 0x54 */
} MonitorSwitch;
CHECK_SIZEOF(MonitorSwitch, 0x58);

/* pixels to sixteenths of them */
#define SCREEN_Y(y) ((y) * (448 * 16) / 448)

static void MonitorSwitchDraw(void* data) {
    MonitorSwitch* self = data;
    GXTexObj texture;
    u8* image;

    if (self != NULL && self->mColor.a > 0.0) {
        GXSetTexCopySrc(0, 0, 512, 448);
        if ((image = fn_8004C3D0()) != NULL) {
            fn_8004B588(4, 1);
            GXSetTexCopyDst(512, 448, kGXRgba8, 0);
            GXInitTexObj(&texture, image, 512, 448, kGXRgba8, 0, 0, 0);
        } else {
            image = fn_8004C6F0();
            fn_8004B784(4, 0);
            GXSetTexCopyDst(512, 448, 4, 0);
            GXInitTexObj(&texture, image, 512, 448, 4, 0, 0, 0);
        }
        GXCopyTex(image, 0);
        GXInitTexObjLOD(&texture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
        GXPixModeSync();
        GXLoadTexObj(&texture, 0);
        GXSetTevColor(1, self->mColor);
        GXSetZMode(1, 3, 0);
        fn_8004D870();
        fn_7F2EADBC(&texture, 0, SCREEN_Y(-self->mTop), 512 * 16, SCREEN_Y(self->mBottom + 448), self->mColor);
        fn_8004D990();
        GXSetZMode(1, 3, 1);
    }
}

static void MonitorSwitchUpdate(void* actor) {
    MonitorSwitch* self = actor;

    if (!self->mShrinks) {
        self->mTop += self->mSpeed * 2;
        self->mBottom += self->mSpeed * 2;
        if (self->mTop >= self->mTopMost) {
            self->mTop = self->mTopMost;
        }
        if (self->mBottom >= self->mBottomMost) {
            self->mBottom = self->mBottomMost;
        }
        if (self->mBottom == self->mBottomMost && self->mTop == self->mTopMost) {
            self->mShrinks = 1;
        }
    } else {
        self->mTop -= self->mSpeed;
        self->mBottom -= self->mSpeed;
        if (self->mTop <= 0) {
            self->mTop = 0;
        }
        if (self->mBottom <= 0) {
            self->mBottom = 0;
        }
        if (self->mBottom == 0 && self->mTop == 0) {
            ActorEnd(self);
        }
    }
}

static void MonitorSwitchEnd(void* actor) {
    MonitorSwitch* self = actor;

    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
}

static s32 MonitorSwitchInit(MonitorSwitch* self, s32 top, s32 bottom, s32 speed, s32 kind) {
    self->mShrinks = 0;
    self->mTopMost = top;
    self->mTop = 0;
    self->x40_ = 0;
    self->mBottomMost = bottom;
    self->mBottom = 0;
    self->x4c_ = 0;
    self->mSpeed = speed;
    self->mColor = (GXColor){255, 255, 255, 76};
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, fn_7F234510(kind));
    if (self->mDraw == NULL) {
        return -1;
    }
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, MonitorSwitchDraw, self);
    return 0;
}

void* NewMonitorSwitch(s32 top, s32 bottom, s32 speed, s32 kind) {
    MonitorSwitch* self = ActorNew(10, 0x2000, sizeof(MonitorSwitch), 0);

    if (self != NULL) {
        ActorSetFuncs(self, MonitorSwitchUpdate, MonitorSwitchEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (MonitorSwitchInit(self, top, bottom, speed, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
