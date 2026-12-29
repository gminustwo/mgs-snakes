#include "Game/MeshLag.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"

static MeshLag* NewMeshLag(ObjectPart* part, MorphShape* shape, s32 flags, s32 delay, Model* model, Object* object);
static void MeshLagFree(MeshLag* lag);
static void MeshLagUpdate(MeshLag* lag, MeshLag* parent, s32 isOn);
static void MeshLagUpdateOn(MeshLag* lag, Matrix* parent, s32 isOn);

MeshLags* NewMeshLags(Object* object, LagFile* file, s32 first, s32 count, s32 flags, s32 delay) {
    MeshLags* lags;
    s32 i, number;

    lags = GV_AllocMemory(count * sizeof(MeshLag*) + sizeof(MeshLags));
    lags->mLags = (MeshLag**)(lags + 1);
    number = first;
    for (i = 0; i < count; i++, number++) {
        /* mObject isn't set yet: the game's mistake. The model only counts with kCopyTexCoords. */
        lags->mLags[i] = NewMeshLag(&object->mParts[number], &file->mParts[number].mShape, flags, delay, lags->mObject->mModel,
                                    lags->mObject);
    }
    lags->mObject = object;
    lags->mFirst = first;
    lags->mCount = count;
    return lags;
}

void MeshLagsFree(MeshLags* lags) {
    s32 i;

    for (i = 0; i < lags->mCount; i++) {
        MeshLagFree(lags->mLags[i]);
    }
    GV_FreeMemory(lags);
}

void MeshLagsUpdate(MeshLags* lags, s32 isOn) {
    MeshLag* lag;
    s32 i, j, number;

    if (lags->mCount >= 21) {
        /* a whole figure */
        lag = lags->mLags[0];
        number = lag->mCopy.mPart->mModel->mParent;
        if (number >= 0) {
            MeshLagUpdateOn(lag, &lags->mObject->mParts[number].mMatrix, isOn);
        } else {
            MeshLagUpdate(lag, NULL, isOn);
        }
        for (j = i = 1; i < lags->mCount; i++, j++) {
            number = lags->mLags[j]->mCopy.mPart->mModel->mParent;
            MeshLagUpdate(lags->mLags[j], number >= 0 ? lags->mLags[number] : NULL, isOn);
        }
    } else {
        /* a limb: each hangs on the one before */
        lag = lags->mLags[0];
        number = lag->mCopy.mPart->mModel->mParent;
        if (number >= 0) {
            MeshLagUpdateOn(lag, &lags->mObject->mParts[number].mMatrix, isOn);
        } else {
            MeshLagUpdate(lag, NULL, isOn);
        }
        for (j = i = 1; i < lags->mCount; i++, j++) {
            MeshLag* before = lag;

            lag = lags->mLags[j];
            MeshLagUpdate(lag, before, isOn);
        }
    }
}


/* Each vertex goes from where it was to where it is, the more the more it is turned the way it goes. */
static void LagPositions(Vec4* to, Vec4* from, Vec4* directions, s32 count, Matrix* now, Matrix* before, Matrix* parentNow,
                         Matrix* parentBefore, Vec4* joint) {
    s32 left = count;
    Matrix inverse;
    Matrix part, parent, partBefore, base;
    Vec4 step, place, parentStep, parentPlace;
    s32 i;

    MatrixInvertTo(&inverse, now);
    if (parentBefore != NULL && parentNow != NULL) {
        part = *now;
        parent = *parentNow;
        partBefore = *before;
        base = *parentBefore;
        MatrixApply(&parent, joint, &parent.mRow[3]);
        MatrixApply(&base, joint, &base.mRow[3]);
    } else {
        part = *now;
        parent = *now;
        partBefore = *before;
        base = *before;
    }
    /* the parts as seen from their parents, then the ways */
    i = 4;
    while (--i >= 0) {
        PSVEC4Subtract(&part.mRow[i], &parent.mRow[i], &part.mRow[i]);
        PSVEC4Subtract(&partBefore.mRow[i], &base.mRow[i], &partBefore.mRow[i]);
    }
    i = 4;
    while (--i >= 0) {
        PSVEC4Subtract(&parent.mRow[i], &base.mRow[i], &parent.mRow[i]);
        PSVEC4Subtract(&part.mRow[i], &partBefore.mRow[i], &part.mRow[i]);
    }
    i = 4;
    while (--i >= 0) {
        MatrixApply(&inverse, &base.mRow[i], &base.mRow[i]);
        MatrixApply(&inverse, &parent.mRow[i], &parent.mRow[i]);
        MatrixApply(&inverse, &partBefore.mRow[i], &partBefore.mRow[i]);
        MatrixApply(&inverse, &part.mRow[i], &part.mRow[i]);
    }
    while (left > 0) {
        f32 x, y, z, w, xx, yy, zz, dx, dy, dz, cosine, share;

        PointApply(&parentStep, &parent, from);
        PointApply(&step, &part, from);
        x = step.x * (w = from->w) + parentStep.x;
        y = step.y * w + parentStep.y;
        z = step.z * w + parentStep.z;
        dx = x * directions->x;
        dy = y * directions->y;
        dz = z * directions->z;
        xx = x * x;
        yy = y * y;
        zz = z * z;
        cosine = dz + (dx + dy);
        cosine = cosine / sqrtf(zz + (xx + yy));
        PointApply(&parentPlace, &base, from);
        PointApply(&place, &partBefore, from);
        share = 0.5f * (1.0f + cosine);
        PSVECScale(&step, &step, from->w);
        PSVECScale(&parentStep, &parentStep, share);
        PSVECScale(&place, &place, from->w);
        PSVECScale(&step, &step, share);
        PSVECAdd(&parentStep, &parentPlace, &parentStep);
        PSVECAdd(&step, &place, &step);
        PSVECAdd(&parentStep, &step, to);
        to->w = 1.0f;
        from++;
        directions++;
        left--;
        to++;
    }
}

/* The same without the places. */
static void LagNormals(Vec4* to, Vec4* from, Vec4* directions, s32 count, Matrix* now, Matrix* before, Matrix* parentNow,
                       Matrix* parentBefore) {
    s32 left = count;
    Matrix inverse;
    Matrix part, parent, partBefore, base;
    Vec4 step, place, parentStep, parentPlace;
    s32 i;

    MatrixInvertTo(&inverse, now);
    if (parentBefore != NULL && parentNow != NULL) {
        part = *now;
        parent = *parentNow;
        partBefore = *before;
        base = *parentBefore;
    } else {
        part = *now;
        parent = *now;
        partBefore = *before;
        base = *before;
    }
    {
        Vec4 none = {0.0f, 0.0f, 0.0f, 1.0f};

        inverse.mRow[3] = base.mRow[3] = partBefore.mRow[3] = parent.mRow[3] = part.mRow[3] = none;
    }
    i = 4;
    while (--i >= 0) {
        PSVEC4Subtract(&part.mRow[i], &parent.mRow[i], &part.mRow[i]);
        PSVEC4Subtract(&partBefore.mRow[i], &base.mRow[i], &partBefore.mRow[i]);
    }
    i = 4;
    while (--i >= 0) {
        PSVEC4Subtract(&parent.mRow[i], &base.mRow[i], &parent.mRow[i]);
        PSVEC4Subtract(&part.mRow[i], &partBefore.mRow[i], &part.mRow[i]);
    }
    i = 4;
    while (--i >= 0) {
        MatrixApply(&inverse, &base.mRow[i], &base.mRow[i]);
        MatrixApply(&inverse, &parent.mRow[i], &parent.mRow[i]);
        MatrixApply(&inverse, &partBefore.mRow[i], &partBefore.mRow[i]);
        MatrixApply(&inverse, &part.mRow[i], &part.mRow[i]);
    }
    while (left > 0) {
        f32 x, y, z, w, xx, yy, zz, dx, dy, dz, cosine, share;

        PointApply(&parentStep, &parent, from);
        PointApply(&step, &part, from);
        x = step.x * (w = from->w) + parentStep.x;
        y = step.y * w + parentStep.y;
        z = step.z * w + parentStep.z;
        dx = x * directions->x;
        dy = y * directions->y;
        dz = z * directions->z;
        xx = x * x;
        yy = y * y;
        zz = z * z;
        cosine = dz + (dx + dy);
        cosine = cosine / sqrtf(zz + (xx + yy));
        PointApply(&parentPlace, &base, from);
        PointApply(&place, &partBefore, from);
        share = 0.5f * (1.0f + cosine);
        PSVECScale(&step, &step, from->w);
        PSVECScale(&parentStep, &parentStep, share);
        PSVECScale(&place, &place, from->w);
        PSVECScale(&step, &step, share);
        PSVECAdd(&parentStep, &parentPlace, &parentStep);
        PSVECAdd(&step, &place, &step);
        PSVECAdd(&parentStep, &step, to);
        to->w = 1.0f;
        from++;
        directions++;
        left--;
        to++;
    }
}

static MeshLag* NewMeshLag(ObjectPart* part, MorphShape* shape, s32 flags, s32 delay, Model* model, Object* object) {
    MeshLag* lag;
    s32 most = 0;

    lag = GV_AllocMemory(sizeof(MeshLag));
    if (lag == NULL) {
        return NULL;
    }
    if (flags & kCopyPositions && shape->mPositions.mCount > most) {
        most = shape->mPositions.mCount;
    }
    if (flags & kCopyNormals && shape->mNormals.mCount > most) {
        most = shape->mNormals.mCount;
    }
    lag->mPlaces = NULL;
    /* the size, reckoned as pointers from 0 on: the work's vectors, the places, the directions */
    if ((lag->mPlaces = GV_AllocMemory((s32)((Vec4*)((Matrix*)(((most + 3) & ~3) * sizeof(Vec4)) + (delay + 1)) +
                                             shape->mPositions.mCount))) == NULL) {
        GV_FreeMemory(lag);
        return NULL;
    }
    lag->mAt = 0;
    lag->mPlaceCount = delay + 1;
    lag->mDelay = 0;
    lag->mMostDelay = delay;
    lag->mDirections = (Vec4*)(&lag->mPlaces[delay] + 1);
    lag->mWork = lag->mDirections + shape->mPositions.mCount;
    lag->mShape = shape;
    lag->mIsOn = 0;
    MeshCopyInit(&lag->mCopy, part, flags, model, object);
    return lag;
}

static void MeshLagFree(MeshLag* lag) {
    if (lag->mPlaces != NULL) {
        GV_FreeMemory(lag->mPlaces);
    }
    MeshCopyFree(&lag->mCopy);
    GV_FreeMemory(lag);
}

static void MeshLagUpdate(MeshLag* lag, MeshLag* parent, s32 isOn) {
    Vec4* work = lag->mWork;
    ObjectPart* part = lag->mCopy.mPart;
    Matrix* before;
    Matrix* parentNow;
    Matrix* parentBefore;
    Vec4 joint;
    s32 at;

    if (isOn ^ lag->mIsOn) {
        if (isOn) {
            MeshCopyUse(&lag->mCopy);
            if (lag->mDelay < 0) {
                lag->mDelay = 0;
            }
        }
        lag->mIsOn = isOn;
    }
    if (isOn == 0) {
        switch (lag->mDelay) {
        case 0:
            fn_7F3B6F40(&lag->mCopy);
            lag->mDelay--;
            /* fall through */
        case -1:
            return;
        default:
            lag->mPlaces[lag->mAt] = part->mMatrix;
            parentNow = parent != NULL ? &parent->mPlaces[lag->mAt] : NULL;
            at = lag->mAt - lag->mDelay;
            if (at < 0) {
                at += lag->mPlaceCount;
            }
            before = &lag->mPlaces[at];
            parentBefore = parent != NULL ? &parent->mPlaces[at] : NULL;
            lag->mAt++;
            if (lag->mAt >= lag->mPlaceCount) {
                lag->mAt = 0;
            }
            lag->mDelay--;
            break;
        }
    } else {
        lag->mPlaces[lag->mAt] = part->mMatrix;
        parentNow = parent != NULL ? &parent->mPlaces[lag->mAt] : NULL;
        at = lag->mAt - lag->mDelay;
        if (at < 0) {
            at += lag->mPlaceCount;
        }
        before = &lag->mPlaces[at];
        parentBefore = parent != NULL ? &parent->mPlaces[at] : NULL;
        lag->mAt++;
        if (lag->mAt >= lag->mPlaceCount) {
            lag->mAt = 0;
        }
        if (lag->mDelay <= lag->mMostDelay) {
            lag->mDelay++;
            if (lag->mDelay > lag->mMostDelay) {
                lag->mDelay = lag->mMostDelay;
            }
        } else {
            lag->mDelay--;
            if (lag->mDelay < lag->mMostDelay) {
                lag->mDelay = lag->mMostDelay;
            }
        }
    }
    joint.x = part->mModel->x20_.x;
    joint.y = part->mModel->x20_.y;
    joint.z = part->mModel->x20_.z;
    joint.w = 1.0f;
    if (lag->mCopy.mFlags & kCopyPositions) {
        LagPositions(work, lag->mShape->mPositions.mVertices, lag->mDirections, lag->mShape->mPositions.mCount, &part->mMatrix, before,
                     parentNow, parentBefore, &joint);
        fn_7F3B6F88(work, lag->mShape->mPositions.mCount);
        MeshCopyPutAll(&lag->mCopy, lag->mShape->mPositions.mIndex);
    }
    if (lag->mCopy.mFlags & kCopyNormals) {
        LagNormals(work, lag->mShape->mNormals.mVertices, lag->mShape->mNormals.mVertices, lag->mShape->mNormals.mCount, &part->mMatrix,
                   before, parentNow, parentBefore);
        MeshWorkNormals(work, lag->mShape->mNormals.mCount);
        MeshCopyPutNormals(&lag->mCopy, lag->mShape->mNormals.mIndex, lag->mShape->mNormals.mCount);
    }
}

/* For the first one: what it hangs on doesn't lag. */
static void MeshLagUpdateOn(MeshLag* lag, Matrix* parent, s32 isOn) {
    Vec4* work = lag->mWork;
    ObjectPart* part = lag->mCopy.mPart;
    Matrix* before;
    Vec4 joint;
    s32 at;

    if (isOn ^ lag->mIsOn) {
        if (isOn) {
            MeshCopyUse(&lag->mCopy);
            if (lag->mDelay < 0) {
                lag->mDelay = 0;
            }
        }
        lag->mIsOn = isOn;
    }
    if (isOn == 0) {
        switch (lag->mDelay) {
        case 0:
            fn_7F3B6F40(&lag->mCopy);
            lag->mDelay--;
            /* fall through */
        case -1:
            return;
        default:
            lag->mPlaces[lag->mAt] = part->mMatrix;
            at = lag->mAt - lag->mDelay;
            if (at < 0) {
                at += lag->mPlaceCount;
            }
            before = &lag->mPlaces[at];
            lag->mAt++;
            if (lag->mAt >= lag->mPlaceCount) {
                lag->mAt = 0;
            }
            lag->mDelay--;
            break;
        }
    } else {
        lag->mPlaces[lag->mAt] = part->mMatrix;
        at = lag->mAt - lag->mDelay;
        if (at < 0) {
            at += lag->mPlaceCount;
        }
        before = &lag->mPlaces[at];
        lag->mAt++;
        if (lag->mAt >= lag->mPlaceCount) {
            lag->mAt = 0;
        }
        if (lag->mDelay <= lag->mMostDelay) {
            lag->mDelay++;
            if (lag->mDelay > lag->mMostDelay) {
                lag->mDelay = lag->mMostDelay;
            }
        } else {
            lag->mDelay--;
            if (lag->mDelay < lag->mMostDelay) {
                lag->mDelay = lag->mMostDelay;
            }
        }
    }
    joint.x = part->mModel->x20_.x;
    joint.y = part->mModel->x20_.y;
    joint.z = part->mModel->x20_.z;
    joint.w = 1.0f;
    if (lag->mCopy.mFlags & kCopyPositions) {
        LagPositions(work, lag->mShape->mPositions.mVertices, lag->mDirections, lag->mShape->mPositions.mCount, &part->mMatrix, before,
                     parent, parent, &joint);
        fn_7F3B6F88(work, lag->mShape->mPositions.mCount);
        MeshCopyPutAll(&lag->mCopy, lag->mShape->mPositions.mIndex);
    }
    if (lag->mCopy.mFlags & kCopyNormals) {
        LagNormals(work, lag->mShape->mNormals.mVertices, lag->mShape->mNormals.mVertices, lag->mShape->mNormals.mCount, &part->mMatrix,
                   before, parent, parent);
        MeshWorkNormals(work, lag->mShape->mNormals.mCount);
        MeshCopyPutNormals(&lag->mCopy, lag->mShape->mNormals.mIndex, lag->mShape->mNormals.mCount);
    }
}
