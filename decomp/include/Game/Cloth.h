#ifndef GAME_CLOTH_H
#define GAME_CLOTH_H

#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/MeshCopy.h"
#include "Game/Body.h"
#include "Game/MeshLag.h"

/* A model of one part whose vertices move like cloth: springs between them, wind on its triangles, and each is drawn towards the place it
   has in the model's pose. A body can push it. */

/* For each vertex. */
typedef struct ClothVertex {
    f32 mWind;                      /* 0x0  how much of the wind it gets */
    f32 mFree;                      /* 0x4  how far from its place it may be; 0: it stays there */
} ClothVertex;

typedef struct ClothTriangle {
    s32 mVertices[3];               /* 0x0 */
    f32 mLength;                    /* 0xC  its normal is made that long before it is added to those of its vertices */
} ClothTriangle;
CHECK_SIZEOF(ClothTriangle, 0x10);

typedef struct ClothSpring {
    s32 mVertices[2];               /* 0x0 */
    f32 mLength;                    /* 0x8 */
    s32 xc_;                        /* 0xC */
} ClothSpring;
CHECK_SIZEOF(ClothSpring, 0x10);

typedef struct Cloth {
    Actor mActor;                   /* 0x000 */
    Object* mObject;                /* 0x030 */
    Lighting mLighting;             /* 0x034 */
    s32 mName;                      /* 0x0B4 */
    s32 mAlwaysShown;               /* 0x0B8  (a guess) */
    Body* mBody;                    /* 0x0BC  its parts push the cloth; or NULL */
    f32 mPushSize;                  /* 0x0C0  of the body's parts */
    Model* mPushModel;              /* 0x0C4  whose parts' sizes count, NULL: the body's own */
    Matrix* mObjectMatrix;          /* 0x0C8 */
    Matrix* mPartMatrix;            /* 0x0CC  what it hangs on */
    Matrix mPlace;                  /* 0x0D0  and how, seen from there */
    MeshCopy mCopy;                 /* 0x110 */
    LagFile** mPoses;               /* 0x140 */
    s32 mPoseCount;                 /* 0x144 */
    s32 mPose;                      /* 0x148 */
    f32 mWindStrength;              /* 0x14C */
    f32 mSpringStrength;            /* 0x150 */
    f32 mMostWay;                   /* 0x154  times mFree: how far a vertex can be from its place */
    f32 mPull;                      /* 0x158  towards its place, a part of the way */
    f32 mKeeps;                     /* 0x15C  so much of the speed is added again */
    s32 mCount;                     /* 0x160  of vertices */
    Vec4* mGoals;                   /* 0x164  the pose's vertices in the world; the block of memory that has the next four and mGoalNormals too */
    Vec4* mPoints;                  /* 0x168 */
    Vec4* mSpeeds;                  /* 0x16C */
    Vec4* mForces;                  /* 0x170 */
    Vec4* mNormals;                 /* 0x174 */
    Vec4* mPoseNormals;             /* 0x178  in the file */
    Vec4* mGoalNormals;             /* 0x17C */
    ClothVertex* mVertices;         /* 0x180 */
    s32 mTriangleCount;             /* 0x184 */
    ClothTriangle* mTriangles;      /* 0x188 */
    s32 mSpringCount;               /* 0x18C */
    ClothSpring* mSprings;          /* 0x190 */
    s32 mFirstPartsOnly;            /* 0x194  only the body's first 13 parts push it */
} Cloth;
CHECK_SIZEOF(Cloth, 0x198);

s32 ClothAlloc(Cloth* self);                /* 7F303EC0  0: no memory */
void ClothFree(Cloth* self);                /* 7F303F8C */
void ClothPose(Cloth* self, Matrix* at);    /* 7F303FD4  where the current pose's vertices are */
void ClothUpdate(Cloth* self);              /* 7F305554 */

#endif
