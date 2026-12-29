#include "Engine/Actor.h"
#include "Engine/Instances.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/PutTools.h"
#include "Game/Status.h"
#include "Game/Walls.h"

/* The shadows of somebody's feet: two dark spots under them and, for each foot, one that lies away from the light. */

enum { kFeet = 2, kSpots = 2 * kFeet };
enum { kAlphaMost = 120, kAlphaStep = 4 };

typedef struct FootShadow {
    Actor mActor;                   /* 0x00 */
    Instances* mSpots;              /* 0x30  0, 1: below the feet; 2, 3: away from the light */
    Vec4 mLight;                    /* 0x34  follows the first row of mLighting */
    s32 mAlpha;                     /* 0x44 */
    s32 mFootAlphas[kFeet];         /* 0x48  below 0: comes back, and is drawn as if it were above */
    Matrix* mFeet[kFeet];           /* 0x50 */
    Control* mControl;              /* 0x58 */
    Lighting* mLighting;            /* 0x5C */
    s32* mIsShown;                  /* 0x60  or NULL */
} FootShadow;
CHECK_SIZEOF(FootShadow, 0x64);

/* What lays something flat on a floor that slopes. */
static void FloorMatrix(Matrix* to, const ControlWall* floor) {
    f32 x, y, z;
    f32 lengthX, lengthZ;

    *to = kIdentity;
    to->mRow[0].y = x = floor->mNormalX / 32000.0f;
    to->mRow[1].y = y = floor->mNormalY / 32000.0f;
    to->mRow[2].y = z = floor->mNormalZ / 32000.0f;
    lengthX = x < 0.001f && y < 0.001f ? 100.0f : sqrtf(x * x + y * y);
    lengthZ = z < 0.001f && y < 0.001f ? 100.0f : sqrtf(z * z + y * y);
    to->mRow[1].x = x / lengthX;
    to->mRow[0].x = -y / lengthX;
    to->mRow[1].z = z / lengthZ;
    to->mRow[2].z = -y / lengthZ;
}

static void FootShadowFall(FootShadow* self, Matrix* foot, f32 height, Matrix* to, s32* alpha) {
    f32 x = -self->mLight.x;
    f32 y = self->mLight.y;
    f32 z = -self->mLight.z;
    f32 length;
    Matrix floor;

    if (*alpha >= 0) {
        length = sqrtf(x * x + z * z);
        if (length > 0.0001f || y < 0.0f) {
            f32 sine, cosine, slope;

            if (length > 0.0f) {
                cosine = z / length;
                sine = x / length;
            } else {
                cosine = 0.0f;
                sine = 1.0f;
            }
            slope = 0.0f == y ? 2.0f : length / y < -2.0f ? -2.0f : length / y > 2.0f ? 2.0f : length / y;
            PSMTX44Copy(&kIdentity, to);
            to->mRow[0].x = cosine;
            to->mRow[2].z = cosine * slope;
            to->mRow[0].z = -sine;
            to->mRow[2].x = sine * slope;
            if (self->mControl->mFloor != NULL) {
                FloorMatrix(&floor, self->mControl->mFloor);
                PSMTX44Concat(to, &floor, to);
            }
            if (foot->mRow[3].y - height < 88.0f) {
                *alpha = *alpha >= kAlphaMost ? kAlphaMost : *alpha + kAlphaStep;
            } else {
                *alpha = *alpha > kAlphaStep ? *alpha - kAlphaStep : 0;
            }
        } else {
            *alpha *= -1;
        }
    } else {
        ++*alpha;
    }
    if (*alpha > self->mAlpha) {
        *alpha = self->mAlpha;
    }
    to->mRow[3].x = foot->mRow[3].x;
    to->mRow[3].y = height;
    to->mRow[3].z = foot->mRow[3].z;
}

/* As wide as the step. */
static void FootShadowPlace(FootShadow* self, f32 height, Matrix* spot1, Matrix* spot2) {
    Matrix* foot1 = self->mFeet[0];
    Matrix* foot2 = self->mFeet[1];
    f32 x = foot2->mRow[3].x - foot1->mRow[3].x;
    f32 z = foot2->mRow[3].z - foot1->mRow[3].z;
    Matrix floor;

    PSMTX44Copy(&kIdentity, spot1);
    PSMTX44Copy(&kIdentity, spot2);
    spot1->mRow[0].x = -(spot2->mRow[0].x = z / 400.0f);
    spot1->mRow[0].z = -(spot2->mRow[0].z = -x / 400.0f);
    spot1->mRow[2].z = -(spot2->mRow[2].z = z / 300.0f);
    spot1->mRow[2].x = -(spot2->mRow[2].x = x / 300.0f);
    if (self->mControl->mFloor != NULL) {
        FloorMatrix(&floor, self->mControl->mFloor);
        PSMTX44Concat(spot1, &floor, spot1);
        PSMTX44Concat(spot2, &floor, spot2);
    }
    spot1->mRow[3].x = foot1->mRow[3].x;
    spot1->mRow[3].z = foot1->mRow[3].z;
    spot1->mRow[3].y = height;
    spot2->mRow[3].y = 1.0f + height;
    spot2->mRow[3].x = foot2->mRow[3].x;
    spot2->mRow[3].z = foot2->mRow[3].z;
}

static void FootShadowUpdate(FootShadow* self) {
    s32 isOnGround, isShown;
    f32 height;

    if (GameStatus(0x10000000)) {
        isOnGround = 1;
    } else {
        isOnGround = !(self->mControl->mFlags & 2);
    }
    isShown = self->mIsShown != NULL ? *self->mIsShown : 1;
    if (isShown && isOnGround) {
        self->mAlpha = self->mAlpha >= kAlphaMost ? kAlphaMost : self->mAlpha + kAlphaStep;
    } else {
        self->mAlpha = self->mAlpha > kAlphaStep ? self->mAlpha - kAlphaStep : 0;
    }
    if (self->mAlpha == 0) {
        self->mSpots->mFlags |= kInstancesNotIn | kInstancesNotIn << 1;
        return;
    }
    self->mSpots->mFlags &= ~(kInstancesNotIn | kInstancesNotIn << 1);
    self->mSpots->mGroups = (s32)CurrentTexture(self->mControl->mMapBit);
    height = 5.0f + self->mControl->mGround;
    self->mLight.x += (self->mLighting->mPlaces.mRow[0].x - self->mLight.x) / 16.0f;
    self->mLight.y += (self->mLighting->mPlaces.mRow[0].y - self->mLight.y) / 16.0f;
    self->mLight.z += (self->mLighting->mPlaces.mRow[0].z - self->mLight.z) / 16.0f;
    FootShadowPlace(self, 1.0f + height, &self->mSpots->mInstances[0].mMatrix, &self->mSpots->mInstances[1].mMatrix);
    FootShadowFall(self, self->mFeet[0], 3.0f + height, &self->mSpots->mInstances[2].mMatrix, &self->mFootAlphas[0]);
    FootShadowFall(self, self->mFeet[1], 4.0f + height, &self->mSpots->mInstances[3].mMatrix, &self->mFootAlphas[1]);
    self->mSpots->mInstances[0].mAlpha = self->mSpots->mInstances[2].mAlpha =
        self->mFootAlphas[0] > 0 ? self->mFootAlphas[0] : -self->mFootAlphas[0];
    self->mSpots->mInstances[1].mAlpha = self->mSpots->mInstances[3].mAlpha =
        self->mFootAlphas[1] > 0 ? self->mFootAlphas[1] : -self->mFootAlphas[1];
}

static void FootShadowEnd(FootShadow* self) {
    if (self->mSpots != NULL) {
        InstancesHide(self->mSpots);
        InstancesFree(self->mSpots);
    }
}

static s32 FootShadowInit(FootShadow* self, Matrix* foot1, Matrix* foot2, Control* control, Lighting* lighting, s32* isShown) {
    Model* model;
    ModelPart* parts;
    s32 i;
    Instance* spot;

    self->mFeet[0] = foot1;
    self->mFeet[1] = foot2;
    self->mControl = control;
    self->mLighting = lighting;
    self->mIsShown = isShown;
    self->mAlpha = 0;
    self->mFootAlphas[0] = self->mAlpha;
    self->mFootAlphas[1] = self->mAlpha;
    self->mLight = lighting->mPlaces.mRow[0];
    model = ResourceGet(ResourceId(NameHash("foot_shadow_cm"), 'k'));
    if (model == NULL) {
        return Complain("Can't find 'foot_shadow_cm.kms' (not in data.cnf) : NewShadow\n");
    }
    parts = model->mLevel->mParts;
    if (parts[0].mMeshCount != 0) {
        if ((self->mSpots = InstancesNew(parts[0].mMeshes, 2, kSpots, 0, model)) == NULL) {
            return Complain("Can't make Comdl(May be no memory) : NewShadow\n");
        }
    } else {
        if ((self->mSpots = InstancesNew(parts[1].mMeshes, 2, kSpots, 0, model)) == NULL) {
            return Complain("Can't make Comdl(May be no memory) : NewShadow\n");
        }
    }
    InstancesShow(self->mSpots);
    spot = self->mSpots->mInstances;
    i = kSpots;
    while (--i >= 0) {
        spot->mMatrix = kIdentity;
        spot->r = spot->g = spot->b = 0x78;
        spot->mAlpha = 0;
        spot++;
    }
    return 0;
}

void* NewShadow(Matrix* part1, Matrix* part2, Control* control, Lighting* lighting, s32* isShown) {
    FootShadow* self = ActorNew(8, 0x2000, sizeof(FootShadow), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FootShadowUpdate, (ActorFunc)FootShadowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FootShadowInit(self, part1, part2, control, lighting, isShown) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
