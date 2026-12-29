#include "Game/ShotTracers.h"
#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Game/Camera.h"
#include "Game/StreakMath.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Tracers: strips that fly 999 mm a frame along the matrix' z and are up to 1000 mm long. */

enum { kTracers = 32, kCorners = 8 };

typedef struct ShotTracers {
    Actor mActor;                   /* 0x000 */
    f32 mColor[4];                  /* 0x030  alpha, blue, green, red */
    Matrix* mAt;                    /* 0x040 */
    f32 mFrames;                    /* 0x044  how long each flies */
    s32 mIsOn[kTracers];            /* 0x048 */
    f32 mTimes[kTracers];           /* 0x0C8 */
    f32 mStep;                      /* 0x148 */
    f32 mSpeed;                     /* 0x14C  1 */
    Vec4 mFronts[kTracers];         /* 0x150 */
    Vec4 mBacks[kTracers];          /* 0x350 */
    Vec4 mWays[kTracers];           /* 0x550  a frame's */
    Matrix mMatrix;                 /* 0x750 */
    Prim* mPrims[kTracers];         /* 0x790 */
    Vec4 mPlace;                    /* 0x810  only for the update's own use */
    u8 x820_[0x40];
} ShotTracers;
CHECK_SIZEOF(ShotTracers, 0x860);

/* u, v of the corners */
static f32 kPictures[kCorners][2] = {
    {0.0f, 0.0f}, {0.0f, 1.0f},
    {0.5f, 0.0f}, {0.5f, 1.0f},
    {0.5f, 0.0f}, {0.5f, 1.0f},
    {0.5f, 0.0f}, {0.5f, 1.0f},
};

static void ShotTracersFire(ShotTracers* self) {
    s32* isOn;
    Vec4* points;
    s32 i, k;

    isOn = self->mIsOn;
    PSMTX44Copy(self->mAt, &self->mMatrix);
    for (i = 0; i < kTracers; i++, isOn++) {
        if (!*isOn) {
            points = self->mPrims[i]->mPoints[0];
            self->mFronts[i] = self->mMatrix.mRow[3];
            self->mBacks[i] = self->mMatrix.mRow[3];
            PSVEC4Scale(&self->mMatrix.mRow[2], &self->mWays[i], 999.0f);
            for (k = 0; k < kCorners; k++) {
                *points = self->mFronts[i];
                points->w = 1.0f;
                points++;
            }
            memcpy(self->mPrims[i]->mPoints[1], self->mPrims[i]->mPoints[0], kCorners * sizeof(Vec4));
            self->mTimes[i] = 0.0f;
            *isOn = 1;
            self->mPrims[i]->mHidden &= ~0x3000;
            break;
        }
    }
}

static void ShotTracersUpdate(ShotTracers* self) {
    Vec4 side, other;
    s32 i;
    s32* isOn;
    Vec4* points;
    Vec4* front;
    Vec4* back;
    Vec4* eye;
    f32 width;

    self->mStep = lbl_7F47E5D0 * self->mSpeed;
    eye = &ViewCamera(0)->mEye;
    isOn = self->mIsOn;
    for (i = 0; i < kTracers; i++, isOn++) {
        if (*isOn) {
            if (self->mPrims[i]->mHidden & 0x3000) {
                *isOn = 0;
            } else {
                self->mPrims[i]->mBuffer ^= 1;
                front = &self->mFronts[i];
                points = self->mPrims[i]->mPoints[self->mPrims[i]->mBuffer];
                back = &self->mBacks[i];
                if (self->mTimes[i] > self->mFrames) {
                    self->mPrims[i]->mHidden |= 0x3000;
                } else {
                    PSVECScale(&self->mWays[i], &self->mPlace, self->mStep);
                    PSVEC4Add(front, &self->mPlace, front);
                    if (VecApart(front, back) > 1000.0f) {
                        VecTowards(back, back, front, 1000.0f);
                    }
                    VecMix(&self->mPlace, front, back, 0.5f);
                    self->mPlace.w = 1.0f;
                    width = 0.0025f * VecApart(&self->mPlace, eye);
                    VecAcross(&side, front, back, eye, 3.0f + width);
                    PSVECScale(&side, &other, -1.0f);
                    PSVEC4Add(front, &side, &points[0]);
                    PSVEC4Add(front, &other, &points[1]);
                    VecMix(&self->mPlace, front, back, 0.05f);
                    PSVEC4Add(&self->mPlace, &side, &points[2]);
                    PSVEC4Add(&self->mPlace, &other, &points[3]);
                    VecMix(&self->mPlace, front, back, 0.5f);
                    PSVEC4Add(&self->mPlace, &side, &points[4]);
                    PSVEC4Add(&self->mPlace, &other, &points[5]);
                    PSVEC4Add(back, &side, &points[6]);
                    PSVEC4Add(back, &other, &points[7]);
                    self->mTimes[i] += self->mStep;
                }
            }
        }
    }
}

static void ShotTracersEnd(ShotTracers* self) {
    s32 i;

    for (i = 0; i < kTracers; i++) {
        PrimDelete(self->mPrims[i]);
    }
}

static s32 ShotTracersMessage(ShotTracers* self, s32 message, s32 value) {
    switch (message) {
    case 2:
        ShotTracersFire(self);
        break;
    case 3:
        self->mFrames = ((s32*)value)[1];
        break;
    case 0:
    case 1:
    case 0x8000:
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 ShotTracersInit(ShotTracers* self, Matrix* at, s32 color) {
    s32 i, k;
    Texture* texture;
    Prim* prim;
    Vec4* points;
    PrimVertex* vertices;

    if (at == NULL) {
        return -1;
    }
    self->mAt = at;
    PSMTX44Copy(self->mAt, &self->mMatrix);
    ColorToFloats(self->mColor, color, 2);
    self->mFrames = 32.0f;
    texture = TextureFind(0x6676D0);
    for (i = 0; i < kTracers; i++) {
        prim = self->mPrims[i] = PrimNew(0x4B0002, 1, kCorners, 0);
        if (prim == NULL) {
            return -1;
        }
        PrimSetTexture(prim, texture);
        prim->mAlpha = 0x48;
    }
    self->mSpeed = 1.0f;
    self->mStep = lbl_7F47E5D0 * self->mSpeed;
    for (i = 0; i < kTracers; i++) {
        prim = self->mPrims[i];
        points = prim->mPoints[0];
        vertices = prim->mVertices[0];
        self->mIsOn[i] = 0;
        self->mTimes[i] = 0.0f;
        self->mFronts[i] = lbl_7F493220;
        self->mBacks[i] = lbl_7F493220;
        self->mWays[i] = lbl_7F493220;
        for (k = 0; k < kCorners; k++) {
            *points++ = lbl_7F493220;
            vertices->u = (s32)(4096.0f * kPictures[k][0]);
            vertices->v = (s32)(4096.0f * kPictures[k][1]);
            vertices->q = 0x1000;
            if (k < 2) {
                vertices->mFlags = 0x8FFF;
            } else {
                vertices->mFlags = 0xFFF;
            }
            vertices->r = self->mColor[3];
            vertices->g = self->mColor[2];
            vertices->b = self->mColor[1];
            if (k < 6) {
                vertices->a = self->mColor[0];
            } else {
                vertices->a = 0;
            }
            vertices++;
        }
        memcpy(prim->mPoints[1], prim->mPoints[0], kCorners * sizeof(Vec4));
        memcpy(prim->mVertices[1], prim->mVertices[0], kCorners * sizeof(PrimVertex));
        self->mPrims[i]->mHidden |= 0x3000;
    }
    ActorSetMessage(self, (ActorMessageFunc)ShotTracersMessage);
    return 1;
}

void* NewShotTracers(Matrix* at, s32 color) {
    ShotTracers* self = ActorNew(9, kActorNoLowMemory, sizeof(ShotTracers), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShotTracersUpdate, (ActorFunc)ShotTracersEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ShotTracersInit(self, at, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
