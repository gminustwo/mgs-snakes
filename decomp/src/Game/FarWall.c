#include "Engine/Math.h"
#include "Game/Ground.h"
#include "Game/Walls.h"

/* Whether something is between two places that are too far apart for one look. */

enum { kLookLength = 20000 };

s32 fn_7F0A1994(Maps* maps, Vec4* from, Vec4* to, u32 r6, u32 r7, u32 r8) {
    Vec4 at;
    Vec4 next;
    f32 dx, dy, dz;
    f32 length;
    f32 x, y, z;
    s32 i, count, reached;

    /* a quarter: the squares stay smaller */
    x = (to->x - from->x) / 4.0f;
    y = (to->y - from->y) / 4.0f;
    z = (to->z - from->z) / 4.0f;
    length = 4.0f * SqrtAbs(x * x + y * y + z * z);
    count = (s32)(length / (f32)kLookLength) + 1;
    reached = 0;
    /* parts of the quarter, not of the way: only the last look, which goes to the end, is a long one */
    dx = x / count;
    dy = y / count;
    dz = z / count;
    at = *from;
    next = *from;
    next.x += dx;
    next.y += dy;
    next.z += dz;
    for (i = 0; i < count; i++) {
        reached += kLookLength;
        if (reached > length) {
            next = *to;
        }
        if (fn_7F10B744(maps->x10_, &at, &next, r6, r7, r8)) {
            return 1;
        }
        at.x += dx;
        at.y += dy;
        at.z += dz;
        next.x += dx;
        next.y += dy;
        next.z += dz;
    }
    return 0;
}
