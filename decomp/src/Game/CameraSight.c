#include "Engine/Vector.h"
#include "Game/Watcher.h"
#include "Game/WatcherList.h"
#include "Game/WatchCamera.h"
#include "Sdk/MTX.h"

/* What a surveillance camera needs to look at something. */

void AnglesTo(const Vec4* from, const Vec4* to, Angles* angles) {
    Vec4 way;
    f32 up, length;

    PSVEC4Subtract(to, from, &way);
    angles->y = VecYaw(&way);
    up = -way.y;
    way.y = 0.0f;
    length = VecLength(&way);
    way.x = up;
    way.z = length;
    angles->x = VecYaw(&way);
    angles->z = 0;
}

/* 1: it is near enough and in the field of view. Walls don't count. */
static s32 SightHolds(CameraSight* sight, const Vec4* at) {
    Vec4 way;
    s32 pitch;

    PSVEC4Subtract(at, sight->mFrom, &way);
    if (VecLength(&way) > sight->mRange) {
        return 0;
    }
    if (AngleBetween(sight->mAngles.y, VecYaw(&way)) > sight->mField.y) {
        return 0;
    }
    pitch = AngleWay(sight->mAngles.x, VecPitch(&way));
    if (pitch > sight->mField.x || pitch < -sight->mField.x) {
        return 0;
    }
    return 1;
}

WatcherLies* SightFindLying(CameraSight* sight, Vec4* at) {
    WatcherLies* lies = WatcherLiesFirst();
    Vec4* place;

    while (lies != NULL) {
        place = &lies->mControl->mPosition;
        *at = *place;
        if (SightHolds(sight, place) && !fn_7F129B3C(lies->mControl->mMap, sight->mFrom, place)) {
            *at = *place;
            return lies;
        }
        lies = lies->mNext;
    }
    return NULL;
}
