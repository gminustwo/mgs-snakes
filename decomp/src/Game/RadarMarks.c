#include "Game/Radar.h"

/* The list of who the radar shows, and its center. */

extern volatile Vec4 gRadarCenter;  /* 805560D8 */
static RadarMark* sMarks = NULL;

void RadarSetCenter(const volatile Vec4* at) {
    gRadarCenter = *at;
}

Vec4* RadarCenter(void) {
    return (Vec4*)&gRadarCenter;
}

static void RadarLink(RadarMark* mark) {
    mark->mNext = sMarks;
    sMarks = mark;
}

static void RadarUnlink(RadarMark* mark) {
    RadarMark* at = (RadarMark*)&sMarks;
    RadarMark* before = at;

    while (at != NULL) {
        if (at == mark) {
            before->mNext = at->mNext;
            return;
        }
        before = at;
        at = at->mNext;
    }
}

void RadarAdd(RadarMark* mark, const Vec4* position, s32 flags, s32 map) {
    RadarLink(mark);
    mark->mFlags = flags;
    mark->mMap = map;
    mark->mPosition = position;
    mark->x10_ = 10.0f / 3.0f;
}

void RadarRemove(RadarMark* mark) {
    RadarUnlink(mark);
}

void RadarClear(void) {
    sMarks = NULL;
}

RadarMark* RadarFirst(void) {
    return sMarks;
}
