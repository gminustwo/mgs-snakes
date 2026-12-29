#include "Game/RandomTables.h"
#include "Game/Effects.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

enum { kRandoms = 4096 };

static f32 sRandom01[kRandoms];         /* 80579EC0 */
static f32 sRandomBothWays[kRandoms];   /* 80575EC0 */
static s32 sHas01;                      /* 80575EB4  1: made */
static s32 sHasBothWays;                /* 80575EB0 */

void Vec4sScale(Vec4* to, const Vec4* from, s32 count, f32 scale) {
    while (--count >= 0) {
        PSVEC4Scale(from, to, scale);
        to++;
        from++;
    }
}

static void RandomMake01(void) {
    s32 count = kRandoms;
    f32* to = sRandom01;

    while (--count >= 0) {
        *to++ = Random01();
    }
}

static void RandomMakeBothWays(void) {
    s32 count = kRandoms;
    f32* to = sRandomBothWays;

    while (--count >= 0) {
        *to++ = RandomBothWays();
    }
}

void RandomFill01(f32* to, s32 count) {
    s32 left, first;

    if (sHas01 == 0) {
        sHas01 = 1;
        RandomMake01();
    }
    if (count > 0) {
        first = Random() >> 8 & 0xFFC;
        left = kRandoms - first;
        if (left >= count) {
            memcpy(to, &sRandom01[first], count * sizeof(f32));
        } else {
            memcpy(to, &sRandom01[first], left * sizeof(f32));
            memcpy(&to[left], sRandom01, (first + count - kRandoms) * sizeof(f32));
        }
    }
}

void fn_7F1C77B0(f32* to, s32 count) {
    s32 left, first;

    if (sHasBothWays == 0) {
        sHasBothWays = 1;
        RandomMakeBothWays();
    }
    if (count > 0) {
        first = Random() >> 8 & 0xFFC;
        left = kRandoms - first;
        if (left >= count) {
            memcpy(to, &sRandomBothWays[first], count * sizeof(f32));
        } else {
            memcpy(to, &sRandomBothWays[first], left * sizeof(f32));
            memcpy(&to[left], sRandomBothWays, (first + count - kRandoms) * sizeof(f32));
        }
    }
}
