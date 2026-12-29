#include "Engine/Ease.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/Ground.h"
#include "Sdk/MTX.h"

/* The list of what can be aimed at, and turning bodies towards it. */

#define kPi 3.1415927f

typedef struct AimTargets {
    AimTarget* mFirst;              /* 0x00 */
    AimTarget* mLast;               /* 0x04 */
    s32 mCount;                     /* 0x08 */
    f32 mRange;                     /* 0x0C */
    s32 mMode;                      /* 0x10 */
} AimTargets;

extern AimTargets gAimTargets;      /* 80556C78 */

enum { kPartHead = 12 };            /* a guess: the second place that is looked at when a wall is before the first */


static void AnglesToFloats(const Angles* angles, Vec4* to);

static s32 VecLengthFlat(const Vec4* v) {
    f32 sum = v->x * v->x;

    sum += v->z * v->z;
    return SqrtAbs(sum);
}

/* 1024: level */
static s32 VecPitchFromUp(const Vec4* v) {
    return (s32)(2048.0f * Atan2F(VecLengthFlat(v), v->y) / kPi) & 0xFFF;
}

static s32 VecLengthWhole(const Vec4* v) {
    f32 x, y, z;

    x = v->x * v->x;
    y = v->y * v->y;
    z = v->z * v->z;
    return SqrtAbs(x + y + z);
}

static s32 AngleSigned(s32 angle) {
    angle &= 0xFFF;
    if (angle >= 0x800) {
        angle -= 0x1000;
    }
    return angle;
}

static void AnglesSigned(Angles* angles) {
    angles->x &= 0xFFF;
    if (angles->x >= 0x800) {
        angles->x -= 0x1000;
    }
    angles->y &= 0xFFF;
    if (angles->y >= 0x800) {
        angles->y -= 0x1000;
    }
    angles->z = 0;
}

void AimTargetsInit(void) {
    gAimTargets.mFirst = NULL;
    gAimTargets.mLast = NULL;
    gAimTargets.mCount = 0;
    gAimTargets.mRange = 6000.0f;
    gAimTargets.mMode = 0;
}

void AimTargetSet(AimTarget* target, Matrix* matrix, Body* body, s32* map, Control* control, s32 flags) {
    target->mMatrix = matrix;
    target->mBody = body;
    target->mMap = map;
    target->mControl = control;
    target->mFlags = flags;
    target->mTarget = NULL;
}

void AimTargetsSetRange(f32 range) {
    gAimTargets.mRange = range;
}

void AimTargetsSetMode(s32 mode) {
    gAimTargets.mMode = mode;
}

void AimTargetSetTarget(AimTarget* aim, Target* target) {
    aim->mTarget = target;
}

void AimTargetAdd(AimTarget* target) {
    if (gAimTargets.mFirst == NULL) {
        gAimTargets.mFirst = target;
    }
    target->mPrev = gAimTargets.mLast;
    if (target->mPrev != NULL) {
        target->mPrev->mNext = target;
    }
    target->mNext = NULL;
    gAimTargets.mLast = target;
    gAimTargets.mCount++;
}

AimTarget* AimTargetFirst(void) {
    return gAimTargets.mFirst;
}

static void AimTargetUnlink(AimTarget* target) {
    if (target->mPrev != NULL) {
        target->mPrev->mNext = target->mNext;
    } else {
        gAimTargets.mFirst = target->mNext;
    }
    if (target->mNext != NULL) {
        target->mNext->mPrev = target->mPrev;
    } else {
        gAimTargets.mLast = target->mPrev;
    }
    gAimTargets.mCount--;
}

void AimTargetRemove(AimTarget* target) {
    AimTarget* at;

    for (at = gAimTargets.mFirst; at != NULL; at = at->mNext) {
        if (at == target) {
            AimTargetUnlink(target);
            return;
        }
    }
}

AimTarget* AimTargetNearest(const Vec4* from, s32 yaw, s32 range, s32 angle, u32 grounds) {
    AimTarget* next;
    AimTarget* target;
    AimTarget* best;
    s32 distance;
    s32 bestDistance = range + 100;
    Vec4 place;
    Vec4 way;

    best = NULL;
    next = gAimTargets.mFirst;
    while (next != NULL) {
        target = next;
        next = next->mNext;
        if (target->mFlags & kAimTargetNotNearest) {
            continue;
        }
        MatrixPlace(target->mMatrix, &place);
        VecSubtract(&place, from, &way);
        distance = VecLengthWhole(&way);
        if (distance > bestDistance) {
            continue;
        }
        if (AngleBetween(yaw, VecYaw(&way)) > angle) {
            continue;
        }
        if (grounds != 0 && fn_7F10B744(grounds, from, &place, 0xF, 0x44, 0x4044)) {
            continue;
        }
        bestDistance = distance;
        best = target;
    }
    return best;
}

AimTarget* AimTargetNext(const Vec4* from, const Angles* look, const Angles* limits, AimTarget* now, s32 way, u32 grounds) {
    f32 distance;
    f32 bestDistance;
    s32 off, pitch, yaw, count;
    AimTarget* next = gAimTargets.mFirst;
    AimTarget* target;
    AimTarget* best;
    Vec4* head;
    s32 bestOff, hasOne;

    Vec4 place;
    Vec4 line;
    Angles start;
    Angles to;
    s32 i;

    start = *look;
    count = gAimTargets.mCount;

    best = NULL;
    if (now != NULL) {
        for (i = 0; next != now;) {
            i++;
            if (i >= count) {
                break;
            }
            next = next->mNext;
        }
        if (i >= count) {
            next = gAimTargets.mFirst;
        } else {
            next = next->mNext;
        }
    } else {
        way = -1;
    }
    bestDistance = 1.0e7f;
    bestOff = 10000000;
    yaw = start.y;
    pitch = start.x;
    hasOne = 0;
    for (; count > 0; count--) {
        if (next == NULL) {
            next = gAimTargets.mFirst;
        }
        target = next;
        next = next->mNext;
        if (now != NULL && target == now && hasOne == 1) {
            continue;
        }
        if (target->mFlags & kAimTargetOff) {
            continue;
        }
        MatrixGetPlace(target->mMatrix, &place);
        distance = VecDistance(from, &place);
        if (target->mBody != NULL) {
            if (distance > gAimTargets.mRange && ChannelMissesObject(target->mBody->mObject, 0)) {
                continue;
            }
        } else if (distance > gAimTargets.mRange) {
            continue;
        }
        PSVEC4Subtract(&place, from, &line);
        VecToAngles(&line, &to);
        if (now != NULL && target != now) {
            s32 turn = AngleWay(yaw, to.y);

            if (way == 0 && turn > 0) {
                continue;
            }
            if (way == 1 && turn < 0) {
                continue;
            }
        }
        off = AngleBetween(yaw, to.y);
        if (limits->y > 0 && off > limits->y) {
            continue;
        }
        i = AngleBetween(pitch, to.x);
        if (limits->x > 0 && i > limits->x) {
            continue;
        }
        off += i;
        if (gAimTargets.mMode == 1) {
            if (off > bestOff) {
                continue;
            }
        } else {
            if (off > bestOff) {
                continue;
            }
            if (distance > bestDistance) {
                continue;
            }
        }
        if (target->mBody != NULL && target->mBody->mObject->mPartCount > kPartHead) {
            head = &target->mBody->mObject->mParts[kPartHead].mMatrix.mRow[3];
        } else {
            head = NULL;
        }
        if (grounds != 0) {
            if (fn_7F10B744(grounds, from, &place, 0xF, 0x10000, 0x14000)) {
                if (head == NULL || fn_7F10B744(grounds, from, head, 0xF, 0x10000, 0x14000)) {
                    continue;
                }
            }
            if (fn_7F10B744(grounds, from, &place, 0xF, 0xC0, 0x40C0)) {
                if (head == NULL || fn_7F10B744(grounds, from, head, 0xF, 0xC0, 0x40C0)) {
                    continue;
                }
            }
        }
        bestDistance = distance;
        bestOff = off;
        best = target;
        hasOne = 1;
    }
    return best;
}

s32 AimTargetIsInView(AimTarget* target, const Vec4* from, const Angles* look, const Angles* limits, s32 grounds) {
    AimTarget* first = gAimTargets.mFirst;
    s32 count = gAimTargets.mCount;
    AimTarget* last;
    AimTarget* next;
    s32 i;
    AimTarget* at;

    at = first;
    for (i = count; i > 0; i--) {
        if (at == target) {
            break;
        }
        at = at->mNext;
    }
    if (i == 0) {
        return 0;
    }
    last = gAimTargets.mLast;
    next = target->mNext;
    gAimTargets.mFirst = target;
    gAimTargets.mLast = target;
    gAimTargets.mCount = 1;
    target->mNext = NULL;
    i = AimTargetNext(from, look, limits, NULL, -1, grounds) != NULL;
    gAimTargets.mLast = last;
    gAimTargets.mFirst = first;
    gAimTargets.mCount = count;
    target->mNext = next;
    return i;
}

void AnglesToTurn(const Angles* angles, Vec4* turn) {
    Vec4 radians;

    AnglesToFloats(angles, &radians);
    fn_7F11350C(turn, &radians);
    fn_7F1139E4(turn, turn);
}

void AnglesToTurnPitch(const Angles* angles, Vec4* turn) {
#pragma STDC FP_CONTRACT OFF         /* the game squares w first and then subtracts */
    Vec4 radians;
    f32 side;

    AnglesToFloats(angles, &radians);
    turn->w = cosf(radians.x / 2.0f);
    side = SqrtAbs(1.0f - turn->w * turn->w);
    if (radians.x < 0.0f) {
        side = -side;
    }
    turn->x = side * cosf(radians.y);
    turn->z = side * -sinf(radians.y);
    turn->y = 0.0f;
}

void AimAngles(const Vec4* from, s32 yaw, const Vec4* to, Angles* angles) {
    Vec4 way;

    PSVEC4Subtract(to, from, &way);
    angles->x = (s16)VecPitchFromUp(&way) - 0x400;
    angles->y = AngleWay(yaw, VecYaw(&way));
    angles->z = 0;
}

void AimEase(const Vec4* from, s32 yaw, const Vec4* to, Angles* angles) {
    Angles want;

    AimAngles(from, yaw, to, &want);
    AnglesSigned(angles);
    EaseAnglesBy8(angles, &want, 2);
}

void AimEaseLimited(const Vec4* from, s32 yaw, const Vec4* to, Angles* angles) {
    Angles want;

    AimAngles(from, yaw, to, &want);
    if (want.y > 0x400) {
        want.y = 0x400;
    }
    if (want.y < -0x400) {
        want.y = -0x400;
    }
    if (want.x < -0x300) {
        want.x = -0x300;
    }
    if (want.x > 0x300) {
        want.x = 0x300;
    }
    AnglesSigned(angles);
    EaseAnglesBy8(angles, &want, 2);
}

void AimEaseTo(const Vec4* from, s32 yaw, s32 before, const Vec4* to, Angles* angles, s32 frames, s32 step, const s16* limits) {
    Angles want;
    s32 now;

    AimAngles(from, yaw, to, &want);
    if (want.y > limits[0]) {
        want.y = limits[0];
    } else if (want.y < -limits[1]) {
        want.y = -limits[1];
    }
    if (want.x < -limits[2]) {
        want.x = -limits[2];
    } else if (want.x > limits[3]) {
        want.x = limits[3];
    }
    AnglesSigned(angles);
    now = before + angles->y;
    if (step != 0) {
        angles->x = EaseStep(angles->x, want.x, step);
        now = EaseStep(now, want.y + yaw, step);
    } else if (frames == 0) {
        angles->x = EaseAngleBy8(angles->x, want.x);
        now = EaseAngleBy8(now, want.y + yaw);
    } else {
        angles->x = EaseAngleIn(angles->x, want.x, frames);
        now = EaseAngleIn(now, want.y + yaw, frames);
    }
    angles->y = AngleSigned((s16)(now - yaw));
    if (angles->y > limits[0]) {
        angles->y = limits[0];
    } else if (angles->y < -limits[1]) {
        angles->y = -limits[1];
    }
}

void AimEaseToYaw(const Vec4* from, s32 yaw, s32 before, s32 to, Angles* angles, s32 frames, s32 step, const s16* limits) {
    s16 wantX, wantY;
    s32 now;

    wantX = 0;
    wantY = AngleWay(yaw, to);
    if (wantY > limits[0]) {
        wantY = limits[0];
    } else if (wantY < -limits[1]) {
        wantY = -limits[1];
    }
    if (wantX < -limits[2]) {
        wantX = -limits[2];
    } else if (wantX > limits[3]) {
        wantX = limits[3];
    }
    AnglesSigned(angles);
    now = before + angles->y;
    if (step != 0) {
        angles->x = EaseStep(angles->x, wantX, step);
        now = EaseStep(now, wantY + yaw, step);
    } else if (frames == 0) {
        angles->x = EaseAngleBy8(angles->x, wantX);
        now = EaseAngleBy8(now, wantY + yaw);
    } else {
        angles->x = EaseAngleIn(angles->x, wantX, frames);
        now = EaseAngleIn(now, wantY + yaw, frames);
    }
    angles->y = AngleSigned((s16)(now - yaw));
}

#define TURN(bone)                             \
    motion->mTurns[bone] = turn;               \
    motion->mTurnedBones |= 1 << (bone)

void BodyTurnWaist(Body* body, Angles* angles, s32 yaw, s32 flags) {
    Motion* motion = body->mMotion;
    Vec4 turn;
    Angles part;

    part.x = 0;
    part.y = 0;
    part.z = 0;
    if (flags & 8) {
        if (angles->y != angles->w) {
            part.y = EaseAngleBy8(angles->w, angles->y);
        } else {
            part.y = angles->y;
        }
        angles->w = part.y;
        AnglesToTurn(&part, &turn);
        TURN(1);
    }
    part.x = angles->x;
    AnglesToTurnPitch(&part, &turn);
    TURN(2);
}

void BodyTurnUpper(Body* body, Angles* angles, s32 yaw, s32 flags, s32 frames) {
    Motion* motion = body->mMotion;
    Vec4 turn;
    Angles part;

    part.x = 0;
    part.y = 0;
    part.z = 0;
    if (flags & 0x20) {
        if (frames == 0) {
            part.y = EaseAngleBy8(angles->w, angles->y / 2);
        } else {
            part.y = EaseAngleIn(angles->w, angles->y / 2, frames);
        }
        angles->w = part.y;
        AnglesToTurn(&part, &turn);
        TURN(2);
    } else if (flags & 8) {
        if (frames == 0) {
            part.y = EaseAngleBy8(angles->w, angles->y);
        } else {
            part.y = EaseAngleIn(angles->w, angles->y, frames);
        }
        angles->w = part.y;
        AnglesToTurn(&part, &turn);
        TURN(2);
    }
    if (flags & 1) {
        if (flags & 0x28) {
            part.y = angles->y - angles->w;
            AnglesToTurn(&part, &turn);
            TURN(11);
            part.y = angles->y;
            part.x = angles->x;
            AnglesToTurnPitch(&part, &turn);
        } else if (angles->w != 0) {
            if (frames == 0) {
                part.y = EaseAngleBy8(angles->w, 0);
            } else {
                part.y = EaseAngleIn(angles->w, 0, frames);
            }
            angles->w = part.y;
            AnglesToTurn(&part, &turn);
            TURN(2);
            part.y = angles->y;
            part.x = angles->x;
            AnglesToTurnPitch(&part, &turn);
        } else {
            part.y = angles->y;
            part.x = angles->x;
            AnglesToTurn(&part, &turn);
        }
        TURN(12);
    }
    if (flags & 6) {
        if (flags & 0x28) {
            part.y = angles->w;
            part.x = angles->x;
            AnglesToTurnPitch(&part, &turn);
        } else if (angles->w != 0) {
            if (frames == 0) {
                part.y = EaseAngleBy8(angles->w, 0);
            } else {
                part.y = EaseAngleIn(angles->w, 0, frames);
            }
            angles->w = part.y;
            part.x = angles->x;
            AnglesToTurnPitch(&part, &turn);
        } else {
            part.y = 0;
            part.x = angles->x;
            AnglesToTurn(&part, &turn);
        }
        if (flags & 2) {
            TURN(4);
        }
        if (flags & 4) {
            TURN(8);
        }
    }
}

void BodyTurnBone(Body* body, const Angles* angles, s32 bone) {
    Vec4 turn;

    AnglesToTurn(angles, &turn);
    body->mMotion->mTurns[bone] = turn;
    body->mMotion->mTurnedBones |= 1 << bone;
}

/* in radians */
static void AnglesToFloats(const Angles* angles, Vec4* to) {
    ShortToFloat(&angles->x, &to->x);
    ShortToFloat(&angles->y, &to->y);
    ShortToFloat(&angles->z, &to->z);
    PSVEC4Scale(to, to, kPi / 2048.0f);
}
