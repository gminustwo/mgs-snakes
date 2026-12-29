#include "Engine/System.h"
#include "Game/SceneTasks.h"

/* Two numbers that a cutscene lets go from one value to another. Whoever read them was left out of the game (a guess: distances, like the
   four of Game/SceneFocus.c, whose table entry is another one). There is only one of these. */

typedef struct SceneDepths {
    Actor mActor;                   /* 0x00 */
    s32 mFlags;                     /* 0x30  1: it stands still */
    f32 mTo1;                       /* 0x34 */
    f32 mFrom1;                     /* 0x38 */
    f32 mTo2;                       /* 0x3C */
    f32 mFrom2;                     /* 0x40 */
    s32 mTime1;                     /* 0x44  300 a second, -1: it is there */
    s32 mLength1;                   /* 0x48 */
    s32 mTime2;                     /* 0x4C */
    s32 mLength2;                   /* 0x50 */
} SceneDepths;
CHECK_SIZEOF(SceneDepths, 0x54);

static SceneDepths* sDepths;        /* 8057F878 */

static void SetDepth2(f32 to, s32 length) {
    SceneDepths* self = sDepths;

    if (self != NULL) {
        if (self->mTime2 >= 0) {
            self->mFrom2 = (f32)self->mTime2 / (f32)self->mLength2 * (self->mTo2 - self->mFrom2) + self->mFrom2;
        } else {
            self->mFrom2 = self->mTo2;
        }
        sDepths->mTo2 = to;
        sDepths->mTime2 = 0;
        sDepths->mLength2 = length;
        if (length <= 0) {
            sDepths->mTime2 = -1;
        }
    }
}

static void SetDepth1(f32 to, s32 length) {
    SceneDepths* self = sDepths;

    if (self != NULL) {
        if (self->mTime1 >= 0) {
            self->mFrom1 = (f32)self->mTime1 / (f32)self->mLength1 * (self->mTo1 - self->mFrom1) + self->mFrom1;
        } else {
            self->mFrom1 = self->mTo1;
        }
        sDepths->mTo1 = to;
        sDepths->mTime1 = 0;
        sDepths->mLength1 = length;
        if (length <= 0) {
            sDepths->mTime1 = -1;
        }
    }
}

static void SceneDepthsUpdate(SceneDepths* self) {
    if (self->mFlags & 1) {
        return;
    }
    if (self->mTime2 >= 0) {
        self->mTime2 += (gFrameTicks + 1) * 5;
        if (self->mTime2 > self->mLength2) {
            self->mTime2 = -1;
        }
    }
    if (self->mTime1 >= 0) {
        self->mTime1 += (gFrameTicks + 1) * 5;
        if (self->mTime1 > self->mLength1) {
            self->mTime1 = -1;
        }
    }
}

static void SceneDepthsEnd(SceneDepths* self) {
    sDepths = NULL;
}

static s32 SceneDepthsMessage(SceneDepths* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case 0:
        self->mFlags &= ~1;
        break;
    case 1:
        self->mFlags |= 1;
        break;
    case 2:
        SetDepth2(words[1], words[3]);
        SetDepth1(words[2], words[3]);
        break;
    case 3:
        SetDepth2(words[1], words[2]);
        break;
    case 4:
        SetDepth1(words[1], words[2]);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneDepths(void) {
    SceneDepths* self;

    if (sDepths != NULL) {
        return NULL;
    }
    self = ActorNew(7, 0x2000, sizeof(SceneDepths), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneDepthsUpdate, (ActorFunc)SceneDepthsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mFlags = 0;
        self->mTo1 = 1000.0f;
        self->mFrom1 = 1000.0f;
        self->mTo2 = 1000.0f;
        self->mFrom2 = 1000.0f;
        self->mTime1 = -1;
        self->mLength1 = 1;
        self->mTime2 = -1;
        self->mLength2 = 1;
        ActorSetMessage(self, (ActorMessageFunc)SceneDepthsMessage);
        sDepths = self;
    }
    return self;
}
