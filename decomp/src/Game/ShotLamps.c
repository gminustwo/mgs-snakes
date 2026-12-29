#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/GunLamp.h"
#include "Game/LampBurst.h"
#include "Game/LampPlaces.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Game/WhiteFlash.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The glow of up to 16 lamps that can be shot out, each three sprites: one is seen from afar, the other two from near. They turn a little
 * when the camera goes away from the middle of the stage. */

enum { kLamps = 16 };

enum { kLampOut, kLampOn, kLampSafe };      /* safe: it can't be shot */

#define kBulletKinds 0x800000004801ELL      /* the weapons that hit it, */
#define kBlastKinds 0x203E0LL               /* and those that need only come near */

typedef struct ShotLamps {
    Actor mActor;                   /* 0x0000 */
    s32 mName;                      /* 0x0030 */
    s32 mMap;                       /* 0x0034 */
    s32 mIsOff;                     /* 0x0038 */
    Vec4 mPlaces[kLamps];           /* 0x003C */
    s32 mCount;                     /* 0x013C */
    Prim* mFarPrim;                 /* 0x0140 */
    Prim* mNearPrim;                /* 0x0144 */
    Prim* mNearPrim2;               /* 0x0148 */
    f32 mFarScale;                  /* 0x014C  how large they are from afar; from near 1 */
    f32 mFarSize;                   /* 0x0150 */
    f32 mNearSize;                  /* 0x0154 */
    f32 mNearSize2;                 /* 0x0158  never used: both have mNearSize */
    Target mTargets[kLamps];        /* 0x0160 */
    TargetDamage mDamages[kLamps];  /* 0x0D60 */
    Target mBlastTargets[kLamps];   /* 0x0F60  larger */
    TargetDamage mBlastDamages[kLamps];     /* 0x1B60 */
    s32 mStates[kLamps];            /* 0x1D60  kLampOut .. */
} ShotLamps;
CHECK_OFFSETOF(ShotLamps, mTargets, 0x160);
CHECK_SIZEOF(ShotLamps, 0x1DA0);

static s32 ShotLampsMakePrim(ShotLamps* self, Prim* prim, Texture* texture, Vec4* place) {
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

/* The oldest message counts. */
static void ShotLampsMessages(ShotLamps* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    for (message += count - 1; --count >= 0; message--) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsOff = 1;
            break;
        case 1:
            self->mIsOff = 0;
            break;
        }
    }
}

static void ShotLampsUpdate(ShotLamps* self) {
    f32 nearest, farthest;
    f32 farX, farY, nearX, nearY;
    f32 glow;
    f32 zoomY;
    f32 zoom;
    f32 depth;
    f32 z;
    f32 scale;
    f32 angle;
    f32 turnX, turnY;
    s32 width, height;
    s32 i;
    s32 buffer;
    s32 size;
    Vec4* point;
    PrimSprite* farVertex; PrimSprite* nearVertex; PrimSprite* nearVertex2;
    Vec4 eye;

    ShotLampsMessages(self);
    if (lbl_80575D60 || self->mIsOff == 1) {
        self->mFarPrim->mFlags |= 3 * kPrimHidden;
        self->mNearPrim->mFlags |= 3 * kPrimHidden;
        self->mNearPrim2->mFlags |= 3 * kPrimHidden;
        return;
    }
    self->mFarPrim->mFlags &= ~(3 * kPrimHidden);
    self->mNearPrim->mFlags &= ~(3 * kPrimHidden);
    self->mNearPrim2->mFlags &= ~(3 * kPrimHidden);
    eye = gChannels[0].mCamera.mRow[3];
    zoom = gChannels[0].mZoom;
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
    nearest *= 0.5f * zoom;
    farthest *= 0.5f * zoom;
    angle = 0.08f * zoom + VecLength(&eye) * (1.0f / 1800.0f);
    turnX = cosf(angle);
    turnY = sinf(angle);
    farX = self->mFarSize * turnX;
    farY = self->mFarSize * turnY;
    nearX = -(self->mNearSize * turnX);
    nearY = self->mNearSize * turnY;
    self->mFarPrim->mBuffer ^= 1;
    self->mNearPrim->mBuffer ^= 1;
    self->mNearPrim2->mBuffer ^= 1;
    buffer = self->mFarPrim->mBuffer;
    size = self->mCount * sizeof(Vec4);
    memcpy(self->mFarPrim->mPoints[buffer], self->mPlaces, size);
    point = self->mFarPrim->mPoints[buffer];
    farVertex = self->mFarPrim->mVertices[buffer];
    nearVertex = self->mNearPrim->mVertices[buffer];
    nearVertex2 = self->mNearPrim2->mVertices[buffer];
    zoomY = zoom * (1.1666666f * gChannels[0].mWidth / gChannels[0].mHeight);
    for (i = 0; i < self->mCount; i++) {
        TransformSet(&gChannels[0].mWorldToScreen);
        TransformPoints(point, point, 1);
        depth = -point->w;
        if (point->z < depth && depth > 161.0f) {
            if (depth > farthest) {
                glow = 32.0f;
            } else if (depth > nearest) {
                glow = 32.0f * (depth - nearest) / (farthest - nearest);
            } else {
                glow = 0.0f;
            }
            /* 110 nearer, but at the same place in the picture */
            z = point->w - 110.0f;
            point->z = z;
            point->x = z * point->x / zoom / point->w;
            point->y = z * point->y / zoomY / point->w;
            TransformSet(&gChannels[0].mCamera);
            TransformPoints(point, point, 1);
            scale = self->mFarScale + (1.0f - self->mFarScale) * (32.0f - glow) / 32.0f;
            farVertex->mWidth = (s32)(farX * scale);
            farVertex->mHeight = (s32)(farY * scale);
            farVertex->r = farVertex->g = farVertex->b = 0x28;
            width = (s32)(nearX * scale);
            height = (s32)(nearY * scale);
            nearVertex->mWidth = width;
            nearVertex->mHeight = height;
            nearVertex->r = nearVertex->g = nearVertex->b = 0x80;
            nearVertex2->mWidth = width;
            nearVertex2->mHeight = height;
            nearVertex2->r = nearVertex2->g = nearVertex2->b = 0x78;
            if (self->mStates[i] == kLampOn || self->mStates[i] == kLampSafe) {
                farVertex->a = (s32)(2.0f * glow);
                nearVertex->a = (s32)(32.0f - glow);
                nearVertex2->a = (s32)(64.0f * (32.0f - glow) / 32.0f);
            } else {
                farVertex->a = 0;
                nearVertex->a = 0;
                nearVertex2->a = 0;
            }
        } else {
            farVertex->mWidth = 0;
            farVertex->mHeight = 0;
            nearVertex->mWidth = 0;
            nearVertex->mHeight = 0;
        }
        point++;
        farVertex++;
        nearVertex++;
        nearVertex2++;
    }
    /* the third one's points are never set again */
    memcpy(self->mNearPrim->mPoints[buffer], self->mFarPrim->mPoints[buffer], size);
}

static void ShotLampsEnd(ShotLamps* self) {
    s32 i;

    self->mFarPrim = fn_7F1C6BB4(self->mFarPrim);
    self->mNearPrim = fn_7F1C6BB4(self->mNearPrim);
    self->mNearPrim2 = fn_7F1C6BB4(self->mNearPrim2);
    for (i = self->mCount; --i >= 0;) {
        if (self->mStates[i] == kLampOn) {
            TargetEnd(&self->mTargets[i]);
            TargetEnd(&self->mBlastTargets[i]);
        }
    }
}

static void ShotLampsHit(Target* attack, Target* target, void* data) {
    ShotLamps* self = data;
    s32 i;

    if (target->mHit & 1) {
        for (i = 0; i < self->mCount; i++) {
            if (self->mStates[i] == kLampOn) {
                if ((&self->mTargets[i] == target && (target->mKind & kBulletKinds))
                    || (&self->mBlastTargets[i] == target && (target->mKind & kBlastKinds))) {
                    TargetEnd(&self->mTargets[i]);
                    TargetEnd(&self->mBlastTargets[i]);
                    self->mStates[i] = kLampOut;
                    if (attack->mDamage != NULL) {
                        NewLampBurst(&target->mOffset, &attack->mDamage->x00_, self->mMap);
                    } else {
                        NewLampBurst(&target->mOffset, &lbl_7F493220, self->mMap);
                    }
                    SoundPlayAt(0x1DC, &target->x80_, 1);
                    TargetForget(&self->mTargets[i]);
                    TargetForget(&self->mBlastTargets[i]);
                }
            }
        }
    }
}

static s32 ShotLampsInit(ShotLamps* self, s32 name, s32 map) {
    s32 count;
    s32 canBeShot;
    Texture* farTexture;
    Texture* nearTexture;
    Texture* nearTexture2;
    Prim* prim;
    Vec4 box[2];                    /* its size; as in Game/FarLamps.c, the second one isn't used */

    self->mName = name;
    farTexture = NULL;
    nearTexture = NULL;
    nearTexture2 = NULL;
    self->mMap = map;
    canBeShot = 1;
    if (ScriptFind('t') != NULL && ScriptMore() != NULL) {
        farTexture = TextureFind(ScriptNextNumber());
    }
    if (ScriptFind('u') != NULL && ScriptMore() != NULL) {
        nearTexture = TextureFind(ScriptNextNumber());
    }
    if (ScriptFind('v') != NULL && ScriptMore() != NULL) {
        nearTexture2 = TextureFind(ScriptNextNumber());
    }
    if (ScriptFind('s') != NULL && ScriptMore() != NULL) {
        self->mFarSize = 2.0f * ScriptNextNumber();
        self->mNearSize = 2.0f * ScriptNextNumber();
        self->mNearSize2 = 2.0f * ScriptNextNumber();
    }
    if (ScriptFind('b') != NULL && ScriptMore() != NULL) {
        canBeShot = ScriptNextNumber();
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
            if (canBeShot) {
                box[0].x = box[0].z = box[0].y = 90.0f;
                TargetInit(&self->mTargets[count], 0x2000001, map, 3, &box[0], &self->mPlaces[count]);
                TargetSetDamage(&self->mTargets[count], &self->mDamages[count], 0, 255, 0, 0, &self->mPlaces[count]);
                TargetSetFunc(&self->mTargets[count], ShotLampsHit, self);
                TargetAdd(&self->mTargets[count]);
                box[0].x = box[0].z = box[0].y = 1500.0f;
                TargetInit(&self->mBlastTargets[count], 0x2001001, map, 3, &box[0], &self->mPlaces[count]);
                TargetSetDamage(&self->mBlastTargets[count], &self->mBlastDamages[count], 0, 255, 0, 0, &self->mPlaces[count]);
                TargetSetFunc(&self->mBlastTargets[count], ShotLampsHit, self);
                TargetAdd(&self->mBlastTargets[count]);
                self->mStates[count] = kLampOn;
            } else {
                self->mStates[count] = kLampSafe;
            }
        }
        self->mCount = count;
    }
    self->mFarScale = 1.0f;
    if (ScriptFind('z') != NULL && ScriptMore() != NULL) {
        self->mFarScale = ScriptNextNumber() / 4096.0f;
    }
    prim = self->mFarPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSpritesTurned, 1, self->mCount, 0);
    if (prim == NULL) {
        return -1;
    }
    ShotLampsMakePrim(self, prim, farTexture, self->mPlaces);
    prim->mFlags |= 14 * kPrimHidden;
    prim = self->mNearPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSpritesTurned, 1, self->mCount, 0);
    if (prim == NULL) {
        return -1;
    }
    ShotLampsMakePrim(self, prim, nearTexture, self->mPlaces);
    prim->mFlags |= 14 * kPrimHidden;
    prim = self->mNearPrim2 = PrimNew(kPrimBlended | kPrimTextured | kPrimSpritesTurned, 1, self->mCount, 0);
    if (prim == NULL) {
        return -1;
    }
    ShotLampsMakePrim(self, prim, nearTexture2, self->mPlaces);
    prim->mFlags |= 14 * kPrimHidden;
    return 0;
}

void* NewShotLamps(s32 name, s32 map) {
    ShotLamps* self = ActorNew(6, kActorNoLowMemory, sizeof(ShotLamps), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShotLampsUpdate, (ActorFunc)ShotLampsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ShotLampsInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
