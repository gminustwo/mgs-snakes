#include "Engine/Math.h"
#include "Engine/ObjectDraw.h"
#include "Game/Bottles.h"
#include "Game/PutTools.h"
#include "Game/Walls.h"

/* What a bottle or a slice runs into: first the barriers of the script, then the map's walls and ground. */

/* What it ran into: from which side, */
enum {
    kHitLeft = 0x1, kHitRight = 0x2, kHitTop = 0x4, kHitBottom = 0x8, kHitFront = 0x10, kHitBack = 0x20,
    kHitBox = 0x100, kHitRamp = 0x200,                  /* and what: a barrier, */
    kHitWall = 0x401, kHitGround = 0x804                /* or the map */
};

static s32 BounceOffMap(u32 grounds, Vec4* to, Vec4* place, Vec4* speed, const Vec4* bounce, f32 radius) {
    f32 heights[2];
    s32 hit = 0;

    if (fn_7F1081A8(grounds, to, (s32)radius, 15, 16, (s32)radius)) {
        fn_7F108740(speed);
        hit |= kHitWall;
    }
    if (fn_7F106A30(grounds, place, 15, 0)) {
        fn_7F106FC0(heights);
        if (to->y < heights[0]) {
            place->y = heights[0];
            hit |= kHitGround;
            speed->y *= bounce->y;
        }
    }
    return hit;
}

/* one side of the thing that goes ahead */
#define AHEAD(axis) (barrier->mSize.axis + (speed->axis > kNone ? -1 : 1) * (target != NULL ? target->mSize.axis : kNone))
#define IS_WITHIN(axis) ((s32)(step.axis / barrier->mSize.axis) == 0)

static s32 BounceOffBarriers(Bottles* self, Vec4* to, Vec4* place, Vec4* speed, const Vec4* bounce, Target* target) {
    Vec4 step, gap, corner;
    Vec4 low, high;
    s32 hit = 0;
    BottleBarrier* barrier = self->mBarriers;
    s32 i, axis;

    while (barrier->mMiddle.w > -5.0f) {
        switch ((s32)barrier->mMiddle.w) {
        case kBarrierBox:
            gap.x = AHEAD(x);
            gap.y = AHEAD(y);
            gap.z = AHEAD(z);
            MatrixApply(&target->mMatrix, &target->mOffset, &corner);
            PSVEC4Add(&corner, &target->mPosition, &corner);
            PSVEC4Add(&corner, speed, &corner);
            PSVEC4Subtract(&corner, &barrier->mMiddle, &corner);
            PSVEC4Subtract(&corner, &gap, &gap);
            if (kNone != speed->x) {
                step.w = gap.x / speed->x;
                if (step.w > kNone && step.w <= 1.0f) {
                    PSVEC4Scale(speed, &step, step.w);
                    PSVEC4Add(&step, &corner, &step);
                    if (IS_WITHIN(y) && IS_WITHIN(z)) {
                        place->x += gap.x;
                        speed->x *= bounce->x;
                        hit |= gap.x > kNone ? kHitBox | kHitLeft : kHitBox | kHitRight;
                    }
                }
            }
            if (kNone != speed->y) {
                step.w = gap.y / speed->y;
                if (step.w > kNone && step.w <= 1.0f) {
                    PSVEC4Scale(speed, &step, step.w);
                    PSVEC4Add(&step, &corner, &step);
                    if (IS_WITHIN(x) && IS_WITHIN(z)) {
                        speed->y *= bounce->y;
                        if (gap.y > kNone) {
                            hit |= kHitBox | kHitTop;
                            place->y = barrier->mMiddle.y + barrier->mSize.y;
                        } else {
                            hit = kHitBox | kHitBottom;         /* forgets the others */
                            place->y += gap.y;
                        }
                    }
                }
            }
            if (kNone != speed->z) {
                step.w = gap.z / speed->z;
                if (step.w > kNone && step.w <= 1.0f) {
                    PSVEC4Scale(speed, &step, step.w);
                    PSVEC4Add(&step, &corner, &step);
                    if (IS_WITHIN(x) && IS_WITHIN(y)) {
                        place->z += gap.z;
                        speed->z *= bounce->z;
                        hit |= gap.y > kNone ? kHitBox | kHitFront : kHitBox | kHitBack;     /* y: a mistake of the game's */
                    }
                }
            }
            barrier++;
            break;
        case kBarrierPlane:
            PSVEC4Subtract(&barrier->mMiddle, place, &gap);
            VecNormalize(speed, &step);
            PSVEC4Scale(&step, &step, PSVECDotProduct(&gap, &step));
            PSVEC4Add(&step, place, &step);
            PSVEC4Subtract(&step, &barrier->mMiddle, &step);
            if (IS_WITHIN(x) && IS_WITHIN(y) && IS_WITHIN(z)) {
                hit |= kHitBack;
            }
            barrier++;
            break;
        case kBarrierRamp:
            MatrixApply(&target->mMatrix, &target->mOffset, &step);
            PSVEC4Add(&step, &target->mPosition, &step);
            PSVEC4Add(&step, speed, &step);
            PSVEC4Subtract(&step, &barrier->mMiddle, &step);
            low.x = low.y = low.z = 60000.0f;
            high.x = high.y = high.z = -60000.0f;
            gap.w = kNone;
            for (i = 8; --i >= 0;) {
                gap.x = i & 1 ? target->mSize.x : -target->mSize.x;
                gap.y = i & 2 ? target->mSize.y : -target->mSize.y;
                gap.z = i & 4 ? target->mSize.z : -target->mSize.z;
                MatrixApply(&target->mMatrix, &gap, &gap);
                BoxExtend(&low, &high, &gap);
            }
            PSVEC4Subtract(&high, &low, &gap);
            PSVEC4Scale(&gap, &gap, 0.5f);
            ((f32*)&gap)[(s32)barrier->mSize.w] = kNone;
            PSVEC4Subtract(&barrier->mSize, &gap, &gap);
            /* The sides it is outside of; none when the one that counts is among them. */
            axis = ((s32)(step.x / gap.x) != 0 ? 1 : 0) | ((s32)(step.y / gap.y) != 0 ? 2 : 0) | ((s32)(step.z / gap.z) != 0 ? 4 : 0);
            axis &= axis & 1 << (s32)barrier->mSize.w ? 0 : ~(1 << (s32)barrier->mSize.w);
            if (axis & 1) {
                if (step.x < kNone) {
                    hit |= kHitRamp | kHitLeft;
                    place->x += speed->x - step.x - gap.x;
                } else {
                    hit |= kHitRamp | kHitRight;
                    place->x += gap.x + (speed->x - step.x);
                }
                speed->x *= bounce->x;
            }
            if (axis & 2) {
                if (step.y < kNone) {
                    hit |= kHitRamp | kHitTop;
                    place->y = barrier->mMiddle.y - barrier->mSize.y;
                } else {
                    hit |= kHitRamp | kHitBottom;
                    place->y += gap.y + (speed->y - step.y);
                }
                speed->y *= bounce->y;
            }
            if (axis & 4) {
                if (step.y < kNone) {           /* y again */
                    hit |= kHitRamp | kHitFront;
                    place->z += speed->z - step.z - gap.z;
                } else {
                    hit |= kHitRamp | kHitBack;
                    place->z += gap.z + (speed->z - step.z);
                }
                speed->z *= bounce->z;
            }
            barrier++;
            break;
        default:
            /* A level is only a middle long, so this size is the next one's. */
            PSVEC4Subtract(to, &barrier->mMiddle, &step);
            if (!IS_WITHIN(z)) {                /* a mistake as well (a guess) */
                place->y = step.y > kNone ? barrier->mMiddle.y : -barrier->mMiddle.y;
                hit |= kHitFront;
                speed->y *= -1.0f;
            }
            barrier = (BottleBarrier*)&barrier->mSize;
            break;
        }
    }
    return hit;
}

s32 BottleBounce(Bottles* self, Vec4* place, Vec4* speed, const Vec4* bounce, Target* target, f32 radius) {
    Vec4 to;
    s32 hit;

    PSVEC4Add(place, speed, &to);
    hit = BounceOffBarriers(self, &to, place, speed, bounce, target);
    if (hit == 0) {
        hit = BounceOffMap(self->mGrounds, &to, place, speed, bounce, radius);
    }
    return hit;
}
