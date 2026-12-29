#include "Game/FloatingText.h"
#include "Engine/Actor.h"
#include "Game/EffectTools.h"
#include "Runtime/String.h"

/* It fades in, stays and fades out. */

enum { kLetters = 64 };
enum { kComes = 1, kStays = 2, kGoes = 3 };                 /* mState */
enum { kComeFrames = 10, kStayFrames = 120, kGoFrames = 30 };

typedef struct FloatingText {
    Actor mActor;                   /* 0x00 */
    s32 mState;                     /* 0x30 */
    s32 mFrames;                    /* 0x34  what is left of the state; NewFloatingText leaves it 0 */
    Vec4 mPlace;                    /* 0x38 */
    GXColor mColor;                 /* 0x48  without its alpha */
    char mText[kLetters];           /* 0x4C */
} FloatingText;
CHECK_SIZEOF(FloatingText, 0x8C);

static void FloatingTextUpdate(FloatingText* self) {
    GXColor color = self->mColor;
    GXColor shown;

    switch (self->mState) {
    case kComes:
        color.a = (kComeFrames - self->mFrames) * 128 / kComeFrames;
        self->mFrames--;
        if (self->mFrames <= 0) {
            self->mState = kStays;
            self->mFrames = kStayFrames;
        }
        break;
    case kStays:
        color.a = 128;
        self->mFrames--;
        if (self->mFrames <= 0) {
            self->mState = kGoes;
            self->mFrames = kGoFrames;
        }
        break;
    case kGoes:
        color.a = self->mFrames * 128 / kGoFrames;
        self->mFrames--;
        if (self->mFrames <= 0) {
            ActorEnd(self);
            return;
        }
        break;
    }
    shown = color;
    DrawTextAt(&self->mPlace, self->mText, &shown);
}

static void FloatingTextEnd(FloatingText* self) {
}

static s32 FloatingTextInit(FloatingText* self) {
    self->mState = kComes;
    return 0;
}

void* NewFloatingText(const Vec4* at, const char* text, GXColor color) {
    FloatingText* self;

    if (strlen(text) >= kLetters) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(FloatingText), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FloatingTextUpdate, (ActorFunc)FloatingTextEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *at;
        self->mColor = color;
        strcpy(self->mText, text);
        if (FloatingTextInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
