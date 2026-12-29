#include "Runtime/Convert.h"
#include "Sound/Playing.h"
#include "Sound/SoundMath.h"
#include "Sound/Voice.h"

/* Distances and volumes. */

/* two settings that fn_8004EEAC sets and no one reads, */
static u8 sFirst;
static u8 sSecond;

typedef struct SoundSetting {
    u8 mPercent, x1_;
    u8 mSecondPercent, x3_;
    u16 x4_, x6_;
} SoundSetting;

static SoundSetting sSettings[4];   /* nor these */

/* Not the true distance: the longest side and a quarter of the other two. */
f32 fn_80051D98(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1) {
    f32 low, high, far;

    x1 -= x0;
    if (x1 < 0.0f) x1 = -x1;
    y1 -= y0;
    if (y1 < 0.0f) y1 = -y1;
    z1 -= z0;
    if (z1 < 0.0f) z1 = -z1;
    if (x1 < y1) {
        low = x1;
        high = y1;
    } else {
        low = y1;
        high = x1;
    }
    if (z1 < high) {
        far = high;
        high = z1;
    } else {
        far = z1;
    }
    return (low + high) / 4.0f + far;
}

/* -1: leave it */
void fn_80051E24(s32 r3, s32 first, s32 second) {
    if (first != -1) sFirst = first < 0 ? 0 : first > 127 ? 127 : first;
    if (second != -1) sSecond = second < 0 ? 0 : second > 127 ? 127 : second;
}

void fn_80051E88(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        sSettings[i].mPercent = 100;
        sSettings[i].mSecondPercent = 100;
        sSettings[i].x1_ = 0;
        sSettings[i].x3_ = 0;
        sSettings[i].x4_ = 0;
    }
}

/* From 100 percent down to `percent` at `near`, then on to 0 at `far`. */
u32 fn_80051ED0(u32 distance, u32 near, u32 far, u32 percent) {
    if (distance < near) return percent + (100 - percent) * (near - distance) / near;
    if (distance < far) return percent * (far - distance) / (far - near);
    return 0;
}

/* The volume at a distance, in tenths of a decibel. */
s32 fn_80051F14(u32 distance, u32 reach, u8 curve) {
    u32 percent = 100;

    if (reach != 0) {
        switch (curve) {
        case 0:
            break;
        case 1: {
            f32 part = (f32)distance / (f32)reach;

            percent = TO_U32(100.0f * (1.0f - part * part));    /* farther than it reaches: 0 */
            break;
        }
        case 2:
            percent = fn_80051ED0(distance, reach * 3 / 4, reach, 75);
            break;
        case 3:
            percent = fn_80051ED0(distance, 1800, 9200, 50);
            break;
        case 4:
            percent = fn_80051ED0(distance, 3700, 15167, 50);
            break;
        case 5:
            percent = fn_80051ED0(distance, 800, 2900, 50);
            break;
        case 6:
            percent = 100;
            break;
        case 7:
            {
                u32 far = fn_80051ED0(distance, 7000, 25000, 50);
                percent = far < 30 ? 30 : far;
            }
            break;
        }
    }
    return percent * 9 - 900;
}

s32 fn_80052050(s32 percent) {
    if (percent > 50) return (percent - 50) * 4 - 200;
    if (percent > 10) return (s32)(2.5f * percent) - 325;
    if (percent > 0) return percent * 60 - 900;
    return -904;
}

s32 fn_800520D8(s32 percent) {
    if (percent > 50) return (percent - 50) * 4 - 200;
    if (percent > 10) return (percent - 10) * 5 - 400;
    if (percent > 0) return percent * 50 - 900;
    return -904;
}
