#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"

/* Matrices from directions, angles from both, and a few more of that kind. */

#define PI 3.1415937f
#define ABS(x) ((x) < 0.0f ? -(x) : (x))
#define ANGLE(radians) (2048.0f * (radians) / PI)

/* A copy with its columns scaled; its place stays. */
void fn_7F22EFC8(Matrix* to, const Matrix* from, const Vec4* scale) {
    to->mRow[3] = from->mRow[3];
    to->mRow[0].x = from->mRow[0].x * scale->x;
    to->mRow[1].x = from->mRow[1].x * scale->x;
    to->mRow[2].x = from->mRow[2].x * scale->x;
    to->mRow[0].y = from->mRow[0].y * scale->y;
    to->mRow[1].y = from->mRow[1].y * scale->y;
    to->mRow[2].y = from->mRow[2].y * scale->y;
    to->mRow[0].z = from->mRow[0].z * scale->z;
    to->mRow[1].z = from->mRow[1].z * scale->z;
    to->mRow[2].z = from->mRow[2].z * scale->z;
}

#define NORMALIZE(row)                                      \
    length = PSVECSquareMag(row);                              \
    if (length != 0.0f) {                                   \
        length = SqrtAbs(length);                           \
        PSVECScale(row, row, 1.0f / length);                \
    }

/* Its z axis goes that way, its x axis lies level. */
void fn_7F22F07C(Matrix* to, Vec4* direction, Vec4* place) {
    Vec4 up = {0.0f, 1.0f, 0.0f, 0.0f};
    Vec4* rows = (Vec4*)to;
    f32 length;

    rows[3] = *place;
    rows[3].w = 1.0f;
    rows[2] = *direction;
    NORMALIZE(&rows[2])
    rows[2].w = 0.0f;
    fn_7F1156FC(&rows[0], &up, direction);
    NORMALIZE(&rows[0])
    rows[0].w = 0.0f;
    PSVECCrossProduct((Vec*)direction, (Vec*)&rows[0], (Vec*)&rows[1]);
    NORMALIZE(&rows[1])
    rows[1].w = 0.0f;
}

/* The same with a direction for its y axis, as near as it gets; NULL: up. If both are the same (or up is 0), it is only turned by a quarter
   about x, whichever way direction goes. */
void fn_7F22F204(Matrix* to, Vec4* direction, Vec4* upward, Vec4* place) {
    Vec4 up = {0.0f, 1.0f, 0.0f, 0.0f};
    f32 meets;
    Vec4* x;                        /* its first row */

    if (upward != NULL) {
        up = *upward;
    }
    VecNormalize(&up, &up);
    meets = PSVECDotProduct(direction, &up);
    x = (Vec4*)to;
    if (0.999999f < ABS(meets) || (up.x == 0.0f && up.y == 0.0f && up.z == 0.0f)) {
        *x = kIdentity.mRow[0];
        to->mRow[1] = kIdentity.mRow[2];
        to->mRow[1].z = -1.0f;
        to->mRow[2] = kIdentity.mRow[1];
        to->mRow[3] = *place;
    } else {
        to->mRow[3] = *place;
        to->mRow[2] = *direction;
        fn_7F1156FC(x, &up, &to->mRow[2]);
        fn_7F1156FC(&to->mRow[1], &to->mRow[2], x);
        VecNormalize(x, x);
        VecNormalize(&to->mRow[1], &to->mRow[1]);
        VecNormalize(&to->mRow[2], &to->mRow[2]);
    }
}

/* The angles of a matrix. -2: it has no direction, -1 or 1: z goes straight up or down. */
s32 fn_7F22F408(Angles* to, const Matrix* matrix) {
    Matrix m;                       /* its rows, of length 1 */
    f32 rise;

    to->x = 0;
    to->y = 0;
    to->z = 0;
    VecNormalize(&matrix->mRow[0], &m.mRow[0]);
    VecNormalize(&matrix->mRow[1], &m.mRow[1]);
    VecNormalize(&matrix->mRow[2], &m.mRow[2]);
    if ((m.mRow[0].y == 0.0f && m.mRow[1].y == 0.0f) || (m.mRow[2].x == 0.0f && m.mRow[2].z == 0.0f)) {
        return -2;
    }
    rise = -m.mRow[2].y;
    if (rise <= -1.0f) {
        to->z = 0;
        to->x = -0x800;
        to->y = ANGLE(Atan2F(-m.mRow[2].x, m.mRow[2].z));
        return -1;
    }
    if (rise >= 1.0f) {
        to->z = 0;
        to->x = 0x800;
        to->y = -(s32)ANGLE(Atan2F(-m.mRow[2].x, m.mRow[2].z));
        return 1;
    }
    to->x = ANGLE(asinf(rise));
    to->y = ANGLE(Atan2F(m.mRow[2].x, m.mRow[2].z));
    to->z = ANGLE(Atan2F(m.mRow[0].y, m.mRow[1].y));
    return 0;
}

/* The angles of a direction of length 1. */
void fn_7F22F628(Angles* to, Vec4* direction) {
    to->x = ANGLE(asinf(-direction->y));
    to->y = ANGLE(Atan2F(direction->x, direction->z));
    to->z = 0;
}

extern u16 lbl_7F482308[0x401];     /* sines of the first quarter of a turn, 32767 = 1 */

/* A sine; 4096 is a full turn. */
f32 fn_7F22F6C4(s32 angle) {
    u32 at = angle & 0xFFF;
    f32 sine;

    if (at > 0xC00) {
        at = 0x1000 - at;
        sine = -(f32)lbl_7F482308[at] / 32768.0f;
    } else if (at > 0x800) {
        at -= 0x800;
        sine = -(f32)lbl_7F482308[at] / 32768.0f;
    } else if (at > 0x400) {
        at = 0x800 - at;
        sine = lbl_7F482308[at] / 32768.0f;
    } else {
        sine = lbl_7F482308[at] / 32768.0f;
    }
    return sine;
}

static f32 sMostLight[4] = {255.0f, 255.0f, 255.0f, 0.0f};

s32 fn_7F22F7F8(const Vec4* normal, const Lighting* lighting) {
    Vec4 light;
    Vec4 color;
    f32 r, g, b;

    TransformSet((Matrix*)&lighting->mPlaces);
    TransformDirections((Vec4*)normal, &light, 1);
    light.x = light.x > 0.0f ? light.x : 0.0f;
    light.y = light.y > 0.0f ? light.y : 0.0f;
    light.z = light.z > 0.0f ? light.z : 0.0f;
    light.w = light.w > 1.0f ? light.w : 1.0f;
    TransformSet((Matrix*)&lighting->mColorRows);
    TransformPoints(&light, &color, 1);
    r = color.x < sMostLight[0] ? color.x : sMostLight[0];
    g = color.y < sMostLight[1] ? color.y : sMostLight[1];
    b = color.z < sMostLight[2] ? color.z : sMostLight[2];
    return (s32)r | (s32)g << 8 | (s32)b << 16;
}
