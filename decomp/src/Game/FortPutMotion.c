#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/FortPutMotion.h"
#include "Game/PutTools.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

/* An object that plays motions where it was put, for doors and the like (Game/FortPutMotion.h). */

typedef void (*EndedFunc)(s32 number);

typedef struct FortPutMotion {
    Actor mActor;                   /* 0x00 */
    Vec4 mPlace;                    /* 0x30 */
    Vec4 mStep;                     /* 0x40  from its motion */
    Angles mAngles;                 /* 0x50 */
    Body mBody;                     /* 0x58 */
    s32 mScript;                    /* 0x84 */
    EndedFunc mEnded;               /* 0x88 */
    s32 mFlags;                     /* 0x8C  kPut... */
    s32 mName;                      /* 0x90 */
    s32 x94_;                       /* 0x94  1 after message 6 */
} FortPutMotion;
CHECK_SIZEOF(FortPutMotion, 0x98);

#define ALL_BONES 0xFFFFFLL

static void FortPutMotionMove(FortPutMotion* self) {
    Vec4 at;

    fn_7F04291C(&self->mBody);
    if (!(self->mFlags & kPutStaysThere)) {
        PSVEC4Add(&self->mPlace, &self->mStep, &self->mPlace);
    }
    at = self->mPlace;
    at.y += self->mBody.mMotion->mHeight;
    TransformMake(&at, &self->mAngles);
    fn_7F0429C4(&self->mBody);
    if (!(self->mFlags & kPutNoEnd) && self->mBody.mMotion->mLayers->mFlags & 4) {
        if (self->mScript != 0) {
            ScriptCall(self->mScript, NULL);
        }
        if (self->mEnded != NULL) {
            self->mEnded(self->mBody.mMotion->mLayers->mNumber);
            switch (self->mBody.mMotion->mLayers->mNumber) {
            case 0: {
                Vec4 middle = self->mPlace;     /* half way to the eye */
                Vec4* eye = &ViewGet(0)->mEye;

                PSVEC4Add(&middle, eye, &middle);
                PSVEC4Scale(&middle, &middle, 0.5f);
                SoundPlayAt(0x2AF, &middle, 0);
                break;
            }
            case 1: {
                Vec4 middle = self->mPlace;
                Vec4* eye = &ViewGet(0)->mEye;

                PSVEC4Add(&middle, eye, &middle);
                PSVEC4Scale(&middle, &middle, 0.5f);
                SoundPlayAt(0x2AD, &middle, 0);
                break;
            }
            }
        }
        self->mFlags |= kPutEnded;
    }
}

static void FortPutMotionRead(FortPutMotion* self);

static void FortPutMotionUpdate(FortPutMotion* self) {
    FortPutMotionRead(self);
    if (!(self->mFlags & kPutEnded)) {
        FortPutMotionMove(self);
    }
}

static void FortPutMotionRead(FortPutMotion* self) {
    Message* message;
    s32 i;

    for (i = MessagesFor(self->mName, &message); i > 0; i--, message++) {
        switch (message->mWords[0]) {
        case 0:
            self->mAngles.x = message->mWords[1];
            self->mAngles.y = message->mWords[2];
            self->mAngles.z = message->mWords[3];
            break;
        case 1:
            self->mPlace.x = message->mWords[1];
            self->mPlace.y = message->mWords[2];
            self->mPlace.z = message->mWords[3];
            break;
        case 2:
            self->mFlags |= kPutEnded;
            break;
        case 3:
            if (self->mEnded != NULL) {
                SoundPlayAt(0x2AE, &self->mPlace, 0);
            }
            self->mFlags &= ~kPutEnded;
            fn_7F042C94(&self->mBody, 0, message->mWords[1], 0, ALL_BONES, message->mWords[2]);
            break;
        case 4:
            if (self->mEnded != NULL) {
                SoundPlayAt(0x2AE, &self->mPlace, 0);
            }
            self->mFlags &= ~kPutEnded;
            self->mFlags |= kPutNoEnd;
            fn_7F042C94(&self->mBody, 0, message->mWords[1], 0, ALL_BONES, message->mWords[2]);
            break;
        case 5:
            SoundPlayAt(0x2AE, &self->mPlace, 0);
            fn_7F042C94(&self->mBody, 0, message->mWords[1], 0, ALL_BONES, message->mWords[2]);
            self->mFlags &= ~kPutEnded;
            self->mFlags |= kPutNoEnd;
            break;
        case 6:
            fn_7F042C94(&self->mBody, 0, 1, 0, ALL_BONES, message->mWords[2]);
            self->x94_ = 1;
            self->mFlags &= ~kPutEnded;
            self->mFlags |= kPutNoEnd;
            break;
        }
    }
}

static void FortPutMotionEnd(FortPutMotion* self) {
    fn_7F042AAC(&self->mBody);
}

static s32 FortPutMotionInit(FortPutMotion* self, s32 name, s32 map, s32 model, s32 r7, s32 motions, s32 number, Vec4* place,
    const Angles* angles, s32 script, s32 flags, EndedFunc ended) {
    self->mName = name;
    self->mFlags = flags;
    self->mScript = script;
    *(Vec*)&self->mPlace = *(Vec*)place;
    self->mAngles.x = angles->x;
    self->mAngles.y = angles->y;
    self->mAngles.z = angles->z;
    self->mEnded = ended;
    if (model == 0) {
        return Complain("No kms-ID : NewFortPutMotion\n");
    }
    fn_7F04272C(&self->mBody, model, 0x22);
    if (motions == 0) {
        return Complain("No mar-ID : NewFortPutMotion\n");
    }
    fn_7F042C2C(&self->mBody, 0, motions, 0x40000);
    fn_7F042B6C(&self->mBody, &self->mStep);
    fn_7F042C94(&self->mBody, 0, number, 0, ALL_BONES, 0);
    if (r7 != 0) {
        BodyNothing(&self->mBody, r7, 0);
    }
    FortPutMotionMove(self);
    return 0;
}

void* NewFortPutMotion(s32 name, s32 map, s32 model, s32 r6, s32 motions, s32 number, Vec4* place, const Angles* angles, s32 flags,
    EndedFunc ended) {
    FortPutMotion* self = ActorNew(6, 0x2000, sizeof(FortPutMotion), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FortPutMotionUpdate, (ActorFunc)FortPutMotionEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FortPutMotionInit(self, name, map, model, r6, motions, number, place, angles, 0, flags, ended) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
