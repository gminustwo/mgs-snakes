#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Texture.h"
#include "Game/Control.h"
#include "Game/PairMath.h"
#include "Game/PairSine.h"
#include "Game/ShadowWalls.h"
#include "Game/WallShadows.h"
#include "Runtime/String.h"

/* Game/WallShadows.h. They are transparent, so it matters which is drawn first: that seems to go by the place of their textures' archives in
   the engine's list, and this file moves the archives about in it. */

#define PI PAIR_PI

#ifndef __MWERKS__
#define fmaf __builtin_fmaf
#endif

enum { kThings = 8, kShadowSets = 16 };

enum { kThingHidden = 1 };                      /* ShadowThing.mFlags */
enum { kShadowsHidden = 1, kShadowsSlant = 2 }; /* WallShadows.mFlags */

/* What goes with the body. */
typedef struct ShadowThing {
    Body* mBody;                    /* 0x00  NULL: none */
    Model* mModel;                  /* 0x04  of its shadow */
    s32 mPartCount;                 /* 0x08 */
    s32 mFlags;                     /* 0x0C */
    s32 mNumber;                    /* 0x10  by which messages name it */
    Object* mShadows[kShadowWalls]; /* 0x14 */
    s32 mTextureSet;                /* 0x24  of its shadows */
} ShadowThing;
CHECK_SIZEOF(ShadowThing, 0x28);

typedef struct WallShadows {
    Actor mActor;                   /* 0x000 */
    Body* mBody;                    /* 0x030 */
    Model* mModel;                  /* 0x034  of its shadow */
    Vec4 mLight;                    /* 0x038  where the light is */
    s32 mPartCount;                 /* 0x048 */
    Object* mShadows[kShadowWalls]; /* 0x04C  one for each wall */
    s32 mFlags;                     /* 0x05C */
    f32 mSlant;                     /* 0x060  radians */
    s16 mColor[4];                  /* 0x064 */
    ShadowThing mThings[kThings];   /* 0x06C */
    f32 mGap;                       /* 0x1AC  between the shadows on a wall */
    f32 mThickness;                 /* 0x1B0  of a shadow, in parts of the model's */
    s32 mAdded;                     /* 0x1B4  things that came since the last frame */
} WallShadows;
CHECK_SIZEOF(WallShadows, 0x1B8);

/* The textures that shadows use, with the number of the bodies' shadows that do. */
typedef struct ShadowSet {
    s32 mTextureSet;                /* 0x0 */
    s32 mCount;                     /* 0x4 */
} ShadowSet;

static ShadowSet sSets[kShadowSets];

static void VecMax(Vec4* to, Vec4* a, Vec4* b) {
    to->x = a->x < b->x ? b->x : a->x;
    to->y = a->y < b->y ? b->y : a->y;
    to->z = a->z < b->z ? b->z : a->z;
    to->w = a->w < b->w ? b->w : a->w;
}

static void VecMin(Vec4* to, Vec4* a, Vec4* b) {
    to->x = a->x < b->x ? a->x : b->x;
    to->y = a->y < b->y ? a->y : b->y;
    to->z = a->z < b->z ? a->z : b->z;
    to->w = a->w < b->w ? a->w : b->w;
}

/* a matrix turned about its own x, as MatrixTurnX does it */
static void TurnX(register Matrix* to, const register Matrix* from, f32 angle) {
    f32 pair[4];
    register f32* turn = pair;

    PairSineAndCosine(turn, angle);
#ifdef __MWERKS__
    asm volatile {
        psq_l f3, 0(turn), 0, 0
        psq_l f0, 16(from), 0, 0
        psq_l f1, 32(from), 0, 0
        ps_neg f4, f3
        ps_muls1 f2, f0, f3
        psq_l f5, 0(from), 0, 0
        ps_madds0 f2, f1, f3, f2
        psq_st f2, 16(to), 0, 0
        ps_muls0 f2, f0, f4
        psq_l f0, 24(from), 0, 0
        ps_madds1 f2, f1, f3, f2
        psq_l f1, 40(from), 0, 0
        psq_st f2, 32(to), 0, 0
        ps_muls1 f2, f0, f3
        psq_st f5, 0(to), 0, 0
        ps_madds0 f2, f1, f3, f2
        psq_l f5, 8(from), 0, 0
        psq_st f2, 24(to), 0, 0
        ps_muls0 f2, f0, f4
        psq_l f0, 48(from), 0, 0
        psq_st f5, 8(to), 0, 0
        ps_madds1 f2, f1, f3, f2
        psq_l f1, 56(from), 0, 0
        psq_st f2, 40(to), 0, 0
        psq_st f0, 48(to), 0, 0
        psq_st f1, 56(to), 0, 0
    }
#else
    {
        const f32* y = &from->mRow[1].x;
        const f32* z = &from->mRow[2].x;
        s32 i;

        for (i = 0; i < 4; i++) {
            f32 a = y[i], b = z[i];

            (&to->mRow[1].x)[i] = fmaf(b, turn[0], a * turn[1]);
            (&to->mRow[2].x)[i] = fmaf(b, turn[1], a * -turn[0]);
        }
        to->mRow[0] = from->mRow[0];
        to->mRow[3] = from->mRow[3];
    }
#endif
}

/* how far apart two points are */
static f32 PointsDistance(const register Vec4* a, const register Vec4* b) {
#ifdef __MWERKS__
    register f32 half = 0.5f, three = 3.0f;

    asm {
        psq_l f1, 0(a), 0, 0
        psq_l f2, 0(b), 0, 0
        psq_l f0, 8(a), 1, 0
        ps_sub f1, f1, f2
        psq_l f2, 8(b), 1, 0
        ps_sub f0, f0, f2
        ps_mul f1, f1, f1
        ps_sum0 f1, f1, f1, f1
        ps_madd f1, f0, f0, f1
        frsqrte f0, f1
        fmuls f2, f0, f0
        fmuls f0, f0, half
        fnmsubs f2, f1, f2, three
        fmuls f0, f0, f2
        fmuls f1, f1, f0
    }
#else
    f32 x = a->x - b->x, y = a->y - b->y, z = a->z - b->z;
    f32 square = fmaf(z, z, x * x + y * y);
    f32 root = __builtin_ppc_frsqrte(square);
    f32 part = -fmaf(square, root * root, -3.0f);

    return square * (root * 0.5f * part);
#endif
}

/* the cosine of the angle between two vectors */
static f32 VecCosine(const register Vec4* a, const register Vec4* b) {
#ifdef __MWERKS__
    register f32 half = 0.5f, three = 3.0f;

    asm {
        psq_l f1, 0(a), 0, 0
        psq_l f2, 0(b), 0, 0
        ps_mul f4, f1, f1
        lfs f0, 8(a)
        ps_mul f5, f2, f2
        lfs f3, 8(b)
        ps_mul f1, f1, f2
        ps_madd f6, f0, f0, f4
        ps_madd f7, f3, f3, f5
        ps_madd f0, f0, f3, f1
        ps_sum0 f6, f6, f6, f4
        ps_sum0 f7, f7, f7, f5
        ps_sum0 f1, f0, f0, f1
        fmuls f4, f6, f7
        frsqrte f2, f4
        fmuls f3, f2, f2
        fmuls f5, f2, half
        fnmsubs f3, f3, f4, three
        fmul f2, f3, f5
        fmul f1, f1, f2
    }
#else
    f32 squareA = fmaf(a->z, a->z, a->x * a->x) + a->y * a->y;
    f32 squareB = fmaf(b->z, b->z, b->x * b->x) + b->y * b->y;
    f32 both = fmaf(a->z, b->z, a->x * b->x) + a->y * b->y;
    f32 square = squareA * squareB;
    f32 root = __builtin_ppc_frsqrte(square);
    f32 part = -fmaf(root * root, square, -3.0f);

    return both * ((f64)part * (root * 0.5f));
#endif
}

/* a turn about an axis */
static void TurnAbout(Matrix* to, Vec4* axis, f32 angle) {
    f32 pair[2];
    f32 z;
    f32 xy;
    f32 y;
    f32 x;

    PairSineAndCosine(pair, angle);
    x = axis->x;
    y = axis->y;
    z = axis->z;
    xy = x * y;
    to->mRow[0].x = (1.0f - pair[1]) * (x * x) + pair[1];
    to->mRow[0].y = (1.0f - pair[1]) * xy + z * pair[0];
    to->mRow[0].z = (1.0f - pair[1]) * (x * z) - y * pair[0];
    to->mRow[0].w = 0.0f;
    to->mRow[1].x = (1.0f - pair[1]) * xy - z * pair[0];
    to->mRow[1].y = (1.0f - pair[1]) * (y * y) + pair[1];
    to->mRow[1].z = (1.0f - pair[1]) * (y * z) + x * pair[0];
    to->mRow[1].w = 0.0f;
    to->mRow[2].x = (1.0f - pair[1]) * (z * x) + y * pair[0];
    to->mRow[2].y = (1.0f - pair[1]) * (z * y) - x * pair[0];
    to->mRow[2].z = (1.0f - pair[1]) * (z * z) + pair[1];
    to->mRow[2].w = 0.0f;
    to->mRow[3] = lbl_7F493220;
}

typedef struct Ray {
    Vec4 mFrom;                     /* 0x00 */
    Vec4 mWay;                      /* 0x10 */
} Ray;

/* Where a ray meets a plane. 0: it does, 1: only backwards, -1: it runs along it, and there is no place */
static s32 RayMeetsPlane(Vec4* to, const Ray* ray, const Plane* plane) {
    f32 slope = PSVECDotProduct(&plane->mNormal, &ray->mWay);
    f32 way;

    if (AbsF(slope) < 0.000001f) {
        return -1;
    }
    way = -(plane->mDistance + PSVECDotProduct(&plane->mNormal, &ray->mFrom)) / slope;
    PairScale(to, &ray->mWay, way);
    PairAdd(to, to, &ray->mFrom);
    return !(0.0f <= way);
}

static s32 IsShadowSet(s32 textureSet) {
    s32 i;

    for (i = 0; i < kShadowSets; i++) {
        if (sSets[i].mCount > 0 && sSets[i].mTextureSet == textureSet) {
            return 1;
        }
    }
    return 0;
}

/* a body's shadow; < 0: it didn't work */
static s32 MakeShadow(WallShadows* self, Object** out, Model* model) {
    Object* object;
    TextureArchive* mine;
    s32 left;
    TextureArchive** archive;
    s32 i;
    s32 isNew;

    *out = object = ObjectNew(model, 0x80800020, 0);
    object->x14c_ |= 2;             /* the game's mistake: before it looks whether there is one */
    if (object == NULL) {
        return -1;
    }
    ObjectShow(object);
    object->mFlags |= 0xF000;
    object->mMatrix = kIdentity;
    object->mColor.r = self->mColor[0];
    object->mColor.g = self->mColor[1];
    object->mColor.b = self->mColor[2];
    object->mColor.a = self->mColor[3];
    object->mAlpha = 0x44;

    isNew = 0;
    for (i = 0; i < kShadowSets; i++) {
        if (object->mTextureSet == sSets[i].mTextureSet) {
            sSets[i].mCount++;
            break;
        }
    }
    if (i >= kShadowSets) {
        for (i = 0; i < kShadowSets; i++) {
            if (sSets[i].mCount == 0) {
                sSets[i].mTextureSet = object->mTextureSet;
                isNew = 1;
                sSets[i].mCount = 1;
                break;
            }
        }
        if (i >= kShadowSets) {
            return -1;
        }
    }
    if (isNew) {
        /* its archive goes behind the next shadows' ones in the list, or to the end */
        archive = gTextureArchives;
        for (left = gTextureArchiveCount; left > 0; left--) {
            if ((s32)(*archive)->mName == object->mTextureSet) {
                mine = *archive;
                break;
            }
            archive++;
        }
        if (left > 0) {
            for (; left > 1; left--) {
                if (IsShadowSet(archive[0]->mName) && !IsShadowSet(archive[1]->mName) && archive[0] != mine) {
                    break;
                }
                archive[0] = archive[1];
                archive++;
            }
            *archive = mine;
        }
    }
    return 0;
}

/* whom a name belongs to, on the current map */
static Control* FindControl(u32 name) {
    s32 i;
    Control** control;
    s32 maps;
    Control* found;

    control = gControls;
    i = gControlCount;
    maps = gTextureSet;
    for (; i > 0; i--) {
        found = *control;
        if (found->mName == name && (found->mMapBit & maps)) {
            return found;
        }
        control++;
    }
    return NULL;
}

static s32 AddThing(WallShadows* self, u32 name, s32 model, s32 number) {
    ShadowThing* thing = self->mThings;
    Control* control;
    s32 i;

    for (i = 0; i < kThings; i++) {
        if (thing->mBody == NULL) {
            break;
        }
        thing++;
    }
    if (i >= kThings) {
        return -1;
    }
    control = FindControl(name);
    if (control == NULL || (thing->mBody = control->mBody) == NULL) {
        return -1;
    }
    thing->mModel = ResourceGet(ResourceId(model, 'k'));
    if (thing->mModel == NULL) {
        return -1;
    }
    if (thing->mModel->mSkeleton != 0) {
        thing->mPartCount = thing->mModel->mSkeleton;
    } else {
        thing->mPartCount = thing->mModel->mTurnCount;
    }
    thing->mNumber = number;
    self->mAdded++;
    return 0;
}

/* The shadow of a thing. The first one of its textures puts their archive, and the thing itself, where they belong; < 0: it didn't work */
static s32 MakeThingShadow(WallShadows* self, Object** out, Model* model) {
    Object* object;
    TextureArchive* mine;
    TextureArchive** archive;
    ShadowThing hold;
    s32 other;                      /* the texture set that its own goes to */
    s32 i, k, left, found, best;
    s32 last;                       /* the last thing that was there before */

    *out = object = ObjectNew(model, 0x800020, 0);
    object->x14c_ |= 2;             /* as above */
    if (object == NULL) {
        return -1;
    }
    ObjectShow(object);
    object->mFlags |= 0xF000;
    object->mMatrix = kIdentity;
    object->mColor.r = self->mColor[0];
    object->mColor.g = self->mColor[1];
    object->mColor.b = self->mColor[2];
    object->mColor.a = self->mColor[3];
    object->mAlpha = 0x44;
    mine = NULL;
    other = 0;

    for (i = 0; i < kThings; i++) {
        if (self->mThings[i].mModel == model) {
            found = 0;
            for (k = 0; k < kShadowWalls; k++) {
                if (self->mThings[i].mShadows[k] == object) {
                    found = 1;
                    self->mThings[i].mTextureSet = object->mTextureSet;
                }
            }
            if (found) {
                for (k = 0; k < kShadowWalls; k++) {
                    if (self->mThings[i].mShadows[k] != NULL && self->mThings[i].mShadows[k] != object) {
                        return 0;
                    }
                }
            }
        }
    }

    if (self->mModel != model) {
        for (i = 0; i < kThings; i++) {
            if (self->mThings[i].mTextureSet == object->mTextureSet) {
                for (k = 0; k < kShadowWalls; k++) {
                    if (self->mThings[i].mShadows[k] != NULL && self->mThings[i].mShadows[k] != object) {
                        goto sorted;
                    }
                }
            }
        }
        for (i = 0; i < kThings - 1; i++) {
            if (self->mThings[i + 1].mBody == NULL) {
                break;
            }
        }
        if (i < self->mAdded) {
            archive = gTextureArchives;
            for (left = gTextureArchiveCount; left > 0; left--) {
                if (IsShadowSet((*archive)->mName)) {
                    other = (*archive)->mName;
                }
                archive++;
            }
        } else {
            last = i - self->mAdded;
            for (k = 0; k < kShadowWalls; k++) {
                if (self->mThings[last].mShadows[k] != NULL) {
                    other = self->mThings[last].mTextureSet;
                }
            }
            self->mAdded--;
            if (gTextureSet == 0x40000000 && object->mTextureSet == 0x49E8C3) {
                archive = gTextureArchives;
                for (left = gTextureArchiveCount; left > 0; left--) {
                    if ((s32)(*archive)->mName == other) {
                        break;
                    }
                    archive++;
                }
                for (; left > 0; left--) {
                    if (!IsShadowSet((*archive)->mName)) {
                        other = (*archive)->mName;
                        break;
                    }
                    archive++;
                }
            }
        }
        if (other != object->mTextureSet) {
            found = 0;
            archive = gTextureArchives;
            for (left = gTextureArchiveCount; left > 0; left--) {
                if ((s32)(*archive)->mName == other) {
                    found = 1;
                }
                if ((s32)(*archive)->mName == object->mTextureSet) {
                    mine = *archive;
                    break;
                }
                archive++;
            }
            if (found == 1) {
                while ((s32)archive[-1]->mName != other) {
                    archive[0] = archive[-1];
                    archive--;
                }
                archive[0] = mine;
            } else {
                while ((s32)archive[0]->mName != other) {
                    archive[0] = archive[1];
                    archive++;
                }
                archive[0] = mine;
            }
        }
    }

sorted:
    best = 9999;
    for (i = 0; i < kThings - 1; i++) {
        if (self->mThings[i + 1].mBody == NULL) {
            break;
        }
    }
    if (i == 0) {
        for (k = 0; k < kShadowWalls; k++) {
            if (self->mShadows[k] != NULL && self->mShadows[k]->mTextureSet == object->mTextureSet) {
                best = 0;
            }
        }
    } else {
        for (i = 0; i < kThings; i++) {
            if (self->mThings[i].mTextureSet == object->mTextureSet) {
                best = i;
            }
        }
    }
    for (i = 0; i < kThings; i++) {
        for (k = 0; k < kShadowWalls; k++) {
            if (self->mThings[i].mShadows[k] == object) {
                goto found;
            }
        }
    }
found:
    hold = self->mThings[i];
    for (; i > best; i--) {
        self->mThings[i] = self->mThings[i - 1];
    }
    self->mThings[i] = hold;
    return 0;
}

static void HideThing(WallShadows* self, s32 number) {
    ShadowThing* thing = self->mThings;
    s32 i;

    for (i = 0; i < kThings; i++) {
        if (thing->mBody != NULL && thing->mNumber == number) {
            thing->mFlags |= kThingHidden;
        }
        thing++;
    }
}

static void ShowThing(WallShadows* self, s32 number) {
    ShadowThing* thing = self->mThings;
    s32 i;

    for (i = 0; i < kThings; i++) {
        if (thing->mBody != NULL && thing->mNumber == number) {
            thing->mFlags &= ~kThingHidden;
        }
        thing++;
    }
}

static void FreeShadow(Object* object) {
    s32 i;

    for (i = 0; i < kShadowSets; i++) {
        if (object->mTextureSet == sSets[i].mTextureSet) {
            if (sSets[i].mCount > 0) {
                sSets[i].mCount--;
            }
            break;
        }
    }
    ObjectHide(object);
    ObjectFree(object);
}

/* Throws every part of the body and of its things from the light onto each wall. A part that would land behind the light's way, more than 100
   off, isn't drawn. */
static void WallShadowsUpdate(WallShadows* self) {
    Matrix turn;                    /* to look at the body as the light does */
    Matrix flat;                    /* to press it onto the wall */
    Matrix inverse;
    Ray ray;
    Vec4 off, at, thingAt;
    Vec4* light = &self->mLight;
    ShadowWall* wall;
    Plane* plane;
    s32 k;
    Body* body;
    f32 cosine;
    s32 layer, i, w, hasBox;
    Object* shadow;
    s32 hit;

    if (self->mFlags & kShadowsHidden) {
        for (w = 0; w < kShadowWalls; w++) {
            if (self->mShadows[w] != NULL) {
                self->mShadows[w]->mFlags |= kObjectNotIn;
            }
            for (i = 0; i < kThings; i++) {
                if (self->mThings[i].mShadows[w] != NULL) {
                    self->mThings[i].mShadows[w]->mFlags |= kObjectNotIn;
                }
            }
        }
        return;
    }

    for (w = 0; w < kShadowWalls; w++) {
        body = self->mBody;
        shadow = self->mShadows[w];
        hasBox = 0;
        wall = ShadowWalls()[w];
        if (shadow == NULL) {
            if (wall == NULL) {
                continue;
            }
            if (MakeShadow(self, &self->mShadows[w], self->mModel) < 0) {
                ActorEnd(self);
                return;
            }
            shadow = self->mShadows[w];
        }
        for (i = 0; i < kThings; i++) {
            if (self->mThings[i].mShadows[w] == NULL && self->mThings[i].mBody != NULL) {
                if (MakeThingShadow(self, &self->mThings[i].mShadows[w], self->mThings[i].mModel) < 0) {
                    ActorEnd(self);
                    return;
                }
            }
        }
        if (wall == NULL) {
            FreeShadow(shadow);
            self->mShadows[w] = NULL;
            for (i = 0; i < kThings; i++) {
                if (self->mThings[i].mShadows[w] != NULL) {
                    ObjectHide(self->mThings[i].mShadows[w]);
                    ObjectFree(self->mThings[i].mShadows[w]);
                    self->mThings[i].mShadows[w] = NULL;
                }
            }
            continue;
        }

        layer = 0;
        for (i = 0; i < kThings; i++) {
            if (self->mThings[i].mBody != NULL) {
                layer++;
            }
        }
        plane = &wall->mPlane;
        shadow->mFlags &= ~kObjectNotIn;
        PairSubtract(&ray.mWay, &body->mObject->mParts[0].mMatrix.mRow[3], light);
        if (0.0f < VecCosine(&ray.mWay, &wall->mMatrix.mRow[2])) {      /* the light is behind it: it is turned round */
            PairScale(&wall->mMatrix.mRow[0], &wall->mMatrix.mRow[0], -1.0f);
            PairScale(&wall->mMatrix.mRow[1], &wall->mMatrix.mRow[1], -1.0f);
            PairScale(&wall->mMatrix.mRow[2], &wall->mMatrix.mRow[2], -1.0f);
            PairScale(&plane->mNormal, &plane->mNormal, -1.0f);
            plane->mDistance *= -1.0f;
        }
        if (self->mFlags & kShadowsSlant) {
            cosine = VecCosine(&ray.mWay, &wall->mMatrix.mRow[2]);
            if (cosf(PI / 2.0f + self->mSlant) < cosine) {
                turn.mRow[2] = ray.mWay;
                fn_7F1156FC(&turn.mRow[0], &wall->mMatrix.mRow[2], &turn.mRow[2]);
                VecNormalize(&turn.mRow[0], &turn.mRow[0]);
                VecNormalize(&turn.mRow[2], &turn.mRow[2]);
                fn_7F1156FC(&turn.mRow[1], &turn.mRow[2], &turn.mRow[0]);
                TurnX(&turn, &turn, PI / 2.0f + self->mSlant - acosf(cosine));
                ray.mWay = turn.mRow[2];
            }
        }
        PSVECScale(&ray.mWay, &off, -1.0f);
        cosine = VecCosine(&off, &wall->mMatrix.mRow[2]);
        if (0.999f < cosine) {
            turn = kIdentity;
        } else {
            fn_7F1156FC(&off, &off, &wall->mMatrix.mRow[2]);
            VecNormalize(&off, &off);
            TurnAbout(&turn, &off, acosf(cosine));
        }
        cosine = VecCosine(&ray.mWay, &wall->mMatrix.mRow[2]);
        if (cosine < -0.999f) {
            MatrixInvert(&wall->mMatrix, &flat);
            PSMTX44Concat(&turn, &flat, &turn);
            flat = wall->mMatrix;
            PairScale(&flat.mRow[2], &flat.mRow[2], self->mThickness);
        } else {
            flat.mRow[2] = wall->mMatrix.mRow[2];
            fn_7F1156FC(&flat.mRow[0], &ray.mWay, &flat.mRow[2]);
            VecNormalize(&flat.mRow[0], &flat.mRow[0]);
            fn_7F1156FC(&flat.mRow[1], &flat.mRow[2], &flat.mRow[0]);
            flat.mRow[3] = lbl_7F493220;
            MatrixInvert(&flat, &inverse);
            PSMTX44Concat(&turn, &inverse, &turn);
            PairScale(&flat.mRow[1], &flat.mRow[1], -1.0f / cosine);
            PairScale(&flat.mRow[2], &flat.mRow[2], self->mThickness);
        }

        for (k = 0; k < self->mPartCount; k++) {
            ray.mFrom = body->mObject->mParts[k].mMatrix.mRow[3];
            hit = RayMeetsPlane(&at, &ray, plane);
            if (hit != 0 && (hit == -1 || 100.0f < PointsDistance(&ray.mFrom, &at))) {
                shadow->mParts[k].mMatrix.mRow[3] = body->mObject->mParts[k].mMatrix.mRow[3];
                shadow->mParts[k].mFlags |= kObjectNotIn;
            } else {
                PSMTX44Concat(&body->mObject->mParts[k].mMatrix, &turn, &shadow->mParts[k].mMatrix);
                PSMTX44Concat(&shadow->mParts[k].mMatrix, &flat, &shadow->mParts[k].mMatrix);
                PairScale(&off, &wall->mMatrix.mRow[2], self->mGap * layer);
                PairAdd(&at, &at, &off);
                shadow->mParts[k].mMatrix.mRow[3] = at;
                shadow->mParts[k].mFlags &= ~kObjectNotIn;
                if (hasBox) {
                    VecMin(&shadow->mMin, &shadow->mMin, &at);
                    VecMax(&shadow->mMax, &shadow->mMax, &at);
                } else {
                    hasBox = 1;
                    shadow->mMin = at;
                    shadow->mMax = at;
                }
            }
        }
        shadow->mMin.x -= 500.0f;
        shadow->mMin.y -= 500.0f;
        shadow->mMin.z -= 500.0f;
        shadow->mMax.x += 500.0f;
        shadow->mMax.y += 500.0f;
        shadow->mMax.z += 500.0f;

        for (i = 0; i < kThings; i++) {
            shadow = self->mThings[i].mShadows[w];
            if (shadow != NULL) {
                hasBox = 0;
                body = self->mThings[i].mBody;
                layer--;
                if (self->mThings[i].mFlags & kThingHidden) {
                    shadow->mFlags |= kObjectNotIn;
                    continue;
                }
                shadow->mFlags &= ~kObjectNotIn;
                for (k = 0; k < self->mThings[i].mPartCount; k++) {
                    ray.mFrom = body->mObject->mParts[k].mMatrix.mRow[3];
                    hit = RayMeetsPlane(&thingAt, &ray, plane);
                    if (hit != 0 && (hit == -1 || 100.0f < PointsDistance(&ray.mFrom, &thingAt))) {
                        shadow->mParts[k].mMatrix.mRow[3] = body->mObject->mParts[k].mMatrix.mRow[3];
                        shadow->mParts[k].mFlags |= kObjectNotIn;
                    } else {
                        PSMTX44Concat(&body->mObject->mParts[k].mMatrix, &turn, &shadow->mParts[k].mMatrix);
                        PSMTX44Concat(&shadow->mParts[k].mMatrix, &flat, &shadow->mParts[k].mMatrix);
                        PairScale(&off, &wall->mMatrix.mRow[2], self->mGap * layer);
                        PairAdd(&thingAt, &thingAt, &off);
                        shadow->mParts[k].mMatrix.mRow[3] = thingAt;
                        shadow->mParts[k].mFlags &= ~kObjectNotIn;
                        if (hasBox) {
                            VecMin(&shadow->mMin, &shadow->mMin, &thingAt);
                            VecMax(&shadow->mMax, &shadow->mMax, &thingAt);
                        } else {
                            hasBox = 1;
                            shadow->mMin = thingAt;
                            shadow->mMax = thingAt;
                        }
                    }
                }
                shadow->mMin.x -= 500.0f;
                shadow->mMin.y -= 500.0f;
                shadow->mMin.z -= 500.0f;
                shadow->mMax.x += 500.0f;
                shadow->mMax.y += 500.0f;
                shadow->mMax.z += 500.0f;
            }
        }
    }
    self->mAdded = 0;
}

static void WallShadowsEnd(WallShadows* self) {
    s32 w, i;

    for (w = 0; w < kShadowWalls; w++) {
        if (self->mShadows[w] != NULL) {
            FreeShadow(self->mShadows[w]);
        }
        for (i = 0; i < kThings; i++) {
            if (self->mThings[i].mShadows[w] != NULL) {
                ObjectHide(self->mThings[i].mShadows[w]);
                ObjectFree(self->mThings[i].mShadows[w]);
            }
        }
    }
}

/* value: a list of numbers, the first isn't looked at; or a matrix (0x8000) */
static s32 WallShadowsMessage(WallShadows* self, s32 message, s32 value) {
    s32* words = (s32*)value;
    Object* shadow;
    s32 w;

    switch (message) {
    case kWallShadowsHide:
        self->mFlags |= kShadowsHidden;
        break;
    case kWallShadowsShow:
        self->mFlags &= ~kShadowsHidden;
        break;
    case kWallShadowsColor:
        for (w = 0; w < kShadowWalls; w++) {
            shadow = self->mShadows[w];
            if (shadow != NULL) {
                shadow->mColor.r = words[1];
                shadow->mColor.g = words[2];
                shadow->mColor.b = words[3];
                shadow->mColor.a = words[4];
            }
        }
        self->mColor[0] = words[1];
        self->mColor[1] = words[2];
        self->mColor[2] = words[3];
        self->mColor[3] = words[4];
        break;
    case kWallShadowsSlant:
        if (words[1] < 0) {
            words[1] = 0;
        } else if (words[1] > 90) {
            words[1] = 90;
        }
        if (words[1] == 0) {
            self->mFlags &= ~kShadowsSlant;
        } else {
            self->mFlags |= kShadowsSlant;
            self->mSlant = 3.1415927f * words[1] / 180.0f;
        }
        break;
    case kWallShadowsAdd:
        AddThing(self, words[1], words[2], words[3]);
        break;
    case kWallShadowsHideThing:
        HideThing(self, words[1]);
        break;
    case kWallShadowsShowThing:
        ShowThing(self, words[1]);
        break;
    case kWallShadowsFlatness:
        self->mGap = 0.01f * words[1];
        self->mThickness = 0.0001f * words[2];
        break;
    case kWallShadowsPlace:
        self->mLight = ((Matrix*)words)->mRow[3];
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

static s32 WallShadowsInit(WallShadows* self, s32 model) {
    s32 w;

    for (w = 0; w < kShadowWalls; w++) {
        self->mShadows[w] = NULL;
    }
    self->mFlags = kShadowsSlant;
    self->mSlant = PI / 4.0f;
    self->mModel = ResourceGet(ResourceId(model, 'k'));
    if (self->mModel == NULL) {
        return -1;
    }
    if (self->mModel->mSkeleton != 0) {
        self->mPartCount = self->mModel->mSkeleton;
    } else {
        self->mPartCount = self->mModel->mTurnCount;
    }
    self->mColor[0] = 0;
    self->mColor[1] = 0;
    self->mColor[2] = 0;
    self->mColor[3] = 0x80;
    memset(self->mThings, 0, sizeof(self->mThings));
    self->mGap = 4.0f;
    self->mThickness = 0.008f;
    self->mAdded = 0;
    return 0;
}

void* NewWallShadows(Body* body, const Matrix* at, s32 model, s32 partCount) {
    WallShadows* self = ActorNew(8, kActorNoLowMemory, sizeof(WallShadows), 0);

    if (self != NULL) {
        self->mBody = body;
        self->mLight = at->mRow[3];
        self->mPartCount = partCount;
        ActorSetFuncs(self, (ActorFunc)WallShadowsUpdate, (ActorFunc)WallShadowsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WallShadowsInit(self, model) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)WallShadowsMessage);
    }
    return self;
}
