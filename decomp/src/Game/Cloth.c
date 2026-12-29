#include "Game/Cloth.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Scratchpad.h"
#include "Engine/VectorWork.h"
#include "Game/PartPush.h"
#include "Game/SmokePlume.h"
#include "Game/WindPlaces.h"

enum { kFirstParts = 13 };

typedef struct Shorts4 {
    s16 x, y, z, w;
} Shorts4;

/* The room in the scratchpad for a frame's work. */
typedef struct ClothWork {
    Shorts4 mPositions[0x380];      /* 0x0000 */
    Shorts4 mNormals[0x380];        /* 0x1C00 */
    Matrix mInverses[0x20];         /* 0x3800  of the body's parts */
} ClothWork;
CHECK_SIZEOF(ClothWork, 0x4000);

static Vec4 kUp = { 0.0f, 1.0f, 0.0f, 0.0f };

static void WorkNormalToInts(void);
static void FloatsToInts(const f32* from, s32* to);
static void WorkPointToInts(void);

static void SetQuotient(f32 square, f32 x) {
    f32 root = SqrtAbs(square);

    if (0.0f == root) {
        root = 1e-7f;
    }
    gVuQuotient = x / root;
}

s32 ClothAlloc(Cloth* self) {
    LagFile* file = self->mPoses[self->mPose];
    s32 count;

    self->mGoals = NULL;
    self->mPoseNormals = NULL;
    self->mGoalNormals = NULL;
    self->mPoints = NULL;
    self->mSpeeds = NULL;
    self->mForces = NULL;
    self->mNormals = NULL;
    count = (file->mParts[0].mShape.mPositions.mCount + 3) & ~3;
    if ((self->mGoals = GV_AllocMemory(count * (6 * sizeof(Vec4)))) == NULL) {
        return 0;
    }
    self->mPoints = self->mGoals + count;
    self->mSpeeds = self->mPoints + count;
    self->mForces = self->mSpeeds + count;
    self->mNormals = self->mForces + count;
    self->mGoalNormals = self->mNormals + count;
    self->mPoseNormals = file->mParts[0].mShape.mNormals.mVertices;
    return 1;
}

void ClothFree(Cloth* self) {
    if (self->mPoses != NULL) {
        GV_FreeMemory(self->mPoses);
    }
    if (self->mGoals != NULL) {
        GV_FreeMemory(self->mGoals);
    }
}

void ClothPose(Cloth* self, Matrix* at) {
    LagFile* file = self->mPoses[self->mPose];
    Vec4* goals = self->mGoals;
    Vec4* poseNormals = self->mPoseNormals;
    Vec4* goalNormals = self->mGoalNormals;
    Vec4* pose = file->mParts[0].mShape.mPositions.mVertices;
    s32 left;

    gVuMatrix = *at;
    left = self->mCount;
    while (left > 0) {
        PointApply(&goals[0], &gVuMatrix, &pose[0]);
        PointApply(&goals[1], &gVuMatrix, &pose[1]);
        PointApply(&goalNormals[0], &gVuMatrix, &poseNormals[0]);
        PointApply(&goalNormals[1], &gVuMatrix, &poseNormals[1]);
        left -= 2;
        pose += 2;
        goals += 2;
        poseNormals += 2;
        goalNormals += 2;
    }
}

static void ClothPutNormals(MeshCopy* copy, const VertexNumber* index, s32 count) {
    MeshCopyPutNormals(copy, index, count);
}

/* PartsPushBack and PartsPushBackOfModel, but only for a body's first parts, without what it wears (a guess). */
static s32 FirstPartsPushBack(Vec4* to, Vec4* from, Vec4* before, Object* object, Matrix* inverses, f32 size) {
    s32 i;
    s32 moved = 0;

    *to = *from;
    for (i = 0; i < kFirstParts; i++) {
        moved |= PartNumberPushBack(to, from, before, object, i, &inverses[i], size);
    }
    return moved;
}

static s32 FirstPartsPushBackOfModel(Vec4* to, Vec4* from, Vec4* before, Model* model, Object* object, Matrix* inverses, f32 size) {
    s32 i;
    s32 moved = 0;

    *to = *from;
    for (i = 0; i < kFirstParts; i++) {
        moved |= PartNumberPushBackOfModel(to, from, before, model, object, i, &inverses[i], size);
    }
    return moved;
}

static void ClothMove(Cloth* self) {
    ClothWork* work = (ClothWork*)gScratchpad;
    LagFile* file = self->mPoses[self->mPose];
    Vec4*  normal;
    Shorts4*  positions;
    Shorts4*  normals;
    Matrix*  inverses;
    ClothVertex*  vertex;
    Vec4*  goal;
    Vec4*  point;
    Vec4*  speed;
    Vec4*  force;
    Vec4*  goalNormal;
    Vec4*  poseNormal;
    f32  mostWay;
    f32  keeps;
    f32  pull;
    Vec4*  pose;
    s32 left;
    Matrix inverse;
    Vec4 pushed;

    positions = work->mPositions;
    normals = work->mNormals;
    inverses = work->mInverses;
    vertex = self->mVertices;
    goal = self->mGoals;
    point = self->mPoints;
    speed = self->mSpeeds;
    force = self->mForces;
    normal = self->mNormals;
    goalNormal = self->mGoalNormals;
    poseNormal = self->mPoseNormals;
    mostWay = self->mMostWay;
    keeps = self->mKeeps;
    pull = self->mPull;
    pose = file->mParts[0].mShape.mPositions.mVertices;
    MatrixInvertTo(&inverse, &self->mObject->mMatrix);
    if (self->mBody != NULL) {
        Object* object = self->mBody->mObject;
        s32 i;
        s32 count = object->mModel->mSkeleton;

        for (i = 0; i < count; i++) {
            MatrixInvertTo(&inverses[i], &object->mParts[i].mMatrix);
        }
    }
    left = self->mCount;
    while (left > 0) {
        if (0.0f == vertex->mFree) {
            *point = *goal;
            *normal = *goalNormal;
            gVuVec = *pose;
            gVuVec2 = *poseNormal;
            VEC4_CLEAR(*speed);
            WorkPointToInts();
            WorkNormalToInts();
            positions->x = ((Ints4*)&gVuVec)->x;
            positions->y = ((Ints4*)&gVuVec)->y;
            positions->z = ((Ints4*)&gVuVec)->z;
            positions->w = ((Ints4*)&gVuVec)->w;
            normals->x = ((Ints4*)&gVuVec2)->x;
            normals->y = ((Ints4*)&gVuVec2)->y;
            normals->z = ((Ints4*)&gVuVec2)->z;
            normals->w = ((Ints4*)&gVuVec2)->w;
        } else {
            f32 most = mostWay * vertex->mFree;
            f32 part;
            f32 square;

            gVuVec2 = *speed;
            gVuVec3 = *force;
            PSVECScale(&gVuVec2, &gVuVec2, keeps);
            gVuVec = *point;
            PSVECAdd(&gVuVec3, &gVuVec2, &gVuVec3);
            gVuVec2 = *goal;
            PSVECSubtract(&gVuVec2, &gVuVec, &gVuVec2);
            PSVECScale(&gVuVec2, &gVuVec2, pull);
            gVuVec.w = 1.0f;
            PSVECAdd(&gVuVec3, &gVuVec2, &gVuVec3);
            gVuVec2 = *speed;
            PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
            part = DivideByRoot(PSVECSquareMag(&gVuVec2), 0.05f * most);
            if (part < 0.95f) {
                PSVECScale(&gVuVec2, &gVuVec2, part);
            }
            gVuVec3 = *goal;
            PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
            *speed = gVuVec2;
            PSVECSubtract(&gVuVec, &gVuVec3, &gVuVec2);
            part = DivideByRoot(PSVECSquareMag(&gVuVec2), most);
            if (part < 0.95f) {
                PSVECScale(&gVuVec2, &gVuVec2, part);
                PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec);
                gVuVec2 = *point;
                PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec2);
                *speed = gVuVec2;
            }
            *point = gVuVec;
            if (self->mBody != NULL) {
                if (self->mPushModel == NULL) {
 if (self->mFirstPartsOnly) { if (!FirstPartsPushBack(&pushed, point, goal, self->mBody->mObject, inverses, self->mPushSize)) goto free; } else { if (!PartsPushBack(&pushed, point, goal, self->mBody->mObject, inverses, self->mPushSize)) goto free; }
 } else { if (self->mFirstPartsOnly) { if (!FirstPartsPushBackOfModel(&pushed, point, goal, self->mPushModel, self->mBody->mObject, inverses, self->mPushSize)) goto free; } else { if (!PartsPushBackOfModel(&pushed, point, goal, self->mPushModel, self->mBody->mObject, inverses, self->mPushSize)) goto free; } }
 {
                    Vec4 to = pushed;

                    gVuVec = to;
                    gVuVec2 = *point;
                    gVuVec3 = *speed;
                    *point = to;
                    PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec2);
                    PSVECAdd(&gVuVec3, &gVuVec2, &gVuVec3);
                    *speed = gVuVec3;
                }
            }
          free:
            gVuVec2 = *normal;
            gVuVec = *point;
            gVuMatrix = inverse;
            square = PSVECSquareMag(&gVuVec2);
            gVuVec2.w = 0.0f;
            SetQuotient(square, 1.0f);
            MatrixApply(&gVuMatrix, &gVuVec2, &gVuVec2);
            MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
            PSVECScale(&gVuVec2, &gVuVec2, gVuQuotient);
            WorkPointToInts();
            WorkNormalToInts();
            positions->x = ((Ints4*)&gVuVec)->x;
            positions->y = ((Ints4*)&gVuVec)->y;
            positions->z = ((Ints4*)&gVuVec)->z;
            positions->w = ((Ints4*)&gVuVec)->w;
            normals->x = ((Ints4*)&gVuVec2)->x;
            normals->y = ((Ints4*)&gVuVec2)->y;
            normals->z = ((Ints4*)&gVuVec2)->z;
            normals->w = ((Ints4*)&gVuVec2)->w;
        }
        left--;
        vertex++;
        goal++;
        pose++;
        point++;
        normal++;
        goalNormal++;
        poseNormal++;
        speed++;
        force++;
        positions++;
        normals++;
    }
    MeshCopySwap(&self->mCopy);
    MeshCopyPutPositions(&self->mCopy, self->mPoses[0]->mParts[0].mShape.mPositions.mIndex, self->mPoses[0]->mParts[0].mShape.mPositions.mIndexCount);
    ClothPutNormals(&self->mCopy, self->mPoses[0]->mParts[0].mShape.mPositions.mIndex, self->mPoses[0]->mParts[0].mShape.mPositions.mIndexCount);
}

/* The numbers in gVuVec2 become integers in place, 4096 for 1. */
static void WorkNormalToInts(void) {
    PSVEC4Scale(&gVuVec2, &gVuVec2, 4096.0f);
    FloatsToInts(&gVuVec2.x, (s32*)&gVuVec2);
}

static void FloatsToInts(const f32* from, s32* to) {
    FloatToInt(&from[0], &to[0]);
    FloatToInt(&from[1], &to[1]);
    FloatToInt(&from[2], &to[2]);
    FloatToInt(&from[3], &to[3]);
}

/* And those in gVuVec. */
static void WorkPointToInts(void) {
    FloatToInt(&gVuVec.x, (s32*)&gVuVec.x);
    FloatToInt(&gVuVec.y, (s32*)&gVuVec.y);
    FloatToInt(&gVuVec.z, (s32*)&gVuVec.z);
    FloatToInt(&gVuVec.w, (s32*)&gVuVec.w);
}

static void ClothPullSprings(Cloth* self) {
    ClothSpring* spring = self->mSprings;
    Vec4* points = self->mPoints;
    Vec4* forces = self->mForces;
    f32 strength = self->mSpringStrength;
    s32 left;

    for (left = self->mSpringCount; left > 0; left--) {
        s32 b = spring->mVertices[1];
        s32 a = spring->mVertices[0];

        gVuVec2 = points[b];
        gVuVec3 = points[a];
        PSVECSubtract(&gVuVec2, &gVuVec3, &gVuVec2);
        PSVECScale(&gVuVec2, &gVuVec3, DivideByRoot(PSVECSquareMag(&gVuVec2), spring->mLength));
        PSVECSubtract(&gVuVec2, &gVuVec3, &gVuVec);
        gVuVec2 = forces[a];
        PSVECScale(&gVuVec, &gVuVec, strength);
        gVuVec3 = forces[b];
        PSVECAdd(&gVuVec2, &gVuVec, &gVuVec2);
        PSVECSubtract(&gVuVec3, &gVuVec, &gVuVec3);
        spring++;
        forces[a] = gVuVec2;
        forces[b] = gVuVec3;
    }
}

static void ClothBlow(Cloth* self) {
    Vec4 open;
    f32 p, q;
    ClothTriangle* triangle = self->mTriangles;
    Vec4* points = self->mPoints;
    Vec4* normals = self->mNormals;
    Vec4* forces = self->mForces;
    Vec4* goalNormals = self->mGoalNormals;
    ClothVertex* vertices = self->mVertices;
    f32 strength = self->mWindStrength;
    s32 left;
    Vec4* wind = &open;

    if (!WindAt(&self->mObject->mMatrix.mRow[3], wind)) {
        wind = &lbl_7F47ED28;
    }
    left = self->mTriangleCount;
    while (left > 0) {
        s32 a = triangle->mVertices[0];
        s32 b = triangle->mVertices[1];
        s32 c = triangle->mVertices[2];
        Vec4 normal;
        Vec4 toA, toB, toC;

        gVuVec2 = points[b];
        gVuVec = points[a];
        gVuVec3 = points[c];
        PSVECSubtract(&gVuVec2, &gVuVec, &gVuVec);
        PSVECSubtract(&gVuVec3, &gVuVec2, &gVuVec3);
        gVuVec2 = normals[a];
        PSVECCrossProduct((Vec*)&gVuVec, (Vec*)&gVuVec3, (Vec*)&gVuVec);
        gVuVec3 = normals[b];
        p = PSVECSquareMag(&gVuVec);
        q = DivideByRoot(p, triangle->mLength);
        PSVECScale(&gVuVec, &normal, q);
        PSVECAdd(&gVuVec2, &normal, &gVuVec2);
        normals[a] = gVuVec2;
        gVuVec2 = normals[c];
        PSVECAdd(&gVuVec2, &normal, &gVuVec2);
        PSVECAdd(&gVuVec3, &normal, &gVuVec3);
        normals[b] = gVuVec3;
        normals[c] = gVuVec2;
        gVuVec2 = *wind;
        p = PSVECDotProduct(&gVuVec, &gVuVec2);
        q = PSVECSquareMag(&gVuVec2);
        PSVECScale(&gVuVec2, &gVuVec2, DivideByRoot(q, strength * AbsF(p)));
        PSVECScale(&goalNormals[a], &toA, PSVECDotProduct(&gVuVec2, &goalNormals[a]));
        PSVECScale(&goalNormals[b], &toB, PSVECDotProduct(&gVuVec2, &goalNormals[b]));
        PSVECScale(&goalNormals[c], &toC, PSVECDotProduct(&gVuVec2, &goalNormals[c]));
        PSVECScale(&toA, &toA, vertices[a].mWind);
        PSVECScale(&toB, &toB, vertices[b].mWind);
        PSVECScale(&toC, &toC, vertices[c].mWind);
        PSVECAdd(&forces[a], &toA, &forces[a]);
        PSVECAdd(&forces[b], &toB, &forces[b]);
        PSVECAdd(&forces[c], &toC, &forces[c]);
        left--;
        triangle++;
    }
}

/* Where it hangs now, and where its vertices would like to be; no forces yet. */
static void ClothBegin(Cloth* self) {
    LagFile* file = self->mPoses[self->mPose];
    Vec4* goals = self->mGoals;
    Vec4* poseNormals = self->mPoseNormals;
    Vec4* goalNormals = self->mGoalNormals;
    Vec4* forces = self->mForces;
    Vec4* normals = self->mNormals;
    Vec4* pose = file->mParts[0].mShape.mPositions.mVertices;
    s32 left;

    gVuMatrix2 = *self->mPartMatrix;
    gVuMatrix3 = self->mPlace;
    PSMTX44Concat(&gVuMatrix3, &gVuMatrix2, &gVuMatrix);
    self->mObject->mMatrix = gVuMatrix;
    self->mObject->mParts[0].mMatrix = gVuMatrix;
    for (left = self->mCount; left > 0; left -= 2) {
        PointApply(&goals[0], &gVuMatrix, &pose[0]);
        PointApply(&goals[1], &gVuMatrix, &pose[1]);
        NormalApply(&goalNormals[0], &gVuMatrix, &poseNormals[0]);
        NormalApply(&goalNormals[1], &gVuMatrix, &poseNormals[1]);
        pose += 2;
        goals += 2;
        poseNormals += 2;
        goalNormals += 2;
        *forces++ = lbl_7F493220;
        *forces++ = lbl_7F493220;
        *normals++ = kUp;
        *normals++ = kUp;
    }
}

void ClothUpdate(Cloth* self) {
    ClothBegin(self);
    ClothBlow(self);
    ClothPullSprings(self);
    ClothMove(self);
}
