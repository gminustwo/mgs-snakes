#include "Game/DroppedMagazine.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Object.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"
#include "Game/BloodTrails.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/MarkList.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Wading.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* The empty magazine that is dropped when a gun is loaded. It turns while it falls, bounces off walls and floors and comes to rest on
 * its side; it goes after a minute, or when 32 others were dropped after it. */

enum { kMagazines = 32, kMagazineKinds = 12, kMagazineFrames = 3600 };

typedef struct DroppedMagazine {
    Actor mActor;                   /* 0x000 */
    Object* mObject;                /* 0x030 */
    Matrix mMatrix;                 /* 0x034 */
    Lighting mLighting;             /* 0x074 */
    Vec4 mPosition;                 /* 0x0F4 */
    Vec4 mVelocity;                 /* 0x104 */
    Angles mTurn;                   /* 0x114 */
    s32 mTime;                      /* 0x11C  frames left */
    s32 mKind;                      /* 0x120 */
    s32 mBounces;                   /* 0x124  the first two are heard */
    s32 mNumber;                    /* 0x128  sNumber when it was made */
    s32 mLies;                      /* 0x12C */
    s32 mIsCleaned;                 /* 0x130  it was seen while the stage is cleaned up (a guess) */
} DroppedMagazine;
CHECK_SIZEOF(DroppedMagazine, 0x134);

s32 sNumber;                        /* the next one's */

static void DroppedMagazineUpdate(DroppedMagazine* self) {
    s32 grounds;
    s32 hit;
    Vec4 before;
    Vec4 to;
    Vec4 hitAt;
    ControlWall wall[2];            /* a place for a second one, which isn't looked at */
    s32 flags[2];

    if (!GameStatus(0x10000000) && gIsCleaning) {
        self->mIsCleaned = 1;
    }
    if (self->mIsCleaned && MarkBoxAt(&self->mPosition) >= 0) {
        ActorEnd(self);
        return;
    }
    if (self->mTime-- < 0 || self->mNumber == sNumber) {
        ActorEnd(self);
        return;
    }
    grounds = MapsGrounds(gTextureSet);
    before = self->mPosition;
    if (!self->mLies) {
        self->mTurn.x += 0x80;
        self->mTurn.y += 0x80;
        self->mVelocity.y += kGravity;
        if (self->mVelocity.y < -250.0f) {
            self->mObject->mFlags |= 0x3000;
            ActorEnd(self);
            return;
        }
        if (self->mPosition.y <= lbl_80556DEC) {
            self->mVelocity.x = 0.0f;
            self->mVelocity.y = -8.0f;
            self->mVelocity.z = 0.0f;
        }
        PSVEC4Add(&self->mPosition, &self->mVelocity, &to);
        if (self->mVelocity.y < 0.0f) {
            hit = fn_7F10B744(grounds, &self->mPosition, &to, 5, 0x84, 0x84);
        } else {
            hit = fn_7F10B744(grounds, &self->mPosition, &to, 4, 0x84, 0x84);
        }
        if (hit == 1) {
            SoundPlayAt(0x48, &self->mPosition, 0);
            fn_7F10B7C4(&hitAt);
            fn_7F10B784(wall, flags);
            /* the wall's normal */
            to.x = wall[0].z1 - wall[0].z0;
            to.y = 0.0f;
            to.z = wall[0].x0 - wall[0].x1;
            MirrorDirection(&to, &self->mVelocity, &self->mVelocity);
            self->mVelocity.x *= 0.6f;
            self->mVelocity.y *= 0.6f;
            self->mVelocity.z *= 0.6f;
            PSVEC4Add(&hitAt, &self->mVelocity, &self->mPosition);
            self->mTurn.x += 0x80;
            self->mTurn.y += 0x80;
            self->mTurn.z += 0x80;
        } else if (hit == 2) {
            if (self->mBounces == 0 || self->mBounces == 1) {
                SoundPlayAt(0x48, &self->mPosition, 0);
                self->mBounces++;
            }
            fn_7F10B7C4(&hitAt);
            fn_7F10B784(wall, flags);
            self->mVelocity.x = self->mVelocity.y * Random01() - 0.5f * self->mVelocity.y;
            self->mVelocity.z = self->mVelocity.y * Random01() - 0.5f * self->mVelocity.y;
            self->mVelocity.y *= -0.6f;
            PSVEC4Add(&hitAt, &self->mVelocity, &self->mPosition);
            if ((self->mVelocity.y > 0.0f ? self->mVelocity.y : -self->mVelocity.y) < 2.0f * AbsF(kGravity)
                || self->mPosition.y < lbl_80556DEC) {
                self->mPosition.y += 15.0f;
                self->mTurn.x = 0;
                self->mTurn.y = 4096.0f * Random01();
                self->mTurn.z = 0x400;
                self->mLies = 1;
                if ((flags[0] & 0x20000) && self->mPosition.y >= lbl_80556DEC) {
                    ActorEnd(self);
                    return;
                }
            } else {
                self->mTurn.x += 0x80;
                self->mTurn.y += 0x80;
                self->mTurn.z += 0x80;
            }
            LightsAt(&self->mPosition, &self->mLighting, NULL);
        } else {
            self->mPosition = to;
        }
        TransformMake(&self->mPosition, &self->mTurn);
        TransformGet2(&self->mMatrix);
    } else {
        TransformSet(&self->mMatrix);
    }
    TransformToObject(self->mObject);
    if (before.y > lbl_80556DEC && self->mPosition.y <= lbl_80556DEC) {
        WaterSplashSmall(&self->mPosition);
    }
}

static void DroppedMagazineEnd(DroppedMagazine* self) {
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
}

/* hashes of the models' names; 0, 7 and 1, 9 are the same */
static const s32 sModels[kMagazineKinds] = {
    0x612B2C, 0x612C70, 0x512DC4, 0x312E84, 0xA52912, 0xE12CAD, 0xE12B19, 0x612B2C, 0x012F9C, 0x612C70, 0x512F63, 0x612FB6
};

static s32 DroppedMagazineInit(DroppedMagazine* self, Matrix* at, s32 kind, Lighting* lighting, s32 set) {
    self->mIsCleaned = 0;
    self->mBounces = 0;
    self->mPosition.x = at->mRow[3].x;
    self->mPosition.y = at->mRow[3].y;
    self->mPosition.z = at->mRow[3].z;
    if (kind >= kMagazineKinds) {
        return -1;
    }
    self->mLies = 0;
    self->mKind = kind;
    if (self->mKind > kMagazineKinds) {
        return -1;
    }
    self->mObject = ObjectNew(ResourceGet(ResourceId(sModels[self->mKind], 'k')), 0x30, 0);
    if (self->mObject == NULL) {
        return -1;
    }
    ObjectShow(self->mObject);
    ObjectUseTextures(self->mObject, set);
    self->mObject->mFlags &= ~0x3000;
    self->mTime = kMagazineFrames;
    self->mVelocity.x = 2.0f * Random01();
    self->mVelocity.y = 0.0f;
    self->mVelocity.z = 2.0f * Random01();
    self->mTurn.x = 0;
    self->mTurn.y = 0;
    self->mTurn.z = 0;
    self->mLighting.mPlaces = lighting->mPlaces;
    self->mLighting.mColorRows = lighting->mColorRows;
    ObjectSetLighting(self->mObject, &self->mLighting);
    self->mNumber = sNumber;
    if (++sNumber >= kMagazines) {
        sNumber = 0;
    }
    TransformMake(&self->mPosition, &self->mTurn);
    TransformToObject(self->mObject);
    return 0;
}

void* NewDroppedMagazine(Matrix* at, s32 kind, Lighting* lighting, s32 set) {
    DroppedMagazine* self = ActorNew(6, kActorNoLowMemory, sizeof(DroppedMagazine), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DroppedMagazineUpdate, (ActorFunc)DroppedMagazineEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DroppedMagazineInit(self, at, kind, lighting, set) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
