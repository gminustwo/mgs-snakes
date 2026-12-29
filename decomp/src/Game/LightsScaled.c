#include "Engine/Instances.h"
#include "Engine/Matrix.h"
#include "Game/LightsScaled.h"
#include "Game/Map.h"
#include "Sdk/MTX.h"

/* The light on small things. */

/* how a map's file of lights begins */
typedef struct MapLight {
    Vec4 mWay;                      /* 0x00 */
    u8 mColor[4];                   /* 0x10 */
    u8 mAround[4];                  /* 0x14  comes from everywhere */
} MapLight;

void fn_7F33BF50(Vec4* at, Lighting* to, f32 part, s32 map) {
    f32 length = 1.0f;
    Map* found;
    Vec4* rows = (Vec4*)to;

    LightsAtStill(at, to, NULL);
    if (1.0f != part) {
        PSVEC4Scale(&rows[2], &rows[2], part);
        PSVEC4Scale(&rows[1], &rows[1], part);
        PSVEC4Scale(rows, rows, part);
        length = sqrtf(PSVECDotProduct((Vec*)(&rows[2]), (Vec*)(&rows[2])));
        if (0.0f == length) {
            length = sqrtf(PSVECDotProduct((Vec*)(&rows[1]), (Vec*)(&rows[1])));
        }
        if (0.0f == length) {
            length = sqrtf(PSVECDotProduct((Vec*)(rows), (Vec*)(rows)));
        }
    }
    if (map != 0) {
        found = MapOfBits(map);
        if (found != NULL && (rows = found->mLights) != NULL) {
            PSVEC4Scale(rows, &to->mPlaces.mRow[2], length);
            to->mColors[2].x = ((MapLight*)rows)->mColor[0];
            to->mColors[2].y = ((MapLight*)rows)->mColor[1];
            to->mColors[2].z = ((MapLight*)rows)->mColor[2];
            to->mColors[3].x = ((MapLight*)rows)->mAround[0];
            to->mColors[3].y = ((MapLight*)rows)->mAround[1];
            to->mColors[3].z = ((MapLight*)rows)->mAround[2];
        }
    }
}

void fn_7F33C120(Matrix* matrix, s32 row) {
    Instance* instance = (Instance*)matrix;
    Lighting lighting;
    Vec4 light;

    LightsAtStill(&instance->mMatrix.mRow[3], &lighting, NULL);
    MatrixApply(&lighting.mPlaces, &instance->mMatrix.mRow[row], &light);
    light.x = AbsF(light.x);
    light.y = AbsF(light.y);
    light.z = AbsF(light.z);
    light.w = 1.0f;
    MatrixApply(&lighting.mColorRows, &light, &light);
    instance->r += ((s32)(light.x < 0.0f ? 0.0f : light.x) - instance->r) / 2;
    instance->g += ((s32)(light.y < 0.0f ? 0.0f : light.y) - instance->g) / 2;
    instance->b += ((s32)(light.z < 0.0f ? 0.0f : light.z) - instance->b) / 2;
    instance->mAlpha = 128;
    if (instance->r > 255) {
        instance->r = 255;
    }
    if (instance->g > 255) {
        instance->g = 255;
    }
    if (instance->b > 255) {
        instance->b = 255;
    }
}
