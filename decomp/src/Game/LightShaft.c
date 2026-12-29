#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BeamSources.h"
#include "Game/Effects.h"
#include "Game/LightShaft.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* The light that falls through a hole in something: a row of sprites away from the nearest light behind it (the
   sources of Game/BeamSources.h). Seen only while Snake has the status 0x4000 and 1. */

enum { kGroups = 2, kGroupSprites = 32, kSprites = kGroups * kGroupSprites, kNearest = 4 };

typedef struct LightShaft {
    Actor mActor;                           /* 0x000 */
    Matrix* mMatrix;                        /* 0x030  of the hole */
    s32 mIsNear[kBeamSources];               /* 0x034 */
    f32 mDistances[kBeamSources];            /* 0x134  of those that are near */
    Prim* mPrim;                            /* 0x234 */
} LightShaft;
CHECK_SIZEOF(LightShaft, 0x238);

static Vec4 sPoints[kSprites];              /* the row, along z */

extern Vec4 lbl_7F47EFC8;                   /* 4000, 4000, 4000, 0: how near they must be */

static void LightShaftFindLights(LightShaft* self, Vec4* place) {
    s32 i;
    s32* isNear;
    f32* distance;
    Vec4 way;
    Vec4 low;
    Vec4 high;

    PSVEC4Subtract(place, &lbl_7F47EFC8, &low);
    PSVEC4Add(place, &lbl_7F47EFC8, &high);
    distance = self->mDistances;
    isNear = self->mIsNear;
    for (i = 0; i < lbl_80575D4C; distance++, isNear++, i++) {
        if ((*isNear = BoxHolds(lbl_80575A4C[i], &low, &high)) == 1) {
            PSVEC4Subtract(place, lbl_80575A4C[i], &way);
            *distance = VecLength(&way);
        }
    }
}

static void LightShaftUpdate(LightShaft* self) {
    s32 buffer;
    s32 i, k;
    s32* isNear;
    f32* distance;
    s32 light;
    f32 least, much;
    s32 alpha;
    PrimSprite* sprite;
    s32 nearest[kNearest];
    Vec4 place;
    Vec4 front;
    Vec4 way;
    Angles angles;

    if (SnakeStatus(0x4000, 0) && SnakeStatus(1, 0)) {
        self->mPrim->mFlags &= ~0x3000;
    } else {
        self->mPrim->mFlags |= 0x3000;
        return;
    }
    place = self->mMatrix->mRow[3];
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    LightShaftFindLights(self, &place);
    least = 4000.0f;
    nearest[0] = -1;
    nearest[1] = -1;
    nearest[2] = -1;
    nearest[3] = -1;
    distance = self->mDistances;
    isNear = self->mIsNear;
    for (i = 0; i < lbl_80575D4C; distance++, isNear++, i++) {
        if (*isNear && *distance < least) {
            least = *distance;
            nearest[3] = nearest[2];
            nearest[2] = nearest[1];
            nearest[1] = nearest[0];
            nearest[0] = i;
        }
    }
    for (i = 0; i < kNearest; i++) {
        light = nearest[i];
        if (light != -1) {
            front.x = 0.0f;
            front.y = 0.0f;
            front.z = 1.0f;
            front.w = 0.0f;
            way.x = 0.0f;
            way.y = 0.0f;
            way.z = -1.0f;
            way.w = 0.0f;
            TransformSet(self->mMatrix);
            TransformDirections(&front, &front, 1);
            fn_7F1C6BF4(lbl_80575A4C[light], &place, &angles);
            TransformMake(&place, &angles);
            TransformPoints(sPoints, self->mPrim->mPoints[buffer], kSprites);
            TransformDirections(&way, &way, 1);
            much = PSVECDotProduct(&way, &front);
            if (much > 0.0f) {
                alpha = 48.0f * (4000.0f - self->mDistances[light]) * much / 4000.0f;
                sprite = self->mPrim->mVertices[buffer];
                for (k = 0; k < kSprites; k++) {
                    sprite->a = alpha;
                    sprite->mHeight = sprite->mWidth = 40.0f * k / 64.0f + 10.0f;
                    sprite++;
                }
                self->mPrim->mFlags &= ~0x3000;
                return;
            } else {
                self->mPrim->mFlags |= 0x3000;
            }
        } else {
            self->mPrim->mFlags |= 0x3000;
            return;
        }
    }
}

static void LightShaftEnd(LightShaft* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 LightShaftMakePrim(LightShaft* self, Prim* prim, Texture* texture) {
    PrimSprite* sprite1;
    PrimSprite* sprite2;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    sprite1 = prim->mVertices[0];
    sprite2 = prim->mVertices[1];
    for (i = 0; i < kGroups; i++) {
        for (k = 0; k < kGroupSprites; k++) {
            sprite2->u0 = sprite1->u0 = 0;
            sprite2->v0 = sprite1->v0 = 0;
            sprite2->u1 = sprite1->u1 = 0x1000;
            sprite2->v1 = sprite1->v1 = 0x1000;
            sprite2->mWidth = sprite1->mWidth = 100;
            sprite2->mHeight = sprite1->mHeight = 100;
            sprite2->r = sprite1->r = 0x30;
            sprite2->g = sprite1->g = 0x30;
            sprite2->b = sprite1->b = 0x30;
            sprite2->a = sprite1->a = 0;
            sprite1++;
            sprite2++;
        }
    }
    return 1;
}

static s32 LightShaftInit(LightShaft* self) {
    Prim* prim;
    Texture* texture;
    s32 i;

    for (i = 0; i < kSprites; i++) {
        sPoints[i].x = 0.0f;
        sPoints[i].y = 0.0f;
        sPoints[i].z = 300.0f * i / 64.0f;
    }
    texture = TextureFind(0x36D73B);
    prim = self->mPrim = PrimNew(0xA0004, kGroups, kGroupSprites, 0);
    if (prim == NULL) {
        return -1;
    }
    if (!LightShaftMakePrim(self, prim, texture)) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewLightShaft(Matrix* matrix) {
    LightShaft* self = ActorNew(6, kActorNoLowMemory, sizeof(LightShaft), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LightShaftUpdate, (ActorFunc)LightShaftEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = matrix;
        if (LightShaftInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
