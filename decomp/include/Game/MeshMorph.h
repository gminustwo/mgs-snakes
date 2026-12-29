#ifndef GAME_MESHMORPH_H
#define GAME_MESHMORPH_H

#include "Engine/MeshCopy.h"

/* A part of a model that changes its shape: the sum of several shapes, each with a weight. */

/* Vertices in fours (positions) or twos (normals and texture coordinates). */
typedef struct MorphList {
    s32 mCount;                     /* 0x0 */
    s32 mIndexCount;                /* 0x4 */
    Vec4* mVertices;                /* 0x8 */
    VertexNumber* mIndex;           /* 0xC */
} MorphList;

typedef struct MorphShape {
    MorphList mPositions;           /* 0x00 */
    MorphList mNormals;             /* 0x10 */
    MorphList mTexCoords;           /* 0x20 */
} MorphShape;
CHECK_SIZEOF(MorphShape, 0x30);

typedef struct MorphEntry {
    s32 x0_[2];
    MorphShape mShape;              /* 0x08 */
} MorphEntry;
CHECK_SIZEOF(MorphEntry, 0x38);

/* A file of shapes (letter 'c'). */
typedef struct MorphFile {
    s32 x0_;
    s32 mCount;                     /* 0x4 */
    MorphEntry mShapes[1];          /* 0x8 */
} MorphFile;

typedef struct MeshMorph {
    MeshCopy mCopy;                 /* 0x00 */
    MorphShape** mShapes;           /* 0x30  the first one is the plain shape, */
    f32* mGoals;                    /* 0x34 */
    Vec4* mWork;                    /* 0x38  the vertices; the other three arrays follow it */
    s32 mCount;                     /* 0x3C */
    f32* mWeights;                  /* 0x40  and the others are added to it */
    s32 mFrames;                    /* 0x44  until the weights are mGoals */
} MeshMorph;
CHECK_SIZEOF(MeshMorph, 0x48);

MeshMorph* NewMeshMorph(ObjectPart* part, MorphShape* shape, s32 flags, s32 count, Model* model, Object* object);    /* 7F0FBEF4 */
void MeshMorphFree(MeshMorph* morph);           /* 7F0FC038 */
void MeshMorphUpdate(MeshMorph* morph);         /* 7F0FC080 */

#endif
