#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Game/Monitor.h"
#include "Game/SceneActors.h"

/* A surveillance camera that the player can look through (Game/Monitor.h). */

typedef struct MonitorCamera {
    Actor mActor;                   /* 0x00 */
    MonitorView* mView;             /* 0x30 */
    Matrix mMatrix;                 /* 0x34 */
    f32 mZoom, mRoll;               /* 0x74 */
    s32 mNumber;                    /* 0x7C */
    f32 x80_;                       /* 0x80 */
    Vec4 mCorners[4];               /* 0x84 */
} MonitorCamera;
CHECK_SIZEOF(MonitorCamera, 0xC4);

MonitorView* MonitorCameraView(MonitorCamera* self) {
    return self->mView;
}

s32 fn_7F1AA8DC(MonitorCamera* self) {
    return self->x80_;
}

/* All the way round: the first one again at the end. */
void MonitorCameraCorners(MonitorCamera* self, Vec4* to) {
    to[0] = self->mCorners[0];
    to[1] = self->mCorners[1];
    to[2] = self->mCorners[2];
    to[3] = self->mCorners[3];
    to[4] = self->mCorners[0];
}

void MonitorCameraUpdate(MonitorCamera* self) {
}

void MonitorCameraEnd(MonitorCamera* self) {
    MonitorRemoveCamera(self);
    if (self->mView != NULL) {
        MemoryFreeLater(self->mView);
    }
}

s32 MonitorCameraMessage(MonitorCamera* self, s32 message, s32* words) {
    Matrix matrix;
    Vec4 ahead = {0.0f, 0.0f, -100.0f, 1.0f};

    switch (message) {
    case 0x8000:
        matrix = *(Matrix*)words;
        self->mView->mEye = matrix.mRow[3];
        MatrixApply(&matrix, &ahead, &self->mView->mTarget);
        break;
    case 0:
    case 1:
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

s32 MonitorCameraInit(MonitorCamera* self, Matrix* at, f32 zoom, f32 roll, s32 number, f32 f3, Vec4* a, Vec4* b, Vec4* c, Vec4* d) {
    Vec4 ahead = {0.0f, 0.0f, -1000.0f, 1.0f};

    self->mView = GV_AllocMemory(sizeof(MonitorView));
    if (self->mView == NULL) {
        return -1;
    }
    *(s32*)self->mView->x1c_ = 0;
    self->mView->mZoom = zoom;
    self->mView->mRoll = roll;
    PSMTX44Copy(at, &self->mMatrix);
    self->mZoom = zoom;
    self->mRoll = roll;
    self->mNumber = number;
    self->x80_ = f3;
    self->mCorners[0] = *a;
    self->mCorners[1] = *b;
    self->mCorners[2] = *c;
    self->mCorners[3] = *d;
    self->mView->mEye = at->mRow[3];
    MatrixApply(at, &ahead, &self->mView->mTarget);
    return MonitorAddCamera(self, number) < 0 ? -1 : 0;
}

void* NewMonitorCamera(const Matrix* at, f32 zoom, f32 roll, s32 number, f32 f3, const Vec4* a, const Vec4* b, const Vec4* c,
                       const Vec4* d) {
    MonitorCamera* self = ActorNew(8, 0x2000, sizeof(MonitorCamera), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MonitorCameraUpdate, (ActorFunc)MonitorCameraEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (MonitorCameraInit(self, (Matrix*)at, zoom, roll, number, f3, (Vec4*)a, (Vec4*)b, (Vec4*)c, (Vec4*)d) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)MonitorCameraMessage);
    }
    return self;
}
