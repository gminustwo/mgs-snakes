#include "Engine/Actor.h"
#include "Engine/ObjectFlags.h"
#include "Game/Body.h"
#include "Game/Ninja.h"
#include "Game/NinjaImage.h"

/* A copy of the ninja that stands where he was a few frames ago, in the same pose: two of them follow him when he is fast. */

enum { kImageFrames = 9, kImageParts = 22 };

typedef struct NinjaImage {
    ActorListEnd mActor;            /* 0x0000  as much as an actor that has no owner needs */
    Body mBody;                     /* 0x0020 */
    Body* mOf;                      /* 0x004C  the ninja's */
    Matrix mParts[kImageFrames][kImageParts];       /* 0x0050  his last poses */
    Matrix mMatrices[kImageFrames]; /* 0x31D0 */
    s32 mNow;                       /* 0x3410  the newest of them */
    s32 mDelay;                     /* 0x3414  which one is shown: so many frames before */
    s32* mIsOn;                     /* 0x3418  Ninja.mIsActive; 2: the image is thrown to the side */
    s8 mShown[kImageFrames];        /* 0x341C  0: not */
    s32 mFrames;                    /* 0x3428 */
    s32 mThrown;                    /* 0x342C  frames left of that */
    Lighting mLight;                /* 0x3430 */
} NinjaImage;
CHECK_SIZEOF(NinjaImage, 0x34B0);
CHECK_OFFSETOF(NinjaImage, mMatrices, 0x31D0);
CHECK_OFFSETOF(NinjaImage, mLight, 0x3430);

/* Two loops over the parts with nothing left in them. */
static void NinjaImageThrowBegins(Object* object) {
    s32 i;

    for (i = 0; i < kImageParts; i++) {
    }
}

static void NinjaImageThrowEnds(Object* object) {
    s32 i;

    for (i = 0; i < kImageParts; i++) {
    }
}

static void NinjaImageRemember(NinjaImage* self) {
    s32 i;
    Object* object;
    ObjectPart* part;

    object = self->mOf->mObject;
    part = object->mParts;
    self->mNow++;
    if (self->mNow >= kImageFrames) {
        self->mNow = 0;
    }
    self->mMatrices[self->mNow] = object->mMatrix;
    for (i = 0; i < object->mPartCount; i++) {
        self->mParts[self->mNow][i] = part->mMatrix;
        part++;
    }
}

static void NinjaImageDecide(NinjaImage* self) {
    Angles step;
    s32 isOn = *self->mIsOn;

    if (isOn == 2) {
        NinjaImageThrowBegins(self->mOf->mObject);
        self->mThrown = 2;
    }
    if (self->mThrown > 0) {
        fn_7F0C4E6C(RandomUnsigned(0x1000), 500, &step);
        self->mMatrices[self->mNow].mRow[3].x += step.x;
        self->mMatrices[self->mNow].mRow[3].z += step.z;
        self->mShown[self->mNow] = 2;
        self->mThrown--;
        if (self->mThrown == 0) {
            NinjaImageThrowEnds(self->mOf->mObject);
        }
    } else if (isOn == 0) {
        self->mShown[self->mNow] = 0;
    } else {
        self->mShown[self->mNow] = 1;
    }
}

static void NinjaImagePlace(NinjaImage* self) {
    s32 at;
    s32 i;
    Object* object;
    ObjectPart* part;

    object = self->mBody.mObject;
    part = object->mParts;
    at = self->mNow - self->mDelay;
    if (at < 0) {
        at += kImageFrames;
    }
    object->mMatrix = self->mMatrices[at];
    for (i = 0; i < object->mPartCount; i++) {
        part->mMatrix = self->mParts[at][i];
        part++;
    }
    if (self->mShown[at] != 0) {
        object->mFlags &= ~0x3000;
    } else {
        object->mFlags |= 0x3000;
    }
    self->mFrames++;
}

static void NinjaImageUpdate(NinjaImage* self) {
    Object* object;

    NinjaImageRemember(self);
    NinjaImageDecide(self);
    NinjaImagePlace(self);
    object = self->mBody.mObject;
    LightsAt(&object->mMatrix.mRow[3], &self->mLight, &object->mLights);
}

static void NinjaImageEnd(NinjaImage* self) {
    fn_7F042AAC(&self->mBody);
}

static s32 NinjaImageInit(NinjaImage* self, Body* of, s32 delay, s32* isOn, s32 isTextured) {
    GXColor color = {255, 255, 255, 255};
    Body* body = &self->mBody;

    fn_7F04272C(body, 0xF3A0E7, 0x22);
    fn_7F042C1C(body, of->mObject->mTurns);
    fn_7F042B20(body, &self->mLight);
    self->mOf = of;
    self->mDelay = delay;
    self->mNow = 0;
    self->mFrames = 0;
    self->mThrown = 0;
    self->mIsOn = isOn;
    if (!isTextured) {
        color.r = (8 - delay) * 10 + 60;
        color.g = (8 - delay) * 10 + 60;
        color.b = (8 - delay) * 10 + 120;
        body->mObject->mFlags |= kObjectPlainColor;
    }
    color.a = (8 - delay) * 10 + 60;
    body->mObject->mColor = color;
    ObjectAddFlags(self->mBody.mObject, kObjectWhole | 0x400000 | kObjectBlends, 0x1000);
    self->mLight.mPower[0] = (8 - delay) * 10 + 40;
    self->mLight.mPower[1] = (8 - delay) * 10 + 40;
    self->mLight.mPower[2] = (8 - delay) * 10 + 40;
    return 0;
}

void* fn_7F0BB40C(Body* of, s32 delay, s32* isOn, s32 isTextured) {
    NinjaImage* self = ActorNew(6, 0x2000, sizeof(NinjaImage), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)NinjaImageUpdate, (ActorFunc)NinjaImageEnd);
        if (NinjaImageInit(self, of, delay, isOn, isTextured) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
