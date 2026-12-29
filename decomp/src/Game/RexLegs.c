#include "Engine/Matrix.h"
#include "Engine/Scratchpad.h"
#include "Game/Motion.h"
#include "Game/Rex.h"

/* Rex's legs. The motion gives the pose of the whole body; the two legs are then bent until the feet stand where the walk (RexWalk.c) wants
 * them. Also the little machine that runs its tasks. */

/* What the solver keeps in the scratchpad. */
typedef struct LegWork {
    Matrix mRoot;                   /* 0x000 */
    Matrix mJoints[32];             /* 0x040  where each joint is; the last one is the foot */
    Vec4 mTurns[32];                /* 0x840 */
    Vec4 mOffsets[32];              /* 0xA40 */
    f32 mStiffness[32];             /* 0xC40 */
} LegWork;
CHECK_SIZEOF(LegWork, 0xCC0);

typedef struct PoseWork {
    Matrix mRoot;                   /* 0x00 */
    Matrix mParts[kRexParts];       /* 0x40 */
} PoseWork;

#define PI 3.1415927f

extern s32 lbl_80558F18;            /* the feet are put where they should be, even if the legs don't reach */


static s32 sNothing[2] = {0, 0};
static s32 sLegParts[8] = {31, 33, 34, 37, 38, 39, 40, 41};
static s32 sLegParts2[8] = {15, 17, 18, 21, 22, 23, 24, 25};
static s32 sTries = 9;
static s32 sTries2 = 9;
static s32 sHasLimits = 1;

static void RexBendLeg(Rex* self, Limb* leg);

void RexTaskInit(Rex* self, RexTask* task, RexTaskFunc* table) {
    task->mNow = 0;
    task->mNext = 0;
    task->mBefore = 0;
    task->mStep = 0;
    task->mTime = 0;
    task->mTable = table;
    if (task->mTable[task->mNow] != NULL) {
        task->mTable[task->mNow](self, task);
    }
    task->x1c_ = sNothing;
}

void RexTaskWant(Rex* self, RexTask* task, s32 next, s32 r6) {
    if (task == NULL) {
        return;
    }
    if (task->mFlags & 1) {
        return;
    }
    if (task->mNow == next) {
        if (self->mTaskKept == self->mWanted) {
            return;
        }
    }
    task->mNext = next;
}

s32 RexTaskRun(Rex* self, RexTask* task) {
    s32 result = -1;
    RexTaskFunc begin;

    if (task->mNow != task->mNext) {
        if (task->mEnd == NULL || task->mEnd(self, task) != -1) {
            task->mBefore = task->mNow;
            task->mNow = task->mNext;
            task->mStep = -1;
            task->mTime = 0;
            begin = task->mTable[task->mNow];
            if (begin != NULL) {
                task->mStep = 0;
                begin(self, task);
            } else {
                task->mRun = NULL;
                task->mEnd = NULL;
            }
        }
    }
    if (task->mRun != NULL) {
        result = task->mRun(self, task);
    }
    return result;
}

/* A pose has the turn of each part in the world; here it becomes the turn seen from the parent. */
static void PoseToParents(Vec4* to, Vec4* from, Object* object, s32 count) {
    ObjectPart* part = object->mParts;
    Vec4* world = from;
    Vec4* local = to;
    s32 i;

    for (i = 0; i < count; i++, part++, world++, local++) {
        if (part->mParent == -1) {
            *local = *world;
        } else {
            Vec4 back;
            Vec4* parent = &from[part->mParent];

            back.x = -parent->x;
            back.y = -parent->y;
            back.z = -parent->z;
            back.w = parent->w;
            fn_7F1139E4(&back, &back);
            fn_7F113AB0(local, &back, world);
        }
    }
}

/* and back again */
static void PoseToWorld(Vec4* to, Vec4* from, Object* object, s32 count) {
    ObjectPart* part = object->mParts;
    Vec4* local;
    Vec4* world;
    Vec4* parent;
    s32 i;

    world = to;
    local = from;
    for (i = 0; i < count; i++, part++, local++, world++) {
        if (part->mParent == -1) {
            *world = *local;
        } else {
            parent = &to[part->mParent];
            fn_7F1139E4(parent, parent);
            fn_7F113AB0(world, parent, local);
        }
    }
}

/* Places all parts of the object. */
static void PosePlaceParts(Rex* self, Object* object, Vec4* turns) {
    PoseWork* work = (PoseWork*)gScratchpad;
    Matrix* matrix = work->mParts;
    ObjectPart* part;
    s32 i;
    Vec4 at;

    work->mRoot = object->mMatrix;
    part = object->mParts;
    for (i = 0; i < kRexParts; matrix++, part++, turns++, i++) {
        fn_7F1139E4(turns, turns);
        fn_7F113430(matrix, turns);
        PSMTX44Concat(matrix, &work->mRoot, matrix);
        if (self->mBody.mMotion->mMoves != NULL) {
            PSVEC4Add(&part->x120_, &self->mBody.mMotion->mMoves[i], &at);
        } else {
            at = part->x120_;
        }
        MatrixApply(&(&work->mRoot)[part->mParent + 1], &at, &matrix->mRow[3]);
        part->mMatrix = *matrix;
    }
}

void RexBend(Rex* self) {
    Vec4* pose;
    s32 i;

    PoseToParents(self->mTurns, self->mBody.mMotion->mPose, self->mBody.mObject, kRexParts);
    RexFeet(self);
    for (i = 0; i < 8; i++) {
        self->mLegs[0]->mJoints[i].mTurn = self->mTurns[self->mLegs[0]->mJoints[i].mPart];
    }
    for (i = 0; i < 8; i++) {
        self->mLegs[1]->mJoints[i].mTurn = self->mTurns[self->mLegs[1]->mJoints[i].mPart];
    }
    self->mLegs[0]->mRoot = self->mBody.mObject->mParts[12].mMatrix;
    self->mLegs[1]->mRoot = self->mBody.mObject->mParts[12].mMatrix;
    self->mLegs[0]->mGoal = self->mFeet[0];
    self->mLegs[1]->mGoal = self->mFeet[1];
    self->mLegs[0]->mTries = sTries;
    self->mLegs[1]->mTries = sTries2;
    if (self->mLegBends[0] != 0) {
        RexBendLeg(self, self->mLegs[0]);
    }
    if (self->mLegBends[1] != 0) {
        RexBendLeg(self, self->mLegs[1]);
    }
    for (i = 0; i < 8; i++) {
        self->mTurns[self->mLegs[0]->mJoints[i].mPart] = self->mLegs[0]->mJoints[i].mTurn;
    }
    for (i = 0; i < 8; i++) {
        self->mTurns[self->mLegs[1]->mJoints[i].mPart] = self->mLegs[1]->mJoints[i].mTurn;
    }
    pose = self->mPose;
    PoseToWorld(pose, self->mTurns, self->mBody.mObject, kRexParts);
    /* the feet and their toes stay as the motion has them */
    pose[42] = self->mBody.mMotion->mPose[42];
    pose[26] = self->mBody.mMotion->mPose[26];
    pose[41] = self->mBody.mMotion->mPose[41];
    pose[25] = self->mBody.mMotion->mPose[25];
    PosePlaceParts(self, self->mBody.mObject, pose);
    if (lbl_80558F18) {
        self->mBody.mObject->mParts[25].mMatrix.mRow[3] = self->mFeet[1];
        self->mBody.mObject->mParts[41].mMatrix.mRow[3] = self->mFeet[0];
    }
}

void RexLegsEnd(Rex* self) {
    fn_7F10F328(self->mLegs[0]);
    fn_7F10F328(self->mLegs[1]);
}

#define LIMITS(leg, joint, max, min)            \
    fn_7F10F39C(leg, joint, max, min);          \
    fn_7F10F3BC(leg, joint, 0.0f, 0.0f);        \
    fn_7F10F3DC(leg, joint, 0.0f, 0.0f)
#define LIMITS_FREE(leg, joint)                 \
    fn_7F10F39C(leg, joint, PI, -PI);           \
    fn_7F10F3BC(leg, joint, PI, -PI);           \
    fn_7F10F3DC(leg, joint, PI, -PI)

void RexLegsInit(Rex* self) {
    Control* control = &self->mControl;
    Body* body = &self->mBody;
    s32 i;
    s32 motion;

    RexTasksInit(self);
    RexWalkInit(self);
    body->mObject->mTurns = (Angles*)self->mTurns;      /* this one has quaternions there */
    for (i = 0; i < kRexParts; i++) {
        self->mTurns[i] = lbl_7F493220;
    }
    self->mLegs[0] = fn_7F10F260(0, 8, body->mObject);
    self->mLegs[1] = fn_7F10F260(0, 8, body->mObject);
    self->mLegs[0]->mTries = 3;
    self->mLegs[1]->mTries = 3;
    for (i = 0; i < 8; i++) {
        fn_7F10F348(self->mLegs[0], i, sLegParts[i]);
    }
    LIMITS_FREE(self->mLegs[0], 0);
    LIMITS(self->mLegs[0], 1, 0.0f, 0.0f);
    LIMITS(self->mLegs[0], 2, 0.0f, 0.0f);
    LIMITS(self->mLegs[0], 3, 0.0f, 0.0f);
    LIMITS(self->mLegs[0], 4, 0.0f, -0.20943952f);
    LIMITS(self->mLegs[0], 5, 0.0f, 0.0f);
    LIMITS(self->mLegs[0], 6, 0.0f, 0.0f);
    LIMITS(self->mLegs[0], 7, 0.0f, 0.0f);
    for (i = 0; i < 8; i++) {
        fn_7F10F348(self->mLegs[1], i, sLegParts2[i]);
    }
    LIMITS_FREE(self->mLegs[1], 0);
    LIMITS(self->mLegs[1], 1, 0.0f, 0.0f);
    LIMITS(self->mLegs[1], 2, 0.0f, 0.0f);
    LIMITS(self->mLegs[1], 3, 0.0f, 0.0f);
    LIMITS(self->mLegs[1], 4, 0.0f, -0.20943952f);
    LIMITS(self->mLegs[1], 5, 0.0f, 0.0f);
    LIMITS(self->mLegs[1], 6, 0.0f, 0.0f);
    LIMITS(self->mLegs[1], 7, 0.0f, 0.0f);
    /* one frame of the walk, then the motion it had */
    motion = body->mMotion->mLayers->mNumber;
    fn_7F042C94(body, 0, 12, 0, -1, 0);
    fn_7F04291C(body);
    control->mHeight = body->mHeight;
    fn_7F023170(control);
    fn_7F0429C4(body);
    self->mLegBends[0] = 0;
    self->mLegBends[1] = 0;
    RexFeet(self);
    self->mStride[0].x = -4682.9834f;
    self->mStride[0].y = -8156.6895f;
    self->mStride[0].z = 4000.0f;
    self->mStride[1].x = 4682.9834f;
    self->mStride[1].y = -8156.6895f;
    self->mStride[1].z = 4000.0f;
    fn_7F042C94(body, 0, motion, 0, -1, 0);
    fn_7F04291C(body);
    control->mHeight = body->mHeight;
    fn_7F023170(control);
    fn_7F0429C4(body);
}

#define LOWER(a, b) ((a) < (b) ? (a) : (b))
#define HIGHER(a, b) ((a) > (b) ? (a) : (b))

/* One joint: turned so that the leg's end points at the goal. */
static void LegTurnJoint(Limb* leg, Matrix* end, Matrix* joint, Vec4* turn, Vec4* offset, f32* stiffness, s32 number) {
    Matrix back;
    Vec4 toEnd, toGoal;
    Vec4 from, to;
    Vec4 by;
    Vec4 angles;
    Vec4 whole;

    PSVEC4Subtract(&end->mRow[3], &joint->mRow[3], &toEnd);
    PSVEC4Subtract(&leg->mGoal, &joint->mRow[3], &toGoal);
    MatrixInvert(joint, &back);
    toGoal.w = toEnd.w = 0.0f;
    MatrixApply(&back, &toEnd, &toEnd);
    MatrixApply(&back, &toGoal, &toGoal);
    from = toEnd;
    to = toGoal;
    VecNormalize(&from, &from);
    VecNormalize(&to, &to);
    fn_7F113C18(&by, &from, &to);
    fn_7F1139E4(&by, &by);
    if (*stiffness != 1.0f) {
        fn_7F113AB0(&whole, turn, &by);
        fn_7F1139E4(&whole, &whole);
        fn_7F11383C(&by, &by, &whole, *stiffness);
        fn_7F1139E4(&by, &by);
        *stiffness = 1.0f;
    } else {
        fn_7F113AB0(&by, turn, &by);
    }
    fn_7F1139E4(&by, &by);
    if (sHasLimits) {
        fn_7F113F90(&angles, &by);
        angles.x = LOWER(angles.x, leg->mJoints[number].mMax.x);
        angles.y = LOWER(angles.y, leg->mJoints[number].mMax.y);
        angles.z = LOWER(angles.z, leg->mJoints[number].mMax.z);
        angles.x = HIGHER(angles.x, leg->mJoints[number].mMin.x);
        angles.y = HIGHER(angles.y, leg->mJoints[number].mMin.y);
        angles.z = HIGHER(angles.z, leg->mJoints[number].mMin.z);
        fn_7F11406C(&by, &angles);
    }
    fn_7F1139E4(&by, &by);
    *turn = by;
}

/* Joint after joint from the foot up, several times over. */
static void RexBendLeg(Rex* self, Limb* leg) {
    Matrix* jointMatrix;
    Vec4* jointTurn;
    Vec4* jointOffset;
    f32* jointStiffness;
    s32 try, j, k, count;
    Matrix* foot;
    Matrix* below;
    s32 i;
    Vec4* belowTurn;
    LegWork* work = (LegWork*)gScratchpad;
    Matrix* matrix;
    Vec4* turn;
    Vec4* offset;
    f32* stiffness;
    Vec4* belowOffset;

    if (leg == NULL) {
        return;
    }
    count = leg->mCount;
    work->mRoot = leg->mRoot;
    matrix = work->mJoints;
    turn = work->mTurns;
    offset = work->mOffsets;
    stiffness = work->mStiffness;
    for (i = 0; i <= count; i++) {
        *turn = leg->mJoints[i].mTurn;
        *offset = leg->mJoints[i].mOffset;
        *stiffness = leg->mJoints[i].mStiffness;
        fn_7F1139E4(turn, turn);
        fn_7F113430(matrix, turn);
        matrix->mRow[3] = *offset;
        PSMTX44Concat(matrix, matrix - 1, matrix);
        turn++;
        offset++;
        matrix++;
        stiffness++;
    }
    foot = &work->mJoints[count];
    for (try = 0; try < leg->mTries; try++) {
        jointMatrix = &work->mJoints[count - 1];
        jointTurn = &work->mTurns[count - 1];
        jointOffset = &work->mOffsets[count - 1];
        jointStiffness = &work->mStiffness[count - 1];
        for (j = count - 1; j >= 0; j--, jointMatrix--, jointTurn--, jointOffset--, jointStiffness--) {
            LegTurnJoint(leg, foot, jointMatrix, jointTurn, jointOffset, jointStiffness, j);
            below = jointMatrix;
            belowTurn = jointTurn;
            belowOffset = jointOffset;
            for (k = j; k <= leg->mCount; k++) {
                fn_7F1139E4(belowTurn, belowTurn);
                fn_7F113430(below, belowTurn);
                below->mRow[3] = *belowOffset;
                PSMTX44Concat(below, below - 1, below);
                belowTurn++;
                belowOffset++;
                below++;
            }
        }
    }
    if (leg == self->mLegs[1]) {
        Vec4 way;

        PSVEC4Subtract(&self->mBody.mObject->mParts[25].mMatrix.mRow[3], &self->mLegs[0]->mGoal, &way);
        SqrtAbs(PSVECDotProduct(&way, &way));       /* nobody looks */
    }
    for (i = 0; i < count; i++) {
        leg->mJoints[i].mTurn = work->mTurns[i];
    }
}
