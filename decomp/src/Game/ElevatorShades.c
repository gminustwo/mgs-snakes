#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Game/ElevatorShades.h"
#include "Game/PrimMake.h"
#include "Game/PutTools.h"
#include "Runtime/String.h"

/* What lies under an open elevator (Game/ElevatorShades.h). */

typedef struct ElevatorShades {
    Actor mActor;                   /* 0x00 */
    Matrix* mMatrix;                /* 0x30  the platform's */
    u8 x34_[4];
    Vec4* mTop;                     /* 0x38  where it stops */
    Prim* mBack;                    /* 0x3C  these two are seen when it is nearly there */
    Prim* mSide;                    /* 0x40 */
    Prim* mPlain;                   /* 0x44  seen until then, without a picture */
} ElevatorShades;
CHECK_SIZEOF(ElevatorShades, 0x48);

/* On the platform. */
static Vec4 sBackPoints[4] = {
    {-2050.0f, -44998.0f, -14000.0f, 1.0f}, {2050.0f, -44998.0f, -14000.0f, 1.0f},
    {-2050.0f, -44998.0f, -13550.0f, 1.0f}, {2050.0f, -44998.0f, -13550.0f, 1.0f}
};
static Vec4 sSidePoints[4] = {
    {1740.0f, -44998.0f, -13750.0f, 1.0f}, {2100.0f, -44998.0f, -14200.0f, 1.0f},
    {1740.0f, -44998.0f, -9746.0f, 1.0f}, {2100.0f, -44998.0f, -10196.0f, 1.0f}
};
static Vec4 sPlainPoints[4] = {
    {-2020.0f, -44995.0f, -14000.0f, 1.0f}, {2020.0f, -44995.0f, -14000.0f, 1.0f},
    {-2020.0f, -44995.0f, -10496.0f, 1.0f}, {2020.0f, -44995.0f, -10496.0f, 1.0f}
};

static void ElevatorShadesUpdate(ElevatorShades* self) {
    f32 way = (self->mTop->y - self->mMatrix->mRow[3].y) / 1000.0f;     /* meters */
    PrimVertex* vertex;
    s32 alpha;
    s32 i;

    if (way < 1.0f) {
        alpha = 96.0f * (1.0f - way);
        self->mSide->mBuffer ^= 1;
        vertex = self->mSide->mVertices[self->mSide->mBuffer];
        i = 4;
        while (--i >= 0) {
            vertex->a = alpha;
            vertex++;
        }
        self->mBack->mBuffer ^= 1;
        vertex = self->mBack->mVertices[self->mBack->mBuffer];
        i = 4;
        while (--i >= 0) {
            vertex->a = alpha;
            vertex++;
        }
    }
    if (way < 12.2f) {
        if (0.0f == way) {
            self->mPlain->mFlags |= 0x3000;
        } else {
            self->mPlain->mFlags &= ~0x3000;
            self->mPlain->mBuffer ^= 1;
            vertex = self->mPlain->mVertices[self->mPlain->mBuffer];
            alpha = 64.0f * (way > 1.0f ? 1.0f : way);
            i = 4;
            while (--i >= 0) {
                vertex->a = alpha;
                vertex++;
            }
        }
    }
}

static void ElevatorShadesEnd(ElevatorShades* self) {
    if (self->mSide != NULL) {
        PrimDelete(self->mSide);
    }
    if (self->mBack != NULL) {
        PrimDelete(self->mBack);
    }
    if (self->mPlain != NULL) {
        PrimDelete(self->mPlain);
    }
}

static s32 ElevatorShadesInit(ElevatorShades* self, Matrix* matrix, Vec4* top) {
    self->mTop = top;
    self->mMatrix = matrix;
    if ((self->mSide = fn_7F33BF18(1, 0x7E2989, 0x44, 0x7F7F7F)) == NULL) {
        return Complain("Fail make Prim(no memory) : NewPutElevator\n");
    }
    self->mSide->mParent = matrix;
    memcpy(self->mSide->mPoints[0], sSidePoints, sizeof(sSidePoints));
    memcpy(self->mSide->mPoints[1], sSidePoints, sizeof(sSidePoints));
    if ((self->mBack = fn_7F33BF18(1, 0x6E2989, 0x44, 0x7F7F7F)) == NULL) {
        return Complain("Fail make Prim(no memory) : NewPutElevator\n");
    }
    self->mBack->mParent = matrix;
    memcpy(self->mBack->mPoints[0], sBackPoints, sizeof(sBackPoints));
    memcpy(self->mBack->mPoints[1], sBackPoints, sizeof(sBackPoints));
    if ((self->mPlain = fn_7F33BF18(1, 0, 0x44, 0x0F0F0F)) == NULL) {
        return Complain("Fail make Prim(no memory) : NewPutElevator\n");
    }
    self->mPlain->mParent = matrix;
    memcpy(self->mPlain->mPoints[0], sPlainPoints, sizeof(sPlainPoints));
    memcpy(self->mPlain->mPoints[1], sPlainPoints, sizeof(sPlainPoints));
    return 0;
}

void* fn_7F3444BC(Matrix* matrix, Vec4* top) {
    ElevatorShades* self = ActorNew(6, 0x2000, sizeof(ElevatorShades), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ElevatorShadesUpdate, (ActorFunc)ElevatorShadesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ElevatorShadesInit(self, matrix, top) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
