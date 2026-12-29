#include "Game/SmokeRows.h"
#include "Engine/Matrix.h"
#include "Sdk/MTX.h"

static f32 sShift;                  /* 0 to 1: how far the places have moved on to the next ones */

static void SmokeRowsPlace(SmokeRows* self, DriftSmoke** smokes, Vec4* first, Vec4* last) {
    Matrix matrix;                  /* the game's mistake: only its place is set. The smoke needs no more */
    Vec4 way;
    Vec4 step;
    Vec4 from;
    Vec4 to;
    Vec4 at;
    s32 i;

    step.x = self->mMatrix.mRow[3].x;
    step.y = self->mMatrix.mRow[3].y;
    step.z = self->mMatrix.mRow[3].z;
    MatrixApply(&self->mMatrix, first, &from);
    PSVEC4Add(&step, &from, &from);
    MatrixApply(&self->mMatrix, last, &to);
    PSVEC4Add(&step, &to, &to);
    PSVEC4Subtract(&to, &from, &way);
    PSVEC4Scale(&way, &step, 1.0f / 7.0f);
    PSVEC4Scale(&step, &step, sShift);
    PSVEC4Subtract(&from, &step, &from);
    if ((sShift += 0.1f) > 1.0f) {
        sShift -= 1.0f;
    }
    for (i = 0; i < kRowSmokes; i++) {
        PSVEC4Scale(&way, &step, i / 7.0f);
        PSVEC4Add(&from, &step, &at);
        matrix.mRow[3].x = at.x;
        matrix.mRow[3].y = at.y;
        matrix.mRow[3].z = at.z;
        ActorSend(smokes[i], 0x8000, (s32)&matrix);
    }
}

void SmokeRowsUpdate(SmokeRows* self) {
    Vec4 from, to;

    SmokeRowsPlace(self, self->mRight, &self->mFrom, &self->mTo);
    from = self->mFrom;
    to = self->mTo;
    from.x = -from.x;
    to.x = -to.x;
    SmokeRowsPlace(self, self->mLeft, &from, &to);
}

void SmokeRowsEnd(SmokeRows* self) {
}

s32 SmokeRowsMessage(void* p, s32 message, s32 value) {
    SmokeRows* self = p;

    switch (message) {
    case 0: {
        s32 i;

        for (i = 0; i < kRowSmokes; i++) {
            DriftSmokeTurnOn(self->mRight[i], 1);
            DriftSmokeTurnOn(self->mLeft[i], 1);
        }
        break;
    }
    case 1: {
        s32 i;

        for (i = 0; i < kRowSmokes; i++) {
            DriftSmokeTurnOn(self->mRight[i], 0);
            DriftSmokeTurnOn(self->mLeft[i], 0);
        }
        break;
    }
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

SmokeRows* NewSmokeRows(Matrix* at, u32 color) {
    SmokeRows* self = ActorNew(6, kActorNoLowMemory, sizeof(SmokeRows), 0);
    s32 i;

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeRowsUpdate, (ActorFunc)SmokeRowsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mFrom.x = 2200.0f;
        self->mFrom.y = -550.0f;
        self->mFrom.z = 2800.0f;
        self->mFrom.w = 0.0f;
        self->mTo.x = 2200.0f;
        self->mTo.y = -550.0f;
        self->mTo.z = -2600.0f;
        self->mTo.w = 0.0f;
        for (i = 0; i < kRowSmokes; i++) {
            self->mRight[i] = NewDriftSmoke(i < 2 ? 45 : 15, i * 60 + 90, 0x14E6C8C8);
            DriftSmokeTurnOn(self->mRight[i], 0);
            self->mLeft[i] = NewDriftSmoke(i < 2 ? 45 : 15, i * 60 + 90, 0x14E6C8C8);
            DriftSmokeTurnOn(self->mLeft[i], 0);
            ActorLink(self, self->mRight[i]);
            ActorLink(self, self->mLeft[i]);
        }
        ActorSetMessage(self, SmokeRowsMessage);
    }
    return self;
}
