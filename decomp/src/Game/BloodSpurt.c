#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Blood.h"
#include "Game/SparkSplash.h"
#include "Game/TailSmoke.h"
#include "Game/TrailVertex.h"
#include "Sdk/MTX.h"

/* A piece that flies off spinning, with a trail of blood behind it ("chi" is blood) that spreads and fades. */

typedef struct BloodSpurt {
    Actor mActor;                   /* 0x00 */
    Object* mObject;                /* 0x30 */
    Lighting mLighting;              /* 0x34 */
    Vec4 mPosition;                 /* 0xB4 */
    Angles mRotation;                 /* 0xC4 */
    Vec4 mVelocity;                 /* 0xCC */
    s32 mLife;                      /* 0xDC  -1: forever */
    s32 mAge;                       /* 0xE0 */
    Prim* mTrail;                   /* 0xE4 */
    f32 mStrength;                  /* 0xE8 */
} BloodSpurt;
CHECK_SIZEOF(BloodSpurt, 0xEC);

#define TRAIL 32

extern Vec4 gTrail[TRAIL];          /* 80580028  the trail's points around the piece */


void BloodSpurtUpdate(BloodSpurt* self) {
    TrailVertex* vertex;
    s32 i;
    s32 buffer;
    s32 alpha;
    f32 strength;

    if (self->mLife != -1 && --self->mLife <= 0) {
        ActorEnd(self);
        return;
    }
    ObjectUseTextures(self->mObject, gTextureSet);
    LightsAt(&self->mPosition, &self->mLighting, NULL);
    self->mRotation.x += 0x20;
    self->mRotation.y += 0x10;
    self->mVelocity.y += kGravity;
    PSVEC4Scale(&self->mVelocity, &self->mVelocity, 0.99f);
    PSVEC4Add(&self->mPosition, &self->mVelocity, &self->mPosition);
    TransformMake(&self->mPosition, &self->mRotation);
    TransformToObject(self->mObject);
    self->mTrail->mHidden &= ~0x3000;
    PrimUseTexture(self->mTrail, gTextureSet);
    self->mTrail->mBuffer ^= 1;
    buffer = self->mTrail->mBuffer;
    TransformMake(&self->mPosition, &self->mRotation);
    TransformPoints(gTrail, self->mTrail->mPoints[buffer], TRAIL);
    vertex = self->mTrail->mVertices[buffer];
    self->mStrength -= 0.25f;
    self->mStrength = self->mStrength > 0.0f ? self->mStrength : 0.0f;
    strength = self->mStrength;
    alpha = 0.5f * (strength * Random01() + strength);
    if (self->mAge < 8) {
        for (i = 0; i < TRAIL; i++) {
            vertex->mWidth = vertex->mHeight = (8 - self->mAge) * (i * 3) + 30;
            vertex->a = alpha * i / 32 + 2;
            vertex++;
        }
    } else {
        for (i = 0; i < TRAIL; i++) {
            vertex->mWidth = vertex->mHeight = i * 3 + 30;
            vertex->a = alpha * i / 32 + 2;
            vertex++;
        }
    }
    if (self->mAge == 0) {
        Vec4 at;                    /* its w is never set */

        at.x = 0.0f;
        at.y = 30.0f;
        at.z = 0.0f;
        ActorLink(self, NewTailSmoke(&self->mObject->mMatrix, &at, 30, 64.0f));
        NewSparkSplash(&self->mObject->mMatrix, 10.0f);
    }
    self->mAge++;
}

void BloodSpurtEnd(BloodSpurt* self) {
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
    self->mTrail = fn_7F1C6BB4(self->mTrail);
}

static void BloodSpurtMakeTrail(BloodSpurt* self, Prim* prim, void* texture, s32 count, s32 points) {
    TrailVertex* vertex;
    s32 buffer, i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mPriority = 0;
    for (buffer = 0; buffer < 2; buffer++) {
        vertex = prim->mVertices[buffer];
        for (i = 0; i < count; i++) {
            for (k = 0; k < points; k++) {
                vertex->u = 0;
                vertex->v = 0;
                vertex->q1 = 0x1000;
                vertex->q2 = 0x1000;
                vertex->mWidth = 0;
                vertex->mHeight = 0;
                vertex->r = 0x10;
                vertex->g = 0x30;
                vertex->b = 0x40;
                vertex->a = 0;
                vertex++;
            }
        }
    }
    MemClear(prim->mPoints[0], 0x200);
    MemClear(prim->mPoints[1], 0x200);
}

static Vec4 sMuzzle = {0.0f, 630.0f, 0.0f, 0.0f};

s32 BloodSpurtInit(BloodSpurt* self, Vec4* position, Angles* rotation, Vec* velocity) {
    void* texture;
    Prim* trail;
    s32 i;

    self->mRotation.x = rotation->x + (Random() & 0xF);
    self->mRotation.y = rotation->y + (Random() & 0xF);
    self->mRotation.z = rotation->z;
    TransformMake(position, rotation);
    TransformPoints(&sMuzzle, &self->mPosition, 1);
    PSVEC4Scale(velocity, &self->mVelocity, 0.8f);
    self->mLife = 120;
    self->mObject = ObjectNew(ResourceGet(ResourceId(0x2C0F86, 'k')), 0x30, 0);
    if (self->mObject == NULL) {
        return -1;
    }
    ObjectShow(self->mObject);
    LightsAt(&self->mPosition, &self->mLighting, &self->mObject->mLights);
    ObjectSetLighting(self->mObject, &self->mLighting);
    texture = TextureFind(NameHash("chi01_msk"));
    trail = self->mTrail = PrimNew(0xA0004, 1, TRAIL, 0);
    if (trail == NULL) {
        return -1;
    }
    BloodSpurtMakeTrail(self, trail, texture, 1, TRAIL);
    for (i = 0; i < TRAIL; i++) {
        gTrail[i].x = 0.0f;
        gTrail[i].y = 30.0f + 100.0f * i / 31.0f;
        gTrail[i].z = 0.0f;
    }
    self->mStrength = 16.0f;
    self->mAge = 0;
    return 0;
}

void* NewBloodSpurt(Vec4* position, Angles* rotation, Vec* velocity) {
    BloodSpurt* self = ActorNew(6, kActorNoLowMemory, sizeof(BloodSpurt), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodSpurtUpdate, (ActorFunc)BloodSpurtEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BloodSpurtInit(self, position, rotation, velocity) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
