#include "Engine/Memory.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Engine/VectorWork.h"
#include "Game/Effects.h"
#include "Game/Hair.h"
#include "Game/TurnBetween.h"
#include "Sdk/MTX.h"

/* A part of a figure that swings after the one it hangs on: a point before it is drawn to where it would be without the swinging, and
   the part turns towards that point. */
typedef struct PartSwing {
    Object* mObject;                /* 0x00 */
    s32 mPart;                      /* 0x04 */
    s32 mParent;                    /* 0x08 */
    Vec4 mAt;                       /* 0x0C  the point */
    Vec4 mSpeed;                    /* 0x1C */
    Vec4 mOffset;                   /* 0x2C  the parent's place in the model */
    Vec4 mTo;                       /* 0x3C  the part's, seen from its parent */
    Vec4 mBack;                     /* 0x4C  from the part to the model's middle */
    f32 mPull;                      /* 0x5C  so much of the way to its goal is added to its speed */
    f32 mKeeps;                     /* 0x60  so much is left of the speed each frame */
    f32 mMostSpeed;                 /* 0x64  (a guess: nothing uses what comes out of it) */
    f32 mMostWay;                   /* 0x68  (the same) */
    f32 mUp;                        /* 0x6C  how much the turn moves up what it turns about (a guess) */
} PartSwing;
CHECK_SIZEOF(PartSwing, 0x70);

#define BONES(object) ((HairBone*)((object)->mModel + 1))

#define BONE(object, part, field, w_, to)   \
    to.x = BONES(object)[part].field.x;     \
    to.y = BONES(object)[part].field.y;     \
    to.z = BONES(object)[part].field.z;     \
    to.w = w_

typedef struct SwingWork {
    Matrix mMatrix;                 /* 0x000  the part as it would be without the swinging */
    Matrix mTurned;                 /* 0x040 */
    Matrix mInverse;                /* 0x080  nothing uses it */
    u8 xc0_[0x40];
    Vec4 mTurn;                     /* 0x100 */
    Vec4 mGoal;                     /* 0x110 */
    Vec4 mTo;                       /* 0x120 */
} SwingWork;

static const Vec4 kAhead = {0.0f, 0.0f, 300.0f, 1.0f};

void fn_7F306768(void* swing) {
    GV_FreeMemory(swing);
}

void* fn_7F306788(Object* object, s32 part, s32 r5, s32 r6, s32 parent) {
    PartSwing* self = GV_AllocMemory(sizeof(PartSwing));

    if (self == NULL) {
        return NULL;
    }
    MemClear(self, sizeof(PartSwing));
    self->mPart = part;
    self->mObject = object;
    self->mParent = parent;
    BONE(object, parent, mPlace, 1.0f, self->mOffset);
    BONE(object, self->mPart, mAt, 1.0f, self->mTo);
    self->mBack.x = -BONES(object)[self->mPart].mPlace.x;
    self->mBack.y = -BONES(object)[self->mPart].mPlace.y;
    self->mBack.z = -BONES(object)[self->mPart].mPlace.z;
    self->mBack.w = 1.0f;
    self->mPull = 0.2f;
    self->mKeeps = 0.65f;
    self->mMostSpeed = 80.0f;
    self->mMostWay = 200.0f;
    self->mUp = 20.0f;
    return self;
}

void fn_7F306920(void* swing, f32 pull, f32 keeps, f32 mostSpeed, f32 mostWay, f32 up) {
    PartSwing* self = swing;

    self->mPull = pull;
    self->mKeeps = keeps;
    self->mMostSpeed = mostSpeed;
    self->mMostWay = mostWay;
    self->mUp = up;
}

void fn_7F306938(void* swing) {
    PartSwing* self = swing;
    SwingWork work;

    /* where the part is without the swinging */
    gVuVec2 = self->mOffset;
    gVuMatrix = self->mObject->mParts[self->mParent].mMatrix;
    MatrixApply(&gVuMatrix, &gVuVec2, &gVuVec2);
    work.mMatrix = gVuMatrix;
    work.mMatrix.mRow[3] = gVuVec2;

    gVuVec = kAhead;
    gVuVec3 = self->mAt;
    gVuMatrix = work.mMatrix;
    MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
    work.mGoal = gVuVec;
    gVuVec2 = self->mSpeed;
    PSVECSubtract(&gVuVec, &gVuVec3, &gVuVec);
    PSVECScale(&gVuVec, &gVuVec, self->mPull);
    PSVECScale(&gVuVec2, &gVuVec2, self->mKeeps);
    PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
    DivideByRoot(PSVECSquareMag(&gVuVec), self->mMostSpeed);
    gVuVec2 = work.mGoal;
    self->mSpeed = gVuVec;
    PSVECAdd(&gVuVec3, &gVuVec, &gVuVec3);
    PSVECSubtract(&gVuVec3, &gVuVec2, &gVuVec);
    DivideByRoot(PSVECSquareMag(&gVuVec), self->mMostWay);
    work.mTo = gVuVec3;

    TurnToPointOf(&work.mTurn, &work.mMatrix.mRow[3], &work.mTo, &work.mMatrix, (Vec4*)&kAhead);
    fn_7F113430(&work.mTurned, &work.mTurn);
    MatrixInvertTo(&work.mInverse, &work.mMatrix);
    work.mTurn = work.mMatrix.mRow[3];
    work.mTurn.y += 10.0f * self->mUp;
    gVuVec3 = work.mTurn;
    gVuMatrix2 = work.mMatrix;
    gVuMatrix = work.mTurned;
    PSVECSubtract(&gVuMatrix2.mRow[3], &gVuVec3, &gVuMatrix2.mRow[3]);
    gVuVec = kAhead;
    PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
    PSVECAdd(&gVuMatrix3.mRow[3], &gVuVec3, &gVuMatrix3.mRow[3]);
    MatrixApply(&gVuMatrix3, &gVuVec, &gVuVec);
    gVuMatrix = gVuMatrix3;
    gVuVec2 = self->mTo;
    self->mAt = gVuVec;
    MatrixApply(&gVuMatrix, &gVuVec2, &gVuVec2);
    gVuVec3 = self->mBack;
    gVuMatrix.mRow[3] = gVuVec2;
    MatrixApply(&gVuMatrix, &gVuVec3, &gVuVec3);
    self->mObject->mParts[self->mPart].mMatrix = gVuMatrix;
    ((Vec4*)&self->mObject->mParts[self->mPart].mMatrix)[3] = gVuVec3;
}
