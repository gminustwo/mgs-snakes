#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Game/Rex.h"

/* The big walking tank turns to where it saw Snake, or walks there: but its nose must not leave the hangar. */

#define PART(n) (&self->mBody.mObject->mParts[n].mMatrix)

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

static f32 sLeastTurn = 113.77f;        /* 10 degrees */
static Vec4 sNose = {-362.0f, -172.0f, 16500.0f, 0.0f};

void fn_7F07173C(Rex* self) {
    Angles angles;
    Vec4 nose;
    s32 last;
    f32 goal;
    s32 isBlocked;
    s32 step;
    f32 turn;
    s32 count;
    s32 i;

    if (self->x2a79_ != 0) {
        last = 0;
        if (self->x2f58_ == 1) {
            turn = 60.0f * 4096.0f / 360.0f;
            if (self->x2ce8_ < 0) {
                turn *= -1.0f;
            }
        } else {
            turn = self->x2ce8_;
        }
        step = 0x71;
        goal = (s32)((f32)self->x2cec_ + turn) & 0xFFF;
        angles = gNoAngles;
        count = AbsF(self->x2ce8_ / 0x71);
        isBlocked = 0;
        if (self->x2ce8_ < 0) {
            step *= -1.0f;
        }
        for (i = 0; i < count; i++) {
            angles.y += step;
            TransformSet(PART(11));
            TransformTurn(&angles);
            TransformPoints(&sNose, &nose, 1);
            if (nose.x > 15000.0f || nose.x < -15000.0f || nose.z > 25000.0f || nose.z < -25000.0f) {
                isBlocked = 1;
                break;
            }
            last = angles.y;
        }
        if (AbsF(turn) >= sLeastTurn && AbsF(last) > 0.0f && (self->x2f58_ == 1 || self->x2ce4_ >= 3000)) {
            if (self->xc08_ == 1) {
                self->mWantedYaw = (s16)((u16)(s32)MIN((f32)((self->x2cec_ + last) & 0xFFF), goal) << 4) >> 4;
            } else if (fn_7F071314(self, 3, 12) == 1) {
                RexSetTask(self, 1);
            }
        } else if (self->x2ce4_ < 10000 || self->x2ce4_ > 25000 || isBlocked == 1) {
            if (self->xc08_ == 1) {
                Vec4 way;
                f32 x, z;

                PSVEC4Subtract(&self->x2cd4_, &self->mControl.mPosition, &way);
                VecNormalize(&way, &way);
                PSVEC4Scale(&way, &way, self->xb94_);
                if (self->x2ce4_ < 10000 || isBlocked == 1) {
                    self->mStride[1].z = self->mStride[0].z = 0.0f;
                } else {
                    self->mStride[1].z = self->mStride[0].z = 4000.0f;
                }
                PSVEC4Add(&self->mControl.mPosition, &way, &self->mWantedPlace);
                x = self->mWantedPlace.x;
                z = self->mWantedPlace.z;
                self->mWantedPlace.x = MAX(MIN(self->mWantedPlace.x, 7500.0f), -7500.0f);
                self->mWantedPlace.z = MAX(MIN(self->mWantedPlace.z, 17500.0f), -17500.0f);
                if (x != self->mWantedPlace.x || z != self->mWantedPlace.z) {
                    self->x2f58_ = 1;
                } else {
                    self->x2f58_ = 0;
                }
            } else if (fn_7F071314(self, 1, 12) == 1) {
                RexSetTask(self, 1);
            }
        }
    }
}
