#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Pad.h"
#include "Engine/View.h"
#include "Game/Camera.h"
#include "Game/Monitor.h"
#include "Game/SceneCamera.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"
#include "Sound/Voice.h"

/* The player looks through a room's surveillance cameras: L2 and R2 change to another one, the directions turn it, circle and cross
   change its zoom. */

enum { kMonitorCameras = 5 };

typedef struct Monitor {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    u8 x34_[0xC];
    Camera mCamera;                 /* 0x040  the camera's pose, for the view to be tried */
    s32 mNumber;                    /* 0x10C  which of the cameras is shown */
    s32 mHasChanged;                /* 0x110  another one was chosen before */
    f32 mZoom;                      /* 0x114  a factor for the camera's */
    Angles mAngles;                 /* 0x118  how far the player has turned it; z isn't used */
    s32 mStarted;                   /* 0x120  vertical blanks */
    s32 x124_;                      /* 0x124  1000 */
    u8 x128_[4];
    Angles mStep;                   /* 0x12C  this frame's turn */
    f32 mPush;                      /* 0x134  0 to 1: how hard the direction is pressed */
    u8 mIsOn;                       /* 0x138  the pad works */
    u8 mZooms;                      /* 0x139  its sound is heard */
    u8 x13a_[6];
} Monitor;
CHECK_SIZEOF(Monitor, 0x140);
CHECK_OFFSETOF(Monitor, mNumber, 0x10C);

enum { kSoundZoom = 0x24, kSoundTurn = 0x5E, kSoundChange = 0x8A3 };

static s32 sCameraCount;
static Monitor* sMonitor;
s8 gMonitorIsRunning;
static struct MonitorCamera* sCameras[kMonitorCameras];

void MonitorGetAngles(Angles* to) {
    to->x = sMonitor->mAngles.x;
    to->y = sMonitor->mAngles.y;
    to->z = sMonitor->mAngles.z;
}

f32 MonitorZoom(void) {
    return sMonitor->mZoom;
}

s32 MonitorNumber(void) {
    return sMonitor->mNumber;
}

MonitorView* MonitorGetView(void) {
    return MonitorCameraView(sCameras[sMonitor->mNumber]);
}

s32 MonitorAddCamera(struct MonitorCamera* camera, s32 number) {
    sCameras[number] = camera;
    sCameraCount++;
    return 1;
}

void MonitorRemoveCamera(struct MonitorCamera* camera) {
    s32 i;

    for (i = 0; i < kMonitorCameras; i++) {
        if (sCameras[i] == camera) {
            sCameras[i] = NULL;
            return;
        }
    }
}

static void MonitorReadPad(Monitor* self) {
    s32 hasChanged = 0;

    self->mStep.x = 0;
    self->mStep.y = 0;
    self->mPush = 0.0f;
    if (!self->mIsOn) {
        return;
    }
    switch (gPads[0].mPressed & (kPadL2 | kPadR2)) {
    case kPadR2:
        hasChanged = 1;
        do {
            self->mNumber++;
            if (self->mNumber >= kMonitorCameras) {
                self->mNumber = 0;
            }
            SoundPlayAlways(63, kSoundChange);
        } while (sCameras[self->mNumber] == NULL);
        break;
    case kPadL2:
        hasChanged = 1;
        do {
            self->mNumber--;
            if (self->mNumber < 0) {
                self->mNumber = sCameraCount - 1;
            }
            SoundPlayAlways(63, kSoundChange);
        } while (sCameras[self->mNumber] == NULL);
        break;
    }
    if (hasChanged) {
        self->mZoom = 0.0f;
        self->mAngles.x = 0;
        self->mAngles.y = 0;
        if (!self->mHasChanged) {
            NewMonitorSwitch(100, 100, 10, 2);
            self->mHasChanged = 1;
        } else {
            NewMonitorSwitch(32, 64, 10, 2);
        }
    }
    switch (GvPads[0].mButtons & (kPadCircle | kPadCross)) {
    case kPadCircle:
        self->mZooms = 1;
        self->mZoom += 0.05f;
        if (self->mZoom > fn_7F1AA8DC(sCameras[self->mNumber])) {
            self->mZoom = fn_7F1AA8DC(sCameras[self->mNumber]);
        } else {
            SoundPlayAlways(63, kSoundZoom);
        }
        break;
    case kPadCross:
        self->mZooms = 1;
        self->mZoom -= 0.05f;
        if (self->mZoom < 0.0f) {
            self->mZoom = 0.0f;
        } else {
            SoundPlayAlways(63, kSoundZoom);
        }
        break;
    default:
        if (self->mZooms) {
            fn_800516D4(kSoundZoom, kSoundZoom, 12, 3, 0, 3);
        }
        self->mZooms = 0;
        break;
    }
    switch (GvPads[0].mButtons & (kPadUp | kPadDown)) {
    case kPadUp:
        self->mPush = GvPads[0].mPressures[2] / 255.0f;
        self->mStep.x = 10.0f * self->mPush;
        break;
    case kPadDown:
        self->mPush = GvPads[0].mPressures[3] / 255.0f;
        self->mStep.x = -10.0f * self->mPush;
        break;
    }
    switch (GvPads[0].mButtons & (kPadLeft | kPadRight)) {
    case kPadLeft:
        self->mPush = GvPads[0].mPressures[1] / 255.0f;
        self->mStep.y = 10.0f * self->mPush;
        break;
    case kPadRight:
        self->mPush = GvPads[0].mPressures[0] / 255.0f;
        self->mStep.y = -10.0f * self->mPush;
        break;
    }
}

/* Points before the division by w. 2: both ends of the line are beyond the same side of the view, 0: neither is, 1: it can't be said. */
static s32 PointsOutside(Vec4* points) {
    Vec4* at;
    s32 all = -1;
    s32 any = 0;
    s32 i;

    for (i = 0; i < 2; i++) {
        f32 w;
        s32 sides;

        at = &points[i];
        w = AbsF(at->w);
        sides = 0;
        if (at->x > w) {
            sides |= 1;
        }
        if (at->x < -w) {
            sides |= 2;
        }
        if (at->y > w) {
            sides |= 4;
        }
        if (at->y < -w) {
            sides |= 8;
        }
        if (at->z > w) {
            sides |= 0x10;
        }
        if (at->z < -w) {
            sides |= 0x20;
        }
        all &= sides;
        any |= sides;
    }
    if (all & 0x3F) {
        return 2;
    }
    return (any & 0x3F) != 0;
}

/* Beyond which sides of the square from -1 to 1 a point is. */
static s32 PointOutside(f32 x, f32 y) {
    u8 sides = 0;

    if (y > 1.0f) {
        sides |= 8;
    } else if (y < -1.0f) {
        sides |= 4;
    }
    if (x > 1.0f) {
        sides |= 2;
    } else if (x < -1.0f) {
        sides |= 1;
    }
    return sides;
}

/* A line and that square: 1 if some of it is inside, 2 if none is. It is cut off at the sides until that is clear. */
static s32 LineCrossesView(f32 x0, f32 y0, f32 x1, f32 y1) {
    u8 result = 0;
    u8 isDone = 0;
    u16 sides0, sides1, sides;
    f32 x, y;

    sides0 = PointOutside(x0, y0);
    sides1 = PointOutside(x1, y1);
    do {
        if (sides0 == 0 && sides1 == 0) {
            result = 1;
            isDone = 1;
        } else if (sides0 & sides1) {
            result = 2;
            isDone = 1;
        } else {
            sides = sides0 != 0 ? sides0 : sides1;
            if (sides & 8) {
                x = x0 + (1.0f - y0) * (x1 - x0) / (y1 - y0);
                y = 1.0f;
            } else if (sides & 4) {
                x = x0 + (-1.0f - y0) * (x1 - x0) / (y1 - y0);
                y = -1.0f;
            } else if (sides & 2) {
                y = y0 + (1.0f - x0) * (y1 - y0) / (x1 - x0);
                x = 1.0f;
            } else if (sides & 1) {
                y = y0 + (-1.0f - x0) * (y1 - y0) / (x1 - x0);
                x = -1.0f;
            }
            if (sides == sides0) {
                x0 = x;
                y0 = y;
                sides0 = PointOutside(x, y);
            } else {
                x1 = x;
                y1 = y;
                sides1 = PointOutside(x, y);
            }
        }
    } while (!isDone);
    return result;
}

/* 1: with these angles no edge of what the camera may show comes into the view. */
static s32 MonitorKeepsInside(Monitor* self, Angles angles, f32 zoom) {
    Channel channel;
    Vec4 corners[5];
    Vec4 seen[5];
    Matrix toView;
    Matrix product;
    Matrix view;
    Matrix projection;
    Matrix unit;
    s32 lines[5];
    Camera* camera;
    s32 i;

    camera = SceneCamera();
    memcpy(&channel, gChannels, sizeof(Channel));
    memcpy(&self->mCamera, camera, sizeof(Camera));
    SceneCameraLook(&self->mCamera, &view, angles);
    ViewSetup(&channel, &view, zoom);
    MTX44Transpose(&channel.mProjection, &projection);
    PSMTX44Identity(&unit);
    PSMTX44Concat(&projection, &channel.mViewTurned, &product);
    PSMTX44Concat(&product, &unit, &product);
    MatrixTranspose(&product, &toView);
    MonitorCameraCorners(sCameras[self->mNumber], corners);
    for (i = 0; i < 5; i++) {
        corners[i].w = 1.0f;
        MatrixApply(&toView, &corners[i], &seen[i]);
    }
    for (i = 0; i < 4; i++) {
        lines[i] = PointsOutside(&seen[i]);
    }
    if (lines[0] == 2 && lines[1] == 2 && lines[2] == 2 && lines[3] == 2) {
        return 1;
    }
    for (i = 0; i < 5; i++) {
        seen[i].w = 1.0f / AbsF(seen[i].w);
        seen[i].x *= seen[i].w;
        seen[i].y *= seen[i].w;
    }
    for (i = 0; i < 4; i++) {
        if (lines[i] != 2) {
            lines[i] = LineCrossesView(seen[i].x, seen[i].y, seen[i + 1].x, seen[i + 1].y);
        }
    }
    if (lines[0] == 2 && lines[1] == 2 && lines[2] == 2 && lines[3] == 2) {
        return 1;
    }
    return 0;
}

static void MonitorUpdate(void* actor) {
    Monitor* self = actor;
    MonitorView* view;
    Angles angles;

    SceneCamera();
    if (self->mNumber == -1) {
        return;
    }
    if (!(gPause & 6)) {
        MonitorReadPad(self);
    }
    view = MonitorGetView();
    self->mCamera.mEye = view->mEye;
    self->mCamera.mTarget = view->mTarget;
    self->mCamera.mZoom = view->mZoom;
    self->mCamera.mAngles.z = 4096.0f * view->mRoll / (2.0f * 3.1415937f);
    angles.x = self->mAngles.x + self->mStep.x;
    angles.y = self->mAngles.y + self->mStep.y;
    if (MonitorKeepsInside(self, angles, self->mCamera.mZoom)) {
        self->mAngles.x += self->mStep.x;
        self->mAngles.y += self->mStep.y;
        if (self->mPush) {
            SoundPlayAlways(63.0f * self->mPush, kSoundTurn);
        }
    }
    self->mCamera.mZoom *= self->mZoom;
}

static void MonitorEnd(void* self) {
    s32 i;

    sMonitor = NULL;
    gMonitorIsRunning = 0;
    sCameraCount = 0;
    for (i = 0; i < kMonitorCameras; i++) {
        sCameras[i] = NULL;
    }
}

static s32 MonitorInit(Monitor* self) {
    gMonitorIsRunning = 1;
    self->mNumber = 0;
    self->mHasChanged = 0;
    self->mStarted = gVBlankTotal;
    self->mZoom = 0.0f;
    self->x124_ = 1000;
    self->mIsOn = 1;
    self->mZooms = 0;
    return 0;
}

static s32 MonitorMessage(void* actor, s32 message, s32 value) {
    Monitor* self = actor;

    switch (message) {
    case 0:
        break;
    case 1:
        self->mIsOn = 1;
        break;
    case 2:
        self->mIsOn = 0;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewMonitor(s32 name) {
    Monitor* self;

    if (sMonitor != NULL) {
        return NULL;
    }
    self = ActorNew(2, 0x2000, sizeof(Monitor), 0);
    if (self != NULL) {
        ActorSetFuncs(self, MonitorUpdate, MonitorEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (MonitorInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, MonitorMessage);
        sMonitor = self;
    }
    return self;
}
