#include "Engine/Actor.h"
#include "Engine/Object.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Splash.h"
#include "Game/StageReset.h"
#include "Game/Status.h"

/* Splashes where a figure's arms and legs move fast. */

enum { kParts = 22 };

typedef struct LimbSplash {
    Actor mActor;                   /* 0x000 */
    Vec4 mPlaces[kParts];           /* 0x030  where its parts are, */
    Vec4 mBefore[kParts];           /* 0x190  and where they were a frame ago */
    Object* mObject;                /* 0x2F0 */
    s32 mCount;                     /* 0x2F4 */
    s32 mFrames;                    /* 0x2F8  below 0: no end */
    f32 mStep;                      /* 0x2FC  only what moves farther than this in a frame */
} LimbSplash;
CHECK_SIZEOF(LimbSplash, 0x300);


/* The part that each one hangs on. */
static s32 sParents[kParts] = {0, 0, 1, 2, 3, 4, 5, 2, 7, 8, 9, 2, 11, 0, 13, 14, 15, 0, 17, 18, 19, 0};

static void LimbSplashUpdate(LimbSplash* self) {
    Angles angles;
    Vec4* place;
    s32 i;
    s32* parent;
    Vec4 way;
    Vec4* before;
    f32 length;

    if (self->mObject == NULL) {
        ActorEnd(self);
        return;
    }
    if (lbl_80575D5C == 0 && !GameStatus(0x10000000)) {
        s32 k;
        ObjectPart* part = self->mObject->mParts;
        Vec4* to = self->mBefore;

        for (k = 0; k < self->mCount; k++) {
            *to++ = part->mMatrix.mRow[3];
            part++;
        }
        return;
    } else {
        ObjectPart* part = self->mObject->mParts;
        Vec4* to = self->mPlaces;
        s32 k;

        for (k = 0; k < self->mCount; k++) {
            *to++ = part->mMatrix.mRow[3];
            part++;
        }
    }
    place = self->mPlaces;
    before = self->mBefore;
    parent = sParents;
    for (i = 0; i < self->mCount; i++) {
        if (i == 5 || i == 6 || i == 9 || i == 10 || i == 14 || i == 16 || i == 18 || i == 20) {
            way.x = place->x - before->x;
            way.y = place->y - before->y;
            way.z = place->z - before->z;
            length = VecLength(&way);
            if (length > self->mStep) {
                /* the game's mistake: the parent's number is counted from this part on, not from the first */
                fn_7F1C6BF4(&place[*parent], place, &angles);
                NewSplash(place, &angles, 2.0f * length);
            }
        }
        *before++ = *place++;
        parent++;
    }
    if (self->mFrames >= 0) {
        self->mFrames--;
        if (self->mFrames < 0) {
            ActorEnd(self);
        }
    }
}

static void LimbSplashEnd(LimbSplash* self) {
}

static s32 LimbSplashInit(LimbSplash* self, Object* object, s32 frames, f32 step) {
    s32 i;
    ObjectPart* part;
    Vec4* before;

    self->mObject = object;
    self->mFrames = frames;
    self->mStep = step;
    self->mCount = self->mObject->mPartCount < kParts ? self->mObject->mPartCount : kParts;
    before = self->mBefore;
    part = self->mObject->mParts;
    for (i = 0; i < self->mCount; i++) {
        *before++ = part->mMatrix.mRow[3];
        part++;
    }
    return 0;
}

void* NewLimbSplash(Object* object, s32 frames, f32 step) {
    LimbSplash* self = ActorNew(8, kActorNoLowMemory, sizeof(LimbSplash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LimbSplashUpdate, (ActorFunc)LimbSplashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LimbSplashInit(self, object, frames, step) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
