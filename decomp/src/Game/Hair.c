#include "Game/Hair.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Refraction.h"
#include "Engine/Resource.h"
#include "Engine/ScratchStack.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/VectorWork.h"
#include "Game/BoneChain.h"
#include "Game/ClothStrip.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/FigurePush.h"
#include "Game/Ground.h"
#include "Game/PartPush.h"
#include "Game/Scene.h"
#include "Game/SmokePlume.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Game/WindPlaces.h"

typedef struct Hair {
    Actor mActor;                   /* 0x000 */
    HairPart mHair;                 /* 0x030 */
    s32 mName;                      /* 0x228 */
    s32 mSetting;                   /* 0x22C  -1: none */
    u8 mIsWaiting;                  /* 0x230  1: HairBegin runs as long as lbl_805732E0 is set */
} Hair;
CHECK_SIZEOF(Hair, 0x234);

/* How it moves. */
typedef struct HairSetting {
    f32 x00_;                       /* 0x00  HairPart's x188_ */
    f32 mMass;                      /* 0x04 */
    f32 x08_;                       /* 0x08  -x190_ */
    f32 x0c_;                       /* 0x0C  x19c_ */
    f32 x10_;                       /* 0x10  -x194_ */
    s32 mDistance;                  /* 0x14 */
    f32 mAlong, mAlongY;            /* 0x18 */
} HairSetting;
CHECK_SIZEOF(HairSetting, 0x20);

/* For each kind of hair: how it moves, */
static const u8 kKindSettings[] = { 1, 4, 4, 0, 2, 5, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 15, 14, 17 };
/* the parts of the body that push it when nothing else is said, */
static const u8 kUsualPushParts[] = { 0, 1, 2 };

static const HairSetting kSettings[] = {
    { 0.00025f, 1.0f, 0.001f, 4.0f, 0.3f, -3000, 0.79999995f, 0.0f },
    { 0.00025f, 0.05f, 0.001f, 5.0f, 0.3f, -3000, 0.5f, 0.0f },
    { 0.00025f, 0.05f, 0.001f, 5.0f, 0.3f, -100, 0.9f, 0.0f },
    { 0.00025f, 0.025f, 0.001f, 8.0f, 0.3f, -3000, 1.0f, 0.0f },
    { 0.00025f, 0.05f, 0.001f, 5.0f, 0.3f, -3000, 0.5f, 0.0f },
    { 0.00025f, 0.05f, 0.001f, 5.0f, 0.3f, -100, 0.9f, 0.0f },
    { 0.00018f, 0.11000001f, 0.002f, 2.3999999f, 0.3f, -3000, 0.099999994f, 0.0f },
    { 0.00014999999f, 0.120000005f, 0.005f, 1.0f, 0.3f, -3000, 0.59999996f, 0.0f },
    { 0.00025f, 0.1f, 0.001f, 3.0f, 0.3f, -3000, 0.0f, 0.0f },
    { 0.00014999999f, 0.120000005f, 0.005f, 1.0f, 0.3f, -3000, 0.59999996f, 0.0f },
    { 0.00025f, 0.4f, 0.001f, 3.0f, 0.3f, -3000, 0.0f, 0.0f },
    { 0.00025f, 0.025f, 0.001f, 3.0f, 0.3f, -3000, 0.0f, 0.0f },
    { 0.0001f, 0.040000003f, 0.002f, 1.5f, 0.3f, -3000, 0.39999998f, 0.0f },
    { 0.00014999999f, 0.120000005f, 0.005f, 1.0f, 0.3f, -3000, 0.59999996f, 0.0f },
    { 0.00018f, 0.13000001f, 0.0025f, 2.0f, 0.3f, -3000, 0.29999998f, 0.099999994f },
    { 0.00018f, 0.13000001f, 0.0025f, 2.0f, 0.3f, -3000, 0.29999998f, 0.099999994f },
    { 0.00018f, 0.13000001f, 0.0025f, 2.0f, 0.3f, -3000, 0.29999998f, 0.099999994f },
    { 0.00025f, 0.05f, 0.001f, 5.0f, 0.3f, -100, 0.9f, 0.0f },
};

/* those of each kind, */
static const u8 kPush0[] = { 0, 13, 14, 17, 18 };
static const u8 kPush1[] = { 0 };
static const u8 kPush2[] = { 0 };
static const u8 kPush3[] = { 2, 3, 7 };
static const u8 kPush4[] = { 0, 13, 14, 17, 18 };
static const u8 kPush5[] = { 7, 8, 9, 10 };
static const u8 kPush6[] = { 3, 4, 5, 6 };
static const u8 kPush7[] = { 2, 11, 12 };
static const u8 kPush8[] = { 2, 11, 12 };
static const u8 kPush9[] = { 2, 11, 12 };
static const u8 kPush10[] = { 11, 12 };
static const u8 kPush11[] = { 2, 11, 12 };
static const u8 kPush12[] = { 2, 3, 7 };
static const u8 kPush13[] = { 0, 1, 2 };
static const u8 kPush14[] = { 2, 11, 12 };
static const u8 kPush15[] = { 2, 3, 7, 11, 12 };
static const u8 kPush16[] = { 11, 12 };
static const u8 kPush17[] = { 11, 12 };
static const u8 kPush18[] = { 11, 12 };
static const u8 kPush19[] = { 0, 13, 17 };
static const u8 kPushCounts[] = { 5, 1, 1, 3, 5, 4, 4, 3, 3, 3, 2, 3, 3, 3, 3, 5, 2, 2, 2, 3 };      /* 0xFF: all */
/* and those it hangs on (0xFF: on none, but on another bone). */
static const u8 kRoots0[] = { 0, 13, 14, 17, 18 };
static const u8 kRoots1[] = { 19, 20 };
static const u8 kRoots2[] = { 15, 16 };
static const u8 kRoots3[] = { 2 };
static const u8 kRoots4[] = { 0, 13, 14, 17, 18 };
static const u8 kRoots5[] = { 7, 8 };
static const u8 kRoots6[] = { 3, 4 };
static const u8 kRoots7[] = { 12 };
static const u8 kRoots8[] = { 12 };
static const u8 kRoots9[] = { 12 };
static const u8 kRoots10[] = { 11, 12 };
static const u8 kRoots11[] = { 12 };
static const u8 kRoots12[] = { 2 };
static const u8 kRoots13[] = { 2 };
static const u8 kRoots14[] = { 12 };
static const u8 kRoots15[] = { 12 };
static const u8 kRoots16[] = { 11, 12 };
static const u8 kRoots17[] = { 12 };
static const u8 kRoots18[] = { 11, 12 };
static const u8 kRoots19[] = { 0, 13, 17 };
static const u8 kRootCounts[] = { 5, 2, 2, 1, 5, 2, 2, 1, 1, 1, 2, 1, 1, 1, 1, 1, 2, 1, 2, 3 };
static const u8* const kPushParts[] = {
    kPush0, kPush1, kPush2, kPush3, kPush4, kPush5, kPush6, kPush7, kPush8, kPush9,
    kPush10, kPush11, kPush12, kPush13, kPush14, kPush15, kPush16, kPush17, kPush18, kPush19
};
static const u8* const kRootParts[] = {
    kRoots0, kRoots1, kRoots2, kRoots3, kRoots4, kRoots5, kRoots6, kRoots7, kRoots8, kRoots9,
    kRoots10, kRoots11, kRoots12, kRoots13, kRoots14, kRoots15, kRoots16, kRoots17, kRoots18, kRoots19
};

static const Vec4 kFall = { 0.0f, -2.7222223f, 0.0f, 0.0f };
static const Vec4 kUp = { 0.0f, 1.0f, 0.0f, 0.0f };
static const Vec4 kUpAgain = { 0.0f, 1.0f, 0.0f, 0.0f };

/* The room in the scratchpad for a frame's work; the pointers' places follow it, one for each point. */
typedef struct HairWork {
    Matrix mRoots[kHairRoots];      /* 0x000 */
    Vec4 mAt;                       /* 0x400 */
    Vec4 mTurn;                     /* 0x410 */
    Vec4 mTurnBack;                 /* 0x420 */
    u8 x430_[0x10];
    Vec4 mRootTurns[kHairRoots];    /* 0x440  quaternions */
    Vec4 mGravity;                  /* 0x540 */
    Matrix* mInverses;              /* 0x550  of the body's parts */
    Vec4* mForces;                  /* 0x554 */
    Vec4* mPulls;                   /* 0x558  the part of the forces along the bone */
    Vec4* mAcross;                  /* 0x55C  and the rest */
    Vec4* mPoints;                  /* 0x560 */
    Vec4* mTurns;                   /* 0x564 */
    Matrix* mMatrices;              /* 0x568 */
    ControlWall mFloors[2];         /* 0x56C */
    s32 mFloorKinds[2];             /* 0x60C */
    f32 mGround;                    /* 0x614 */
    s32 mFound;                     /* 0x618  1: there is a floor below, 2: one above */
} HairWork;
CHECK_SIZEOF(HairWork, 0x61C);

/* All points hang as the model has them. For the last bone of a chain, and after the last of all, there is one more point below it. */
static void HairStart(HairPart* hair) {
    s32 parent;
    HairBone* bone;
    s32 count = hair->mPartCount;
    s32 i;
    s32 tip = count;
    HairBone* bones = (HairBone*)(hair->mObject->mModel + 1);
    s32 roots = hair->mRootCount;
    s32 last;
    s32 n, k;
    Vec4 at;
    Vec4 step;
    Vec4 middle;
    Vec4 size;

    for (i = 0; i < count; i++) {
        bone = &bones[i];
        parent = i - 1;
        if (parent != bone->mParent) {
            VEC4_CLEAR(hair->mTurns[tip]);
            hair->mTurns[tip].w = 1.0f;
            hair->mOffsets[tip].x = 0.0f;
            hair->mOffsets[tip].y = -50.0f;
            hair->mOffsets[tip].z = 0.0f;
            hair->mOffsets[tip].w = 1.0f;
            PSVECAdd(&hair->mPoints[parent], &hair->mOffsets[tip], &hair->mPoints[tip]);
            hair->mPoints[tip].w = 1.0f;
            VEC4_CLEAR(hair->mSpeeds[tip]);
            hair->mMatrices[tip] = kIdentity;
            hair->mMatrices[tip].mRow[3] = hair->mPoints[tip];
            hair->mParentOf[tip] = parent;
            hair->mRootOf[tip] = hair->mRootOf[parent];
            tip++;
        }
        parent = bone->mParent;
        VEC4_CLEAR(hair->mTurns[i]);
        hair->mTurns[i].w = 1.0f;
        hair->mOffsets[i].x = bone->mAt.x;
        hair->mOffsets[i].y = bone->mAt.y;
        hair->mOffsets[i].z = bone->mAt.z;
        hair->mOffsets[i].w = 1.0f;
        if (i < roots) {
            if (hair->mParents[i] != NULL) {
                hair->mPoints[i] = hair->mParents[i]->mRow[3];
            } else {
                hair->mPoints[i] = hair->mMatrix.mRow[3];
            }
            hair->mRootOf[i] = i;
        } else {
            PSVECAdd(&hair->mPoints[parent], &hair->mOffsets[i], &hair->mPoints[i]);
            hair->mPoints[i].w = 1.0f;
            hair->mRootOf[i] = hair->mRootOf[parent];
        }
        VEC4_CLEAR(hair->mSpeeds[i]);
        hair->mMatrices[i] = kIdentity;
        hair->mMatrices[i].mRow[3] = hair->mPoints[i];
        hair->mParentOf[i] = parent;
    }
    last = i - 1;
    VEC4_CLEAR(hair->mTurns[tip]);
    hair->mTurns[tip].w = 1.0f;
    hair->mOffsets[tip].x = 0.0f;
    hair->mOffsets[tip].y = -50.0f;
    hair->mOffsets[tip].z = 0.0f;
    hair->mOffsets[tip].w = 1.0f;
    PSVECAdd(&hair->mPoints[last], &hair->mOffsets[tip], &hair->mPoints[tip]);
    hair->mPoints[tip].w = 1.0f;
    VEC4_CLEAR(hair->mSpeeds[tip]);
    hair->mMatrices[tip] = kIdentity;
    ((Vec4*)&hair->mMatrices[tip])[3] = hair->mPoints[tip];
    hair->mParentOf[tip] = last;
    hair->mRootOf[tip] = hair->mRootOf[last];

    for (n = count; n < hair->mPointCount; n++) {
        at.x = 0.0f;
        at.y = 0.0f;
        at.z = 0.0f;
        for (k = n; k >= 0; k = last) {
            last = hair->mParentOf[k];
            step = hair->mOffsets[k];
            at.y += -2.7222223f;
            if (step.y == 0.0f) {
                step.y = 0.00001f;
            }
            PSVECScale(&step, &step, at.y / step.y);
            hair->mBack[k].x = step.x - at.x;
            hair->mBack[k].y = 0.0f;
            hair->mBack[k].z = step.z - at.z;
            hair->mBack[k].w = 0.0f;
            at = step;
        }
    }
    if (hair->mBody == NULL) {
        for (i = 0; i < hair->mPointCount; i++) {       /* reads bones that aren't there for the points after them */
            last = hair->mParentOf[i];
            if (last != -1) {
                middle.x = bones[i].mAt.x / 2.0f;
                size.x = AbsF(middle.x);
                middle.y = bones[i].mAt.y / 2.0f;
                size.y = AbsF(middle.y);
                middle.z = bones[i].mAt.z / 2.0f;
                size.z = AbsF(middle.z);
                if (size.x < hair->mDistance) {
                    size.x = hair->mDistance;
                }
                if (size.y < hair->mDistance) {
                    size.y = hair->mDistance;
                }
                if (size.z < hair->mDistance) {
                    size.z = hair->mDistance;
                }
                TargetInit(&hair->mTargets[i], 0x2005005, 0, 3, &size, &middle);
                TargetSetMatrix(&hair->mTargets[i], &hair->mMatrices[last], gCurrentMap);
                TargetSetFunc(&hair->mTargets[i], fn_7F305EE4, &hair->mSpeeds[i]);
                TargetAdd(&hair->mTargets[i]);
            }
        }
    }
}

/* 0: no such model or no memory */
static s32 HairMakeObject(HairPart* hair, s32 name, s32 isScript) {
    Model* model = ResourceGet(ResourceId(name, 'k'));
    HairBone* bones;
    s32 count;
    s32 points;
    s32 i;

    if (model == NULL) {
        return 0;
    }
    count = model->x48_;
    bones = (HairBone*)(model + 1);
    points = count;
    for (i = 0; i < count; i++, bones++) {
        if (i - 1 != bones->mParent) {
            points++;
        }
    }
    if ((hair->mObject = ObjectNew(model, 0x922, 0)) == NULL) {
        return 0;
    }
    ObjectShow(hair->mObject);
    if (hair->mBody == NULL) {
        if ((hair->mPoints = GV_AllocMemory((points + 1) * (5 * sizeof(Vec4) + sizeof(Matrix) + sizeof(Target) + 2 * sizeof(s32))))
            == NULL) {
            return 0;
        }
    } else {
        if ((hair->mPoints = GV_AllocMemory((points + 1) * (5 * sizeof(Vec4) + sizeof(Matrix) + 2 * sizeof(s32)))) == NULL) {
            return 0;
        }
    }
    hair->mSpeeds = hair->mPoints + (points + 1);
    hair->mBack = hair->mSpeeds + (points + 1);
    hair->mOffsets = hair->mBack + (points + 1);
    hair->mTurns = hair->mOffsets + (points + 1);
    hair->mMatrices = (Matrix*)(hair->mTurns + (points + 1));
    if (hair->mBody == NULL) {
        hair->mTargets = (Target*)(hair->mMatrices + (points + 1));
        hair->mParentOf = (s32*)(hair->mTargets + (points + 1));
        hair->mRootOf = hair->mParentOf + (points + 1);
    } else {
        hair->mTargets = NULL;
        hair->mParentOf = (s32*)(hair->mMatrices + (points + 1));
        hair->mRootOf = hair->mParentOf + (points + 1);
    }
    hair->mPartCount = count;
    hair->mPointCount = points + 1;
    hair->mHideFlags = 0x3000;
    return 1;
}

static void HairFree(HairPart* hair) {
    s32 i;

    if (hair->mObject != NULL) {
        if (hair->mObject->mFlags & 0x4000080) {
            RefractionRemove(hair->mObject);
        }
        ObjectHide(hair->mObject);
        ObjectFree(hair->mObject);
    }
    if (hair->mBody == NULL) {
        for (i = 0; i < hair->mPointCount; i++) {
            TargetEnd(&hair->mTargets[i]);
        }
    }
    if (hair->mPoints != NULL) {
        GV_FreeMemory(hair->mPoints);
    }
}

/* A frame: gravity, wind and the hair's own shape pull at each point; the body, the ground and walls keep it away; then the bones are
   turned towards the points, which stay about as far apart as the model has them. */
static void HairMove(HairPart* hair, u32 grounds) {
    f32 square;
    Object* object = hair->mObject;
    s32 top;
    s32 points = hair->mPointCount;
    s32 parts = hair->mPartCount;
    s32 isMoved;
    s32 roots = hair->mRootCount;
    Matrix* first = hair->mParents[0];
    HairWork* work;
    Object* body;
    const Vec4* wind;
    f32 stretch;
    s32 parent;
    s32 next;
    Vec4* above;
    s32 root;
    s32 i;
    s32 k;
    s32 count;
    f32 other;
    f32 ratio;
    f32 part;
    f32 value;
    Vec4 here;
    Vec4 none;

    ScratchReset();
    work = ScratchTake(sizeof(HairWork));
    if (hair->mBody != NULL) {
        work->mInverses = ScratchTake(hair->mBody->mObject->mPartCount * sizeof(Matrix));
    }
    work->mForces = ScratchTake(points * (5 * sizeof(Vec4) + sizeof(Matrix)));
    work->mPulls = work->mForces + points;
    work->mAcross = work->mPulls + points;
    work->mPoints = work->mAcross + points;
    work->mTurns = work->mPoints + points;
    work->mMatrices = (Matrix*)(work->mTurns + points);
    gVuVec = kFall;
    if (hair->mPushFrames != 0 || hair->mFadeFrames != 0) {
        PSVECScale(&gVuVec, &gVuVec, -hair->mPush);
    }
    work->mGravity = gVuVec;

    if (first != NULL) {
        for (i = 0; i < roots; i++) {
            if (hair->mParents[i] == NULL) {
                gVuVec = hair->mOffsets[i];
                gVuMatrix = work->mRoots[hair->mParentOf[i]];
                gVuVec.w = 1.0f;
                work->mRoots[i] = gVuMatrix;
                MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
                work->mRoots[i].mRow[3] = gVuVec;
            } else {
                gVuMatrix = *hair->mParents[i];
                gVuMatrix2 = hair->mMatrix;
                PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
                work->mRoots[i] = gVuMatrix3;
            }
        }
    } else {
        work->mRoots[0] = hair->mMatrix;
    }
    for (i = 0; i < roots; i++) {
        fn_7F11365C(&work->mRootTurns[i], &work->mRoots[i]);
    }
    work->mFound = 0;
    if (hair->mPushCount != 0) {
        if ((work->mFound = fn_7F106A30(grounds, &work->mRoots[0].mRow[3], 3, 0)) != 0) {
            fn_7F106DDC(work->mFloors, work->mFloorKinds);
        }
        if (hair->mBody != NULL) {
            body = hair->mBody->mObject;
            count = body->mPartCount;
            for (k = 0; k < count; k++) {
                MatrixInvertTo(&work->mInverses[k], &body->mParts[k].mMatrix);
            }
        }
    }
    for (i = 0; i < points; i++) {
        work->mPoints[i] = hair->mPoints[i];
    }

    if (hair->mBody != NULL) {
        gVuVec = hair->mBody->mObject->mMatrix.mRow[3];
        gVuVec2 = hair->mBodyAt;
        PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
        hair->mBodyAt = hair->mBody->mObject->mMatrix.mRow[3];
        gVuVec2 = work->mPoints[0];
        gVuVec.x *= hair->mAlong;
        gVuVec.z *= hair->mAlong;
        gVuVec.y *= hair->mAlongY;
        gVuVec3.w = 1.0f;
        for (i = 0; i < points; i++) {
            PSVECAdd(&gVuVec, &gVuVec2, &gVuVec3);
            work->mPoints[i] = gVuVec3;
            hair->mPoints[i] = gVuVec3;
            gVuVec2 = work->mPoints[i + 1];
        }
    }

    for (i = 0; i < roots; i++) {
        work->mForces[i] = lbl_7F493220;
    }
    for (i = roots; i < points; i++) {
        wind = &here;
        parent = hair->mParentOf[i];
        root = hair->mRootOf[i];
        if (!WindAt(&work->mPoints[i], &here)) {
            wind = &lbl_7F47ED28;
        }
        gVuVec2.x = gVuVec2.y = gVuVec2.z = gVuVec2.w = 0.0f;
        gVuMatrix = work->mRoots[root];
        gVuVec2 = hair->mBack[i];
        gVuVec = work->mGravity;
        MatrixApply(&gVuMatrix, &gVuVec2, &gVuVec2);
        PSVECScale(&gVuVec, &gVuVec, hair->mMass);
        PSVECScale(&gVuVec2, &gVuVec2, hair->mMass);
        gVuVec3 = *wind;
        PSVECAdd(&gVuVec2, &gVuVec, &gVuVec2);
        PSVECScale(&gVuVec3, &gVuVec3, hair->x188_);
        gVuVec = hair->mSpeeds[i];
        PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
        PSVECScale(&gVuVec, &gVuVec, hair->x190_);
        PSVECAdd(&gVuVec2, &gVuVec, &gVuVec2);
        if (parent >= roots) {
            next = hair->mParentOf[parent];
            above = &work->mPoints[parent];
            gVuVec = work->mPoints[i];
            gVuVec3 = *above;
            PSVECSubtract(&gVuVec, &gVuVec3, &gVuVec);
            gVuVec3 = hair->mTurns[parent];
            gVuMatrix = hair->mMatrices[next];
            gVuVec3.w = 0.0f;
            value = hair->mTurns[parent].w;
            value = 1.0f - value * value;
            MatrixApply(&gVuMatrix, &gVuVec3, &gVuVec3);
            value *= hair->x19c_;
            PSVECCrossProduct((Vec*)&gVuVec, (Vec*)&gVuVec3, (Vec*)&gVuVec);
            PSVECScale(&gVuVec, &gVuVec, DivideByRoot(PSVECSquareMag(&gVuVec), value));
        }
        PSVECAdd(&gVuVec2, &gVuVec, &gVuVec2);
        work->mForces[i] = gVuVec2;

        count = hair->mPushCount;
        if (count != 0) {
            if (hair->mBody != NULL) {
                if (count < 0) {
                    if (hair->mModel != NULL) {
                        if (!PartsPushOfModel(&work->mAt, &work->mPoints[i], hair->mModel, hair->mBody->mObject, hair->mSize,
                                              work->mInverses)) {
                            goto ground;
                        }
                    } else {
                        if (!PartsPush(&work->mAt, &work->mPoints[i], hair->mBody->mObject, hair->mSize, work->mInverses)) {
                            goto ground;
                        }
                    }
                } else {
                    isMoved = 0;
                    work->mAt = work->mPoints[i];
                    if (hair->mModel != NULL) {
                        for (k = 0; k < count; k++) {
                            s32 number = hair->mPushParts[k];

                            isMoved |= PartNumberPushOfModel(&work->mAt, &work->mAt, hair->mModel, hair->mBody->mObject, number,
                                                             &work->mInverses[number], hair->mSize);
                        }
                    } else {
                        for (k = 0; k < count; k++) {
                            s32 number = hair->mPushParts[k];

                            isMoved |= PartNumberPush(&work->mAt, &work->mAt, hair->mBody->mObject, number, &work->mInverses[number],
                                                      hair->mSize);
                        }
                    }
                    if (!isMoved) {
                        goto ground;
                    }
                }
                gVuVec = work->mAt;
                gVuVec2 = work->mPoints[i];
                work->mPoints[i] = gVuVec;
                PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
                gVuVec3 = hair->mSpeeds[i];
                PSVECScale(&gVuVec, &gVuVec, DivideByRoot(PSVECSquareMag(&gVuVec), 1.0f));
                part = PSVECDotProduct(&gVuVec, &gVuVec3);
                gVuVec2 = work->mForces[i];
                PSVECScale(&gVuVec, &gVuVec, hair->x194_ * (part * hair->mMass));
                PSVECAdd(&gVuVec2, &gVuVec, &gVuVec2);
                work->mForces[i] = gVuVec2;
            ground:
                if (work->mFound & 1 && hair->mDistance > -2000) {
                    fn_7F1070C0(&work->mGround, &work->mPoints[i], work->mFloors);
                    work->mGround += hair->mDistance;
                    if (work->mPoints[i].y < work->mGround) {
                        gVuVec2 = work->mForces[i];
                        work->mPoints[i].y = work->mGround;
                        gVuVec = kUp;
                        PSVECScale(&gVuVec, &gVuVec3, hair->x194_ * (hair->mMass * hair->mSpeeds[i].y));
                        PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
                        work->mForces[i] = gVuVec2;
                    }
                }
            } else {
                if (fn_7F1081A8(grounds, &work->mPoints[i], hair->mDistance, 0xF, 0, hair->mDistance)) {
                    fn_7F108740(&work->mAt);
                    gVuVec2 = work->mForces[i];
                    gVuVec = work->mAt;
                    gVuVec3 = work->mPoints[i];
                    part = PSVECSquareMag(&gVuVec);
                    PSVECAdd(&gVuVec3, &gVuVec, &gVuVec3);
                    work->mPoints[i] = gVuVec3;
                    gVuVec3 = hair->mSpeeds[i];
                    ratio = PSVECDotProduct(&gVuVec, &gVuVec3);
                    if (part == 0.0f) {
                        part = 0.00001f;
                    }
                    PSVECScale(&gVuVec, &gVuVec3, hair->x194_ * (hair->mMass * (ratio / part)));
                    PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
                    work->mForces[i] = gVuVec2;
                }
                if (fn_7F106A30(grounds, &work->mPoints[i], 3, 0)) {
                    work->mGround = hair->mDistance + fn_7F106FDC();
                    if (work->mPoints[i].y < work->mGround) {
                        gVuVec2 = work->mForces[i];
                        work->mPoints[i].y = work->mGround;
                        gVuVec = kUpAgain;
                        PSVECScale(&gVuVec, &gVuVec3, hair->x194_ * (hair->mMass * hair->mSpeeds[i].y));
                        PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
                        work->mForces[i] = gVuVec2;
                    }
                }
                if (FiguresPush(&work->mAt, &work->mPoints[i], hair->mDistance)) {
                    PSVECSubtract(&work->mAt, &work->mPoints[i], &work->mTurn);
                    if (PSVECSquareMag(&work->mTurn) >= 535.83673f) {
                        SoundPlayAt(0x521, &work->mPoints[i], 0);
                    }
                    work->mPoints[i] = work->mAt;
                }
            }
        }
    }

    for (i = 0; i < roots; i++) {
        work->mPoints[i] = work->mRoots[i].mRow[3];
        hair->mPoints[i] = work->mRoots[i].mRow[3];
    }
    /* what pulls along a bone goes to the point above it */
    for (i = points - 1; i >= roots; i--) {
        parent = hair->mParentOf[i];
        gVuVec = work->mPoints[i];
        gVuVec2 = work->mPoints[parent];
        gVuVec3 = work->mForces[i];
        PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
        value = PSVECSquareMag(&gVuVec);
        part = PSVECDotProduct(&gVuVec, &gVuVec3);
        if (value == 0.0f) {
            value = 0.00001f;
        }
        PSVECScale(&gVuVec, &gVuVec, part / value);
        gVuVec2 = work->mForces[parent];
        PSVECSubtract(&gVuVec3, &gVuVec, &gVuVec3);
        work->mPulls[parent] = gVuVec;
        PSVECAdd(&gVuVec2, &gVuVec, &gVuVec2);
        work->mAcross[i] = gVuVec3;
        work->mForces[parent] = gVuVec2;
    }
    for (i = points - 1; i >= roots; i--) {
        gVuVec3 = work->mAcross[i];
        gVuVec2 = hair->mSpeeds[i];
        PSVECScale(&gVuVec3, &gVuVec3, hair->mInverseMass);
        gVuVec = work->mPoints[i];
        PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
        PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
        work->mPoints[i] = gVuVec;
    }

    for (i = 0; i < roots; i++) {
        work->mMatrices[i] = work->mRoots[i];
        fn_7F11365C(&work->mTurns[i], &work->mRoots[i]);
    }
    for (i = roots; i < points; i++) {
        parent = hair->mParentOf[i];
        top = hair->mRootOf[i];
        work->mAt = hair->mOffsets[i];
        if (parent < roots) {
            work->mAt.w = 1.0f;
            gVuVec = work->mAt;
            gVuMatrix = work->mRoots[top];
            MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
            gVuVec2 = work->mPoints[i];
            PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec2);
            gVuVec.w = 1.0f;
            work->mPoints[i] = gVuVec;
            hair->mPoints[i] = gVuVec;
            hair->mSpeeds[i] = gVuVec2;
        } else {
            work->mAt.w = 0.0f;
            next = hair->mParentOf[parent];
            gVuVec = work->mPoints[i];
            gVuVec2 = work->mPoints[parent];
            gVuVec3 = work->mAt;
            gVuMatrix = work->mRoots[top];
            PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
            MatrixApply(&gVuMatrix, &gVuVec3, &gVuVec3);
            square = PSVECSquareMag(&gVuVec);
            other = PSVECSquareMag(&gVuVec3);
            part = square;
            part *= other;
            ratio = PSVECDotProduct(&gVuVec, &gVuVec3);
            work->mAt = gVuVec;
            PSVECCrossProduct((Vec*)&gVuVec3, (Vec*)&gVuVec, (Vec*)&gVuVec3);
            /* half the angle between them */
            part = DivideByRoot(part, ratio);
            ratio = PSVECSquareMag(&gVuVec3);
            if (ratio == 0.0f) {
                ratio = 0.00001f;
            }
            PSVECScale(&gVuVec3, &gVuVec3, SqrtAbs(0.5f * (1.0f - part) / ratio));
            part = SqrtAbs(0.5f * (1.0f + part));
            if (other == 0.0f) {
                other = 0.00001f;
            }
            stretch = square / other;
            work->mTurn = gVuVec3;
            work->mTurn.w = part;
            fn_7F113AB0(&work->mTurn, &work->mTurn, &work->mRootTurns[top]);
            work->mTurns[parent] = work->mTurn;
            fn_7F113B68(&work->mTurnBack, &work->mTurns[next]);
            fn_7F113AB0(&hair->mTurns[parent], &work->mTurnBack, &work->mTurns[parent]);
            fn_7F113430(&work->mMatrices[parent], &work->mTurn);
            work->mMatrices[parent].mRow[3] = work->mPoints[parent];
            if (hair->mTurns[parent].w < 0.0f) {
                hair->mTurns[parent].x = -hair->mTurns[parent].x;
                hair->mTurns[parent].y = -hair->mTurns[parent].y;
                hair->mTurns[parent].z = -hair->mTurns[parent].z;
                hair->mTurns[parent].w = -hair->mTurns[parent].w;
            }
            /* not more than 1% too long or too short, and slower the closer it is to that */
            gVuVec2 = work->mAt;
            gVuVec = work->mPoints[parent];
            if (stretch > 1.01f * 1.01f) {
                PSVECScale(&gVuVec2, &gVuVec2, DivideByRoot(stretch, 1.009f));
                PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
                work->mPoints[i] = gVuVec;
                part = 0.001f / 0.0025f;
            } else if (stretch < 0.99f * 0.99f) {
                PSVECScale(&gVuVec2, &gVuVec2, DivideByRoot(stretch, 0.991f));
                PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
                work->mPoints[i] = gVuVec;
                part = 0.001f / 0.0025f;
            } else if (stretch > (1.01f - 0.0025f) * (1.01f - 0.0025f)) {
                part = (1.01f - sqrtf(stretch)) / 0.0025f;
            } else if (stretch < (0.99f + 0.0025f) * (0.99f + 0.0025f)) {
                part = (sqrtf(stretch) - 0.99f) / 0.0025f;
            } else {
                part = 1.0f;
            }
            gVuVec = work->mPoints[i];
            gVuVec2 = hair->mPoints[i];
            PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec2);
            gVuVec.w = 1.0f;
            PSVECScale(&gVuVec2, &gVuVec2, part);
            hair->mPoints[i] = gVuVec;
            hair->mSpeeds[i] = gVuVec2;
        }
    }

    for (i = 0; i < parts; i++) {
        hair->mMatrices[i] = work->mMatrices[i];
    }
    if (hair->mBody == NULL) {
        for (i = 0; i < parts; i++) {
            TargetSetMatrix(&hair->mTargets[i], &work->mMatrices[hair->mParentOf[i]], gCurrentMap);
        }
    }
    object->mMatrix = work->mMatrices[0];
    for (i = 1; i < parts; i++) {
        none.x = 0.0f;
        none.y = 0.0f;
        none.z = 0.0f;
        none.w = 1.0f;
        MatrixApply(&work->mMatrices[i], &none, &work->mMatrices[i].mRow[3]);
    }
    for (i = 0; i < parts; i++) {
        object->mParts[i].mMatrix = work->mMatrices[i];
    }
    ScratchGiveBack();
    if (hair->mBody != NULL) {
        ScratchGiveBack();
    }
    ScratchGiveBack();
}

/* 0x4001: 0 stops it, anything else lets it go on; from the beginning if it was stopped. */
static s32 HairMessage(Hair* self, s32 message, s32 value) {
    switch (message) {
    case 0x4001:
        if (self->mHair.mRuns == 0 && value != 0) {
            self->mHair.mRuns = 2;
        } else {
            self->mHair.mRuns = value;
        }
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

#define SET_MOVES(hair, number)                             \
    (hair)->mMass = kSettings[number].mMass;                \
    (hair)->mInverseMass = 1.0f / (hair)->mMass;            \
    (hair)->x188_ = kSettings[number].x00_;                 \
    (hair)->x190_ = -kSettings[number].x08_;                \
    (hair)->x19c_ = kSettings[number].x0c_;                 \
    (hair)->x194_ = -kSettings[number].x10_;                \
    (hair)->mDistance = kSettings[number].mDistance;        \
    (hair)->mAlong = kSettings[number].mAlong;              \
    (hair)->mAlongY = kSettings[number].mAlongY

static void HairBegin(Hair* self);

static void HairUpdate(Hair* self) {
    s32 runs = self->mHair.mRuns;
    s32 grounds = gShownGrounds;
    HairPart* hair = &self->mHair;
    s32 beginsAnew = 0;
    s32 isStill;
    Message* message;
    s32 count;

    if (runs == 2) {
        beginsAnew = 1;
        hair->mRuns = 1;
        runs = 0;
    }
    if (lbl_805732E0 & 1 && !self->mIsWaiting) {
        self->mIsWaiting = 1;
        ActorSetUpdate(self, (ActorFunc)HairBegin);
    }
    count = MessagesFor(self->mName, &message);
    if (self->mHair.mBody != NULL) {
        self->mHair.mObject->mColor.a = self->mHair.mBody->mObject->mColor.a;
    }
    isStill = !runs;
    for (; count > 0; count--) {
        s32 what = message->mWords[0];
        s32 value = message->mWords[1];

        switch (what) {
        case 0:
            switch (value) {
            case 0:
            case 1:
                hair->mIsShown = value;
                break;
            case -1:
                hair->mIsShown ^= 1;
                break;
            }
            break;
        case 1:
            SET_MOVES(hair, value);
            self->mSetting = value;
            break;
        case 2:
            hair->x1d8_ = value;
            break;
        case 3:
            switch (value) {
            case 0:
            case 1:
                hair->mRuns = value;
                break;
            case -1:
                hair->mRuns ^= 1;
                break;
            case -2:
                beginsAnew = 1;
                break;
            }
            beginsAnew |= isStill && hair->mRuns;
            break;
        case 4: {                                       /* gravity turned around: percent, frames, frames until it is gone */
            s32 frames = message->mWords[2];
            s32 fade = message->mWords[3];

            switch (frames) {
            case 0:
                hair->mPushFrames = frames;
                if (fade > 0) {
                    hair->mFadeFrames = fade;
                }
                break;
            default:
                if (value > 0) {
                    hair->mPush = 0.01f * value;
                } else {
                    hair->mPush = 10.0f;
                }
                if (frames < 0) {
                    hair->mPushFrames = -1;
                } else {
                    hair->mPushFrames = frames;
                }
                if (fade < 0) {
                    hair->mFadeFrames = 0;
                } else {
                    hair->mFadeFrames = fade;
                }
                break;
            }
            break;
        }
        case 5: {
            Vec4 at;

            at.x = value;
            at.y = message->mWords[2];
            at.z = message->mWords[3];
            at.w = 1.0f;
            hair->mMatrix.mRow[3] = at;
            break;
        }
        case 6:
            hair->mMatrix.mRow[3].x += value;
            hair->mMatrix.mRow[3].y += message->mWords[2];
            hair->mMatrix.mRow[3].z += message->mWords[3];
            break;
        case 7: {
            Vec4 at;
            Angles turn;

            turn.x = value;
            turn.y = message->mWords[2];
            turn.z = message->mWords[3];
            at = hair->mMatrix.mRow[3];
            TransformSet(&kIdentity);
            TransformTurnYXZ(&turn);
            TransformGet2(&hair->mMatrix);
            hair->mMatrix.mRow[3] = at;
            break;
        }
        case 8: {
            Vec4 at;
            Angles turn;

            turn.x = value;
            turn.y = message->mWords[2];
            turn.z = message->mWords[3];
            at = hair->mMatrix.mRow[3];
            TransformSet(&hair->mMatrix);
            TransformTurnYXZ(&turn);
            TransformGet2(&hair->mMatrix);
            hair->mMatrix.mRow[3] = at;
            break;
        }
        case 9: {
            Message answer;
            s32 words[2];

            answer.mTo = value;
            answer.mWords = words;
            answer.mWordCount = 2;
            words[0] = self->mName;
            words[1] = self->mSetting;
            MessageSend(&answer);
            break;
        }
        }
        message++;
    }

    if (hair->mBody != NULL) {
        if (hair->mBody->mShadow == NULL) {
            hair->mObject->mTextures = hair->mBody->mObject->mTextures;
        } else {
            hair->mObject->mTextures = hair->mBody->mShadow->mTextures;
        }
        if (hair->mIsAlone) {
            if (hair->mIsShown) {
                hair->mObject->mFlags &= ~hair->mHideFlags;
            } else {
                hair->mObject->mFlags |= hair->mHideFlags;
            }
        } else {
            s32 part = hair->mParts[hair->mRootCount - 1];
            Object* body = hair->mBody->mObject;
            u32 hide = hair->mHideFlags;
            s32 hidden = hide & (body->mFlags & 0xF000);
            s32 i = hair->mRootCount - 1;

            while (part < 0 && i > 0) {
                part = hair->mParts[--i];
            }
            hidden &= (body->mFlags | (body->mParts[part].mFlags & ~body->mFlags)) & 0xF000;
            if (hair->mIsShown) {
                s32 keep = ~hide;

                hair->mObject->mFlags = hair->mObject->mFlags & keep | hidden;
            } else {
                hair->mObject->mFlags |= hide;
            }
            RefractionCopy(hair->mBody->mObject, hair->mObject);
        }
        hair->mLighting.mPlaces = hair->mBody->mObject->mLight->mPlaces;
        hair->mLighting.mColorRows = hair->mBody->mObject->mLight->mColorRows;
        hair->mObject->mLights = hair->mBody->mObject->mLights;
    } else {
        if (hair->mIsShown) {
            hair->mObject->mFlags &= ~0x3000;
        } else {
            hair->mObject->mFlags |= 0x3000;
        }
        LightsAt(&hair->mObject->mMatrix.mRow[3], &hair->mLighting, &hair->mObject->mLights);
    }
    if (GameStatus(0x10000000) && lbl_805732E4 & 1) {
        fn_7F305A40(hair);
    } else if (beginsAnew) {
        fn_7F305A40(hair);
    }
    if (hair->mRuns) {
        HairMove(hair, grounds);
    }
    if (hair->mPushFrames > 0) {
        hair->mPushFrames--;
    } else if (hair->mFadeFrames > 0) {
        hair->mPush -= hair->mPush / hair->mFadeFrames;
        hair->mFadeFrames--;
    }
}

static void HairBegin(Hair* self) {
    HairStart(&self->mHair);
    fn_7F305A40(&self->mHair);
    if (!(lbl_805732E0 & 1)) {
        ActorSetUpdate(self, (ActorFunc)HairUpdate);
        self->mIsWaiting = 0;
    } else {
        HairUpdate(self);
    }
}

static void HairEnd(Hair* self) {
    HairFree(&self->mHair);
}

#define SET_USUAL(hair)                                     \
    (hair).mMass = 0.001f;                                  \
    (hair).mInverseMass = 1.0f / (hair).mMass;              \
    (hair).x188_ = 0.001f;                                  \
    (hair).x190_ = -0.0001f;                                \
    (hair).x194_ = -1.0f;                                   \
    (hair).mDistance = 100;                                 \
    (hair).x19c_ = 0.1f;                                    \
    (hair).mSize = 1.2f;                                    \
    (hair).mAlong = 0.0f;                                   \
    (hair).mAlongY = 0.0f;                                  \
    (hair).mPushCount = 0;                                  \
    (hair).mIsAlone = 0;                                    \
    (hair).x1d8_ = 0;                                       \
    (hair).mIsShown = 1;                                    \
    (hair).mRuns = 1;                                       \
    (hair).mPush = 0.0f;                                    \
    (hair).mPushFrames = 0;                                 \
    (hair).mFadeFrames = 0;                                 \
    (hair).mParents[0] = NULL

static void HairRead(Hair* self) {
    HairPart* hair = &self->mHair;
    Vec4 at;
    s32 place[3];
    s32 angles[3];
    Angles turn;
    s32 i;

    SET_USUAL(*hair);
    hair->mMatrix = kIdentity;
    VEC4_CLEAR(at);
    turn = gNoAngles;
    hair->mBody = NULL;
    hair->mParts[0] = 0;
    hair->mRootCount = 1;
    hair->mModel = NULL;
    if (ScriptFind('d') != NULL) {
        s32 setting = ScriptNextNumber();

        SET_MOVES(hair, setting);
        self->mSetting = setting;
    }
    if (ScriptFind('x') != NULL) {
        ScriptInts(ScriptMore(), place);
        IntsToVec4(place, &at);         /* reads one number too many */
    }
    at.w = 1.0f;
    if (ScriptFind('y') != NULL) {
        Control* control = ControlFind(ScriptNextNumber());

        if (control != NULL) {
            hair->mBody = control->mBody;
            if (hair->mBody == NULL) {
                hair->mBody = (Body*)((u8*)control + 0x190);        /* guess: the body of one of the owners of controls */
            }
        }
    }
    if (ScriptFind('z') != NULL) {
        char* more;

        i = 0;
        while ((more = ScriptMore()) != NULL) {
            hair->mParts[i++] = ScriptValue(more);
        }
        hair->mRootCount = i;
    }
    if (hair->mBody != NULL) {
        i = hair->mRootCount;
        while (i > 0) {
            i--;
            if (hair->mParts[i] == -1) {
                hair->mParents[i] = NULL;
            } else {
                hair->mParents[i] = &hair->mBody->mObject->mParts[hair->mParts[i]].mMatrix;
            }
        }
        hair->mLighting.mPlaces = hair->mBody->mObject->mLight->mPlaces;
        hair->mLighting.mColorRows = hair->mBody->mObject->mLight->mColorRows;
    } else {
        LightsAt(&at, &hair->mLighting, NULL);
    }
    hair->mObject->mLight = &hair->mLighting;
    ObjectSetLighting(hair->mObject, &hair->mLighting);
    if (ScriptFind('b') != NULL) {
        hair->mModel = ResourceGet(ResourceId(ScriptNextNumber(), 'k'));
    }
    if (ScriptFind('m') != NULL) {
        s32 number = ScriptNextNumber();
        f32 mass = 0.001f * number;

        hair->mMass = mass;
        hair->mInverseMass = 1.0f / mass;
    }
    if (ScriptFind('p') != NULL) {
        s32 number = ScriptNextNumber();

        hair->x188_ = 0.000001f * number;
    }
    if (ScriptFind('k') != NULL) {
        s32 number = ScriptNextNumber();

        hair->x190_ = -(0.000001f * number);
    }
    if (ScriptFind('a') != NULL) {
        s32 number = ScriptNextNumber();

        hair->x19c_ = 0.01f * number;
    }
    if (ScriptFind('e') != NULL) {
        s32 number = ScriptNextNumber();
        f32 value = 0.001f * number + 1.0f;

        hair->x194_ = -value;
    }
    if (ScriptFind('l') != NULL) {
        hair->mDistance = ScriptNextNumber();
    }
    if (ScriptFind('o') != NULL) {
        s32 number = ScriptNextNumber();

        hair->mSize = 0.01f * number;
    }
    if (ScriptFind('w') != NULL) {
        s32 number = ScriptNextNumber();

        hair->mAlong = 0.01f * number;
    }
    if (ScriptFind('j') != NULL) {
        s32 number = ScriptNextNumber();

        hair->mAlongY = 0.01f * number;
    }
    if (ScriptFind('f') != NULL) {
        hair->mPushCount = ScriptNextNumber() != 0 ? -1 : 0;
    }
    if (ScriptFind('c') != NULL) {
        s32 count = ScriptNextNumber();

        for (i = 0; i < count; i++) {
            hair->mPushParts[i] = ScriptNextNumber();
        }
        if (hair->mBody != NULL && hair->mPushCount != 0) {
            hair->mPushCount = count;
        }
    }
    if (ScriptFind('v') != NULL) {
        hair->mIsAlone = 1;
    }
    if (ScriptFind('q') != NULL) {
        hair->x1d8_ = ScriptNextNumber();
    }
    if (ScriptFind('r') != NULL) {
        ScriptInts(ScriptMore(), angles);
        turn.x = angles[0];
        turn.y = angles[1];
        turn.z = angles[2];
    }
    TransformSet(&kIdentity);
    TransformTurnYXZ(&turn);
    TransformGet2(&hair->mMatrix);
    hair->mMatrix.mRow[3] = at;
    if (ScriptFind('i') != NULL) {
        if (ScriptNextNumber() != 0) {
            hair->mObject->mFlags &= ~kObjectWarm;
        }
    }
}

static s32 HairInitFromScript(Hair* self) {
    s32 model;

    if (!ScriptModelName(&model)) {
        return 0;
    }
    if (!HairMakeObject(&self->mHair, model, 1)) {
        return 0;
    }
    HairRead(self);
    return 1;
}

void* HairScript(s32 name) {
    Hair* self = ActorNew(8, 0x2000, sizeof(Hair), 0);

    if (self != NULL) {
        self->mName = name;
        self->mSetting = -1;
        ActorSetFuncs(self, (ActorFunc)HairBegin, (ActorFunc)HairEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorEndOn(self, name);
        ActorSetMessage(self, (ActorMessageFunc)HairMessage);
        self->mIsWaiting = 0;
        if (!HairInitFromScript(self)) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* On one part of the body. */
static void HairSetPart(Hair* self, s32 setting, Body* body, s32 part, Vec4* place, Angles* angles, s32 pushCount,
                        const u8* pushParts, s32 isAlone, s32 x1d8, s32 pushModel, f32 size) {
    HairPart* hair = &self->mHair;
    Vec4 at;
    Angles turn;
    s32 i;

    SET_USUAL(*hair);
    hair->mMatrix = kIdentity;
    VEC4_CLEAR(at);
    turn = gNoAngles;
    hair->mBody = NULL;
    hair->mParts[0] = 0;
    hair->mRootCount = 1;
    hair->mModel = NULL;
    SET_MOVES(hair, setting);
    self->mSetting = setting;
    if (place != NULL) {
        at = *place;
    }
    at.w = 1.0f;
    hair->mBody = body;
    hair->mParts[0] = part;
    if (hair->mBody != NULL) {
        hair->mParents[0] = &hair->mBody->mObject->mParts[hair->mParts[0]].mMatrix;
        hair->mLighting.mPlaces = hair->mBody->mObject->mLight->mPlaces;
        hair->mLighting.mColorRows = hair->mBody->mObject->mLight->mColorRows;
    } else {
        LightsAt(&at, &hair->mLighting, NULL);
    }
    hair->mObject->mLight = &hair->mLighting;
    ObjectSetLighting(hair->mObject, &hair->mLighting);
    hair->mSize = size;
    hair->mPushCount = pushCount;
    if (pushCount > 0 && pushParts != NULL) {
        for (i = 0; i < pushCount; i++) {
            hair->mPushParts[i] = pushParts[i];
        }
        if (hair->mBody != NULL && hair->mPushCount != 0) {
            hair->mPushCount = pushCount;
        }
    }
    if (pushModel != 0) {
        hair->mModel = ResourceGet(ResourceId(pushModel, 'k'));
    }
    hair->mIsAlone = isAlone;
    hair->x1d8_ = x1d8;
    if (angles != NULL) {
        turn = *angles;
    }
    TransformSet(&kIdentity);
    TransformTurnYXZ(&turn);
    TransformGet2(&hair->mMatrix);
    hair->mMatrix.mRow[3] = at;
}

static s32 HairInitPart(Hair* self, s32 model, s32 setting, Body* body, s32 part, Vec4* at, Angles* turn, s32 pushCount,
                        const u8* pushParts, s32 isAlone, s32 x1d8, s32 pushModel, f32 size) {
    if (!HairMakeObject(&self->mHair, model, 0)) {
        return 0;
    }
    HairSetPart(self, setting, body, part, at, turn, pushCount, pushParts, isAlone, x1d8, pushModel, size);
    self->mIsWaiting = 0;
    return 1;
}

void* fn_7F2FD26C(s32 name, s32 model, s32 setting, Body* body, s32 part, const Vec4* at, const Angles* turn, s32 pushCount, s32 isAlone,
                  s32 x1d8, s32 pushModel, f32 size) {
    Hair* self = ActorNew(8, 0x2000, sizeof(Hair), 0);

    if (self != NULL) {
        self->mName = name;
        self->mSetting = -1;
        ActorSetFuncs(self, (ActorFunc)HairBegin, (ActorFunc)HairEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorEndOn(self, name);
        ActorSetMessage(self, (ActorMessageFunc)HairMessage);
        self->mIsWaiting = 0;
        if (!HairInitPart(self, model, setting, body, part >= 0 ? part : 0, (Vec4*)at, (Angles*)turn, pushCount, kUsualPushParts,
                          isAlone, x1d8, pushModel, size)) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* On several parts. */
static void HairSetParts(Hair* self, s32 setting, Body* body, const u8* parts, s32 partCount, Vec4* place, Angles* angles,
                         s32 pushCount, const u8* pushParts, s32 isAlone, s32 x1d8, s32 pushModel, f32 size) {
    HairPart* hair = &self->mHair;
    Vec4 at;
    Angles turn;
    s32 i;

    SET_USUAL(*hair);
    hair->mMatrix = kIdentity;
    VEC4_CLEAR(at);
    turn = gNoAngles;
    hair->mBody = NULL;
    hair->mParts[0] = 0;
    hair->mRootCount = 1;
    hair->mModel = NULL;
    SET_MOVES(hair, setting);
    self->mSetting = setting;
    if (place != NULL) {
        at = *place;
    }
    at.w = 1.0f;
    hair->mBody = body;
    hair->mRootCount = partCount;
    for (i = 0; i < hair->mRootCount; i++) {
        if (parts[i] == 0xFF) {
            hair->mParts[i] = -1;
        } else {
            hair->mParts[i] = parts[i];
        }
    }
    if (hair->mBody != NULL) {
        i = hair->mRootCount;
        while (i > 0) {
            i--;
            if (hair->mParts[i] == -1) {
                hair->mParents[i] = NULL;
            } else {
                hair->mParents[i] = &hair->mBody->mObject->mParts[hair->mParts[i]].mMatrix;
            }
        }
        hair->mLighting.mPlaces = hair->mBody->mObject->mLight->mPlaces;
        hair->mLighting.mColorRows = hair->mBody->mObject->mLight->mColorRows;
    } else {
        LightsAt(&at, &hair->mLighting, NULL);
    }
    hair->mObject->mLight = &hair->mLighting;
    ObjectSetLighting(hair->mObject, &hair->mLighting);
    hair->mSize = size;
    hair->mPushCount = pushCount;
    if (pushCount > 0 && pushParts != NULL) {
        for (i = 0; i < pushCount; i++) {
            hair->mPushParts[i] = pushParts[i];
        }
        if (hair->mBody != NULL && hair->mPushCount != 0) {
            hair->mPushCount = pushCount;
        }
    }
    if (pushModel != 0) {
        hair->mModel = ResourceGet(ResourceId(pushModel, 'k'));
    }
    hair->mIsAlone = isAlone;
    hair->x1d8_ = x1d8;
    if (angles != NULL) {
        turn = *angles;
    }
    TransformSet(&kIdentity);
    TransformTurnYXZ(&turn);
    TransformGet2(&hair->mMatrix);
    hair->mMatrix.mRow[3] = at;
}

static s32 HairInitParts(Hair* self, s32 model, s32 setting, Body* body, const u8* parts, s32 partCount, Vec4* at, Angles* turn,
                         s32 pushCount, const u8* pushParts, s32 isAlone, s32 x1d8, s32 pushModel, f32 size) {
    if (!HairMakeObject(&self->mHair, model, 0)) {
        return 0;
    }
    if (model == 0x2916F0) {
        ObjectAddFlags(self->mHair.mObject, 0x10400000, 0);
    } else if (body->mObject->mFlags & 0x1000) {
        ObjectAddFlags(self->mHair.mObject, 0, 0x1000);
    }
    HairSetParts(self, setting, body, parts, partCount, at, turn, pushCount, pushParts, isAlone, x1d8, pushModel, size);
    self->mIsWaiting = 0;
    return 1;
}

static s32 HairInit(Hair* self, s32 name, s32 model, s32 kind, Body* body, Vec4* at, Angles* turn, s32 isAlone, s32 x1d8,
                    s32 pushModel, f32 size) {
    const u8* pushParts;
    s32 pushCount;
    s32 setting;
    const u8* parts;
    s32 partCount;

    self->mName = name;
    self->mSetting = -1;
    ActorSetFuncs(self, (ActorFunc)HairBegin, (ActorFunc)HairEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    ActorEndOn(self, name);
    ActorSetMessage(self, (ActorMessageFunc)HairMessage);
    pushCount = kPushCounts[kind];
    setting = kKindSettings[kind];
    parts = kRootParts[kind];
    partCount = kRootCounts[kind];
    pushParts = kPushParts[kind];
    if (pushCount == 0xFF) {
        pushCount = -1;
    }
    self->mIsWaiting = 0;
    if (!HairInitParts(self, model, setting, body, parts, partCount, at, turn, pushCount, pushParts, isAlone, x1d8, pushModel, size)) {
        ActorEnd(self);
        return 0;
    }
    return 1;
}

void* HairNew(s32 name, s32 model, s32 kind, Body* body, const Vec4* offset, const Angles* angles, s32 isAlone, s32 x1d8, s32 collision,
              f32 size) {
    Hair* self = ActorNew(8, 0x2000, sizeof(Hair), 0);

    if (self != NULL) {
        self->mIsWaiting = 0;
        if (!HairInit(self, name, model, kind, body, (Vec4*)offset, (Angles*)angles, isAlone, x1d8, collision, size)) {
            return NULL;
        }
    }
    return self;
}

void* fn_7F2FDAF0(s32 name, s32 model, s32 kind, Body* body, const Vec4* offset, const Angles* angles, s32 isAlone, s32 x1d8,
                  s32 collision, s32 order, f32 size) {
    Hair* self = ActorNew(8, 0x2000, sizeof(Hair), order);

    if (self != NULL) {
        self->mIsWaiting = 0;
        if (!HairInit(self, name, model, kind, body, (Vec4*)offset, (Angles*)angles, isAlone, x1d8, collision, size)) {
            return NULL;
        }
    }
    return self;
}
