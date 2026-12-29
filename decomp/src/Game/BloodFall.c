#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Prim.h"
#include "Game/Blood.h"
#include "Game/BloodFall.h"
#include "Game/EffectTools.h"
#include "Game/Effects.h"
#include "Game/Map.h"
#include "Game/Walls.h"

/* A lump that falls and leaves a stain. In what is left the stain is made at once and the actor ends before its first frame. */

typedef struct BloodFall {
    Actor mActor;                   /* 0x00 */
    u8 x30_[4];
    s32 mSpot;                      /* 0x34  for fn_7F1E6358 */
    Prim* mPrim;                    /* 0x38  never made */
    s32 mGround;                    /* 0x3C  what fn_7F106A30 found, 0: no ground that it can land on */
    f32 mGroundY;                   /* 0x40 */
    Angles mSlope;                  /* 0x44 */
    s32 x4c_;
    s32 mTime;                      /* 0x50  frames left */
    s32 mFrames;                    /* 0x54  for the stain */
    f32 mSize;                      /* 0x58 */
    Vec4 mPlace;                    /* 0x5C */
    Vec4 mSpeed;                    /* 0x6C */
} BloodFall;
CHECK_SIZEOF(BloodFall, 0x7C);

/* 0: it has landed */
static s32 BloodFallMove(BloodFall* self) {
    self->mSpeed.y += kGravity;
    if (self->mSpeed.y < -300.0f) {
        self->mSpeed.y = -300.0f;
    }
    self->mPlace.y += self->mSpeed.y;
    self->mPrim->mBuffer ^= 1;
    self->mPrim->mPoints[self->mPrim->mBuffer][0] = self->mPlace;
    if (self->mGround != 0 && self->mPlace.y < self->mGroundY) {
        self->mPlace.y = self->mGroundY;
        if (self->mSize > 0.0f) {
            fn_7F1E6358(&self->mPlace, &self->mSlope, self->mFrames, self->mSize, self->mSpot);
        }
        return 0;
    }
    return 1;
}

static void BloodFallUpdate(BloodFall* self) {
    if (self->mTime-- > 0) {
        if (self->mTime > 890) {
            self->mPrim->mFlags |= 0x3000;
        } else {
            self->mPrim->mFlags &= ~0x3000;
        }
        PrimUseTexture(self->mPrim, gTextureSet);
        if (!BloodFallMove(self)) {
            ActorEnd(self);
        }
    } else {
        ActorEnd(self);
    }
}

static void BloodFallEnd(BloodFall* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 BloodFallInit(BloodFall* self, Vec4* at, s32 frames, s32 x4c, s32 size, s32 spot) {
    ControlWall floors[2];
    f32 heights[2];
    s32 kinds[2];

    self->mPlace = *at;
    self->mSpeed = lbl_7F493220;
    self->mSpot = spot;
    self->mSize = size;
    self->x4c_ = x4c;
    self->mGround = fn_7F106A30(MapsGrounds(gTextureSet), at, 15, 0x800);
    self->mGroundY = -32000.0f;
    if (self->mGround & 1) {
        fn_7F106DDC(floors, kinds);
        if (!(floors[0].mFlags & 0x28000)) {
            f32 minX, maxX, minZ, maxZ;
            f32 width, depth;

            FloorAngles(&floors[0], &self->mSlope);
            fn_7F106FC0(heights);
            self->mGroundY = 2.0f + heights[0];
            minX = floors[0].x0 < floors[0].x1 ? floors[0].x0 : floors[0].x1;
            minX = minX < floors[0].x2 ? minX : floors[0].x2;
            minX = minX < floors[0].x3 ? minX : floors[0].x3;
            minZ = floors[0].z0 < floors[0].z1 ? floors[0].z0 : floors[0].z1;
            minZ = minZ < floors[0].z2 ? minZ : floors[0].z2;
            minZ = minZ < floors[0].z3 ? minZ : floors[0].z3;
            maxX = floors[0].x0 > floors[0].x1 ? floors[0].x0 : floors[0].x1;
            maxX = maxX > floors[0].x2 ? maxX : floors[0].x2;
            maxX = maxX > floors[0].x3 ? maxX : floors[0].x3;
            maxZ = floors[0].z0 > floors[0].z1 ? floors[0].z0 : floors[0].z1;
            maxZ = maxZ > floors[0].z2 ? maxZ : floors[0].z2;
            maxZ = maxZ > floors[0].z3 ? maxZ : floors[0].z3;
            width = maxX - minX;
            depth = maxZ - minZ;
            if ((width < depth ? width : depth) < 400.0f) {
                self->mGround = 0;
            } else {
                /* off the floor's edges */
                if (self->mPlace.x > maxX - size) {
                    self->mPlace.x = maxX - size;
                } else if (self->mPlace.x < minX + size) {
                    self->mPlace.x = minX + size;
                }
                if (self->mPlace.z > maxZ - size) {
                    self->mPlace.z = maxZ - size;
                } else if (self->mPlace.z < minZ + size) {
                    self->mPlace.z = minZ + size;
                }
            }
        }
    }
    self->mFrames = frames;
    self->mTime = 900;
    if (self->mTime <= 0) {
        self->mTime = 1;
    }
    if ((self->mGround & 1) && !(kinds[0] & 0x800)) {
        self->mPlace.y = self->mGroundY;
        fn_7F1E6358(&self->mPlace, &self->mSlope, 3000, self->mSize, self->mSpot);
    }
    return -1;
}

void* fn_7F1E33AC(Vec4* at, s32 frames, s32 x4c, s32 place) {
    BloodFall* self;

    if (gState->mFlags & 8) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(BloodFall), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodFallUpdate, (ActorFunc)BloodFallEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BloodFallInit(self, at, frames, x4c, 128, place) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
