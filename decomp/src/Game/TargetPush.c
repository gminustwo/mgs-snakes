#include "Game/Target.h"
#include "Game/TargetPush.h"

#ifdef __MWERKS__
#define ABS(x) __abs(x)
#else
#define ABS(x) __builtin_abs(x)
#endif

/* Two targets that stand in each other push each other apart, along x or z. */

/* How far the second of two stretches has to move to leave the first: 0 if they don't touch. Each is given by its middle and half of its
   length. */
static s32 PushAlong(s32 a, s32 aHalf, s32 b, s32 bHalf) {
    s32 way = b - a;
    s32 room = aHalf + bHalf;

    if (way >= 0) {
        room -= way;
        if (room < 0) {
            room = 0;
        }
        return room;
    }
    way += room;
    if (way < 0) {
        way = 0;
    }
    return -way;
}

s32 fn_7F0E6B1C(Target* a, Target* b) {
    s32 x, z;

    if (a->mPush == NULL || b->mPush == NULL) {
        return 0;
    }
    x = PushAlong(a->mPosition.x + a->mOffset.x, a->mSize.x, b->mPosition.x + b->mOffset.x, b->mSize.x);
    if (x == 0) {
        return 0;
    }
    z = PushAlong(a->mPosition.z + a->mOffset.z, a->mSize.z, b->mPosition.z + b->mOffset.z, b->mSize.z);
    if (z == 0) {
        return 0;
    }
    if (ABS(x) <= ABS(z)) {
        x /= 2;
        b->mPush->mStep.x += x;
        a->mPush->mStep.x -= x;
    } else {
        z /= 2;
        b->mPush->mStep.z += z;
        a->mPush->mStep.z -= z;
    }
    return 1;
}
