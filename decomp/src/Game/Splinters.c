#include "Game/Effects.h"
#include "Game/HitEffects.h"
#include "Game/JeepSnake.h"
#include "Game/Splinters.h"
#include "Game/Status.h"

/* Splinters that glow and fly up from a place, all around. */

/* Reddish ones. A few only while Snake has that status; in the jeep they fly longer. */
void fn_7F1E088C(const Matrix* at) {
    Vec4 color;
    Angles low;
    Angles high;
    s32 count;

    low.x = 0x300;
    low.y = 0;
    low.z = 0;
    high.x = 0x200;
    high.y = 0x1000;
    high.z = 0;
    color.x = 255.0f;
    color.y = 128.0f;
    color.z = 128.0f;
    color.w = 50.0f;
    if (SnakeStatus(0x200000000000LL, 0)) {
        count = 4;
    } else {
        count = 24;
    }
    fn_7F1D4B50(count, at, &low, &high, 1.0f, 32.0f, 0.0f, 1.0f, &color, JeepSnakeIsThere() ? 40 : 15);
}

void* fn_7F1E0984(const Matrix* at) {
    Vec4 color;
    Angles low;
    Angles high;

    low.x = 0x300;
    low.y = 0;
    low.z = 0;
    high.x = 0x200;
    high.y = 0x1000;
    high.z = 0;
    color.x = 255.0f;
    color.y = 255.0f;
    color.z = 255.0f;
    color.w = 50.0f;
    return fn_7F1D4B50(24, at, &low, &high, 1.0f, 32.0f, 0.0f, 1.0f, &color, 15);
}
