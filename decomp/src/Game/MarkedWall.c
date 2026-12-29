#include "Game/MarkedWall.h"
#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Game/WeaponUse.h"

enum { kWeapon = 14 };
#define kReach 1800.0f
#define kMargin 500.0f              /* so far beside the wall still counts */

static void MarkedWallUpdate(MarkedWall* self) {
    Vec4 from, toHit;
    Vec4 forward = {0.0f, 0.0f, 1.0f, 1.0f};
    Vec4 way;
    f32 length, top, bottom, most, least;

    MapSetCurrent(self->mMap);
    if (lbl_80580A24 != kWeapon) {
        return;
    }
    TransformSet(&gChannels[kChannelMain].mCamera);
    TransformDirections(&forward, &self->mAim, 1);
    if (-AbsF(PSVECDotProduct(&self->mAim, &self->mNormal)) < -0.7f && lbl_80580B54 != NULL) {
        MatrixApply(lbl_80580B54->mObject->mParent, &self->mMuzzle, &from);
        PSVEC4Subtract(&self->mPlace, &from, &way);
        length = PSVECDotProduct(&self->mNormal, &way);
        length = length / PSVECDotProduct(&self->mNormal, &self->mAim);
        if (length > 0.0f) {
            PSVEC4Scale(&self->mAim, &way, length);
            PSVEC4Add(&from, &way, &self->mHit);
            PSVEC4Scale(&self->mNormal, &way, 2.0f);
            PSVEC4Add(&self->mHit, &way, &self->mHit);
            self->mHit.w = 1.0f;
            top = kMargin + (self->mPlace.y + self->mHeight);
            bottom = self->mPlace.y - self->mHeight - kMargin;
            if (self->mHit.y < top && self->mHit.y > bottom) {
                if (self->mNormal.z >= 0.0f) {
                    most = kMargin + (self->mPlace.x + self->mWidth * self->mNormal.z);
                    least = self->mPlace.x - self->mWidth * self->mNormal.z - kMargin;
                } else {
                    most = kMargin + (self->mPlace.x - self->mWidth * self->mNormal.z);
                    least = self->mPlace.x + self->mWidth * self->mNormal.z - kMargin;
                }
                if (self->mHit.x < most && self->mHit.x > least) {
                    if (self->mNormal.x >= 0.0f) {
                        most = kMargin + (self->mPlace.z + self->mWidth * self->mNormal.x);
                        least = self->mPlace.z - self->mWidth * self->mNormal.x - kMargin;
                    } else {
                        most = kMargin + (self->mPlace.z - self->mWidth * self->mNormal.x);
                        least = self->mPlace.z + self->mWidth * self->mNormal.x - kMargin;
                    }
                    if (self->mHit.z < most && self->mHit.z > least) {
                        PSVEC4Subtract(&self->mHit, &from, &toHit);
                        if (fn_7F2F0218((Vec*)&toHit) < kReach) {
                            if (!(self->mFlags & kWallHasMarks)) {
                                ActorLink(self, NewWallMarks(self));
                                self->mFlags |= kWallHasMarks;
                            } else {
                                ActorSendToChildren(self, 2, 0);
                            }
                        }
                    }
                }
            }
        }
    }
}

static void MarkedWallEnd(MarkedWall* self) {
}

static s32 MarkedWallInit(MarkedWall* self, Vec4* place, Vec4* normal, f32 width, f32 height) {
    self->mPlace.x = place->x;
    self->mPlace.y = place->y;
    self->mPlace.z = place->z;
    self->mPlace.w = 1.0f;
    self->mHeight = height;
    self->mWidth = width;
    self->mNormal.x = normal->x;
    self->mNormal.y = normal->y;
    self->mNormal.y = 0.0f;
    self->mNormal.z = normal->z;
    VecNormalize(&self->mNormal, &self->mNormal);
    self->mNormal.w = 1.0f;
    self->mMuzzle.x = 0.0f;
    self->mMuzzle.y = 0.0f;
    self->mMuzzle.z = 0.0f;
    self->mMuzzle.w = 1.0f;
    return 0;
}

void* NewMarkedWall(Vec4* place, Vec4* normal, f32 width, f32 height) {
    MarkedWall* self = ActorNew(6, 0x2000, sizeof(MarkedWall), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MarkedWallUpdate, (ActorFunc)MarkedWallEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (MarkedWallInit(self, place, normal, width, height) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    self->mMap = gCurrentMap;       /* also when there is no memory: the game's mistake */
    return self;
}
