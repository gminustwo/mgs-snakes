#include "Game/BoneChain.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ScratchStack.h"
#include "Engine/VectorWork.h"
#include "Game/PartPush.h"
#include "Game/SmokePlume.h"
#include "Game/Walls.h"
#include "Game/WindPlaces.h"
#include "Sdk/MTX.h"

/* A bone may be pulled out to 1.2 of its length and pressed together to 0.8. Near these ends it loses its speed. */
#define kLongest 1.2f
#define kShortest 0.8f
#define kNear 0.05f
#define kBack 0.02f                                 /* so far within them it is put when it was outside */
#define SQUARE(x) ((x) * (x))
#define kTiny 0.00001f                              /* stands for a length of 0 */

typedef struct ChainWork {
    Matrix mRoot;                                   /* 0x00  where it begins */
    Vec4 mAt;                                       /* 0x40 */
    Vec4 mTurn;                                     /* 0x50 */
    Vec4 x60_;                                      /* 0x60  a copy of mRootTurn, not used */
    Vec4 x70_;
    Vec4 mRootTurn;                                 /* 0x80 */
    Matrix* mInverses;                              /* 0x90  the body's parts the other way round */
    Vec4* mForces;                                  /* 0x94  for each bone; one block for these four */
    Vec4* mAlong;                                   /* 0x98  their part along the next bone, which hands it on, */
    Vec4* mAcross;                                  /* 0x9C  and the rest */
    Vec4* mPlaces;                                  /* 0xA0  the new points */
} ChainWork;
CHECK_SIZEOF(ChainWork, 0xA4);

s32 BoneChainMake(Object* object, BoneChain* chain) {
    s32 count = object->mModel->mSkeleton;

    chain->mPoints = NULL;
    chain->mSpeeds = NULL;
    if ((chain->mPoints = GV_AllocMemory(count * (3 * sizeof(Vec4)))) == NULL) {
        return 0;
    }
    chain->mSpeeds = chain->mPoints + count;
    chain->mForces = chain->mSpeeds + count;
    MemClear(chain->mSpeeds, count * sizeof(Vec4));
    return 1;
}

void BoneChainFree(Object* object, BoneChain* chain) {
    if (chain->mPoints != NULL) {
        GV_FreeMemory(chain->mPoints);
    }
}

void BoneChainMove(Object* object, u32 grounds, BoneChain* chain, Vec4* push) {
    s32 count = object->mModel->mSkeleton;
    ModelPart* parts = object->mModel->mLevel->mParts;
    ChainWork* work;
    s32 i;
    f32 keep, cosine, height, length, dot, part, ratio, turnLength;

    ScratchReset();
    work = ScratchTake(sizeof(ChainWork));
    if (chain->mBody != NULL) {
        work->mInverses = ScratchTake(chain->mBody->mObject->mPartCount * sizeof(Matrix));
    }
    work->mForces = ScratchTake(count * (4 * sizeof(Vec4)));
    work->mAlong = work->mForces + count;
    work->mAcross = work->mAlong + count;
    work->mPlaces = work->mAcross + count;
    if (chain->mParent != NULL) {
        gVuMatrix = *chain->mParent;
        gVuMatrix2 = chain->mMatrix;
        PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
        work->mRoot = gVuMatrix3;
    } else {
        work->mRoot = chain->mMatrix;
    }
    fn_7F11365C(&work->mRootTurn, &work->mRoot);
    if (chain->x78_ && chain->mBody != NULL) {
        Object* other = chain->mBody->mObject;
        s32 k;
        s32 others = other->mPartCount;

        for (k = 0; k < others; k++) {
            MatrixInvertTo(&work->mInverses[k], &other->mParts[k].mMatrix);
        }
    }
    if (chain->mBody != NULL) {
        if (chain->x80_) {
            gVuVec = object->mParts[1].x120_;
            gVuMatrix = work->mRoot;
            MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
            gVuVec2 = chain->mRoot;
            chain->mRoot = gVuVec;
            PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
        } else {
            gVuVec = work->mRoot.mRow[3];
            gVuVec2 = chain->mRoot;
            PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
            chain->mRoot = work->mRoot.mRow[3];
        }
        gVuVec2 = chain->mPoints[0];
        gVuVec.x *= chain->x98_;
        gVuVec.y *= chain->x9c_;
        gVuVec.z *= chain->x98_;
        gVuVec3.w = 1.0f;
        for (i = 0; i < count; i++) {
            PSVECAdd(&gVuVec, &gVuVec2, &gVuVec3);
            chain->mPoints[i] = gVuVec3;
            chain->mPoints[i] = gVuVec3;
            gVuVec2 = chain->mPoints[i + 1];        /* one too many at the end; nobody uses it */
        }
    }
    /* what pulls at each point */
    for (i = 1; i < count; i++) {
        static const Vec4 gravity = {0.0f, kGravity, 0.0f, 0.0f};
        Vec4 ownWind;
        Vec4* wind = &ownWind;

        if (!WindAt(&chain->mPoints[i], wind)) {
            wind = &lbl_7F47ED28;
        }
        gVuVec2.x = gVuVec2.y = gVuVec2.z = gVuVec2.w = 0.0f;
        gVuMatrix = work->mRoot;
        gVuVec2 = chain->mForces[i];
        gVuVec = gravity;
        MatrixApply(&gVuMatrix, &gVuVec2, &gVuVec2);
        PSVECScale(&gVuVec, &gVuVec, chain->mMass);
        gVuVec3 = *wind;
        PSVECAdd(&gVuVec2, &gVuVec, &gVuVec2);
        PSVECScale(&gVuVec3, &gVuVec3, chain->x5c_);
        gVuVec = chain->mSpeeds[i];
        PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
        PSVECScale(&gVuVec, &gVuVec, chain->x68_);
        PSVECAdd(&gVuVec2, &gVuVec, &gVuVec2);
        gVuVec3 = chain->mPoints[0];
        gVuVec = chain->mPoints[count - 1];
        PSVECSubtract(&gVuVec3, &gVuVec, &gVuVec3);
        length = sqrt(PSVECSquareMag(&gVuVec3));
        gVuVec3 = chain->mPoints[0];
        gVuVec = chain->mPoints[i];
        PSVECSubtract(&gVuVec3, &gVuVec, &gVuVec3);
        part = sqrt(PSVECSquareMag(&gVuVec3));
        gVuVec3 = *push;                            /* the more the farther down it is */
        PSVECScale(&gVuVec3, &gVuVec3, part / length);
        PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
        work->mForces[i] = gVuVec2;
        if (chain->x78_) {
            if (chain->mBody != NULL) {
                if (chain->mModel != NULL) {
                    if (!PartsPushOfModel(&work->mAt, &chain->mPoints[i], chain->mModel, chain->mBody->mObject, chain->mSize,
                                          work->mInverses)) {
                        goto ground;
                    }
                } else if (!PartsPush(&work->mAt, &chain->mPoints[i], chain->mBody->mObject, chain->mSize, work->mInverses)) {
                    goto ground;
                }
                gVuVec = work->mAt;
                gVuVec2 = chain->mPoints[i];
                chain->mPoints[i] = gVuVec;
                PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
                gVuVec3 = chain->mSpeeds[i];
                length = DivideByRoot(PSVECSquareMag(&gVuVec), 1.0f);
                PSVECScale(&gVuVec, &gVuVec, length);
                part = PSVECDotProduct(&gVuVec, &gVuVec3);
                gVuVec2 = work->mForces[i];
                PSVECScale(&gVuVec, &gVuVec, chain->x6c_ * (part * chain->mMass));
                PSVECAdd(&gVuVec2, &gVuVec, &gVuVec2);
                work->mForces[i] = gVuVec2;
            ground:
                if (fn_7F106A30(grounds, &chain->mPoints[i], 3, 0)) {
                    height = fn_7F106FDC();
                    height = chain->x70_ + height;
                    if (chain->mPoints[i].y < height && chain->mPoints[i].y > height - 2000.0f) {
                        static const Vec4 up = {0.0f, 1.0f, 0.0f, 0.0f};

                        gVuVec2 = work->mForces[i];
                        chain->mPoints[i].y = height;
                        gVuVec = up;
                        PSVECScale(&gVuVec, &gVuVec3, chain->x6c_ * (chain->mMass * chain->mSpeeds[i].y));
                        PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
                        work->mForces[i] = gVuVec2;
                    }
                }
            } else {
                if (fn_7F1081A8(grounds, &chain->mPoints[i], chain->x70_, 15, 0, chain->x70_)) {
                    fn_7F108740(&work->mAt);
                    gVuVec2 = work->mForces[i];
                    gVuVec = work->mAt;
                    gVuVec3 = chain->mPoints[i];
                    length = PSVECSquareMag(&gVuVec);
                    PSVECAdd(&gVuVec3, &gVuVec, &gVuVec3);
                    chain->mPoints[i] = gVuVec3;
                    gVuVec3 = chain->mSpeeds[i];
                    part = PSVECDotProduct(&gVuVec, &gVuVec3);
                    if (length == 0.0f) {
                        length = kTiny;
                    }
                    PSVECScale(&gVuVec, &gVuVec3, chain->x6c_ * (chain->mMass * (part / length)));
                    PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
                    work->mForces[i] = gVuVec2;
                }
                fn_7F106A30(grounds, &chain->mPoints[i], 3, 0);
                height = fn_7F106FDC();
                height = chain->x70_ + height;
                if (chain->mPoints[i].y < height) {
                    static const Vec4 up = {0.0f, 1.0f, 0.0f, 0.0f};

                    gVuVec2 = work->mForces[i];
                    chain->mPoints[i].y = height;
                    gVuVec = up;
                    PSVECScale(&gVuVec, &gVuVec3, chain->x6c_ * (chain->mMass * chain->mSpeeds[i].y));
                    PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
                    work->mForces[i] = gVuVec2;
                }
            }
        }
    }
    /* from the last bone up: each force's part along the bone goes on to the one above */
    i = count - 1;
    gVuVec = chain->mPoints[i];
    gVuVec2 = chain->mPoints[i - 1];
    work->mPlaces[0] = work->mRoot.mRow[3];
    chain->mPoints[0] = work->mRoot.mRow[3];
    PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
    gVuVec3 = work->mForces[i];
    length = PSVECSquareMag(&gVuVec);
    part = PSVECDotProduct(&gVuVec, &gVuVec3);
    if (length == 0.0f) {
        length = kTiny;
    }
    PSVECScale(&gVuVec, &gVuVec, part / length);
    PSVECSubtract(&gVuVec3, &gVuVec, &gVuVec3);
    for (i--; i > 0; i--) {
        work->mAlong[i] = gVuVec;
        work->mAcross[i + 1] = gVuVec3;
        gVuVec3 = work->mForces[i];
        PSVECAdd(&gVuVec3, &gVuVec, &gVuVec3);
        gVuVec = gVuVec2;
        gVuVec2 = chain->mPoints[i - 1];
        PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
        length = PSVECSquareMag(&gVuVec);
        part = PSVECDotProduct(&gVuVec, &gVuVec3);
        if (length == 0.0f) {
            length = kTiny;
        }
        PSVECScale(&gVuVec, &gVuVec, part / length);
        PSVECSubtract(&gVuVec3, &gVuVec, &gVuVec3);
    }
    work->mAlong[0] = gVuVec;
    work->mAcross[1] = gVuVec3;
    /* the points move */
    for (i = count - 1; i > 0; i--) {
        gVuVec3 = work->mAcross[i];
        gVuVec2 = chain->mSpeeds[i];
        PSVECScale(&gVuVec3, &gVuVec3, chain->mInverseMass);
        gVuVec = chain->mPoints[i];
        PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
        PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
        work->mPlaces[i] = gVuVec;
    }
    work->mPlaces[0] = work->mRoot.mRow[3];
    chain->mPoints[0] = work->mRoot.mRow[3];
    if (chain->x80_) {
        ModelPart* second = object->mModel->mLevel->mParts;
        Vec4 way;

        way.x = second[1].x20_.x;
        way.y = second[1].x20_.y;
        way.z = second[1].x20_.z;
        way.w = 1.0f;
        gVuVec = way;
        gVuMatrix = work->mRoot;
        MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
        work->mPlaces[1] = gVuVec;
        chain->mPoints[1] = gVuVec;
    }
    work->x60_ = work->mRootTurn;
    /* the bones turn to the next one's point, which is kept about a bone's length away */
    for (i = 0; i < count - 1; i++) {
        work->mAt.x = parts[i + 1].x20_.x;
        work->mAt.y = parts[i + 1].x20_.y;
        work->mAt.z = parts[i + 1].x20_.z;
        work->mAt.w = 0.0f;
        gVuVec = work->mPlaces[i + 1];
        gVuVec2 = work->mPlaces[i];
        gVuVec3 = work->mAt;
        gVuMatrix = work->mRoot;
        PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
        MatrixApply(&gVuMatrix, &gVuVec3, &gVuVec3);
        length = PSVECSquareMag(&gVuVec);
        turnLength = PSVECSquareMag(&gVuVec3);
        part = length * turnLength;
        dot = PSVECDotProduct(&gVuVec, &gVuVec3);
        work->mAt = gVuVec;
        PSVECCrossProduct((Vec*)&gVuVec3, (Vec*)&gVuVec, (Vec*)&gVuVec3);
        cosine = DivideByRoot(part, dot);
        part = PSVECSquareMag(&gVuVec3);
        if (part == 0.0f) {
            part = kTiny;
        }
        PSVECScale(&gVuVec3, &gVuVec3, SqrtAbs(0.5f * (1.0f - cosine) / part));
        part = SqrtAbs(0.5f * (1.0f + cosine));
        if (turnLength == 0.0f) {
            turnLength = kTiny;
        }
        ratio = length / turnLength;
        work->mTurn = gVuVec3;
        work->mTurn.w = part;
        fn_7F113AB0(&work->mTurn, &work->mTurn, &work->mRootTurn);
        fn_7F113430(&object->mParts[i].mMatrix, &work->mTurn);
        object->mParts[i].mMatrix.mRow[3] = work->mPlaces[i];
        gVuVec2 = work->mAt;
        gVuVec = work->mPlaces[i];
        if (ratio > SQUARE(kLongest)) {
            PSVECScale(&gVuVec2, &gVuVec2, DivideByRoot(ratio, kLongest - kBack));
            PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
            work->mPlaces[i + 1] = gVuVec;
            keep = kBack / kNear;
        } else if (ratio < SQUARE(kShortest)) {
            PSVECScale(&gVuVec2, &gVuVec2, DivideByRoot(ratio, kShortest + kBack));
            PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
            work->mPlaces[i + 1] = gVuVec;
            keep = kBack / kNear;
        } else if (ratio > SQUARE(kLongest - kNear)) {
            keep = (kLongest - SqrtAbs(ratio)) / kNear;
        } else if (ratio < SQUARE(kShortest + kNear)) {
            keep = (SqrtAbs(ratio) - kShortest) / kNear;
        } else {
            keep = 1.0f;
        }
        gVuVec = work->mPlaces[i + 1];
        gVuVec2 = chain->mPoints[i + 1];
        PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec2);
        gVuVec.w = 1.0f;
        PSVECScale(&gVuVec2, &gVuVec2, keep);
        chain->mPoints[i + 1] = gVuVec;
        chain->mSpeeds[i + 1] = gVuVec2;
    }
    object->mMatrix = object->mParts[0].mMatrix;
    object->mParts[count - 1].mMatrix = object->mParts[count - 2].mMatrix;
    *(Vec4*)&object->mParts[count - 1].mMatrix.mRow[3] = work->mPlaces[count - 1];
    ScratchGiveBack();
    if (chain->mBody != NULL) {
        ScratchGiveBack();
    }
    ScratchGiveBack();
}
