#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/GunLamp.h"
#include "Game/LampPlaces.h"
#include "Game/Target.h"
#include "Game/WhiteFlash.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The glow of up to 16 lamps, each two sprites on top of each other: one is seen from near, the other from far away. */

enum { kLamps = 16, kGlow = 48 };

typedef struct FarLamps {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 mMap;                       /* 0x034 */
    Vec4 mPlaces[kLamps];           /* 0x038 */
    s32 mCount;                     /* 0x138 */
    Prim* mFarPrim;                 /* 0x13C */
    Prim* mNearPrim;                /* 0x140 */
    f32 mFarScale;                  /* 0x144  how large it is from afar; from near 1 */
    f32 mSize;                      /* 0x148 */
    Target mTargets[kLamps];        /* 0x150 */
    TargetDamage mDamages[kLamps];  /* 0xD50 */
    s32 mIsOn[kLamps];              /* 0xF50  0: it was shot; that changes nothing */
} FarLamps;
CHECK_OFFSETOF(FarLamps, mTargets, 0x150);
CHECK_SIZEOF(FarLamps, 0xF90);

static s32 FarLampsMakePrim(FarLamps* self, Prim* prim, Texture* texture, Vec4* place) {
    Vec4* point;
    PrimSprite* vertex;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (i = 0; i < self->mCount; i++) {
        *point = *place;
        vertex->u0 = 0;
        vertex->v0 = 0;
        vertex->u1 = 0x1000;
        vertex->v1 = 0x1000;
        vertex->mWidth = 0;
        vertex->mHeight = 0;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        place++;
        point++;
        vertex++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], self->mCount * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], self->mCount * sizeof(PrimSprite));
    return 1;
}

static void FarLampsUpdate(FarLamps* self) {
    f32 nearest, farthest;
    f32 length;
    f32 glow;
    f32 scale;
    s32 i;
    s32 buffer;
    s32 size;
    Vec4* point;
    PrimSprite* vertex; PrimSprite* other;
    Vec4 toward;
    Vec4 way;

    if (lbl_80575D60) {
        self->mFarPrim->mFlags |= 3 * kPrimHidden;
        self->mNearPrim->mFlags |= 3 * kPrimHidden;
        return;
    }
    self->mFarPrim->mFlags &= ~(3 * kPrimHidden);
    self->mNearPrim->mFlags &= ~(3 * kPrimHidden);
    if (0.0f != lbl_8057F520) {
        nearest = lbl_8057F520 - -700.0f;
        if (nearest < 1.0f) {
            nearest = 1.0f;
        }
        farthest = 8000.0f + lbl_8057F520;
    } else {
        nearest = 5700.0f;
        farthest = 13000.0f;
    }
    TransformSet(&gChannels[0].mCamera);
    toward.x = 0.0f;
    toward.y = 0.0f;
    toward.z = -150.0f;
    TransformDirections(&toward, &toward, 1);
    way.x = 0.0f;
    way.y = 0.0f;
    way.z = 1.0f;
    TransformSet(&gChannels[0].mView);
    TransformDirections(&way, &way, 1);
    cosf(way.z);                    /* nobody uses the two */
    sinf(way.z);
    self->mFarPrim->mBuffer ^= 1;
    self->mNearPrim->mBuffer ^= 1;
    buffer = self->mFarPrim->mBuffer;
    size = self->mCount * sizeof(Vec4);
    memcpy(self->mFarPrim->mPoints[buffer], self->mPlaces, size);
    point = self->mFarPrim->mPoints[buffer];
    vertex = self->mFarPrim->mVertices[buffer];
    other = self->mNearPrim->mVertices[buffer];
    for (i = 0; i < self->mCount; i++) {
        PSVEC4Subtract(point, &gChannels[0].mCamera.mRow[3], &way);
        PSVEC4Add(point, &toward, point);
        length = VecLength(&way);
        if (length > farthest) {
            glow = 48.0f;
        } else if (length > nearest) {
            glow = 48.0f * (length - nearest) / (farthest - nearest);
        } else {
            glow = 0.0f;
        }
        scale = self->mFarScale + (1.0f - self->mFarScale) * (48.0f - glow) / 48.0f;
        vertex->mWidth = vertex->mHeight = self->mSize * scale;
        vertex->r = vertex->g = vertex->b = 0x20;
        vertex->a = (s32)glow;
        vertex++;
        other->mWidth = other->mHeight = self->mSize * scale;
        other->r = other->g = other->b = 0x20;
        other->a = (s32)(48.0f - glow);
        other++;
        point++;
    }
    memcpy(self->mNearPrim->mPoints[buffer], self->mFarPrim->mPoints[buffer], size);
}

static void FarLampsEnd(FarLamps* self) {
    s32 i;

    self->mFarPrim = fn_7F1C6BB4(self->mFarPrim);
    self->mNearPrim = fn_7F1C6BB4(self->mNearPrim);
    for (i = self->mCount; --i >= 0;) {
        TargetEnd(&self->mTargets[i]);
    }
}

static void FarLampsHit(Target* attack, Target* target, void* data) {
    FarLamps* self = data;
    s32 i;

    if (target->mHit & 1) {
        for (i = self->mCount; --i >= 0;) {
            if (&self->mTargets[i] == target) {
                self->mIsOn[i] = 0;
                TargetForget(target);
            }
        }
    }
}

static s32 FarLampsInit(FarLamps* self, s32 name, s32 map) {
    s32 count;
    Texture* farTexture;
    Texture* nearTexture;
    Prim* prim;
    Vec4 box[2];                    /* its size; the game's stack has room for a second vector that nobody uses */

    self->mName = name;
    farTexture = NULL;
    nearTexture = NULL;
    self->mMap = map;
    if (ScriptFind('t') != NULL && ScriptMore() != NULL) {
        farTexture = TextureFind(ScriptNextNumber());
    }
    if (ScriptFind('u') != NULL && ScriptMore() != NULL) {
        nearTexture = TextureFind(ScriptNextNumber());
    }
    if (ScriptFind('s') != NULL && ScriptMore() != NULL) {
        self->mSize = 2.0f * ScriptNextNumber();
    }
    self->mCount = 0;
    if (ScriptFind('p') != NULL) {
        for (count = 0; count < kLamps; count++) {
            if (ScriptMore() == NULL) {
                break;
            }
            self->mPlaces[count].x = ScriptNextNumber();
            self->mPlaces[count].y = ScriptNextNumber();
            self->mPlaces[count].z = ScriptNextNumber();
            LampPlaceAdd(&self->mPlaces[count]);
            box[0].x = box[0].z = box[0].y = 90.0f;
            TargetInit(&self->mTargets[count], 0x2000000, map, 2, &box[0], &self->mPlaces[count]);
            TargetSetDamage(&self->mTargets[count], &self->mDamages[count], 0, gState->mLife, 0, 0, &self->mPlaces[count]);
            TargetSetFunc(&self->mTargets[count], FarLampsHit, self);
            TargetAdd(&self->mTargets[count]);
            self->mIsOn[count] = 1;
        }
        self->mCount = count;
    }
    self->mFarScale = 1.0f;
    if (ScriptFind('z') != NULL && ScriptMore() != NULL) {
        self->mFarScale = ScriptNextNumber() / 4096.0f;
    }
    prim = self->mFarPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, 1, self->mCount, 0);
    if (prim == NULL) {
        return -1;
    }
    FarLampsMakePrim(self, prim, farTexture, self->mPlaces);
    prim->mFlags |= 14 * kPrimHidden;
    prim = self->mNearPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, 1, self->mCount, 0);
    if (prim == NULL) {
        return -1;
    }
    FarLampsMakePrim(self, prim, nearTexture, self->mPlaces);
    prim->mFlags |= 14 * kPrimHidden;
    return 0;
}

void* NewFarLamps(s32 name, s32 map) {
    FarLamps* self = ActorNew(6, kActorNoLowMemory, sizeof(FarLamps), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FarLampsUpdate, (ActorFunc)FarLampsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FarLampsInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
