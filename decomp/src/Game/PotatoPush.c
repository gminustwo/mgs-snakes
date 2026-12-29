#include "Game/BreakPotato.h"

/* Potatoes that come too close to each other: each takes a part of the other's speed, and one that lay still is woken. */

s32 PotatoesPushApart(BreakPotato* self, f32 square) {
    s32 i = self->mPotatoCount;
    s32 k;
    s32 hasWoken = 0;
    Potato* potato = self->mPotatoes;
    Potato* other;
    Vec4 way;

    while (--i >= 0) {
        if (potato->mAct != NULL) {
            other = potato + 1;
            k = i;
            while (--k >= 0) {
                if (other->mAct != NULL) {
                    f32 x, y, z, distance;

                    VecBetween(&way, &potato->mPlace, &other->mPlace);
                    x = way.x * way.x;
                    y = way.y * way.y;
                    z = way.z * way.z;
                    distance = x + y + z;
                    if (distance <= square) {
                        f32 part = (way.x * (other->mSpeed.x - potato->mSpeed.x) + way.y * (other->mSpeed.y - potato->mSpeed.y) +
                                    way.z * (other->mSpeed.z - potato->mSpeed.z)) / distance;

                        part = part < 0.0f ? 0.2f : (part < 0.7f ? part : 0.7f);
                        PSVEC4Scale(&way, &way, part);
                        PSVEC4Subtract(&other->mSpeed, &way, &other->mSpeed);
                        PSVEC4Add(&potato->mSpeed, &way, &potato->mSpeed);
                        if (other->mAct == PotatoRests) {
                            other->mAct = PotatoFalls;
                            other->mIsPushed = hasWoken = 1;
                        }
                        if (potato->mAct == PotatoRests) {
                            potato->mAct = PotatoFalls;
                            potato->mIsPushed = hasWoken = 1;
                        }
                    }
                }
                other++;
            }
        }
        potato++;
    }
    return hasWoken;
}

s32 PotatoPushOthers(BreakPotato* self, Potato* potato, f32 reach) {
    s32 i = self->mPotatoCount;
    s32 hasWoken = 0;
    Potato* other = self->mPotatoes;
    Vec4 way;

    while (--i >= 0) {
        if (other->mAct != NULL && potato != other) {
            f32 x, y, z, distance, far;

            VecBetween(&way, &other->mPlace, &potato->mPlace);
            x = way.x * way.x;
            y = way.y * way.y;
            z = way.z * way.z;
            distance = x + y + z;
            far = other->mTarget.mSize.x + reach;
            if (distance <= far * far) {
                f32 part = (way.x * (potato->mSpeed.x - other->mSpeed.x) + way.y * (potato->mSpeed.y - other->mSpeed.y) +
                            way.z * (potato->mSpeed.z - other->mSpeed.z)) / distance;

                part = part < 0.0f ? 0.1f : (part < 0.7f ? part : 0.7f);
                PSVEC4Scale(&way, &way, part);
                PSVEC4Subtract(&potato->mSpeed, &way, &potato->mSpeed);
                PSVEC4Add(&other->mSpeed, &way, &other->mSpeed);
                potato->mSpeed.y += 8.0f;
                other->mSpeed.y += 8.0f;
                if (potato->mAct == PotatoRests) {
                    potato->mAct = PotatoFalls;
                    potato->mIsPushed = hasWoken = 1;
                }
                if (other->mAct == PotatoRests) {
                    other->mAct = PotatoFalls;
                    other->mIsPushed = hasWoken = 1;
                }
            }
        }
        other++;
    }
    return hasWoken;
}
