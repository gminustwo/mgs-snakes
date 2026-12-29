#include "Engine/Actor.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/BodyLenses.h"
#include "Game/CurveTools.h"
#include "Game/ScreenLens.h"

/* Lenses (Game/ScreenLens.c) where a body's bones cross a level plane, two at a time that grow and shrink in turn. */

enum { kBones = 20, kLenses = 2 };

typedef struct BodyLenses {
    Actor mActor;                   /* 0x000 */
    s32 x30_;                       /* 0x030  0 */
    Vec4 mPlaces[kBones];           /* 0x034  where each bone meets the plane; their w is never set */
    s32 mCrosses[kBones];           /* 0x174  1: the plane is between its ends */
    Matrix mMatrices[kBones];       /* 0x1C4 */
    void* mLenses[kLenses][kBones]; /* 0x6C4 */
    u8 x764_[0x5C];
    Body* mBody;                    /* 0x7C0 */
    f32 mSizes[kBones];             /* 0x7C4  mm */
    f32 mScales[kLenses][kBones];   /* 0x814  0.8 to 1.2 */
    s32 mGrows[kLenses][kBones];    /* 0x8B4  0: shrinks */
    f32 mHeight;                    /* 0x954 */
    s32 mIsOn;                      /* 0x958 */
    f32 mSize;                      /* 0x95C  0.01 to 100 */
} BodyLenses;
CHECK_SIZEOF(BodyLenses, 0x960);

static void BodyLensesStep(BodyLenses* self) {
    /* the body's parts at both ends of each */
    s32 ends[kBones][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {2, 7}, {7, 8}, {8, 9}, {9, 10}, {2, 11}, {11, 12},
                           {0, 13}, {13, 14}, {14, 15}, {15, 16}, {0, 17}, {17, 18}, {18, 19}, {19, 20}};
    Vec4 from, to, way;             /* their w is never set */
    s32 words[2];
    s32 i, k;
    f32 slope, base;

    words[0] = 0;
    words[1] = 0;
    for (i = 0; i < kBones; i++) {
        Object* object = self->mBody->mObject;
        Matrix* first = &object->mParts[ends[i][0]].mMatrix;
        Matrix* last = &object->mParts[ends[i][1]].mMatrix;

        from.x = first->mRow[3].x;
        from.y = first->mRow[3].y;
        from.z = first->mRow[3].z;
        to.x = last->mRow[3].x;
        to.y = last->mRow[3].y;
        to.z = last->mRow[3].z;
        VectorSubtract(&way, &to, &from);
        /* hands, head and neck go on behind their joint */
        if (ends[i][1] == 10 || ends[i][1] == 6) {
            way.x *= 1.5f;
            way.y *= 1.5f;
            way.z *= 1.5f;
            VectorAdd(&to, &from, &way);
        } else if (ends[i][1] == 12) {
            way.x *= 2.0f;
            way.y *= 2.0f;
            way.z *= 2.0f;
            VectorAdd(&to, &from, &way);
        } else if (ends[i][1] == 11) {
            way.x *= 1.2f;
            way.y *= 1.2f;
            way.z *= 1.2f;
            VectorAdd(&to, &from, &way);
        }
        if (!way.x) {
            way.x = 0.00001f;
        }
        if (!way.z) {
            way.z = 0.00001f;
        }
        slope = way.y / way.x;
        if (!slope) {
            slope = 0.000001f;
        }
        base = to.y - slope * to.x;
        if (!base) {
            base = 0.000001f;
        }
        self->mPlaces[i].x = (self->mHeight - base) / slope;
        slope = way.y / way.z;
        if (!slope) {
            slope = 0.000001f;
        }
        base = to.y - slope * to.z;
        if (!base) {
            base = 0.000001f;
        }
        self->mPlaces[i].z = (self->mHeight - base) / slope;
        self->mPlaces[i].y = self->mHeight;
        self->mMatrices[i].mRow[3].x = self->mPlaces[i].x;
        self->mMatrices[i].mRow[3].y = self->mPlaces[i].y;
        self->mMatrices[i].mRow[3].z = self->mPlaces[i].z;
        self->mCrosses[i] = 0;
        for (k = 0; k < kLenses; k++) {
            ActorSend(self->mLenses[k][i], 1, (s32)words);
        }
        if (from.y > self->mHeight) {
            if (to.y < self->mHeight) {
                self->mCrosses[i] = 1;
                for (k = 0; k < kLenses; k++) {
                    ActorSend(self->mLenses[k][i], 0, (s32)words);
                }
            }
        } else if (to.y > self->mHeight) {
            self->mCrosses[i] = 1;
            for (k = 0; k < kLenses; k++) {
                ActorSend(self->mLenses[k][i], 0, (s32)words);
            }
        }
    }
    if (self->mIsOn == 0) {
        for (i = 0; i < kBones; i++) {
            for (k = 0; k < kLenses; k++) {
                ActorSend(self->mLenses[k][i], 1, (s32)words);
            }
        }
    }
    for (i = 0; i < kBones; i++) {
        for (k = 0; k < kLenses; k++) {
            if (self->mGrows[k][i] != 0) {
                self->mScales[k][i] += 0.05;
                if (self->mScales[k][i] > 1.2f) {
                    self->mScales[k][i] = 1.2f;
                    self->mGrows[k][i] = 0;
                }
            } else {
                self->mScales[k][i] -= 0.05f;
                if (self->mScales[k][i] < 0.8f) {
                    self->mScales[k][i] = 0.8f;
                    self->mGrows[k][i] = 1;
                }
            }
            words[0] = 0;
            words[1] = self->mSize * (self->mSizes[i] * self->mScales[k][i]);
            ActorSend(self->mLenses[k][i], 2, (s32)words);
        }
    }
}

static void BodyLensesUpdate(BodyLenses* self) {
    BodyLensesStep(self);
    self->x30_ = 0;
}

static void BodyLensesEnd(BodyLenses* self) {
    self->x30_ = 0;
}

static void BodyLensesInit(BodyLenses* self, Body* body) {
    f32 sizes[kBones] = {200.0f, 200.0f, 150.0f, 100.0f, 100.0f, 100.0f, 150.0f, 100.0f, 100.0f, 70.0f,
                         200.0f, 100.0f, 170.0f, 150.0f, 100.0f, 70.0f, 170.0f, 150.0f, 100.0f, 100.0f};
    s32 i, k;

    self->mBody = body;
    self->mSize = 1.0f;
    TransformSet(&kIdentity);
    for (i = 0; i < kBones; i++) {
        self->mCrosses[i] = 0;
        TransformGet2(&self->mMatrices[i]);
        self->mSizes[i] = sizes[i];
        for (k = 0; k < kLenses; k++) {
            if (k != 0) {
                self->mScales[k][i] = 1.2f;
                self->mGrows[k][i] = 1;
            } else {
                self->mGrows[k][i] = 0;
                self->mScales[k][i] = 0.8f;
            }
            self->mLenses[k][i] = NewScreenLens(&self->mMatrices[i], self->mSize * (self->mSizes[i] * self->mScales[k][i]));
        }
    }
}

static s32 BodyLensesMessage(BodyLenses* self, s32 message, s32* words) {
    switch (message) {
    case 0:
        self->mIsOn = 1;
        break;
    case 1:
        self->mIsOn = 0;
        break;
    case 2:
        self->mHeight = words[1];
        break;
    case 3:
        self->mSize = (f32)words[1] / 100.0f;
        if (self->mSize < 0.01f) {
            self->mSize = 0.01f;
        } else if (self->mSize > 100.0f) {
            self->mSize = 100.0f;
        }
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewBodyLenses(Body* body) {
    BodyLenses* self;

    if (body == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(BodyLenses), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BodyLensesUpdate, (ActorFunc)BodyLensesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        BodyLensesInit(self, body);
        ActorSetMessage(self, (ActorMessageFunc)BodyLensesMessage);
    }
    return self;
}
