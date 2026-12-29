#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Vector.h"
#include "Game/LightColor.h"

/* What color a thing has in a Lighting, for prims, which the graphics chip doesn't light. */

static u8 ColorByte(f32 value) {
    if (value > 255.0f) {
        return 255;
    }
    if (value < 0.0f) {
        return 0;
    }
    return value;
}

static void LightColorAround(u8* color, Lighting* light);

void LitColor(u8* color, Lighting* light, const Vec4* normal) {
    f32 power[4];
    Vec4 to;
    Vec4 way;
    s32 i;

    if (normal == NULL) {
        LightColorAround(color, light);
        return;
    }
    VecNormalize(normal, &way);
    for (i = 0; i < 3; i++) {
        to.x = light->mX[i];
        to.y = light->mY[i];
        to.z = light->mZ[i];
        power[i] = PSVECDotProduct(&way, &to);
    }
    to.x = power[0] * light->mColors[0].x + power[1] * light->mColors[1].x + power[2] * light->mColors[2].x;
    to.y = power[0] * light->mColors[0].y + power[1] * light->mColors[1].y + power[2] * light->mColors[2].y;
    to.z = power[0] * light->mColors[0].z + power[1] * light->mColors[1].z + power[2] * light->mColors[2].z;
    color[0] = ColorByte(light->mColors[3].x + to.x);
    color[1] = ColorByte(light->mColors[3].y + to.y);
    color[2] = ColorByte(light->mColors[3].z + to.z);
}

/* From no side in particular: half of what each light can do. */
static void LightColorAround(u8* color, Lighting* light) {
    f32 power[4];
    Vec4 to;
    s32 i;

    for (i = 0; i < 3; i++) {
        to.x = light->mX[i];
        to.y = light->mY[i];
        to.z = light->mZ[i];
        power[i] = VecLength(&to);
    }
    to.x = 0.5f * (light->mColors[0].x * power[0] + light->mColors[1].x * power[1] + light->mColors[2].x * power[2]);
    to.y = 0.5f * (light->mColors[0].y * power[0] + light->mColors[1].y * power[1] + light->mColors[2].y * power[2]);
    to.z = 0.5f * (light->mColors[0].z * power[0] + light->mColors[1].z * power[1] + light->mColors[2].z * power[2]);
    color[0] = ColorByte(light->mColors[3].x + to.x);
    color[1] = ColorByte(light->mColors[3].y + to.y);
    color[2] = ColorByte(light->mColors[3].z + to.z);
}
