#include "Engine/gcn_dgd.h"
#include "Engine/Light.h"
#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Engine/Vector.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

enum { kLightFiles = 16, kLightsAdded = 32, kModeShade = 3 };

typedef struct LightFile {
    s32 mGroups;                    /* 0x0  the maps it belongs to */
    s32 mChanged;                   /* 0x4  1: a set of it has kLightSetChanged */
    s32 x8_;                        /* 0x8 */
    LightResource* mFile;           /* 0xC  NULL: the end */
} LightFile;
CHECK_SIZEOF(LightFile, 0x10);

/* The lights of one frame, as if they came from a file. */
typedef struct FrameLights {
    u8 x00_[0x18];
    s32 mSetCount;                  /* 0x0018 */
    u8 x1c_[4];
    LightSet mSets[3];              /* 0x0020 */
    PointLight mPoints[kLightsAdded];       /* 0x00B0 */
    SpotLight mSpots[kLightsAdded];         /* 0x04B0 */
    DarkPlace mDarks[kLightsAdded];         /* 0x0EB0  nothing adds any */
} FrameLights;
CHECK_SIZEOF(FrameLights, 0x16B0);

enum { kSetPoints, kSetSpots, kSetDarks };

/* 7F493380 and 7F4933C0 are the two halves of a Lighting. */
Matrix gDefaultLight = {{{0.347f, 0.0f, 0.0f, 0.0f}, {-0.625f, 0.0f, 0.0f, 0.0f}, {0.694f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}}};
Matrix gDefaultColors = {{{64.0f, 64.0f, 96.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {8.0f, 8.0f, 8.0f, 0.0f}}};
static GXColor sBack = {0x40, 0x40, 0x60, 0};
static GXColor sBall = {0x40, 0x40, 0x60, 0};
static GXColor sBallBack = {0x40, 0x40, 0x60, 0};
static Vec sBallDirection = {-1.0f, -1.0f, 0.0f};
static GXColor sShade = {8, 8, 8, 0};
static Vec4 sHighest = {1.0e8f, 1.0e8f, 1.0e8f, 0.0f};
static Vec4 sLowest = {-1.0e8f, -1.0e8f, -1.0e8f, 0.0f};

static GXLightObj sLights[8];                       /* 8059BF28 */
static LightFile sFiles[kLightFiles];               /* 8059C028 */
static s32 sNow;                                    /* 8059C128  which of the two is being filled */
static FrameLights sFrames[2];                      /* 8059C12C */
static Lighting sSpare;                             /* 8059EE8C */


static void LightResourceOn(LightResource* file);
static s32 LightsCollect(Vec4* place, Lighting* to, s32 still, LightSources* sources);
static f32 LightReach(Vec4* way, Vec4* to, f32 range);
static void LightUsePoint(Lighting* lighting, LightSources* sources, GXLightObj* light, s32 which, Mtx camera, s32 i);
static void LightUseLamp(Lighting* lighting, LightSources* sources, GXLightObj* light, s32 which, Mtx camera, s32 i);
static void LightUseSpot(Lighting* lighting, LightSources* sources, GXLightObj* light, s32 which, Mtx camera, s32 i);
static void LightUseLine(Lighting* lighting, LightSources* sources, GXLightObj* light, s32 which, Mtx camera, s32 i);
static void LightUseChannels(s32 lights, GXColor* ambient, GXColor* color, s32 material);

void LightsReset(void) {
    s32 i, k;

    sNow = 0;
    LightFilesForget();
    for (i = 0; i < 2; i++) {
        Vec4 max, min;
        sFrames[i].mSetCount = 3;
        max = sLowest;
        min = sHighest;
        for (k = 0; k < 3; k++) {
            sFrames[i].mSets[k].mCount = 0;
            sFrames[i].mSets[k].mMax = max;
            sFrames[i].mSets[k].mMin = min;
        }
    }
    /* Both use the first one's room (the game's doing). */
    for (i = 0; i < 2; i++) {
        sFrames[i].mSets[kSetPoints].mLights = sFrames[0].mPoints;
        sFrames[i].mSets[kSetPoints].mKind = kLightPoint;
        sFrames[i].mSets[kSetSpots].mLights = sFrames[0].mSpots;
        sFrames[i].mSets[kSetSpots].mKind = kLightSpot;
        sFrames[i].mSets[kSetDarks].mLights = sFrames[0].mDarks;
        sFrames[i].mSets[kSetDarks].mKind = kLightDark;
    }
    memset(&sSpare, 0, sizeof(sSpare));
    LightSetAmbient(8, 8, 8);
    LightSetShade(8, 8, 8);
}

void LightSetAmbient(s32 r, s32 g, s32 b) {
    gDefaultColors.mRow[3].x = r;
    gDefaultColors.mRow[3].y = g;
    gDefaultColors.mRow[3].z = b;
    sSpare.mColors[3].x = r;
    sSpare.mColors[3].y = g;
    sSpare.mColors[3].z = b;
}

void LightGetAmbient(GXColor* to) {
    to->r = (s32)gDefaultColors.mRow[3].x;
    to->g = (s32)gDefaultColors.mRow[3].y;
    to->b = (s32)gDefaultColors.mRow[3].z;
}

void LightSetShade(s32 r, s32 g, s32 b) {
    sShade.r = r;
    sShade.g = g;
    sShade.b = b;
}

void LightGetShade(GXColor* to) {
    to->r = sShade.r;
    to->g = sShade.g;
    to->b = sShade.b;
}

void LightSetMainDirection(s32 x, s32 y, s32 z) {
    Vec4 direction;

    direction.x = x;
    direction.y = y;
    direction.z = z;
    VecNormalize(&direction, &direction);
    gDefaultLight.mRow[0].x = direction.x;
    gDefaultLight.mRow[1].x = direction.y;
    gDefaultLight.mRow[2].x = direction.z;
}

void LightGetMainDirection(Vec* to) {
    to->x = gDefaultLight.mRow[0].x;
    to->y = gDefaultLight.mRow[1].x;
    to->z = gDefaultLight.mRow[2].x;
}

void LightSetMain(s32 r, s32 g, s32 b) {
    gDefaultColors.mRow[0].x = r;
    gDefaultColors.mRow[0].y = g;
    gDefaultColors.mRow[0].z = b;
}

void LightGetMain(GXColor* to) {
    to->r = (s32)gDefaultColors.mRow[0].x;
    to->g = (s32)gDefaultColors.mRow[0].y;
    to->b = (s32)gDefaultColors.mRow[0].z;
}

void LightSetBack(s8 r, s8 g, s8 b) {
    sBack.r = r;
    sBack.g = g;
    sBack.b = b;
}

void LightGetBack(GXColor* to) {
    to->r = sBack.r;
    to->g = sBack.g;
    to->b = sBack.b;
}

void LightSetBallBack(s8 r, s8 g, s8 b) {
    sBallBack.r = r;
    sBallBack.g = g;
    sBallBack.b = b;
}

void LightGetBallBack(GXColor* to) {
    to->r = sBallBack.r;
    to->g = sBallBack.g;
    to->b = sBallBack.b;
}

void LightSetBall(s8 r, s8 g, s8 b) {
    sBall.r = r;
    sBall.g = g;
    sBall.b = b;
}

void LightGetBall(GXColor* to) {
    to->r = sBall.r;
    to->g = sBall.g;
    to->b = sBall.b;
}

void LightGetBallDirection(Vec* to) {
    *to = sBallDirection;
}

void LightSetBallDirection(f32 x, f32 y, f32 z) {
    sBallDirection.x = x;
    sBallDirection.y = y;
    sBallDirection.z = z;
}

void LightFilesForget(void) {
    LightFile* file = sFiles;
    s32 i;

    for (i = 0; i < kLightFiles; i++) {
        file->mGroups = 0;
        file->mChanged = 0;
        file->mFile = NULL;
        file++;
    }
}

void LightFileAdd(LightResource* resource, s32 groups) {
    LightFile* file = sFiles;
    s32 i;

    for (i = 0; i < kLightFiles - 1; i++) {
        if (file->mFile == resource) {
            file->mGroups |= groups;
            return;
        }
        if (file->mFile == NULL) {
            file->mGroups = groups;
            file->mChanged = 0;
            file->mFile = resource;
            LightResourceOn(resource);
            return;
        }
        file++;
    }
}

/* Lights that were put out shine again. Those of the kind kLightSpot stay as they are: the second test is the same as the first, a mistake
   of the game's. */
static void LightResourceOn(LightResource* file) {
    LightSet* set;
    s32 left, i;
    PointLight* point;
    SpotLight* spot;
    LineLight* line;
    DarkPlace* dark;

    if (file == NULL) {
        return;
    }
    set = file->mSets;
    for (left = file->mSetCount; left > 0; left--, set++) {
        if (set->mKind & kLightPoint) {
            point = set->mLights;
            for (i = set->mCount; i > 0; i--) {
                point->mFlags &= ~kLightOff;
                point++;
            }
        } else if (set->mKind & kLightPoint) {
            spot = set->mLights;
            for (i = set->mCount; i > 0; i--) {
                spot->mFlags &= ~kLightOff;
                spot++;
            }
        } else if (set->mKind & kLightLine) {
            line = set->mLights;
            for (i = set->mCount; i > 0; i--) {
                line->mFlags &= ~kLightOff;
                line++;
            }
        } else if (set->mKind & kLightDark) {
            dark = set->mLights;
            for (i = set->mCount; i > 0; i--) {
                dark->mFlags &= ~kLightOff;
                dark++;
            }
        }
    }
}

void LightsNextFrame(void) {
    FrameLights* lights;

    if (gPause == 0) {
        sNow = 1 - sNow;
        lights = &sFrames[sNow];
        lights->mSets[kSetPoints].mCount = 0;
        lights->mSets[kSetSpots].mCount = 0;
        lights->mSets[kSetDarks].mCount = 0;
    }
}

static void BoxAddPoint(Vec4* max, Vec4* min, Vec4* point);

s32 LightAddWhite(Vec4* place, f32 radius, f32 reach) {
    Vec4 high, low;
    LightSet* set = &sFrames[sNow].mSets[kSetPoints];
    PointLight* light;
    s32 i = set->mCount;

    if (i >= kLightsAdded) {
        return -1;
    }
    set->mCount = i + 1;
    light = &((PointLight*)set->mLights)[i];
    light->mPlace = *place;
    light->mPlace.w = 1.5f;
    light->mRadius = radius;
    light->mReach = reach;
    light->mFlags = kLightObjects;
    light->mColor.mAll = 0xFFFFFF;
    high.x = place->x + reach;
    high.y = place->y + reach;
    high.z = place->z + reach;
    low.x = place->x - reach;
    low.y = place->y - reach;
    low.z = place->z - reach;
    BoxAddPoint(&set->mMax, &set->mMin, &high);
    BoxAddPoint(&set->mMax, &set->mMin, &low);
    return 0;
}

static void BoxAddPoint(Vec4* max, Vec4* min, Vec4* point) {
    max->x = max->x > point->x ? max->x : point->x;
    max->y = max->y > point->y ? max->y : point->y;
    max->z = max->z > point->z ? max->z : point->z;
    min->x = min->x < point->x ? min->x : point->x;
    min->y = min->y < point->y ? min->y : point->y;
    min->z = min->z < point->z ? min->z : point->z;
}

s32 LightAddPoint(Vec4* place, f32 radius, f32 reach, s32 color, s32 flags) {
    Vec4 high, low;
    LightSet* set = &sFrames[sNow].mSets[kSetPoints];
    PointLight* light;
    s32 i = set->mCount;

    if (i >= kLightsAdded) {
        return -1;
    }
    set->mCount = i + 1;
    light = &((PointLight*)set->mLights)[i];
    light->mPlace = *place;
    light->mPlace.w = 1.5f;
    light->mRadius = radius;
    light->mReach = reach;
    light->mFlags = flags;
    light->mColor.mAll = color;
    high.x = place->x + reach;
    high.y = place->y + reach;
    high.z = place->z + reach;
    low.x = place->x - reach;
    low.y = place->y - reach;
    low.z = place->z - reach;
    BoxAddPoint(&set->mMax, &set->mMin, &high);
    BoxAddPoint(&set->mMax, &set->mMin, &low);
    return 0;
}

s32 LightAddSpot(Vec4* place, Vec4* direction, f32 length, f32 inner, f32 outer, s32 color, s32 flags) {
    LightSet* set = &sFrames[sNow].mSets[kSetSpots];
    s32 i = set->mCount;
    SpotLight* light;
    f32 x, y, z, margin;

    if (i >= kLightsAdded) {
        return -1;
    }
    set->mCount = i + 1;
    light = &((SpotLight*)set->mLights)[i];
    light->mPlace = *place;
    light->mPlace.w = 1.5f;
    VecNormalize(direction, (Vec4*)&light->mDirection);
    light->mLength = length;
    light->mInner = inner;
    light->mOuter = outer;
    light->mFlags = flags;
    light->mColor.mAll = color;
    margin = 2.0f * (length * sqrtf(1.0f - outer * outer));
    x = 2.0f * (light->mDirection.x * length) + place->x;
    y = 2.0f * (light->mDirection.y * length) + place->y;
    z = 2.0f * (light->mDirection.z * length) + place->z;
    light->mMax.x = x + margin;
    light->mMax.y = y + margin;
    light->mMax.z = z + margin;
    light->mMin.x = x - margin;
    light->mMin.y = y - margin;
    light->mMin.z = z - margin;
    BoxAddPoint(&light->mMax, &light->mMin, &light->mPlace);
    BoxAddPoint(&set->mMax, &set->mMin, &light->mMax);
    BoxAddPoint(&set->mMax, &set->mMin, &light->mMin);
    return 0;
}

/* Room for one more light in front of number i: the ones from there on move back. */
#define MOVE_BACK(to, sources, i)                                                                                               \
    for (k = kLightsAtOnce - 1; k > (i); k--) {                                                                                 \
        (to)->mX[k] = (to)->mX[k - 1];                                                                                          \
        (to)->mY[k] = (to)->mY[k - 1];                                                                                          \
        (to)->mZ[k] = (to)->mZ[k - 1];                                                                                          \
        (to)->mPower[k] = (to)->mPower[k - 1];                                                                                  \
        (to)->mColors[k].x = (to)->mColors[k - 1].x;                                                                            \
        (to)->mColors[k].y = (to)->mColors[k - 1].y;                                                                            \
        (to)->mColors[k].z = (to)->mColors[k - 1].z;                                                                            \
        (to)->mColors[k].w = (to)->mColors[k - 1].w;                                                                            \
        if ((sources) != NULL) {                                                                                                \
            (sources)->mKinds[k] = (sources)->mKinds[k - 1];                                                                    \
            (sources)->mLights[k] = (sources)->mLights[k - 1];                                                                  \
            (sources)->mPlaces[k] = (sources)->mPlaces[k - 1];                                                                  \
        }                                                                                                                       \
    }

/* Puts a light there. */
#define PUT_LIGHT(to, sources, i, atX, atY, atZ, power, light, kind, at)                                                        \
    (to)->mX[i] = (atX);                                                                                                        \
    (to)->mY[i] = (atY);                                                                                                        \
    (to)->mZ[i] = (atZ);                                                                                                        \
    (to)->mPower[i] = (power);                                                                                                  \
    (to)->mColors[i].x = (light)->mColor.c.r;                                                                                   \
    (to)->mColors[i].y = (light)->mColor.c.g;                                                                                   \
    (to)->mColors[i].z = (light)->mColor.c.b;                                                                                   \
    if ((sources) != NULL) {                                                                                                    \
        (sources)->mCount = count;                                                                                              \
        (sources)->mKinds[i] = (kind);                                                                                          \
        (sources)->mLights[i] = (light);                                                                                        \
        (sources)->mPlaces[i] = (at);                                                                                           \
    }

#define ABS(x) ((x) >= 0.0f ? (x) : -(x))
#define IS_OUTSIDE(p, box) \
    ((p)->x > (box)->mMax.x || (p)->x < (box)->mMin.x || (p)->y > (box)->mMax.y || (p)->y < (box)->mMin.y || (p)->z > (box)->mMax.z || \
     (p)->z < (box)->mMin.z)

static s32 LightsCollect(Vec4* place, Lighting* to, s32 still, LightSources* sources) {
    Vec4 way = {0.0f, 0.0f, 0.0f, 0.0f};
    s32 count;
    LightFile* file;
    LightResource* resource;
    LightSet* set;
    DarkPlace* dark = NULL;
    s32 left, i, k, n;
    f32 near;

    count = 0;
    to->mPlaces = gDefaultLight;
    to->mColorRows = gDefaultColors;
    if (sources != NULL) {
        if (sources->mMode == kModeShade) {
            GXColor shade;

            LightGetShade(&shade);
            to->mColors[3].x = shade.r;
            to->mColors[3].y = shade.g;
            to->mColors[3].z = shade.b;
            to->mColors[3].w = 0.0f;
        }
        LightSourcesClear(sources, 0);
    }
    file = sFiles;
    if (still) {
        resource = NULL;
        left = -1;
    } else {
        resource = (LightResource*)&sFrames[1 - sNow];
        left = resource->mSetCount;
        set = resource->mSets;
    }
    do {
        do {
            if (resource != NULL && set->mMax.x > place->x && set->mMin.x < place->x && set->mMax.y > place->y &&
                set->mMin.y < place->y && set->mMax.z > place->z && set->mMin.z < place->z) {
                if (set->mKind & kLightPoint) {
                    PointLight* light = set->mLights;

                    for (n = set->mCount; n > 0; n--, light++) {
                        Vec4 whole;
                        Vec4 at = {0.0f, 0.0f, 0.0f, 0.0f};

                        f32 length, reach, power, away;

                        if (!(light->mFlags & kLightObjects) || light->mFlags & kLightOff) {
                            continue;
                        }
                        reach = light->mReach;
                        away = place->x - light->mPlace.x;
                        way.x = away;
                        whole.x = away;
                        away = ABS(away);
                        if (away > reach) {
                            continue;
                        }
                        away = place->y - light->mPlace.y;
                        way.y = away;
                        whole.y = away;
                        away = ABS(away);
                        if (away > reach) {
                            continue;
                        }
                        away = place->z - light->mPlace.z;
                        way.z = away;
                        whole.z = away;
                        away = ABS(away);
                        if (away > reach) {
                            continue;
                        }
                        near = 1.5f * LightReach(&way, &way, 2.0f * light->mRadius);
                        if (near <= 0.0f) {
                            continue;
                        }
                        length = VecLength(&whole);
                        at.w = length;
                        length *= length;
                        light->mPlace.w = length * near;
                        power = light->mPlace.w;
                        for (i = 0; i < count; i++) {
                            if (to->mPower[i] < power) {
                                break;
                            }
                        }
                        if (i == kLightsAtOnce) {
                            continue;
                        }
                        MOVE_BACK(to, sources, i)
                        if (count < kLightsAtOnce) {
                            count++;
                        }
                        PUT_LIGHT(to, sources, i, light->mPlace.x, light->mPlace.y, light->mPlace.z, power, light, kLightPoint,
                                  at)
                    }
                } else if (set->mKind & kLightSpot) {
                    SpotLight* light = set->mLights;

                    for (n = set->mCount; n > 0; n--, light++) {
                        Vec4 whole;
                        Vec4 at = {0.0f, 0.0f, 0.0f, 0.0f};
                        f32 length, toward;

                        if (!(light->mFlags & kLightObjects) || light->mFlags & kLightOff) {
                            continue;
                        }
                        length = 2.0f * light->mLength;
                        if (IS_OUTSIDE(place, light)) {
                            continue;
                        }
                        whole.x = way.x = place->x - light->mPlace.x;
                        whole.y = way.y = place->y - light->mPlace.y;
                        whole.z = way.z = place->z - light->mPlace.z;
                        near = LightReach(&way, &way, length);
                        if (near <= 0.0f) {
                            continue;
                        }
                        toward = PSVECDotProduct(&way, &light->mDirection);
                        if (!(toward >= light->mInner) && !(toward >= light->mOuter)) {
                            continue;
                        }
                        at.w = VecLength(&whole);
                        light->mPlace.w = 1.5f * near;
                        for (i = 0; i < count; i++) {
                            if (to->mPower[i] < near) {
                                break;
                            }
                        }
                        if (i == kLightsAtOnce) {
                            continue;
                        }
                        MOVE_BACK(to, sources, i)
                        if (count < kLightsAtOnce) {
                            count++;
                        }
                        PUT_LIGHT(to, sources, i, way.x, way.y, way.z, near, light, kLightSpot, at)
                    }
                } else if (set->mKind & kLightLine) {
                    LineLight* light = set->mLights;

                    for (n = set->mCount; n > 0; n--, light++) {
                        Vec4 at;
                        Vec4 whole;
                        f32 first, last, here, length, power;

                        if (!(light->mFlags & kLightObjects) || light->mFlags & kLightOff) {
                            continue;
                        }
                        if (IS_OUTSIDE(place, light)) {
                            continue;
                        }
                        at.x = light->mDirection.x * light->mLength + light->mPlace.x;
                        at.y = light->mDirection.y * light->mLength + light->mPlace.y;
                        at.z = light->mDirection.z * light->mLength + light->mPlace.z;
                        first = PSVECDotProduct(&light->mPlace, &light->mDirection);
                        last = PSVECDotProduct(&at, &light->mDirection);
                        here = PSVECDotProduct(place, &light->mDirection);
                        if (here <= first) {
                            at = light->mPlace;
                        } else if (here >= last) {
                            /* the other end */
                        } else {
                            here -= first;
                            at.x = light->mDirection.x * here + light->mPlace.x;
                            at.y = light->mDirection.y * here + light->mPlace.y;
                            at.z = light->mDirection.z * here + light->mPlace.z;
                        }
                        whole.x = way.x = place->x - at.x;
                        whole.y = way.y = place->y - at.y;
                        whole.z = way.z = place->z - at.z;
                        near = LightReach(&way, &way, 2.0f * light->mRadius);
                        if (near <= 0.0f) {
                            continue;
                        }
                        near = 1.5f * near;
                        length = VecLength(&whole);
                        at.w = length;
                        length *= length;
                        light->mPlace.w = length * near;
                        power = light->mPlace.w;
                        for (i = 0; i < count; i++) {
                            if (to->mPower[i] < power) {
                                break;
                            }
                        }
                        if (i == kLightsAtOnce) {
                            continue;
                        }
                        MOVE_BACK(to, sources, i)
                        if (count < kLightsAtOnce) {
                            count++;
                        }
                        PUT_LIGHT(to, sources, i, at.x, at.y, at.z, power, light, kLightLine, at)
                    }
                } else if (set->mKind & kLightDark) {
                    DarkPlace* it = set->mLights;

                    for (n = set->mCount; n > 0 && dark == NULL; n--, it++) {
                        if (!(it->mFlags & kLightObjects) || it->mFlags & kLightOff) {
                            continue;
                        }
                        if (IS_OUTSIDE(place, it)) {
                            continue;
                        }
                        dark = it;
                    }
                }
            }
            left--;
            set++;
        } while (left > 0);
        do {
            resource = file->mFile;
            if (resource == NULL) {
                break;
            }
            left = resource->mSetCount;
            set = resource->mSets;
            file++;
        } while (left == 0);
    } while (resource != NULL);
    if (dark != NULL) {
        way.x = place->x - dark->mPlace.x;
        way.y = place->y - dark->mPlace.y;
        way.z = place->z - dark->mPlace.z;
        near = LightReach(&way, &way, 2.0f * dark->mRadius);
        if (near < 0.0f) {
            near = 1.0f;
        } else {
            near = 1.0f - near;
        }
        PSVEC4Scale(&to->mColors[0], &to->mColors[0], near);
        PSVEC4Scale(&to->mColors[1], &to->mColors[1], near);
        PSVEC4Scale(&to->mColors[2], &to->mColors[2], near);
        PSVEC4Scale(&to->mColors[3], &to->mColors[3], near);
    }
    return 2;
}

/* 1 at the light, 0 from range on; to: the direction, only when it is not 0. */
static f32 LightReach(Vec4* way, Vec4* to, f32 range) {
    f32 length, left, reach, scale;
    f32 xx = way->x * way->x;
    f32 yy = way->y * way->y;
    f32 zz = way->z * way->z;

    length = xx + yy + zz;
    if (length >= range * range) {
        return 0.0f;
    }
    length = sqrtf(length);
    if (length < 1.0f) {
        length = 1.0f;
    }
    left = range - length;
    if (left < 0.0f) {
        return 0.0f;
    }
    reach = left / range;
    scale = 1.0f / length;
    to->x = way->x * scale;
    to->y = way->y * scale;
    to->z = way->z * scale;
    return reach;
}

void LightsAt(Vec4* place, Lighting* to, LightSources* sources) {
    LightsCollect(place, to, 0, sources);
}

void LightsAtStill(Vec4* place, Lighting* to, LightSources* sources) {
    LightsCollect(place, to, 1, sources);
}

/* direction and lightPlace belong to the light that is returned. */
void* LightBrightest(Vec4* lightPlace, Vec4* direction, f32* power, Vec4* place, s32 still) {
    Vec4 way;
    s32 n;
    void* found;
    LightFile* file;
    LightResource* resource;
    LightSet* set;
    s32 left, map, groups;
    f32 most, now, near, edge;

    most = 0.0f;
    found = NULL;
    file = sFiles;
    if (still) {
        resource = NULL;
        set = NULL;
        left = -1;
    } else {
        resource = (LightResource*)&sFrames[1 - sNow];
        left = resource->mSetCount;
        set = resource->mSets;
    }
    do {
        do {
            if (resource != NULL && set->mMax.x > place->x && set->mMin.x < place->x && set->mMax.y > place->y &&
                set->mMin.y < place->y && set->mMax.z > place->z && set->mMin.z < place->z) {
                if (set->mKind & kLightPoint) {
                    PointLight* light = set->mLights;

                    for (n = set->mCount; n > 0; n--, light++) {
                        f32 reach, away;

                        if (!(light->mFlags & kLightShadows) || light->mFlags & kLightOff) {
                            continue;
                        }
                        reach = light->mReach;
                        away = place->x - light->mPlace.x;
                        way.x = away;
                        away = ABS(away);
                        if (away > reach) {
                            continue;
                        }
                        away = place->y - light->mPlace.y;
                        way.y = away;
                        away = ABS(away);
                        if (away > reach) {
                            continue;
                        }
                        away = place->z - light->mPlace.z;
                        way.z = away;
                        away = ABS(away);
                        if (away > reach) {
                            continue;
                        }
                        near = LightReach(&way, &way, 2.0f * light->mRadius);
                        if (near <= 0.0f) {
                            continue;
                        }
                        now = 1.5f * near * light->mPlace.w;
                        if (now < most) {
                            continue;
                        }
                        most = now;
                        found = light;
                        *lightPlace = light->mPlace;
                        *direction = way;
                        *power = now;
                    }
                } else if (set->mKind & kLightSpot) {
                    SpotLight* light = set->mLights;

                    for (n = set->mCount; n > 0; n--, light++) {
                        f32 length;

                        if (!(light->mFlags & kLightShadows) || light->mFlags & kLightOff) {
                            continue;
                        }
                        length = 2.0f * light->mLength;
                        if (IS_OUTSIDE(place, light)) {
                            continue;
                        }
                        way.x = place->x - light->mPlace.x;
                        way.y = place->y - light->mPlace.y;
                        way.z = place->z - light->mPlace.z;
                        near = LightReach(&way, &way, length);
                        if (near <= 0.0f) {
                            continue;
                        }
                        edge = PSVECDotProduct(&way, &light->mDirection);
                        if (edge >= light->mInner) {
                            edge = 1.0f;
                        } else if (edge >= light->mOuter) {
                            edge = (edge - light->mOuter) / (light->mInner - light->mOuter);
                        } else {
                            continue;
                        }
                        now = light->mPlace.w * (1.5f * (near * edge));
                        if (now < most) {
                            continue;
                        }
                        most = now;
                        found = light;
                        *lightPlace = light->mPlace;
                        *direction = way;
                        *power = now;
                    }
                } else if (set->mKind & kLightLine) {
                    LineLight* light = set->mLights;

                    for (n = set->mCount; n > 0; n--, light++) {
                        Vec4 at;

                        if (!(light->mFlags & kLightShadows) || light->mFlags & kLightOff) {
                            continue;
                        }
                        if (IS_OUTSIDE(place, light)) {
                            continue;
                        }
                        /* The game forgets to work out way, and the rest of at. */
                        at.x = 0.0f;
                        near = LightReach(&way, &way, 2.0f * light->mRadius);
                        now = 1.5f * near * light->mPlace.w;
                        if (now < most) {
                            continue;
                        }
                        most = now;
                        found = light;
                        *lightPlace = at;
                        *direction = way;
                        *power = now;
                    }
                }
            }
            left--;
            set++;
        } while (left > 0);
        map = gCurrentMap;
        do {
            resource = file->mFile;
            if (resource == NULL) {
                break;
            }
            groups = file->mGroups;
            left = resource->mSetCount;
            set = resource->mSets;
            file++;
            if (map == 0) {
                break;
            }
        } while (!(groups & map));
    } while (resource != NULL);
    return found;
}

void ObjectSetLighting(Object* object, Lighting* lighting) {
    ObjectPart* part = object->mParts;
    s32 i;

    object->mLight = lighting;
    for (i = object->mPartCount; i > 0; i--) {
        part->mLight = lighting;
        part++;
    }
}

void LightsPutOut(Vec4* place, f32 radius) {
    LightsSwitch(place, 0, radius);
}

#define SWITCH_LIGHTS(Kind)                                                                                                     \
    Kind* light = set->mLights;                                                                                                 \
                                                                                                                                \
    for (n = set->mCount; n > 0; n--, light++) {                                                                                \
        if ((light->mFlags & kLightOff) == off) {                                                                               \
            continue;                                                                                                           \
        }                                                                                                                       \
        PSVEC4Subtract(&light->mPlace, place, &way);                                                                            \
        if (LENGTH_SQUARED(way) < radius) {                                                                                     \
            light->mFlags = (light->mFlags & ~kLightOff) | off;                                                                 \
            if (light->mFlags & kLightTells) {                                                                                  \
                set->mKind |= kLightSetChanged;                                                                                 \
                file->mChanged |= 1;                                                                                            \
            }                                                                                                                   \
        }                                                                                                                       \
    }

#define LENGTH_SQUARED(v) ((v).x * (v).x + (v).y * (v).y + (v).z * (v).z)

/* The boxes are asked with the square of the radius, so they hardly ever keep a set out. */
void LightsSwitch(Vec4* place, s32 on, f32 radius) {
    Vec4 way;
    s32 off = on ? 0 : kLightOff;
    LightFile* file;
    LightSet* set;
    s32 left, i, n;

    radius *= radius;
    file = sFiles;
    for (i = kLightFiles; i > 0; i--, file++) {
        if (file->mFile == NULL) {
            continue;
        }
        set = file->mFile->mSets;
        for (left = file->mFile->mSetCount; left > 0; left--, set++) {
            Vec high, low;

            low.x = place->x - radius;
            high.x = place->x + radius;
            high.y = place->y + radius;
            high.z = place->z + radius;
            low.y = place->y - radius;
            low.z = place->z - radius;
            if (set->mMax.x < low.x || set->mMin.x > high.x || set->mMax.y < low.y || set->mMin.y > high.y || set->mMax.z < low.z ||
                set->mMin.z > high.z) {
                continue;
            }
            if (set->mKind & kLightPoint) {
                SWITCH_LIGHTS(PointLight)
            } else if (set->mKind & kLightSpot) {
                SWITCH_LIGHTS(SpotLight)
            } else if (set->mKind & kLightLine) {
                SWITCH_LIGHTS(LineLight)
            } else if (set->mKind & kLightDark) {
                SWITCH_LIGHTS(DarkPlace)
            }
        }
    }
}

void LightSourcesClear(LightSources* sources, s32 all) {
    if (sources != NULL) {
        memset(sources->mKinds, 0, sizeof(sources->mKinds));
        memset(sources->mLights, 0, sizeof(sources->mLights));
        memset(sources->mPlaces, 0, sizeof(sources->mPlaces));
        sources->mCount = 0;
        if (all) {
            sources->mMode = 0;
        }
    }
}

void LightingUse(LightSources* sources, Mtx camera, Lighting* lighting, s32 material, s32 pass) {
    GXColor white = {255, 255, 255, 255};
    GXColor ambient = {25, 25, 25, 255};
    s32 i, lights;

    ambient.r = (s32)gDefaultColors.mRow[3].x;
    ambient.g = (s32)gDefaultColors.mRow[3].y;
    ambient.b = (s32)gDefaultColors.mRow[3].z;
    if (sources == NULL) {
        return;
    }
    lights = 0;
    for (i = 0; i < sources->mCount; i++) {
        lights |= 1 << i;
        switch (sources->mKinds[i]) {
        case kLightPoint:
            LightUsePoint(lighting, sources, &sLights[i], 1 << i, camera, i);
            break;
        case kLightSpot:
            LightUseSpot(lighting, sources, &sLights[i], 1 << i, camera, i);
            break;
        case kLightLine:
            LightUseLine(lighting, sources, &sLights[i], 1 << i, camera, i);
            break;
        case kLightLamp:
            LightUseLamp(lighting, sources, &sLights[i], 1 << i, camera, i);
            break;
        default:
            lights = 0;
            break;
        }
    }
    ambient.r = (s32)lighting->mColors[3].x;
    ambient.g = (s32)lighting->mColors[3].y;
    ambient.b = (s32)lighting->mColors[3].z;
    if (lbl_8059F24C & 2 && !lbl_805732DC && pass != 2) {
        ambient.r = 100;
        ambient.g = 100;
        ambient.b = 100;
    }
    LightUseChannels(lights, &ambient, &white, material);
}

static void LightUsePoint(Lighting* lighting, LightSources* sources, GXLightObj* light, s32 which, Mtx camera, s32 i) {
    Vec at;
    GXColor color;
    s32 power;

    color.a = 0;
    at.x = lighting->mX[i];
    at.y = lighting->mY[i];
    at.z = lighting->mZ[i];
    power = (s32)lighting->mPower[i];
    color.r = lighting->mColors[i].x;
    color.g = lighting->mColors[i].y;
    color.b = lighting->mColors[i].z;
    PSMTXMultVec(camera, &at, &at);
    GXInitLightPos(light, at.x, at.y, at.z);
    GXInitLightColor(light, color);
    GXInitLightAttn(light, power, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    GXLoadLightObjImm(light, which);
}

static void LightUseLamp(Lighting* lighting, LightSources* sources, GXLightObj* light, s32 which, Mtx camera, s32 i) {
    Vec at;
    GXColor color;
    f32 power;

    color.a = 0;
    at.x = lighting->mX[i];
    at.y = lighting->mY[i];
    at.z = lighting->mZ[i];
    color.r = (s32)lighting->mColors[i].x;
    color.g = (s32)lighting->mColors[i].y;
    color.b = (s32)lighting->mColors[i].z;
    power = lighting->mPower[i];
    PSMTXMultVec(camera, &at, &at);
    GXInitLightPos(light, at.x, at.y, at.z);
    GXInitLightColor(light, color);
    GXInitLightAttn(light, power, 0.0f, 0.0f, 1.0f, 0.1f, 0.0f);
    GXLoadLightObjImm(light, which);
}

static void LightUseSpot(Lighting* lighting, LightSources* sources, GXLightObj* light, s32 which, Mtx camera, s32 i) {
    Mtx normals;
    Vec at;
    GXColor color;
    SpotLight* spot;
    f32 angle, distance;
    Mtx inverse;
    Vec direction;

    if (sources == NULL) {
        return;
    }
    spot = sources->mLights[i];
    color.a = 0;
    at.x = spot->mPlace.x;
    at.y = spot->mPlace.y;
    at.z = spot->mPlace.z;
    color.r = lighting->mColors[i].x;
    color.g = lighting->mColors[i].y;
    color.b = lighting->mColors[i].z;
    direction.x = spot->mDirection.x;
    direction.y = spot->mDirection.y;
    direction.z = spot->mDirection.z;
    angle = 57.29578f * acosf(spot->mInner);
    PSMTXMultVec(camera, &at, &at);
    PSVECNormalize(&direction, &direction);
    PSMTXInverse(camera, inverse);
    PSMTXTranspose(inverse, normals);
    PSMTXMultVec(normals, &direction, &direction);
    GXInitLightPos(light, at.x, at.y, at.z);
    GXInitLightColor(light, color);
    GXInitLightDir(light, direction.x, direction.y, direction.z);
    distance = sources->mPlaces[i].w;
    GXInitLightSpot(light, angle, 2);
    GXInitLightDistAttn(light, distance, spot->mPlace.w, 1);
    GXLoadLightObjImm(light, which);
}

static void LightUseLine(Lighting* lighting, LightSources* sources, GXLightObj* light, s32 which, Mtx camera, s32 i) {
    Vec at;
    GXColor color;
    s32 power;

    color.a = 0;
    at.x = lighting->mX[i];
    at.y = lighting->mY[i];
    at.z = lighting->mZ[i];
    power = (s32)lighting->mPower[i];
    color.r = lighting->mColors[i].x;
    color.g = lighting->mColors[i].y;
    color.b = lighting->mColors[i].z;
    PSMTXMultVec(camera, &at, &at);
    GXInitLightPos(light, at.x, at.y, at.z);
    GXInitLightColor(light, color);
    GXInitLightAttn(light, power, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    GXLoadLightObjImm(light, which);
}

static void LightUseChannels(s32 lights, GXColor* ambient, GXColor* color, s32 material) {
    GXSetChanAmbColor(4, *ambient);
    GXSetChanMatColor(4, *color);
    if (material == 1) {
        GXSetChanCtrl(0, 1, 0, 1, lights, 2, 1);
        GXSetChanCtrl(2, 0, 0, 0, 0, 0, 1);
        GXSetNumChans(1);
    } else {
        GXSetChanCtrl(0, 1, 0, 0, lights, 2, 1);
        GXSetChanCtrl(2, 0, 0, 0, 0, 0, 1);
        GXSetNumChans(1);
    }
}

Lighting* LightingSpare(void) {
    return &sSpare;
}

void ObjectSetLights(Object* object, Lighting* lighting, LightSources* sources) {
    s32 i, count;
    ObjectPart* part;

    if (object->mLevels[0] != NULL) {
        for (i = 0; i < kObjectLevels; i++) {
            ObjectSetLights(object->mLevels[i], lighting, sources);
        }
    }
    part = object->mParts;
    count = object->mPartCount;
    object->mLights = *sources;
    object->mLight = lighting;
    for (i = 0; i < count; i++) {
        part->mLight = lighting;
        part++;
    }
}
