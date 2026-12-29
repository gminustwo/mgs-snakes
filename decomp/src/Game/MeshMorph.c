#include "Game/MeshMorph.h"
#include "Engine/Memory.h"
#include "Engine/Scratchpad.h"
#include "Sdk/MTX.h"

static void AddVertices(Vec4* to, Vec4* a, Vec4* b, s32 count, f32 ofA, f32 ofB) {
    Vec4 partA, partB;

    while (count > 0) {
        Vec4 first;

        PSVECScale(a, &partA, ofA);
        PSVECScale(b, &first, ofB);
        PSVECAdd(&partA, &first, to);
        if (count == 1) {
            break;
        }
        PSVECScale(a + 1, &partA, ofA);
        PSVECScale(b + 1, &partB, ofB);
        PSVECAdd(&partA, &partB, to + 1);
        a += 2;
        b += 2;
        to += 2;
        count -= 2;
    }
}

MeshMorph* NewMeshMorph(ObjectPart* part, MorphShape* shape, s32 flags, s32 count, Model* model, Object* object) {
    MeshMorph* morph;
    s32 most = 0;

    morph = GV_AllocMemory(sizeof(MeshMorph));
    if (morph == NULL) {
        return NULL;
    }
    if (flags & kCopyPositions && shape->mPositions.mCount > most) {
        most = shape->mPositions.mCount;
    }
    if (flags & kCopyNormals && shape->mNormals.mCount > most) {
        most = shape->mNormals.mCount;
    }
    if (flags & kCopyTexCoords && shape->mTexCoords.mCount > most) {
        most = shape->mTexCoords.mCount;
    }
    most = ((most + 3) & ~3) * sizeof(Vec4);
    morph->mWork = NULL;
    if ((morph->mWork = GV_AllocMemory(most + count * 12)) == NULL) {
        GV_FreeMemory(morph);
        return NULL;
    }
    morph->mShapes = (MorphShape**)((u8*)morph->mWork + most);
    morph->mGoals = (f32*)(morph->mShapes + count);
    morph->mWeights = morph->mGoals + count;
    morph->mCount = count;
    morph->mFrames = 0;
    MeshCopyInit(&morph->mCopy, part, flags, model, object);
    if (morph->mCopy.mMemory[0] == NULL) {
        GV_FreeMemory(morph);
        return NULL;
    }
    return morph;
}

void MeshMorphFree(MeshMorph* morph) {
    if (morph->mWork != NULL) {
        GV_FreeMemory(morph->mWork);
    }
    MeshCopyFree(&morph->mCopy);
    GV_FreeMemory(morph);
}

void MeshMorphUpdate(MeshMorph* morph) {
    Vec4* work = morph->mWork;
    s32 i;

    MeshCopySwap(&morph->mCopy);
    if (morph->mFrames <= 0) {
        for (i = morph->mCount - 1; i >= 0; i--) {
            morph->mWeights[i] = morph->mGoals[i];
        }
        morph->mFrames = 0;
    } else {
        f32 part = 1.0f / morph->mFrames;

        for (i = morph->mCount - 1; i >= 0; i--) {
            morph->mWeights[i] += part * (morph->mGoals[i] - morph->mWeights[i]);
        }
        morph->mFrames--;
    }
    if (morph->mCopy.mFlags & kCopyPositions) {
        MemClear(work, ((morph->mShapes[0]->mPositions.mCount + 3) & ~3) * sizeof(Vec4));
        for (i = morph->mCount - 1; i >= 0; i--) {
            f32 weight = morph->mWeights[i];

            if (weight != 0.0f) {
                AddVertices(work, work, morph->mShapes[i]->mPositions.mVertices, morph->mShapes[0]->mPositions.mCount, 1.0f,
                            1.000001f * weight);
            }
        }
        MeshWorkPositions(work, morph->mShapes[0]->mPositions.mCount);
        MeshCopyPutPositions(&morph->mCopy, morph->mShapes[0]->mPositions.mIndex, morph->mShapes[0]->mPositions.mIndexCount);
    }
    if (morph->mCopy.mFlags & kCopyNormals) {
        MemClear(work, ((morph->mShapes[0]->mNormals.mCount + 1) & ~1) * sizeof(Vec4));
        for (i = morph->mCount - 1; i >= 0; i--) {
            f32 weight = morph->mWeights[i];

            if (weight != 0.0f) {
                AddVertices(work, work, morph->mShapes[i]->mNormals.mVertices, morph->mShapes[0]->mNormals.mCount, 1.0f, weight);
            }
        }
        MeshWorkNormals(work, morph->mShapes[0]->mNormals.mCount);
        /* here and below another count than for the positions: the game's mistake, or the lists are as long as their indices */
        MeshCopyPutNormals(&morph->mCopy, morph->mShapes[0]->mNormals.mIndex, morph->mShapes[0]->mNormals.mCount);
    }
    if (morph->mCopy.mFlags & kCopyTexCoords) {
        MemClear(work, ((morph->mShapes[0]->mTexCoords.mCount + 1) & ~1) * sizeof(Vec4));
        for (i = morph->mCount - 1; i >= 0; i--) {
            f32 weight = morph->mWeights[i];

            if (weight != 0.0f) {
                AddVertices(work, work, morph->mShapes[i]->mTexCoords.mVertices, morph->mShapes[0]->mTexCoords.mCount, 1.0f, weight);
            }
        }
        MeshWorkTexCoords(work, morph->mShapes[0]->mTexCoords.mCount);
        MeshCopyPutTexCoords(&morph->mCopy, morph->mShapes[0]->mTexCoords.mIndex, morph->mShapes[0]->mPositions.mCount);
    }
}
