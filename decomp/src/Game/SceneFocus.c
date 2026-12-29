#include "Engine/System.h"
#include "Game/SceneFx.h"

/* Which distances are sharp in a cutscene's picture: there are two depths, and the picture becomes blurred over some way before and behind
   each (a guess: SceneBlurFarDraw and SceneBlurNearDraw, which ask here, draw with a depth test). */

/* a number that changes in some time */
typedef struct FocusValue {
    f32 mFrom, mTo;                 /* 0x00 */
    f32 mNow;                       /* 0x08 */
    s32 mTime;                      /* 0x0C  300 a second; -1: it stands still */
    s32 mLength;                    /* 0x10 */
} FocusValue;

typedef struct SceneFocus {
    Actor mActor;                   /* 0x00 */
    s32 mFlags;                     /* 0x30  1: it is off */
    FocusValue mNearBefore;         /* 0x34 */
    FocusValue mNearBehind;         /* 0x48 */
    FocusValue mFarBefore;          /* 0x5C */
    FocusValue mFarBehind;          /* 0x70 */
} SceneFocus;
CHECK_SIZEOF(SceneFocus, 0x84);

extern f32 lbl_80574688;            /* the farther depth, */
extern f32 lbl_8057468C;            /* the nearer one (guesses) */

static SceneFocus* sFocus;          /* 80575800 */

f32 SceneFocusFarBegin(void) {
    if (sFocus != NULL && !(sFocus->mFlags & 1)) {
        return lbl_80574688 - sFocus->mFarBefore.mNow;
    }
    return lbl_80574688;
}

f32 SceneFocusFarEnd(void) {
    if (sFocus != NULL && !(sFocus->mFlags & 1)) {
        return lbl_80574688 + sFocus->mFarBehind.mNow;
    }
    return lbl_80574688;
}

f32 SceneFocusNearBegin(void) {
    if (sFocus != NULL && !(sFocus->mFlags & 1)) {
        return lbl_8057468C - sFocus->mNearBefore.mNow;
    }
    return lbl_8057468C;
}

f32 SceneFocusNearEnd(void) {
    if (sFocus != NULL && !(sFocus->mFlags & 1)) {
        return lbl_8057468C + sFocus->mNearBehind.mNow;
    }
    return lbl_8057468C;
}

static void FocusValueMove(f32* now, s32* time, f32 from, f32 to, s32 length) {
    f32 part;

    *time += (gFrameTicks + 1) * 5;
    if (*time > length) {
        *time = -1;
        part = 1.0f;
    } else {
        part = (f32)*time / (f32)length;
    }
    *now = part * (to - from) + from;
}

#define FOCUS_MOVE(value)                                                                               \
    if (value.mTime >= 0) {                                                                             \
        FocusValueMove(&value.mNow, &value.mTime, value.mFrom, value.mTo, value.mLength);               \
    }

static void SceneFocusUpdate(SceneFocus* self) {
    if (self->mFlags & 1) {
        return;
    }
    FOCUS_MOVE(self->mNearBefore);
    FOCUS_MOVE(self->mNearBehind);
    FOCUS_MOVE(self->mFarBefore);
    FOCUS_MOVE(self->mFarBehind);
}

static void SceneFocusEnd(SceneFocus* self) {
    sFocus = NULL;
}

static void FocusValueSet(f32* to, s32* length, s32* time, f32 value, s32 frames) {
    if (frames == 0) {
        frames = 1;
    }
    *to = value;
    *length = frames;
    *time = 0;
}

#define FOCUS_SET(value, to, frames) FocusValueSet(&value.mTo, &value.mLength, &value.mTime, to, frames)

/* value: the number again, one to four distances, and the time it takes */
static s32 SceneFocusMessage(SceneFocus* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case 0:
        self->mFlags &= ~1;
        break;
    case 1:
        self->mFlags |= 1;
        break;
    case 2:
        FOCUS_SET(self->mNearBefore, words[1], words[2]);
        break;
    case 3:
        FOCUS_SET(self->mNearBehind, words[1], words[2]);
        break;
    case 4:
        FOCUS_SET(self->mNearBefore, words[1], words[3]);
        FOCUS_SET(self->mNearBehind, words[2], words[3]);
        break;
    case 5:
        FOCUS_SET(self->mFarBefore, words[1], words[2]);
        break;
    case 6:
        FOCUS_SET(self->mFarBehind, words[1], words[2]);
        break;
    case 7:
        FOCUS_SET(self->mFarBefore, words[1], words[3]);
        FOCUS_SET(self->mFarBehind, words[2], words[3]);
        break;
    case 8:
        FOCUS_SET(self->mNearBefore, words[1], words[5]);
        FOCUS_SET(self->mNearBehind, words[2], words[5]);
        FOCUS_SET(self->mFarBefore, words[3], words[5]);
        FOCUS_SET(self->mFarBehind, words[4], words[5]);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

#define FOCUS_INIT(value)   \
    value.mFrom = 500.0f;   \
    value.mTo = 500.0f;     \
    value.mNow = 500.0f;    \
    value.mTime = -1;       \
    value.mLength = -1

void* NewSceneFocus(void) {
    SceneFocus* self;

    if (sFocus != NULL) {
        return NULL;
    }
    self = ActorNew(7, 0x2000, sizeof(SceneFocus), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneFocusUpdate, (ActorFunc)SceneFocusEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mFlags = 0;
        FOCUS_INIT(self->mNearBefore);
        FOCUS_INIT(self->mNearBehind);
        FOCUS_INIT(self->mFarBefore);
        FOCUS_INIT(self->mFarBehind);
        ActorSetMessage(self, (ActorMessageFunc)SceneFocusMessage);
        sFocus = self;
    }
    return self;
}
