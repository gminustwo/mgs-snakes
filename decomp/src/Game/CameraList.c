#include "Game/Camera.h"
#include "Game/CameraWork.h"

/* A camera joins the ones that a view chooses from, or leaves them. */

void fn_7F02593C(Camera* camera, s32 name, s32 view, s32 priority, u32 started) {
    Camera* before;
    Camera* next;

    if (gCameraWork == NULL) {
        return;
    }
    CameraRemember(camera);
    before = &gCameraWork->mViews[view].mLists[priority];
    next = before->x30_;
    for (;;) {
        if (next == NULL) {
            goto last;
        }
        if (started <= next->mStarted) {
            camera->x30_ = next;
            before->x30_ = camera;
            goto placed;
        }
        before = next;
        next = next->x30_;
    }
last:
    before->x30_ = camera;
    camera->x30_ = NULL;
placed:
    camera->mName = name;
    camera->mView = view;
    camera->mPriority = priority;
    camera->mStarted = started;
    camera->mEdge = 0;
}

void fn_7F0259FC(Camera* camera) {
    Camera* before;
    Camera* next;

    if (gCameraWork == NULL || camera == NULL) {
        return;
    }
    if (camera->mFlags & kCameraIsGone) {
        return;
    }
    CameraFreeOther(camera);
    if (ViewCamera(camera->mView) == camera) {
        ViewChange(camera->mView);
    }
    CameraForget(camera->mName);
    before = &gCameraWork->mViews[camera->mView].mLists[camera->mPriority];
    for (next = before->x30_; next != NULL; next = next->x30_) {
        if (next == camera) {
            before->x30_ = camera->x30_;
            return;
        }
        before = next;
    }
}
