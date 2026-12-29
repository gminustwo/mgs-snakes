#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Shadow.h"
#include "Game/GunSpot.h"

/* What the lamp on a gun shines on: a spot light that follows the gun, and the shadows it casts. */

/* The shadow lies over the actor's last fields: both were once made for a shorter Actor (a guess). It has no children and gets no
   messages, so nothing comes of it. */
typedef struct GunSpot {
    union {
        Actor mActor;               /* 0x000 */
        struct {
            u8 x00_[0x20];
            Shadow mShadow;         /* 0x020  mDirection: 0x15C */
        } mCast;
    };
    Matrix* mAt;                    /* 0x16C */
    f32 mInner;                     /* 0x170  not used */
    f32 mOuter;                     /* 0x174  not used */
    f32 mRange;                     /* 0x178 */
    f32 mAngle;                     /* 0x17C  taken as an angle, but the caller gives a cosine. The game's mistake (a guess) */
} GunSpot;
CHECK_OFFSETOF(GunSpot, mAt, 0x16C);
CHECK_SIZEOF(GunSpot, 0x180);

#define SPOT_SHADOW(self) (&(self)->mCast.mShadow)

static void GunSpotUpdate(GunSpot* self) {
    static const Vec4 kLampPlace = {0.0f, -300.0f, 0.0f, 1.0f};
    f32 sine;

    SPOT_SHADOW(self)->mMatrix = *self->mAt;
    MatrixApply(&SPOT_SHADOW(self)->mMatrix, &kLampPlace, &SPOT_SHADOW(self)->mMatrix.mRow[3]);
    SPOT_SHADOW(self)->mMatrix.mRow[1] = self->mAt->mRow[2];
    SPOT_SHADOW(self)->mMatrix.mRow[2] = self->mAt->mRow[1];
    SPOT_SHADOW(self)->mMatrix.mRow[2].x *= -1.0f;
    SPOT_SHADOW(self)->mMatrix.mRow[2].y *= -1.0f;
    SPOT_SHADOW(self)->mMatrix.mRow[2].z *= -1.0f;
    SPOT_SHADOW(self)->mReach = self->mRange;
    sine = sinf(self->mAngle);
    SPOT_SHADOW(self)->mZoom = cosf(self->mAngle) / sine;
    LightAddSpot(&SPOT_SHADOW(self)->mMatrix.mRow[3], &SPOT_SHADOW(self)->mMatrix.mRow[2], self->mRange, 1.0f,
                 cosf(self->mAngle), SPOT_SHADOW(self)->mColor, 0x100);
}

static void GunSpotEnd(GunSpot* self) {
    ShadowHide(SPOT_SHADOW(self));
}

static s32 GunSpotInit(GunSpot* self, Matrix* at, u32 color, f32 inner, f32 outer, f32 range) {
    f32 sine;

    self->mAt = at;
    self->mInner = inner;
    self->mOuter = outer;
    self->mRange = range;
    self->mAngle = outer;
    SPOT_SHADOW(self)->mMatrix = *at;
    ShadowShow(SPOT_SHADOW(self));
    SPOT_SHADOW(self)->mReach = range;
    sine = sinf(self->mAngle);
    SPOT_SHADOW(self)->mZoom = cosf(self->mAngle) / sine;
    SPOT_SHADOW(self)->mColor = color;
    SPOT_SHADOW(self)->mGroups[0] = 0x56C7D;
    return 0;
}

void* fn_7F2D0694(Matrix* at, u32 color, f32 inner, f32 outer, f32 range) {
    GunSpot* self = ActorNew(8, 0x2000, sizeof(GunSpot), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GunSpotUpdate, (ActorFunc)GunSpotEnd);
        if (GunSpotInit(self, at, color, inner, outer, range) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
