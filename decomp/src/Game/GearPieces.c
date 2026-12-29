#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Refraction.h"
#include "Engine/Resource.h"
#include "Game/ClothStrip.h"
#include "Game/Control.h"
#include "Game/Gear.h"
#include "Game/Hanging.h"
#include "Game/Scene.h"
#include "Game/Status.h"

/* The gear of one body: pieces that swing, pieces between two of its parts and pieces that follow late, in this order. */

/* The body belongs to an owner with a control: Snake (Game/SnakeActor.h) and the guards have them at this distance. */
#define BODY_CONTROL(body) ((Control*)((u8*)(body) - 0x190))

typedef struct GearPieces {
    Actor mActor;                   /* 0x00 */
    Object** mObjects;              /* 0x30  of all of them */
    Body* mBody;                    /* 0x34 */
    HangSwing* mSwinging;           /* 0x38 */
    s32 mSwingingCount;             /* 0x3C */
    HangBetween* mFixed;            /* 0x40 */
    s32 mFixedCount;                /* 0x44 */
    HangLater* mMore;               /* 0x48 */
    s32 mMoreCount;                 /* 0x4C */
    s32 mName;                      /* 0x50  its body's owner's */
    s32 mIsHidden;                  /* 0x54 */
} GearPieces;
CHECK_SIZEOF(GearPieces, 0x58);

static void GearPiecesUpdate(GearPieces* self) {
    Object** object;
    Message* messages;
    s32 count = self->mSwingingCount + self->mFixedCount + self->mMoreCount;
    s32 k, i;
    s32 hidden;
    s32 isJump;

    /* "soubihin S" (equipment): body's name, 0 hide, 1 show, -1 the other way round */
    for (i = MessagesFor(NameHash("\xC1\xF5\xC8\xF7\xC9\xCA\xA3\xD3"), &messages); i > 0; i--) {
        s32* words = messages->mWords;
        s32 command = words[0];

        if (words[1] == self->mName) {
            switch (command) {
            case 0:
                switch (words[2]) {
                case 0:
                case 1:
                    self->mIsHidden = !words[2];
                    break;
                case -1:
                    self->mIsHidden ^= 1;
                    break;
                }
                break;
            }
        }
        messages++;
    }

    object = self->mObjects;
    for (k = 0; k < count; k++, object++) {
        if (*object != NULL) {
            (*object)->mFlags &= ~0x3000;
            (*object)->mGroups = self->mBody->mObject->mGroups;
            RefractionCopy(self->mBody->mObject, *object);
        }
    }
    object = self->mObjects;
    hidden = 0xF;
    if (self->mBody->mShadow != NULL) {
        hidden &= self->mBody->mShadow->mFlags >> 8 & 0xF;
    }
    hidden &= self->mBody->mObject->mFlags >> 12 & 0xF;
    for (i = 0; i < count; i++, object++) {
        if (*object != NULL) {
            (*object)->mFlags = (*object)->mFlags & ~0xF000 | hidden << 12;
        }
    }
    if (self->mIsHidden) {
        object = self->mObjects;
        for (i = 0; i < count; i++, object++) {
            if (*object != NULL) {
                (*object)->mFlags |= 0xF000;
            }
        }
    }

    if ((lbl_805732E0 & 1) && lbl_805732DC || GameStatus(0x10000000) && (lbl_805732E4 & 1)) {
        isJump = 1;
    } else {
        isJump = 0;
    }
    object = self->mObjects;
    for (i = 0; i < self->mSwingingCount; i++, object++) {
        if (*object != NULL) {
            if (self->mSwinging[i].mIsNew || isJump) {
                HangSwingReset(&self->mSwinging[i]);
                self->mSwinging[i].mIsNew = 0;
            }
            HangSwingMove(*object, &self->mSwinging[i]);
        }
    }
    for (i = 0; i < self->mFixedCount; i++, object++) {
        if (*object != NULL) {
            if (self->mFixed[i].mIsNew) {
                self->mFixed[i].mIsNew = 0;
            }
            HangBetweenMove(*object, &self->mFixed[i]);
        }
    }
    for (i = 0; i < self->mMoreCount; i++, object++) {
        if (*object != NULL) {
            if (self->mMore[i].mIsNew || isJump) {
                HangLaterReset(&self->mMore[i]);
                self->mMore[i].mIsNew = 0;
            }
            HangLaterMove(*object, &self->mMore[i]);
        }
    }
}

static void GearPiecesEnd(GearPieces* self) {
    s32 count, i, k;

    if (self->mObjects != NULL) {
        count = self->mSwingingCount + self->mFixedCount + self->mMoreCount;
        for (i = 0; i < count; i++) {
            if (self->mObjects[i] != NULL) {
                if (self->mObjects[i]->mFlags & 0x4000080) {
                    RefractionRemove(self->mObjects[i]);
                }
                ObjectHide(self->mObjects[i]);
                ObjectFree(self->mObjects[i]);
            }
        }
        GV_FreeMemory(self->mObjects);
    }
    if (self->mSwinging != NULL) {
        GV_FreeMemory(self->mSwinging);
    }
    if (self->mFixed != NULL) {
        GV_FreeMemory(self->mFixed);
    }
    if (self->mMore != NULL) {
        for (k = 0; k < self->mMoreCount; k++) {
            HangLaterFree(&self->mMore[k]);
        }
        GV_FreeMemory(self->mMore);
    }
}

static s32 GearPieceMake(Object** object, s32 model) {
    Model* resource = ResourceGet(ResourceId(model, 'k'));

    if (resource == NULL) {
        return 0;
    }
    if ((*object = ObjectNew(resource, 0x22, 0)) == NULL) {
        return 0;
    }
    ObjectShow(*object);
    (*object)->mFlags |= 0x3000;
    return 1;
}

static s32 GearPiecesInit(GearPieces* self, Body* body, const GearSwinging* swinging, s32 swingingCount, const GearFixed* fixed, s32 fixedCount,
                          const GearMore* more, s32 moreCount) {
    Object** object;
    s32 i;
    s32 count = swingingCount + fixedCount + moreCount;

    self->mObjects = NULL;
    self->mBody = body;
    self->mSwinging = NULL;
    self->mSwingingCount = 0;
    self->mFixed = NULL;
    self->mFixedCount = 0;
    self->mMore = NULL;
    self->mMoreCount = 0;
    if (body == NULL) {
        return 0;
    }
    self->mName = (s32)body->mShadow;       /* set again below */
    if ((self->mObjects = GV_AllocMemory(count * sizeof(Object*))) == NULL) {
        return 0;
    }
    MemClear(self->mObjects, count * sizeof(Object*));
    self->mSwingingCount = swingingCount;
    self->mFixedCount = fixedCount;
    self->mMoreCount = moreCount;
    if (swingingCount > 0) {
        if ((self->mSwinging = GV_AllocMemory(swingingCount * sizeof(HangSwing))) == NULL) {
            return 0;
        }
    }
    if (fixedCount > 0) {
        if ((self->mFixed = GV_AllocMemory(fixedCount * sizeof(HangBetween))) == NULL) {
            return 0;
        }
    }
    if (moreCount > 0) {
        if ((self->mMore = GV_AllocMemory(moreCount * sizeof(HangLater))) == NULL) {
            return 0;
        }
    }
    object = self->mObjects;
    for (i = 0; i < swingingCount; i++, object++) {
        if (GearPieceMake(object, swinging[i].mModel) && HangSwingMeasure(*object, &self->mSwinging[i])) {
            HangSwingSet(&self->mSwinging[i], *object, swinging[i].mAxis, swinging[i].mAngles, body, swinging[i].mPart, swinging[i].mPlace,
                         swinging[i].mWays, swinging[i].mAngle, swinging[i].x1c_);
        }
    }
    for (i = 0; i < fixedCount; i++, object++) {
        if (GearPieceMake(object, fixed[i].mModel) && HangBetweenMeasure(*object, &self->mFixed[i])) {
            HangBetweenSet(&self->mFixed[i], *object, fixed[i].mAxis, fixed[i].mAngles, body, fixed[i].mPart, fixed[i].mPlace,
                           fixed[i].mEndPart, fixed[i].mEnd);
        }
    }
    for (i = 0; i < moreCount; i++, object++) {
        if (GearPieceMake(object, more[i].mModel)) {
            HangLaterSet(&self->mMore[i], *object, more[i].mAngles, body, more[i].mPart, more[i].mPlace, more[i].mDelay);
            HangLaterAlloc(&self->mMore[i]);
        }
    }
    if (self->mBody != NULL) {
        self->mName = BODY_CONTROL(self->mBody)->mName;
    }
    return 1;
}

void* fn_7F2F8060(Body* body, const GearSwinging* swinging, s32 swingingCount, const GearFixed* fixed, s32 fixedCount, const GearMore* more,
                  s32 moreCount) {
    GearPieces* self = ActorNew(10, 0x2000, sizeof(GearPieces), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GearPiecesUpdate, (ActorFunc)GearPiecesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = 0;
        self->mIsHidden = 0;
        if (!GearPiecesInit(self, body, swinging, swingingCount, fixed, fixedCount, more, moreCount)) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
