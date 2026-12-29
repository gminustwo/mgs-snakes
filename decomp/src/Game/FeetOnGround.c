#include "Game/FeetOnGround.h"
#include "Engine/Matrix.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Engine/VectorWork.h"
#include "Game/Walls.h"

/* Bends a figure's legs so that both feet stand on the ground. The hip stays where the motion has it, unless both feet would hang in the
   air: then the whole figure is lowered. Each leg is a triangle of thigh, shin and the way from the hip to where the foot has to be. */

enum { kThigh, kShin, kFoot, kLegParts };                       /* one after the other among the figure's parts, */
enum { kRightLeg = 13, kLeftLeg = 17 };                         /* from here on (which is the right one is a guess) */

enum {                                                          /* FeetWork.mFlags */
    kRightBends = 1, kLeftBends = 2,                            /* the leg has to change */
    kRightFlat = 4, kLeftFlat = 8                               /* the foot takes the ground's slope */
};

/* Its place is the end of the scratchpad. */
typedef struct FeetWork {
    Matrix mRoot;                                               /* 0x000  the figure's */
    Matrix mBack;                                               /* 0x040  its turn the other way round */
    Vec4 mTurn, mTurnBack;                                      /* 0x080  the same two as quaternions */
    Matrix mRight[kLegParts];                                   /* 0x0A0 */
    Matrix mLeft[kLegParts];                                    /* 0x160 */
    Vec4 mRightFoot, mLeftFoot;                                 /* 0x220  where they go */
    Vec4 mShinAxis, mShinRest;                                  /* 0x240  the parts' turns taken apart */
    Vec4 mThighAxis, mThighRest;                                /* 0x260 */
    Vec4 mAt;                                                   /* 0x280 */
    Vec4 mAxis;                                                 /* 0x290  the knee's */
    Vec4 mDown;                                                 /* 0x2A0  along the thigh */
    Vec4 mAcross;                                               /* 0x2B0 */
    Vec4 mThighTurn, mShinTurn;                                 /* 0x2C0  what is added */
    f32 mThighLength, mShinLength;                              /* 0x2E0 */
    f32 mRightGround, mLeftGround;                              /* 0x2E8  how high it is there */
    s32 mHasTurn;                                               /* 0x2F0  mBack, mTurn and mTurnBack are made */
    s32 mFlags;                                                 /* 0x2F4 */
} FeetWork;
CHECK_SIZEOF(FeetWork, 0x2F8);
CHECK_OFFSETOF(FeetWork, mFlags, 0x2F4);


/* The same as AbsF: another header's (a guess). The file has a copy of each. */
INLINE f32 AbsF2(f32 x) {
    s32 bits = *(s32*)&x & 0x7FFFFFFF;

    return *(f32*)&bits;
}

/* Where a part is, seen from the figure. Turns in a pose are the figure's already, so only the ways from part to part add up. */
static void PartFromRoot(Matrix* to, Body* body, s32 part) {
    Matrix turn;
    Vec4 way;
    s32 at;
    ModelPart* parts;
    ModelPart* model;

    gVuVec.x = gVuVec.y = gVuVec.z = gVuVec.w = 0.0f;
    ((s32*)&way)[0] = ((s32*)&way)[1] = ((s32*)&way)[2] = ((s32*)&way)[3] = 0;
    fn_7F113430(to, &body->mMotion->mPose[at = part]);
    gVuVec.w = 1.0f;
    parts = body->mObject->mModel->mLevel->mParts;
    while (at != 0) {
        model = &parts[at];
        at = model->mParent;
        fn_7F113430(&turn, &body->mMotion->mPose[at]);
        way.x = model->x20_.x;
        way.y = model->x20_.y;
        way.z = model->x20_.z;
        gVuMatrix = turn;
        gVuVec2 = *(volatile Vec4*)&way;            /* read from memory each time, w too */
        MatrixApply(&gVuMatrix, &gVuVec2, &gVuVec2);
        PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
    }
    to->mRow[3] = gVuVec;
}

/* The same when the part it hangs on is known. */
static void PartFromParent(Matrix* to, Matrix* parent, Body* body, s32 part) {
    Vec4 way;
    ModelPart* model;

    fn_7F113430(to, &body->mMotion->mPose[part]);
    model = &body->mObject->mModel->mLevel->mParts[part];
    way.x = model->x20_.x;
    way.y = model->x20_.y;
    way.z = model->x20_.z;
    way.w = 1.0f;
    gVuMatrix = *parent;
    gVuVec = way;
    MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
    to->mRow[3] = gVuVec;
}

/* The two turns about "axis" that bring the end of a leg (thigh and shin long, straight along "down") from the hip to the goal, as quaternions.
   Of the four pairs of angles, those are taken that come out there: the one with the least sine of the thigh's (byLeast), or the
   least angle. 0: it is too far away. */
static s32 LegTurns(Vec4* hip, Vec4* goal, Vec4* axis, Vec4* down, Vec4* across, f32 thigh, f32 shin, Vec4* thighTurn, Vec4* shinTurn,
                    s32 byLeast) {
    f32 x, y, turnCosine, cosine, bendSine, bestCosine, sine, along, side, bestSine, angle, bend, bestAngle;
    s32 i;
    f32 bestBend = 0.0f;
    s32 k;

    gVuVec2 = *hip;
    gVuVec3 = *goal;
    gVuVec = *across;
    PSVECSubtract(&gVuVec3, &gVuVec2, &gVuVec3);
    gVuVec2 = *down;
    x = PSVECDotProduct(&gVuVec2, &gVuVec3);
    y = PSVECDotProduct(&gVuVec, &gVuVec3);
    cosine = (x * x + y * y - thigh * thigh - shin * shin) / (2.0f * thigh * shin);
    if (cosine > 1.0001f || cosine < -1.0001f) {
        return 0;
    }
    if (cosine > 1.0f) {
        cosine = 1.0f;
    }
    if (cosine < -1.0f) {
        cosine = -1.0f;
    }
    bend = acosf(cosine);
    bendSine = sinf(bend);
    bestCosine = -2.0f;
    bestSine = 2.0f;
    bestAngle = 7.0f;
    for (i = 0; i < 2; i++, bendSine = -bendSine, bend = -bend) {
        along = shin * cosine + thigh;
        side = shin * bendSine;
        turnCosine = (along * x + side * y) / (along * along + side * side);
        if (turnCosine > 1.0001f || turnCosine < -1.0001f) {
            continue;
        }
        if (turnCosine > 1.0f) {
            turnCosine = 1.0f;
        }
        if (turnCosine < -1.0f) {
            turnCosine = -1.0f;
        }
        angle = acosf(turnCosine);
        sine = sinf(angle);
        for (k = 0; k < 2; k++) {
            f32 toX = shin * (turnCosine * cosine - sine * bendSine) + thigh * turnCosine;
            f32 toY = shin * (sine * cosine + turnCosine * bendSine) + thigh * sine;

            if (toX < x + 0.05f && toX > x - 0.05f && toY < y + 0.05f && toY > y - 0.05f) {
                if (byLeast) {
                    if (bestSine > sine) {
                        bestSine = sine;
                        bestCosine = turnCosine;
                        bestAngle = angle;
                        bestBend = bend;
                    }
                } else if (bestCosine < turnCosine || bestAngle > angle) {
                    bestCosine = turnCosine;
                    bestAngle = angle;
                    bestBend = bend;
                }
            }
            sine = -sine;
            angle = -angle;
        }
    }
    if (bestCosine < -1.0f) {
        return 0;
    }
    bestAngle *= 0.5f;
    bestBend *= 0.5f;
    sine = sinf(bestAngle);
    angle = cosf(bestAngle);
    bendSine = sinf(bestBend);
    bend = cosf(bestBend);
    shinTurn->x = axis->x * bendSine;
    shinTurn->y = axis->y * bendSine;
    shinTurn->z = axis->z * bendSine;
    shinTurn->w = bend;
    thighTurn->x = axis->x * sine;
    thighTurn->y = axis->y * sine;
    thighTurn->z = axis->z * sine;
    thighTurn->w = angle;
    return 1;
}

/* millimeters, for each kind of figure */
static const f32 kSoles[] = {90.0f, 107.0f, 77.0f, 137.0f};             /* from the ankle down */
static const f32 kAnkles[] = {150.0f, 107.0f, 37.0f, 77.0f};            /* how high the ankle is above the ground */
static const f32 kSlacks[] = {40.0f, 0.0f, 30.0f, 30.0f};               /* a foot so near its place is left alone */
static const f32 kToes[] = {160.0f, 160.0f, 110.0f, 240.0f};            /* from the ankle to the front */

/* stores the matrix that was just put through the root's, and goes on with the next */
#define TO_ROOT_NEXT(matrix, next)                                      \
    gVuMatrix2 = next;                                                  \
    matrix = gVuMatrix3;                                                \
    PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3)

/* the ground under a foot, looked for from a bit before the ankle */
#define FIND_GROUND(ground, leg, foot)                                  \
    foot = leg[kFoot].mRow[3];                                          \
    PSVECScale(&leg[kFoot].mRow[2], &work->mAt, 60.0f);                 \
    PSVECAdd(&foot, &work->mAt, &work->mAt);                            \
    work->mAt.y += 1000.0f;                                             \
    fn_7F106A30(map, &work->mAt, kinds, mask);                          \
    ground = fn_7F106FDC()

#define BEND_LEG(leg, foot, first)                                                                                  \
    gVuVec3 = leg[kFoot].mRow[3];                                                                                   \
    gVuVec2 = leg[kShin].mRow[3];                                                                                   \
    gVuVec = leg[kThigh].mRow[3];                                                                                   \
    PSVECSubtract(&gVuVec3, &gVuVec2, &gVuVec3);                                                                    \
    PSVECSubtract(&gVuVec2, &gVuVec, &gVuVec2);                                                                     \
    work->mAt = gVuVec;                                                                                             \
    work->mThighLength = PSVECSquareMag(&gVuVec2);                                                                     \
    gVuVec = leg[kShin].mRow[0];                                                                                    \
    gVuVec2 = leg[kThigh].mRow[1];                                                                                  \
    work->mThighLength = SqrtAbs(work->mThighLength);                                                               \
    PSVECScale(&gVuVec2, &gVuVec2, -1.0f);                                                                          \
    work->mAxis = gVuVec;                                                                                           \
    work->mDown = gVuVec2;                                                                                          \
    PSVECCrossProduct((Vec*)&gVuVec, (Vec*)&gVuVec2, (Vec*)&gVuVec);                                                      \
    length = PSVECDotProduct(&gVuVec2, &gVuVec3);                                                                   \
    work->mShinLength = length * length;                                                                            \
    work->mAcross = gVuVec;                                                                                         \
    length = PSVECDotProduct(&gVuVec, &gVuVec3);                                                                    \
    work->mShinLength = length * length + work->mShinLength;                                                        \
    work->mShinLength = SqrtAbs(work->mShinLength);                                                                 \
    if (LegTurns(&work->mAt, &foot, &work->mAxis, &work->mDown, &work->mAcross, work->mThighLength, work->mShinLength, \
                 &work->mThighTurn, &work->mShinTurn, 1)) {                                                         \
        if (!work->mHasTurn) {                                                                                      \
            fn_7F11365C(&work->mTurn, &work->mRoot);                                                                \
            fn_7F113B68(&work->mTurnBack, &work->mTurn);                                                            \
            fn_7F113430(&work->mBack, &work->mTurnBack);                                                            \
            work->mHasTurn = 1;                                                                                     \
        }                                                                                                           \
        fn_7F113AB0(&work->mThighTurn, &work->mThighTurn, &work->mTurn);                                            \
        fn_7F113AB0(&work->mThighTurn, &work->mTurnBack, &work->mThighTurn);                                        \
        fn_7F113AB0(&body->mMotion->mPose[first], &work->mThighTurn, &body->mMotion->mPose[first]);                 \
        gVuMatrix = work->mBack;                                                                                    \
        gVuVec = work->mAxis;                                                                                       \
        gVuVec.w = 0.0f;                                                                                            \
        MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);                                                                  \
        work->mThighAxis = gVuVec;                                                                                  \
        work->mShinAxis = gVuVec;                                                                                   \
        fn_7F113F40(&body->mMotion->mPose[first], &work->mThighAxis, &work->mThighRest);                            \
        fn_7F113F40(&body->mMotion->mPose[first + 1], &work->mShinAxis, &work->mShinRest);                          \
        fn_7F113AB0(&work->mShinTurn, &work->mShinTurn, &work->mTurn);                                              \
        fn_7F113AB0(&work->mShinTurn, &work->mShinTurn, &work->mThighAxis);                                         \
        fn_7F113AB0(&work->mShinTurn, &work->mTurnBack, &work->mShinTurn);                                          \
        fn_7F113AB0(&body->mMotion->mPose[first + 1], &work->mShinTurn, &work->mShinRest);                          \
    }

/* The foot is tilted by half of what lies between its front and the ground. */
#define TILT_FOOT(leg, ground, part) {                                                                              \
    f32 length, height, angle, sine;                                                                                    \
    PartFromRoot(&leg[0], body, part);                                                                              \
    gVuMatrix = work->mRoot;                                                                                        \
    gVuMatrix2 = leg[0];                                                                                            \
    gVuVec = toe;                                                                                                   \
    PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);                                                            \
    MatrixApply(&gVuMatrix3, &gVuVec, &gVuVec);                                                                     \
    work->mThighTurn.x = leg[0].mRow[0].x;                                                                          \
    work->mThighTurn.y = leg[0].mRow[0].y;                                                                          \
    work->mThighTurn.z = leg[0].mRow[0].z;                                                                          \
    leg[0] = gVuMatrix3;                                                                                            \
    work->mAt = gVuVec;                                                                                             \
    work->mAt.y += 500.0f;                                                                                          \
    fn_7F106A30(map, &work->mAt, kinds, mask);                                                                      \
    ground = fn_7F106FDC();                                                                                         \
    work->mAt.y -= 500.0f;                                                                                          \
    height = work->mAt.y - ground;                                                                                  \
    length = kToes[kind];                                                                                           \
    if (!(AbsF(height) > 200.0f)) {                                                                                 \
        angle = Atan2F(height, length) / 2.0f;                                                                     \
        work->mThighTurn.w = cosf(angle);                                                                          \
        sine = sinf(angle);                                                                                        \
        work->mThighTurn.x *= sine;                                                                                 \
        work->mThighTurn.y *= sine;                                                                                 \
        work->mThighTurn.z *= sine;                                                                                 \
        fn_7F113AB0(&body->mMotion->mPose[part], &work->mThighTurn, &body->mMotion->mPose[part]);                   \
    }                                                                                                               \
}

static void FeetPlace(Control* control, Body* body, s32 kind) {
    FeetWork* work = (FeetWork*)&gScratchpad[sizeof(gScratchpad) - sizeof(FeetWork)];
    Vec4 toe;
    u32 map;
    s32 kinds, mask;
    f32 length;

    mask = control->xb4_ & ~0x4000;
    kinds = control->xc0_;
    map = control->mMap;
    toe.x = 0.0f;
    toe.y = -kSoles[kind];
    toe.z = kToes[kind];
    toe.w = 1.0f;
    work->mFlags = 0;
    work->mHasTurn = 0;
    TransformGet2(&work->mRoot);
    PartFromRoot(&work->mRight[kThigh], body, kRightLeg + kThigh);
    PartFromParent(&work->mRight[kShin], &work->mRight[kThigh], body, kRightLeg + kShin);
    PartFromParent(&work->mRight[kFoot], &work->mRight[kShin], body, kRightLeg + kFoot);
    PartFromRoot(&work->mLeft[kThigh], body, kLeftLeg + kThigh);
    PartFromParent(&work->mLeft[kShin], &work->mLeft[kThigh], body, kLeftLeg + kShin);
    PartFromParent(&work->mLeft[kFoot], &work->mLeft[kShin], body, kLeftLeg + kFoot);
    gVuMatrix = work->mRoot;
    gVuMatrix2 = work->mRight[kThigh];
    PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
    TO_ROOT_NEXT(work->mRight[kThigh], work->mRight[kShin]);
    TO_ROOT_NEXT(work->mRight[kShin], work->mRight[kFoot]);
    TO_ROOT_NEXT(work->mRight[kFoot], work->mLeft[kThigh]);
    TO_ROOT_NEXT(work->mLeft[kThigh], work->mLeft[kShin]);
    TO_ROOT_NEXT(work->mLeft[kShin], work->mLeft[kFoot]);
    work->mLeft[kFoot] = gVuMatrix3;
    FIND_GROUND(work->mRightGround, work->mRight, work->mRightFoot);
    FIND_GROUND(work->mLeftGround, work->mLeft, work->mLeftFoot);
    if (AbsF(work->mRightGround - control->mGround) > 750.0f) {
        work->mRightGround = control->mGround;
    }
    if (AbsF(work->mLeftGround - control->mGround) > 750.0f) {
        work->mLeftGround = control->mGround;
    }
    if (!(control->mGroundKinds[0] & 0x8000) && !(control->mGroundKinds[0] & 2)) {
        f32 way = work->mRightGround - work->mLeftGround;

        if (AbsF(way) < 750.0f) {
            if (way < 0.0f) {
                way = work->mRightGround - (work->mRoot.mRow[3].y - body->mHeight);
                if (way > 0.0f) {
                    way = 0.0f;
                }
            } else {
                way = work->mLeftGround - (work->mRoot.mRow[3].y - body->mHeight);
                if (way > 0.0f) {
                    way = 0.0f;
                }
            }
            work->mRoot.mRow[3].y += way;
            TransformSet(&work->mRoot);
            work->mRight[kThigh].mRow[3].y += way;
            work->mRight[kShin].mRow[3].y += way;
            work->mRight[kFoot].mRow[3].y += way;
            work->mLeft[kThigh].mRow[3].y += way;
            work->mLeft[kShin].mRow[3].y += way;
            work->mLeft[kFoot].mRow[3].y += way;
            work->mRightFoot.y += way;
            work->mLeftFoot.y += way;
        }
    }
    work->mRightGround += kAnkles[kind];
    work->mLeftGround += kAnkles[kind];
    if (body->mMotion->mLayers->mFlags & 2) {
        if (work->mRightFoot.y >= work->mRightGround + kSlacks[kind]) {
            work->mFlags |= kRightBends;
        }
        work->mFlags |= kRightFlat;
    }
    if (work->mRightFoot.y <= work->mRightGround - kSlacks[kind]) {
        work->mFlags |= kRightBends | kRightFlat;
    }
    work->mRightFoot.y = work->mRightGround;
    if (body->mMotion->mLayers->mFlags & 2) {
        if (work->mLeftFoot.y >= work->mLeftGround + kSlacks[kind]) {
            work->mFlags |= kLeftBends;
        }
        work->mFlags |= kLeftFlat;
    }
    if (work->mLeftFoot.y <= work->mLeftGround - kSlacks[kind]) {
        work->mFlags |= kLeftBends | kLeftFlat;
    }
    work->mLeftFoot.y = work->mLeftGround;
    if (body->mHeight < 750.0f) {
        if (AbsF2(work->mRightGround - work->mLeftGround) > 300.0f) {
            if (work->mRightGround > work->mLeftGround) {
                work->mFlags &= ~(kRightBends | kRightFlat);
            } else {
                work->mFlags &= ~(kLeftBends | kLeftFlat);
            }
        }
    }
    if (work->mFlags & kRightBends) {
        BEND_LEG(work->mRight, work->mRightFoot, kRightLeg);
    }
    if (work->mFlags & kRightFlat) {
        TILT_FOOT(work->mRight, work->mRightGround, kRightLeg + kFoot);
    }
    if (work->mFlags & kLeftBends) {
        BEND_LEG(work->mLeft, work->mLeftFoot, kLeftLeg);
    }
    if (work->mFlags & kLeftFlat) {
        TILT_FOOT(work->mLeft, work->mLeftGround, kLeftLeg + kFoot);
    }
}

void FeetOnGroundA(Control* control, Body* body) {
    FeetPlace(control, body, 0);
}

void FeetOnGroundB(Control* control, Body* body) {
    FeetPlace(control, body, 1);
}
