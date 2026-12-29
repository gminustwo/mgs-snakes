#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Game/Rex.h"

/* Small things that several files of the big walking tank use. */

/* Beyond these a point doesn't fit into an s16 any more, with 16 mm to spare. */
#define LOWEST (-0x8000 + 16)
#define HIGHEST (0x7FFF - 16)

/* One direction of it: the end moves along the line to where that coordinate is in range. */
#define KEEP_IN_RANGE(c, a, b)                                          \
    whole = at.c;                                                       \
    if (whole < LOWEST) {                                               \
        at.c = limit = LOWEST;                                          \
    } else if (whole > HIGHEST) {                                       \
        at.c = limit = HIGHEST;                                         \
    } else {                                                            \
        goto c##Done;                                                   \
    }                                                                   \
    all = (whole - from->c) / 16.0f;                                    \
    part = (limit - from->c) / 16.0f;                                   \
    at.a = from->a + (f32)part * (at.a - from->a) / (f32)all;           \
    at.b = from->b + (f32)part * (at.b - from->b) / (f32)all;           \
    isShorter = 1;                                                      \
c##Done:

s32 fn_7F06E1EC(Vec4* from, Vec4* to, Vec4* end, s32 length) {
    Vec4 at = *to;
    s32 isShorter = 0;
    s32 whole, limit, part, all;

    KEEP_IN_RANGE(x, y, z)
    KEEP_IN_RANGE(y, x, z)
    KEEP_IN_RANGE(z, y, x)
    if (isShorter == 1 || length == -1) {
        Vec4 way;

        way.x = (at.x - from->x) / 16.0f;
        way.y = (at.y - from->y) / 16.0f;
        way.z = (at.z - from->z) / 16.0f;
        length = 16.0f * SqrtAbs(PSVECDotProduct((Vec*)&way, (Vec*)&way));
    }
    end->x = at.x;
    end->y = at.y;
    end->z = at.z;
    end->w = 0.0f;
    return length;
}

void fn_7F06E70C(Matrix* matrix, Vec4* at, Vec4* to) {
    Matrix back = kIdentity;
    Vec4 way;

    back.mRow[0].x = matrix->mRow[0].x;
    back.mRow[0].y = matrix->mRow[1].x;
    back.mRow[0].z = matrix->mRow[2].x;
    back.mRow[1].x = matrix->mRow[0].y;
    back.mRow[1].y = matrix->mRow[1].y;
    back.mRow[1].z = matrix->mRow[2].y;
    back.mRow[2].x = matrix->mRow[0].z;
    back.mRow[2].y = matrix->mRow[1].z;
    back.mRow[2].z = matrix->mRow[2].z;
    way.x = at->x - matrix->mRow[3].x;
    way.y = at->y - matrix->mRow[3].y;
    way.z = at->z - matrix->mRow[3].z;
    way.w = 1.0f;
    MatrixApply(&back, &way, to);
}

s32 fn_7F06E7E4(u16 to, s32 word) {
    Message message;
    s32 words[8];

    message.mTo = to;
    message.mWords = words;
    message.mWords[0] = word;
    message.mCount = 1;             /* not mWordCount, which MessageSend reads: nobody sets that */
    return MessageSend(&message);
}

Matrix* fn_7F06E824(Matrix* by, Matrix* from, Matrix* to) {
    f32 b21, b22, a00, a12, a02, a01, a11, b20, b11, b02, a10, b10, b00, b01, b12, a21, a20, a22;

    a00 = by->mRow[0].x;
    a01 = by->mRow[0].y;
    a02 = by->mRow[0].z;
    a10 = by->mRow[1].x;
    a11 = by->mRow[1].y;
    a12 = by->mRow[1].z;
    a20 = by->mRow[2].x;
    a21 = by->mRow[2].y;
    a22 = by->mRow[2].z;
    b00 = from->mRow[0].x;
    b01 = from->mRow[0].y;
    b02 = from->mRow[0].z;
    b10 = from->mRow[1].x;
    b11 = from->mRow[1].y;
    b12 = from->mRow[1].z;
    b20 = from->mRow[2].x;
    b21 = from->mRow[2].y;
    b22 = from->mRow[2].z;
    to->mRow[0].x = b00 * a00 + b10 * a01 + b20 * a02;
    to->mRow[1].x = b00 * a10 + b10 * a11 + b20 * a12;
    to->mRow[2].x = b00 * a20 + b10 * a21 + b20 * a22;
    to->mRow[0].y = b01 * a00 + b11 * a01 + b21 * a02;
    to->mRow[1].y = b01 * a10 + b11 * a11 + b21 * a12;
    to->mRow[2].y = b01 * a20 + b11 * a21 + b21 * a22;
    to->mRow[0].z = b02 * a00 + b12 * a01 + b22 * a02;
    to->mRow[1].z = b02 * a10 + b12 * a11 + b22 * a12;
    to->mRow[2].z = b02 * a20 + b12 * a21 + b22 * a22;
    return to;
}
