#include "Engine/Math.h"

/* Up to eight boxes that somebody keeps; nobody does in the finished game. */

typedef struct Boxes {
    u8 x00_[0x48];
    s32 mCount;                     /* 0x48 */
    Vec4 mMin[8];                   /* 0x4C */
    Vec4 mMax[8];                   /* 0xCC */
} Boxes;
CHECK_OFFSETOF(Boxes, mMax, 0xCC);

extern Boxes* lbl_8057F438;         /* always NULL */

/* 1: the point is in none of the boxes. The game's mistake: it looks at the first one again and again. */
s32 fn_7F1F849C(const Vec4* at) {
    s32 isOutside;
    s32 i;

    if (lbl_8057F438 == NULL) {
        return 1;
    }
    isOutside = 1;
    for (i = 0; i < lbl_8057F438->mCount; i++) {
        if (at->x < lbl_8057F438->mMin[0].x || at->x > lbl_8057F438->mMax[0].x || at->y < lbl_8057F438->mMin[0].y
            || at->y > lbl_8057F438->mMax[0].y || at->z < lbl_8057F438->mMin[0].z || at->z > lbl_8057F438->mMax[0].z) {
            continue;
        }
        isOutside = 0;
        break;
    }
    return isOutside;
}
