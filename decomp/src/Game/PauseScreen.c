#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Script.h"
#include "Game/GameTask.h"
#include "Game/Layout.h"
#include "Game/PadRepeat.h"
#include "Game/SoundPlace.h"
#include "Game/StatusSet.h"

/* The menu that a pause may open: go on, or one of two things that the script does. */

enum { kGoesOn = 0, kRetry = 1, kEnd = 2, kChoices = 3 };       /* guesses, by the script's letters r and e */

enum { kStepClosed = 0, kStepChoose = 1, kStepLeave = 2 };

typedef struct PauseScreen {
    Actor mActor;                   /* 0x00 */
    s32 mScript;                    /* 0x30  what the script's command was given */
    s32 mLayout;                    /* 0x34 */
    s32 mNext;                      /* 0x38  the movement that is to come, 0: none */
    s32 mMoves;                     /* 0x3C  1: one runs */
    s32 mOnRetry;                   /* 0x40  the script's functions, 0: none */
    s32 mOnEnd;                     /* 0x44 */
    PadRepeat mPad;                 /* 0x48 */
    s32 mChoice;                    /* 0xD8 */
    s32 mStep;                      /* 0xDC  kStepLeave and more: after a choice (kStepLeave + mChoice) */
} PauseScreen;
CHECK_SIZEOF(PauseScreen, 0xE0);

static s8 sIsOff;                   /* 1: a pause is only a pause */

static void PauseScreenChoose(PauseScreen* self) {
    static const s32 kUp[kChoices] = {0x3029A, 0xC1E0B5, 0x3118B9};         /* the movements from each choice to the next */
    static const s32 kDown[kChoices] = {0xC9465A, 0x6241D3, 0xDFD9A3};

    switch (self->mPad.mPressed) {
    case kPadStart:
        self->mChoice = kGoesOn;
    case kPadSquare:
        switch (self->mChoice) {
        case kGoesOn:
            SoundPlay(0x20, 0x3F, 0xF9);
            break;
        case kRetry:
            SoundPlay(0x20, 0x3F, 0xFA);
            if (self->mOnRetry != 0) {
                GameScriptCallInPlay(self->mOnRetry, NULL);
            }
            break;
        case kEnd:
            SoundPlay(0x20, 0x3F, 0xFA);
            if (self->mOnEnd != 0) {
                GameScriptCallInPlay(self->mOnEnd, NULL);
            }
            break;
        }
        self->mNext = 0x2515E2;
        self->mStep = self->mChoice + kStepLeave;
        break;
    case kPadUp:
        self->mNext = kUp[self->mChoice];
        self->mChoice--;
        if (self->mChoice < 0) {
            self->mChoice = kChoices - 1;
        }
        SoundPlay(0x20, 0x3F, 0xF8);
        break;
    case kPadDown:
        self->mNext = kDown[self->mChoice];
        self->mChoice++;
        if (self->mChoice > kChoices - 1) {
            self->mChoice = 0;
        }
        SoundPlay(0x20, 0x3F, 0xF8);
        break;
    }
}

static void PauseScreenUpdate(PauseScreen* self) {
    if (fn_7F2E50A0(self->mLayout) == 0) {
        if (self->mNext != 0) {
            fn_7F2E4C98(self->mLayout, self->mNext);
            self->mNext = 0;
            self->mMoves = 1;
        } else {
            self->mMoves = 0;
        }
    } else {
        self->mMoves = 1;
    }
    fn_7F306FA4(&self->mPad, 30, 20, self->mMoves);
    if (self->mMoves == 0) {
        switch (self->mStep) {
        case kStepLeave + kRetry:           /* the script goes on from here */
            break;
        case kStepClosed:
            if (gPause == 2 && sIsOff == 0) {
                SoundPlay(0x20, 0x3F, 0xF9);
                GameStatusSet(0x200);
                fn_7F3AED60(1);
                self->mNext = 0x85A712;
                self->mChoice = kGoesOn;
                self->mStep = kStepChoose;
            }
            break;
        case kStepChoose:
            PauseScreenChoose(self);
            break;
        case kStepLeave:
            fn_7F3AED60(0);
            gPauseWanted = 2;
            GameStatusClear(0x200);
            self->mStep = kStepClosed;
            break;
        }
    }
}

static void PauseScreenEnd(PauseScreen* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
    sIsOff = 0;
}

static s32 PauseScreenInit(PauseScreen* self) {
    self->mLayout = fn_7F2E4A7C(0xE51856, 4, 0, 0x2000, 1);
    if (self->mLayout < 0) {
        return -1;
    }
    fn_7F2E57F8(self->mLayout);
    sIsOff = 0;
    self->mOnRetry = ScriptNumber('r', 0);
    self->mOnEnd = ScriptNumber('e', 0);
    return 0;
}

void* NewPauseScreen(s32 name) {
    PauseScreen* self = ActorNew(10, 0x2000, sizeof(PauseScreen), 0xFE);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)PauseScreenUpdate, (ActorFunc)PauseScreenEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mScript = name;
    if (PauseScreenInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}

void PauseScreenToggle(void) {
    sIsOff ^= 1;
}
