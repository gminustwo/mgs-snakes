#include "Game/Camera.h"

static s32 ViewRuns(s32 view);

/* The game asks for four views though CameraWork has two. */
enum { kViews = 4, kHiddenInView = 0x1000 };

/* Whether a view's eye is on the plane's side that its normal points to. */
static s32 ViewInFront(const Vec4* plane, s32 view) {
    const Vec4* eye = &ViewGet(view)->mEye;

    return plane->x * eye->x + plane->y * eye->y + plane->z * eye->z + plane->w > 0.0f ? 1 : 0;
}

/* Bits for Object's mHidden: the views that look from behind the plane. */
static s32 ViewsBehind(const Vec4* plane) {
    s32 i;
    s32 bit;
    s32 hidden = 0;

    for (i = 0; i < kViews; i++) {
        if (ViewRuns(i)) {
            bit = kHiddenInView << i;
            if (!ViewInFront(plane, i)) {
                hidden |= bit;
            }
        }
    }
    return hidden;
}

static s32 ViewRuns(s32 view) {
    return !(gCameraWork->mViews[view].mFlags & kViewStopped);
}

/* The views from above this height, which shouldn't see what hangs there: bits for Object's mHidden. */
s32 ViewsAbove(f32 height) {
    Vec4 down;
    Vec4 plane;
    Vec at;

    down.x = 0.0f;
    down.y = -1.0f;
    down.z = 0.0f;
    plane = down;
    at.x = 0.0f;
    at.y = height;
    at.z = 0.0f;
    plane.w = -(plane.x * at.x + plane.y * at.y + plane.z * at.z);
    return ViewsBehind(&plane);
}
