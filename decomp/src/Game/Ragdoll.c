#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Object.h"
#include "Engine/Scratchpad.h"
#include "Game/Ground.h"
#include "Game/MotionStream.h"
#include "Game/Ragdoll.h"
#include "Game/WallPush.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* Bodies that lie or fall: each limb is a chain of joints that is bent until its end is where it should be, and that place falls to the
   ground and stays out of walls. */

#define PI 3.1415927f

enum { kLimbJoints = 4, kBackJoints = 5 };

/* The parts of a body, all figures have the same. Left and right are guesses. */
enum {
    kHips = 0,
    kBack1 = 1, kBack2 = 2,
    kShoulderL = 3, kUpperArmL = 4, kForearmL = 5, kHandL = 6,
    kShoulderR = 7, kUpperArmR = 8, kForearmR = 9, kHandR = 10,
    kNeck = 11, kHead = 12,
    kThighL = 13, kShinL = 14, kFootL = 15, kToesL = 16,
    kThighR = 17, kShinR = 18, kFootR = 19, kToesR = 20
};

typedef struct Joint {
    Matrix mMatrix;                 /* 0x00 */
    Vec4 mOffset;                   /* 0x40  from the joint before it */
    Vec4 mTurn;                     /* 0x50  a quaternion */
    Vec4 mRest;                     /* 0x60  the motion's, which the angles are counted from */
    Vec4 mMax;                      /* 0x70  angles */
    Vec4 mMin;                      /* 0x80 */
    f32 mLength;                    /* 0x90 */
    s32 mCount;                     /* 0x94  the first one's: how many the chain has */
    s32 mParent;                    /* 0x98  the part that this one hangs on */
    s32 mPart;                      /* 0x9C */
} Joint;
CHECK_SIZEOF(Joint, 0xA0);

/* Where the end of a chain should be. */
typedef struct Goal {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mVelocity;                 /* 0x10 */
    Vec4 mLast;                     /* 0x20  where the end got to */
    Vec4 x30_;
    Vec4 x40_;                      /* 0x40  y is -2: how it falls (a guess). Not used */
    f32 mGround;                    /* 0x50  how high it is there */
    s32 x54_[3];
} Goal;
CHECK_SIZEOF(Goal, 0x60);

enum { kOff = 0, kFalls = 1, kLies = 2, kRests = 3 };       /* mState */

enum {                              /* mFlags */
    kFromMotion = 1,                /* the pose is taken from the motion again, */
    kFromBody = 2,                  /* and the goals from the body */
    kArmL = 0x100,                  /* these chains are used */
    kArmR = 0x200,
    kLegL = 0x400,
    kLegR = 0x800,
    kBack = 0x1000
};

enum {                              /* RagdollTell */
    kTellFall = 1,
    kTellLie = 2,
    kTellOff = 3,
    kTellFromMotion = 4,
    kTellFromBody = 5,
    kTellArms = 6,                  /* these three: on or off */
    kTellLegs = 7,
    kTellBack = 8
};

struct Ragdoll {
    Joint mBack[kBackJoints];       /* 0x000 */
    Joint mArmR[kLimbJoints];       /* 0x320 */
    Joint mArmL[kLimbJoints];       /* 0x5A0 */
    Joint mLegR[kLimbJoints];       /* 0x820 */
    Joint mLegL[kLimbJoints];       /* 0xAA0 */
    Control* mControl;              /* 0xD20 */
    Body* mBody;                    /* 0xD24 */
    Goal mArmRGoal;                 /* 0xD28 */
    Goal mArmLGoal;                 /* 0xD88 */
    Goal mLegRGoal;                 /* 0xDE8 */
    Goal mLegLGoal;                 /* 0xE48 */
    Goal mBackGoal;                 /* 0xEA8 */
    Vec4 mHipsTurn;                 /* 0xF08  this and the next two are set, but not used */
    Vec4 mFootLPlace;               /* 0xF18  seen from the body */
    Vec4 mFootRPlace;               /* 0xF28 */
    s32 mState;                     /* 0xF38 */
    s32 mStateBefore;               /* 0xF3C  kRests came after this one */
    s32 mFlags;                     /* 0xF40 */
    s32 xf44_;
    s32 mStillFrames;               /* 0xF48 */
    s32 mIsStill;                   /* 0xF4C  a goal has hardly moved in this frame */
    Vec4 mPosition;                 /* 0xF50  the control's in the last frame, */
    Angles mRotation;               /* 0xF60 */
    s32 xf68_;
    u8 xf6c_[0x24];
};
CHECK_OFFSETOF(Ragdoll, mControl, 0xD20);
CHECK_OFFSETOF(Ragdoll, mState, 0xF38);
CHECK_SIZEOF(Ragdoll, 0xF90);

/* the scratchpad */
typedef struct PoseWork {
    u8 x000_[0x10];
    Vec4 mPose[0x84];               /* 0x010 */
    Vec4 mPoint;                    /* 0x850 */
    u8 x860_[0x40];
    Matrix mRoot;                   /* 0x8A0  mMatrices[-1]: the parent of the first part */
    Matrix mMatrices[1];            /* 0x8E0 */
} PoseWork;
CHECK_OFFSETOF(PoseWork, mMatrices, 0x8E0);

/* One round: from the last joint but one down to the second, each is turned so that the chain's end points at the goal. */
static void ChainReach(Joint* joints, s32 count, const Vec4* goal) {
    Matrix matrix;
    Matrix turned;
    Matrix inverse;
    Vec4 toEnd, toGoal;
    Vec4 turn;
    Vec4 from, to;
    Vec4 angles;
    Vec4 bent;
    s32 i, j;

    matrix = joints[0].mMatrix;
    for (i = 1; i < count; i++) {
        joints[i].mOffset.w = 1.0f;
        fn_7F113430(&turned, &joints[i].mTurn);
        turned.mRow[3] = joints[i].mOffset;
        PSMTX44Concat(&turned, &matrix, &matrix);
        joints[i].mMatrix = matrix;
    }
    for (i = count - 2; i > 0; i--) {
        PSVEC4Subtract(&joints[count - 1].mMatrix.mRow[3], &joints[i].mMatrix.mRow[3], &toEnd);
        PSVEC4Subtract(goal, &joints[i].mMatrix.mRow[3], &toGoal);
        MatrixInvert(&joints[i].mMatrix, &inverse);
        toEnd.w = 0.0f;
        toGoal.w = 0.0f;
        MatrixApply(&inverse, &toEnd, &toEnd);
        MatrixApply(&inverse, &toGoal, &toGoal);
        from = toEnd;
        to = toGoal;
        VecNormalize(&from, &from);
        VecNormalize(&to, &to);
        fn_7F113C18(&turn, &from, &to);
        fn_7F113AB0(&turn, &joints[i].mTurn, &turn);
        fn_7F113B68(&bent, &joints[i].mRest);
        fn_7F113AB0(&bent, &turn, &bent);
        fn_7F113F90(&angles, &bent);
        angles.x = angles.x < joints[i].mMax.x ? angles.x : joints[i].mMax.x;
        angles.y = angles.y < joints[i].mMax.y ? angles.y : joints[i].mMax.y;
        angles.z = angles.z < joints[i].mMax.z ? angles.z : joints[i].mMax.z;
        angles.x = angles.x > joints[i].mMin.x ? angles.x : joints[i].mMin.x;
        angles.y = angles.y > joints[i].mMin.y ? angles.y : joints[i].mMin.y;
        angles.z = angles.z > joints[i].mMin.z ? angles.z : joints[i].mMin.z;
        fn_7F11406C(&bent, &angles);
        fn_7F113AB0(&turn, &bent, &joints[i].mRest);
        joints[i].mTurn = turn;
        matrix = joints[i - 1].mMatrix;
        for (j = i; j < count; j++) {
            fn_7F113430(&turned, &joints[j].mTurn);
            turned.mRow[3] = joints[j].mOffset;
            PSMTX44Concat(&turned, &matrix, &matrix);
            joints[j].mMatrix = matrix;
        }
    }
}

/* The object takes the pose. */
static void RagdollPoseObject(Motion* motion, Object* object) {
    PoseWork* work = (PoseWork*)gScratchpad;
    Vec4* turn;
    Matrix* matrix;
    ModelPart* bone;
    ObjectPart* part;
    Model* model;
    s32 i;

    work->mRoot = object->mMatrix;
    turn = motion->mPose;
    model = object->mModel;
    matrix = work->mMatrices;
    part = object->mParts;
    work->mPoint.w = 1.0f;
    for (i = model->mSkeleton; i > 0; i--) {
        bone = part->mModel;
        fn_7F113430(matrix, turn);
        PSMTX44Concat(matrix, &work->mRoot, matrix);
        work->mPoint.x = bone->x20_.x;
        work->mPoint.y = bone->x20_.y;
        work->mPoint.z = bone->x20_.z;
        MatrixApply(&work->mMatrices[bone->mParent], &work->mPoint, &matrix->mRow[3]);
        part->mMatrix = *matrix;
        part++;
        matrix++;
        turn++;
    }
}

/* What casts its shadow takes it, as fn_7F1103C8 in Motion.c does it. */
static void ShadowPose(Motion* motion, BodyShadow* shadow) {
    PoseWork* work = (PoseWork*)gScratchpad;
    Matrix* out;
    Vec4* turn;
    Matrix* matrix;
    SkeletonBone* bone;
    s32 i;

    if (shadow->mParent != NULL) {
        work->mRoot = *shadow->mParent;
    } else {
        work->mRoot = shadow->mMatrix;
    }
    out = shadow->mMatrices[shadow->mBuffer];
    memcpy(work->mPose, motion->mPose, motion->mBoneCount * sizeof(Vec4));
    turn = work->mPose;
    matrix = work->mMatrices;
    bone = shadow->mSkeleton->mBones;
    work->mPoint.w = 1.0f;
    for (i = 0; i < shadow->mBoneCount; i++) {
        if (i < motion->mBoneCount) {
            fn_7F113430(matrix, turn);
            PSMTX44Concat(matrix, &work->mRoot, matrix);
            work->mPoint.x = bone->mPlace.x;
            work->mPoint.y = bone->mPlace.y;
            work->mPoint.z = bone->mPlace.z;
            MatrixApply(&work->mMatrices[bone->mParent], &work->mPoint, &matrix->mRow[3]);
            work->mPoint.x = -bone->mPlace.x;
            work->mPoint.y = -bone->mPlace.y;
            work->mPoint.z = -bone->mPlace.z;
            MatrixApply(matrix, &work->mPoint, &matrix->mRow[3]);
            *out = *matrix;
        } else {
            *out = work->mMatrices[bone->mParent];
            *matrix = *out;
        }
        bone++;
        matrix++;
        out++;
        turn++;
    }
}

static f32 Distance(const Vec4* a, const Vec4* b) {
    Vec4 way;

    PSVEC4Subtract(a, b, &way);
    return SqrtAbs(way.x * way.x + way.y * way.y + way.z * way.z);
}

static void PartPlace(Vec4* to, Object* object, s32 part) {
    Matrix* matrix = &object->mParts[part].mMatrix;

    *to = matrix->mRow[3];
}

/* 0: they are too near to each other, and it stays */
static s32 MoveIfFar(Vec4* to, const Vec4* from, f32 far) {
    Vec4 way;

    PSVEC4Subtract(to, from, &way);
    if (way.x * way.x + way.y * way.y + way.z * way.z > far * far) {
        *to = *from;
        return 1;
    }
    return 0;
}

/* How high a floor is at a place. */
static f32 FloorHeight(ControlWall* floor, Vec4* at) {
    Vec4 corner;
    Vec4 normal;
    Vec4 way;

    corner.x = floor->x0;
    corner.y = floor->y0;
    corner.z = floor->z0;
    normal.x = floor->mNormalX;
    normal.y = floor->mNormalY;
    normal.z = floor->mNormalZ;
    VecNormalize(&normal, &normal);
    PSVEC4Subtract(&corner, at, &way);
    return at->y + (way.x * normal.x + way.y * normal.y + way.z * normal.z) / normal.y + 1.0f;
}

/* The angles are degrees. */
static void JointInit(Joint* joint, s32 part, Object* object, s32 maxX, s32 minX, s32 maxY, s32 minY, s32 maxZ, s32 minZ) {
    joint->mPart = part;
    joint->mParent = object->mModel->mLevel->mParts[part].mParent;
    joint->mTurn = lbl_7F493220;
    joint->mRest = lbl_7F493220;
    joint->mOffset.x = object->mModel->mLevel->mParts[part].x20_.x;
    joint->mOffset.y = object->mModel->mLevel->mParts[part].x20_.y;
    joint->mOffset.z = object->mModel->mLevel->mParts[part].x20_.z;
    joint->mOffset.w = 1.0f;
    joint->mLength = SqrtAbs(joint->mOffset.x * joint->mOffset.x + joint->mOffset.y * joint->mOffset.y
                             + joint->mOffset.z * joint->mOffset.z);
    joint->mMax.x = PI * (maxX / 180.0f);
    joint->mMax.y = PI * (maxY / 180.0f);
    joint->mMax.z = PI * (maxZ / 180.0f);
    joint->mMin.x = PI * (minX / 180.0f);
    joint->mMin.y = PI * (minY / 180.0f);
    joint->mMin.z = PI * (minZ / 180.0f);
}

static void GoalInit(Ragdoll* self, Goal* goal, Vec4* place) {
    Vec4 from = self->mControl->mPosition;

    from.y += 250.0f;
    goal->mPlace = *place;
    if (fn_7F10B744(self->mControl->mMap, &from, &goal->mPlace, 0xF, 0x14000, 0x4000)) {
        fn_7F10B7C4(&goal->mPlace);
    }
    goal->mLast = goal->mPlace;
    goal->x40_.y = -2.0f;
    fn_7F106A30(self->mControl->mMap, &goal->mPlace, 3, 0x4000);
    goal->mGround = fn_7F106FDC();
}

static void ChainFromPose(Ragdoll* self, Joint* joints) {
    Motion* motion = self->mBody->mMotion;
    s32 i;

    for (i = 1; i < joints[0].mCount - 1; i++) {
        Vec4 turn;

        if (joints[i].mParent != -1) {
            Vec4 parent;
            Vec4 inverse;

            parent = motion->mPose[joints[i].mParent];
            fn_7F113B68(&inverse, &parent);
            fn_7F113AB0(&turn, &inverse, &motion->mPose[joints[i].mPart]);
        } else {
            turn = motion->mPose[joints[i].mPart];
        }
        joints[i].mTurn = turn;
        joints[i].mRest = turn;
    }
}

static void ChainSolve(Joint* joints, const Vec4* goal, Object* object, s32 times) {
    s32 i;

    joints[0].mMatrix = object->mParts[joints[0].mPart].mMatrix;
    for (i = 0; i < times; i++) {
        ChainReach(joints, joints[0].mCount, goal);
    }
}

static void ChainToPose(Ragdoll* self, Joint* joints) {
    Motion* motion = self->mBody->mMotion;
    s32 i;

    for (i = 1; i < joints[0].mCount - 1; i++) {
        fn_7F113AB0(&motion->mPose[joints[i].mPart], &motion->mPose[joints[i].mParent], &joints[i].mTurn);
    }
}

/* at was met on the way to wanted: a bit back from there */
#define KEEP_OFF(at, wanted)                          \
    at.x += at.x > wanted.x ? 8.0f : -8.0f;           \
    at.y += at.y > wanted.y ? 2.0f : -2.0f;           \
    at.z += at.z > wanted.z ? 8.0f : -8.0f

static void GoalMove(Ragdoll* self, Joint* joints, Goal* goal, s32 isBack) {
    ControlWall floor;
    Vec4 ways[2];
    Vec4 at;
    Vec4 wanted;
    Vec4 push;
    Vec4 from;
    Vec4 before;
    s32 kind;
    s32 radius;
    s32 count;
    f32 ground;
    s32 last = joints[0].mCount;
    s32 isNear = 0;
    s32 kinds, walls, floors;       /* what fn_7F10B744 looks for: the same in both states */

    if (self->mState == kFalls) {
        at = goal->mLast;
        kinds = 0xF;
        walls = 0x14000;
        floors = 0x4000;
    } else {
        PartPlace(&at, self->mBody->mObject, joints[last - 1].mPart);
        PSVEC4Add(&at, &goal->mVelocity, &at);
        goal->mVelocity.x *= 0.8f;
        goal->mVelocity.y *= 0.8f;
        goal->mVelocity.z *= 0.8f;
        kinds = 0xF;
        walls = 0x14000;
        floors = 0x4000;
    }
    if (at.y < goal->mGround + 100.0f && at.y > goal->mGround - 1000.0f) {
        at.y = goal->mGround + 100.0f;
    }
    from = self->mControl->mPosition;
    before = at;
    if (fn_7F10B744(self->mControl->mMap, &from, &at, kinds, walls, floors)) {
        wanted = at;
        if (fn_7F10B7E4() == 1) {
            fn_7F10B7C4(&at);
            KEEP_OFF(at, wanted);
        } else if (self->mState == kFalls && isBack == 1) {
            PartPlace(&at, self->mBody->mObject, kBack2);
            if (fn_7F10B744(self->mControl->mMap, &from, &at, kinds, walls, floors)) {
                if (fn_7F10B7E4() == 1) {
                    fn_7F10B7C4(&at);
                    KEEP_OFF(at, wanted);
                } else {
                    fn_7F10B784(&floor, &kind);
                    at.y = FloorHeight(&floor, &at) + 51.0f;
                }
            }
            from = at;
            at = goal->mLast;
            if (fn_7F10B744(self->mControl->mMap, &from, &at, kinds, walls, floors)) {
                if (fn_7F10B7E4() == 1) {
                    fn_7F10B7C4(&at);
                    KEEP_OFF(at, wanted);
                } else {
                    fn_7F10B784(&floor, &kind);
                    at.y = FloorHeight(&floor, &at) + 51.0f;
                }
            }
        } else {
            fn_7F10B784(&floor, &kind);
            at.y = FloorHeight(&floor, &at) + 51.0f;
        }
    }
    count = fn_7F1081A8(self->mControl->mMap, &at, 200, 0xC, walls, radius = isBack == 1 ? 200.0f : 150.0f);
    if (count != 0) {
        fn_7F1086D8(ways);
        WallsPush(&push, count, ways, radius);
        PSVEC4Add(&at, &push, &at);
        isNear = 1;
    }
    if (self->mState == kFalls) {
        at.y -= 50.0f;
    }
    if (fn_7F106A30(self->mControl->mMap, &at, 3, 0x4000)) {
        ground = fn_7F106FDC();
        if (at.y < ground + 100.0f) {
            at.y = ground + 100.0f;
        }
        goal->mGround = ground;
    }
    /* the head was pushed nearer to the hips: it goes up instead (a guess) */
    if (isNear && isBack == 1 && self->mState == kLies) {
        f32 far = Distance(&from, &before);
        f32 now = Distance(&from, &at);

        if (far > 0.000001f) {
            f32 half = far / 2.0f;
            f32 square;

            now -= half;
            far -= half;
            square = far * far - now * now;
            if (square < 0.0f) {
                square = -square;
            }
            at.y += SqrtAbs(square);
        }
    }
    if (!MoveIfFar(&goal->mPlace, &at, 20.0f)) {
        self->mIsStill |= 1;
    }
}

static void RagdollRestart(Ragdoll* self) {
    Matrix inverse;

    GoalInit(self, &self->mArmLGoal, &self->mBody->mObject->mParts[kHandL].mMatrix.mRow[3]);
    GoalInit(self, &self->mArmRGoal, &self->mBody->mObject->mParts[kHandR].mMatrix.mRow[3]);
    GoalInit(self, &self->mLegLGoal, &self->mBody->mObject->mParts[kFootL].mMatrix.mRow[3]);
    GoalInit(self, &self->mLegRGoal, &self->mBody->mObject->mParts[kFootR].mMatrix.mRow[3]);
    GoalInit(self, &self->mBackGoal, &self->mBody->mObject->mParts[kHead].mMatrix.mRow[3]);
    self->mFlags |= kFromMotion;
    self->mHipsTurn = self->mBody->mMotion->mPose[kHips];
    MatrixInvert(&self->mBody->mObject->mMatrix, &inverse);
    PartPlace(&self->mFootLPlace, self->mBody->mObject, kFootL);
    PartPlace(&self->mFootRPlace, self->mBody->mObject, kFootR);
    MatrixApply(&inverse, &self->mFootLPlace, &self->mFootLPlace);
    MatrixApply(&inverse, &self->mFootRPlace, &self->mFootRPlace);
}

static void RagdollTell(Ragdoll* self, s32 what, s32 isOn) {
    switch (what) {
    case kTellFall:
        if (self->mState != kFalls && (self->mState != kRests || self->mStateBefore != kFalls)) {
            self->mState = kFalls;
        }
        break;
    case kTellOff:
        if (self->mState != kOff && (self->mState != kRests || self->mStateBefore != kOff)) {
            self->mState = kOff;
        }
        break;
    case kTellLie:
        if (self->mState != kLies && (self->mState != kRests || self->mStateBefore != kLies)) {
            self->mState = kLies;
            self->xf68_ = 0;
        }
        break;
    case kTellFromMotion:
        self->mFlags |= kFromMotion;
        break;
    case kTellFromBody:
        self->mFlags |= kFromBody;
        break;
    case kTellArms:
        if (isOn) {
            self->mFlags |= kArmL | kArmR;
        } else {
            self->mFlags &= ~(kArmL | kArmR);
        }
        break;
    case kTellLegs:
        if (isOn) {
            self->mFlags |= kLegL | kLegR;
        } else {
            self->mFlags &= ~(kLegL | kLegR);
        }
        break;
    case kTellBack:
        if (isOn) {
            self->mFlags |= kBack;
        } else {
            self->mFlags &= ~kBack;
        }
        break;
    }
}

s32 fn_7F2D1DE0(Ragdoll* self) {
    Control* control;
    Body* body;

    if (self->mState == kOff) {
        return 1;
    }
    control = self->mControl;
    body = self->mBody;
    if (self->mFlags & kFromBody) {
        RagdollRestart(self);
        self->mFlags &= ~kFromBody;
    }
    if (self->mFlags & kFromMotion) {
        ChainFromPose(self, self->mArmL);
        ChainFromPose(self, self->mLegL);
        ChainFromPose(self, self->mArmR);
        ChainFromPose(self, self->mLegR);
        ChainFromPose(self, self->mBack);
        self->mFlags &= ~kFromMotion;
    }
    self->mIsStill = 0;
    if (self->mState != kRests) {
        if (self->mFlags & kBack) {
            GoalMove(self, self->mBack, &self->mBackGoal, 1);
        }
        if (self->mFlags & kArmL) {
            GoalMove(self, self->mArmL, &self->mArmLGoal, 0);
        }
        if (self->mFlags & kArmR) {
            GoalMove(self, self->mArmR, &self->mArmRGoal, 0);
        }
        if (self->mFlags & kLegL) {
            GoalMove(self, self->mLegL, &self->mLegLGoal, 0);
        }
        if (self->mFlags & kLegR) {
            GoalMove(self, self->mLegR, &self->mLegRGoal, 0);
        }
    }
    if (self->mFlags & kBack) {
        ChainSolve(self->mBack, &self->mBackGoal.mPlace, body->mObject, 2);
        ChainToPose(self, self->mBack);
        body->mMotion->mPose[kHead] = body->mMotion->mPose[kNeck];
        RagdollPoseObject(body->mMotion, body->mObject);
    }
    if (self->mFlags & kArmL) {
        ChainSolve(self->mArmL, &self->mArmLGoal.mPlace, body->mObject, 2);
    }
    if (self->mFlags & kArmR) {
        ChainSolve(self->mArmR, &self->mArmRGoal.mPlace, body->mObject, 2);
    }
    if (self->mFlags & kLegL) {
        ChainSolve(self->mLegL, &self->mLegLGoal.mPlace, body->mObject, 2);
    }
    if (self->mFlags & kLegR) {
        ChainSolve(self->mLegR, &self->mLegRGoal.mPlace, body->mObject, 2);
    }
    if (self->mFlags & kArmL) {
        ChainToPose(self, self->mArmL);
        body->mMotion->mPose[kHandL] = body->mMotion->mPose[kForearmL];
        body->mMotion->mPose[kHandR] = body->mMotion->mPose[kForearmR];
    }
    if (self->mFlags & kArmR) {
        ChainToPose(self, self->mArmR);
        body->mMotion->mPose[kHandR] = body->mMotion->mPose[kForearmR];
    }
    if (self->mFlags & kLegL) {
        ChainToPose(self, self->mLegL);
        body->mMotion->mPose[kFootL] = body->mMotion->mPose[kShinL];
        body->mMotion->mPose[kToesL] = body->mMotion->mPose[kShinL];
    }
    if (self->mFlags & kLegR) {
        ChainToPose(self, self->mLegR);
        body->mMotion->mPose[kFootR] = body->mMotion->mPose[kShinR];
        body->mMotion->mPose[kToesR] = body->mMotion->mPose[kShinR];
    }
    RagdollPoseObject(body->mMotion, body->mObject);
    if (body->mShadow != NULL) {
        ShadowPose(body->mMotion, body->mShadow);
    }
    if (self->mState != kRests) {
        PartPlace(&self->mBackGoal.mLast, self->mBody->mObject, kHead);
        PartPlace(&self->mArmLGoal.mLast, self->mBody->mObject, kHandL);
        PartPlace(&self->mArmRGoal.mLast, self->mBody->mObject, kHandR);
        PartPlace(&self->mLegLGoal.mLast, self->mBody->mObject, kFootL);
        PartPlace(&self->mLegRGoal.mLast, self->mBody->mObject, kFootR);
        if (!(self->mFlags & kBack)) {
            self->mBackGoal.mGround = self->mBackGoal.mLast.y - 101.0f;
        }
        if (!(self->mFlags & kArmL)) {
            self->mArmLGoal.mGround = self->mArmLGoal.mLast.y - 101.0f;
        }
        if (!(self->mFlags & kArmR)) {
            self->mArmRGoal.mGround = self->mArmRGoal.mLast.y - 101.0f;
        }
        /* the legs get the arms' heights: the game's mistake */
        if (!(self->mFlags & kLegL)) {
            self->mLegLGoal.mGround = self->mArmLGoal.mLast.y - 101.0f;
        }
        if (!(self->mFlags & kLegR)) {
            self->mLegRGoal.mGround = self->mArmRGoal.mLast.y - 101.0f;
        }
    }
    if (self->mState != kRests) {
        if (self->mState == kLies) {
            if (self->mIsStill != 0) {
                if (++self->mStillFrames > 10) {
                    self->mStateBefore = self->mState;
                    self->mState = kRests;
                }
            } else {
                self->mStillFrames = 0;
            }
            if (Distance(&control->mPosition, &self->mPosition) > 5.0f) {
                self->mStillFrames = 0;
            }
        }
        self->mPosition = control->mPosition;
        self->mRotation = control->mRotation;
    } else if (self->mState == kRests) {
        if (Distance(&control->mPosition, &self->mPosition) > 5.0f || control->mRotation.x != self->mRotation.x
            || control->mRotation.y != self->mRotation.y || control->mRotation.z != self->mRotation.z) {
            self->mState = self->mStateBefore;
            self->mStillFrames = 0;
        }
    }
    return self->mState == kRests;
}

void fn_7F2D23E8(Ragdoll* self) {
    if (self != NULL) {
        GV_FreeMemory(self);
    }
}

Ragdoll* fn_7F2D2410(Control* control, Body* body) {
    Ragdoll* self = GV_AllocMemory(sizeof(Ragdoll));

    if (self == NULL) {
        return NULL;
    }
    MemClear(self, sizeof(Ragdoll));
    self->mControl = control;
    self->mBody = body;

    self->mArmL[0].mCount = 4;
    JointInit(&self->mArmL[0], kShoulderL, body->mObject, 0, 0, 0, 0, 0, 0);
    JointInit(&self->mArmL[1], kUpperArmL, body->mObject, 120, -120, 40, -40, 80, -50);
    JointInit(&self->mArmL[2], kForearmL, body->mObject, 0, -150, 20, -20, 0, 0);
    JointInit(&self->mArmL[3], kHandL, body->mObject, 0, 0, 0, 0, 0, 0);
    GoalInit(self, &self->mArmLGoal, &body->mObject->mParts[kHandL].mMatrix.mRow[3]);
    ChainSolve(self->mArmL, &self->mArmLGoal.mPlace, body->mObject, 3);

    self->mArmR[0].mCount = 4;
    JointInit(&self->mArmR[0], kShoulderR, body->mObject, 0, 0, 0, 0, 0, 0);
    JointInit(&self->mArmR[1], kUpperArmR, body->mObject, 120, -120, 40, -40, 50, -80);
    JointInit(&self->mArmR[2], kForearmR, body->mObject, 0, -150, 20, -20, 0, 0);
    JointInit(&self->mArmR[3], kHandR, body->mObject, 0, 0, 0, 0, 0, 0);
    GoalInit(self, &self->mArmRGoal, &body->mObject->mParts[kHandR].mMatrix.mRow[3]);
    ChainSolve(self->mArmR, &self->mArmRGoal.mPlace, body->mObject, 3);

    self->mLegL[0].mCount = 4;
    JointInit(&self->mLegL[0], kHips, body->mObject, 0, 0, 0, 0, 0, 0);
    JointInit(&self->mLegL[1], kThighL, body->mObject, 40, -120, 40, -70, 20, -70);
    JointInit(&self->mLegL[2], kShinL, body->mObject, 150, 0, 0, 0, 0, 0);
    JointInit(&self->mLegL[3], kFootL, body->mObject, 0, 0, 0, 0, 0, 0);
    GoalInit(self, &self->mLegLGoal, &body->mObject->mParts[kFootL].mMatrix.mRow[3]);
    ChainSolve(self->mLegL, &self->mLegLGoal.mPlace, body->mObject, 3);

    self->mLegR[0].mCount = 4;
    JointInit(&self->mLegR[0], kHips, body->mObject, 0, 0, 0, 0, 0, 0);
    JointInit(&self->mLegR[1], kThighR, body->mObject, 40, -120, 70, -40, 70, -20);
    JointInit(&self->mLegR[2], kShinR, body->mObject, 150, 0, 0, 0, 0, 0);
    JointInit(&self->mLegR[3], kFootR, body->mObject, 0, 0, 0, 0, 0, 0);
    GoalInit(self, &self->mLegRGoal, &body->mObject->mParts[kFootR].mMatrix.mRow[3]);
    ChainSolve(self->mLegR, &self->mLegRGoal.mPlace, body->mObject, 3);

    self->mBack[0].mCount = 5;
    JointInit(&self->mBack[0], kHips, body->mObject, 0, 0, 0, 0, 0, 0);
    JointInit(&self->mBack[1], kBack1, body->mObject, 140, -140, 0, 0, 30, -30);
    JointInit(&self->mBack[2], kBack2, body->mObject, 130, -130, 0, 0, 30, -30);
    JointInit(&self->mBack[3], kNeck, body->mObject, 50, -50, 30, -30, 0, 0);
    JointInit(&self->mBack[4], kHead, body->mObject, 0, 0, 0, 0, 0, 0);
    GoalInit(self, &self->mBackGoal, &body->mObject->mParts[kHead].mMatrix.mRow[3]);
    ChainSolve(self->mBack, &self->mBackGoal.mPlace, body->mObject, 3);

    self->mState = kOff;
    self->xf44_ = 0;
    return self;
}

void fn_7F2D2900(Ragdoll* self, s32 strength) {
    Control* control = self->mControl;

    switch (strength) {
    case 0:
        if (self->mState == kOff) {
            RagdollTell(self, kTellFromBody, 0);
        }
        if (control->mPosition.y < control->mGround + 300.0f) {
            RagdollTell(self, kTellFromMotion, 0);
        }
        RagdollTell(self, kTellFromMotion, 0);
        RagdollTell(self, kTellLie, 0);
        RagdollTell(self, kTellArms, 1);
        RagdollTell(self, kTellLegs, 1);
        RagdollTell(self, kTellBack, 1);
        break;
    case 1:
        if (self->mState != kFalls && control->mPosition.y > control->mGround + 500.0f) {
            RagdollTell(self, kTellFall, 0);
            RagdollTell(self, kTellFromMotion, 0);
            RagdollTell(self, kTellArms, 0);
            RagdollTell(self, kTellLegs, 1);
            RagdollTell(self, kTellBack, 0);
        }
        RagdollTell(self, kTellArms, 0);
        RagdollTell(self, kTellBack, 0);
        break;
    case 2:
        if (self->mState != kFalls && control->mPosition.y > control->mGround + 500.0f) {
            RagdollTell(self, kTellFall, 0);
            RagdollTell(self, kTellFromMotion, 0);
            RagdollTell(self, kTellArms, 1);
            RagdollTell(self, kTellLegs, 0);
            RagdollTell(self, kTellBack, 1);
        }
        RagdollTell(self, kTellLegs, 0);
        break;
    default:
        RagdollTell(self, kTellOff, 0);
        break;
    }
}

static void ChainCopy(Joint* to, const Joint* from) {
    s32 i;

    for (i = 0; i < from[0].mCount; i++) {
        to[i] = from[i];
    }
}

static void GoalCopy(Goal* to, const Goal* from) {
    *to = *from;
}

void fn_7F2D2B90(Ragdoll* to, Ragdoll* from) {
    ChainCopy(to->mBack, from->mBack);
    ChainCopy(to->mArmL, from->mArmL);
    ChainCopy(to->mArmR, from->mArmR);
    ChainCopy(to->mLegL, from->mLegL);
    ChainCopy(to->mLegR, from->mLegR);
    GoalCopy(&to->mBackGoal, &from->mBackGoal);
    GoalCopy(&to->mArmLGoal, &from->mArmLGoal);
    GoalCopy(&to->mArmRGoal, &from->mArmRGoal);
    GoalCopy(&to->mLegLGoal, &from->mLegLGoal);
    GoalCopy(&to->mLegRGoal, &from->mLegRGoal);
    to->mState = from->mState;
    to->mStateBefore = from->mStateBefore;
    to->mFlags = from->mFlags;
    to->xf44_ = from->xf44_;
    to->mStillFrames = from->mStillFrames;
    to->mIsStill = from->mIsStill;
    to->mPosition = from->mPosition;
    to->mRotation = from->mRotation;
}

static void GoalShake(Goal* goal) {
    goal->mVelocity.x += (rand() * 160 >> 15) - 80;
    goal->mVelocity.y += rand() * 100 >> 15;
    goal->mVelocity.z += (rand() * 160 >> 15) - 80;
}

void fn_7F2D2D64(Ragdoll* self, s32 part) {
    if (self->mState == kRests) {
        self->mState = self->mStateBefore;
        self->mStillFrames = 0;
    }
    switch (part) {
    case kShoulderL:
    case kUpperArmL:
    case kForearmL:
    case kHandL:
        GoalShake(&self->mArmLGoal);
        break;
    case kShoulderR:
    case kUpperArmR:
    case kForearmR:
    case kHandR:
        GoalShake(&self->mArmRGoal);
        break;
    case kThighL:
    case kShinL:
    case kFootL:
    case kToesL:
        GoalShake(&self->mLegLGoal);
        break;
    case kThighR:
    case kShinR:
    case kFootR:
    case kToesR:
        GoalShake(&self->mLegRGoal);
        break;
    case kNeck:
    case kHead:
        GoalShake(&self->mBackGoal);
        break;
    default:
        GoalShake(&self->mArmLGoal);
        GoalShake(&self->mArmRGoal);
        GoalShake(&self->mLegLGoal);
        GoalShake(&self->mLegRGoal);
        GoalShake(&self->mBackGoal);
        break;
    }
}
