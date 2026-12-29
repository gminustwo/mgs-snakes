#include "Game/TitleMenu.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Game/Layout.h"
#include "Game/MemoryCard.h"
#include "Game/PadRepeat.h"
#include "Game/SoundPlace.h"
#include "Game/TitleScreen.h"

enum { kChoices = 5 };

enum { kStepChoose = 0, kStepLeave = 0x10 };

typedef struct TitleMenu {
    Actor mActor;                   /* 0x00 */
    s32 mTo;                        /* 0x30  who gets the answer, 0 or 1: nobody */
    s32 mMoves;                     /* 0x34  1: a movement runs */
    s32 mLayout;                    /* 0x38 */
    s32 mNext;                      /* 0x3C  the movement that is to come, 0: none */
    s32 mScript;                    /* 0x40 */
    s32 mStep;                      /* 0x44 */
    PadRepeat mPad;                 /* 0x48 */
    s32 mAnswer;                    /* 0xD8  kMenu... */
    s32 mChoice;                    /* 0xDC */
    u32 mWait;                      /* 0xE0  frames until it ends */
} TitleMenu;
CHECK_SIZEOF(TitleMenu, 0xE4);

/* the movements when one is chosen, and from each to the next */
static const s32 kChosen[kChoices] = {0, 0xDA3025, 0x9B0286, 0x5929DB, 0xB4D136};
static const s32 kUp[kChoices] = {0xEC6C36, 0x5871FD, 0xAF178A, 0x77DEB8, 0xB1F14C};
static const s32 kDown[kChoices] = {0xCA73FD, 0x98B1F1, 0xD284C, 0xF730B6, 0x3FDE87};

/* 1: something was chosen, -1: back */
static s32 fn_7F307048(TitleMenu* self) {
    u8 secrets;

    if (self->mMoves == 0) {
        switch (self->mPad.mRepeated & (kPadUp | kPadDown | kPadSquare | kPadCircle)) {
        case kPadCircle:
            self->mNext = 0x177091;
            SoundPlay(0x20, 0x3F, 0xF7);
            return -1;
        case kPadSquare:
            self->mNext = kChosen[self->mChoice];
            switch (self->mChoice) {
            case 0:
            case 2:
                self->mWait = 0;
                break;
            case 1:
            default:
                TitleSend(kTitleFadeOut);
                self->mWait = 20;
                break;
            }
            SoundPlay(0x20, 0x3F, 0xF9);
            return 1;
        /* The next three can't be reached, the buttons aren't among those above: they switched the secrets on and off. */
        case kPadR1:
            gState->x15b2_ ^= 1;
            break;
        case kPadCross:
            secrets = CardSecrets();
            if (gState->x15b2_ & 1) {
                if (secrets & 0x10) {
                    if (secrets & 0x20) {
                        CardSetSecrets(secrets & ~0x30);
                        gState->x00_ -= 2;
                    } else {
                        CardSetSecrets(secrets | 0x20);
                        gState->x00_++;
                    }
                } else {
                    CardSetSecrets(secrets | 0x10);
                    gState->x00_++;
                }
            }
            break;
        case kPadTriangle:
            secrets = CardSecrets();
            if (gState->x15b2_ & 1) {
                if (CardSecrets() & 0x40) {
                    if (CardSecrets() & 0x80) {
                        CardSetSecrets(secrets & ~0xC0);
                        gState->x00_ -= 2;
                    } else {
                        CardSetSecrets(secrets | 0x80);
                        gState->x00_++;
                    }
                } else {
                    CardSetSecrets(secrets | 0x40);
                    gState->x00_++;
                }
            }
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
    return 0;
}

static void fn_7F30735C(TitleMenu* self) {
    switch (self->mStep) {
    case kStepChoose:
        switch (fn_7F307048(self)) {
        case 1:
            self->mAnswer = kMenuChosen;
            self->mStep = kStepLeave;
            break;
        case -1:
            self->mAnswer = kMenuBack;
            self->mStep = kStepLeave;
            TitleSend(kTitleAgain);
            break;
        case 0:
            break;
        }
        break;
    case kStepLeave:
        if (self->mWait != 0) {
            self->mWait--;
        } else if (self->mMoves == 0) {
            ActorEnd(self);
        }
        break;
    }
}

static void fn_7F30741C(TitleMenu* self) {
    if (fn_7F2E50A0(self->mLayout) == 0) {
        self->mMoves = 0;
        if (self->mNext != 0) {
            fn_7F2E4C98(self->mLayout, self->mNext);
            self->mNext = 0;
            self->mMoves = 1;
        }
    } else {
        self->mMoves = 1;
    }
    fn_7F306FA4(&self->mPad, 30, 20, self->mMoves);
    fn_7F30735C(self);
}

static void fn_7F3074A8(TitleMenu* self) {
    Message message;
    s32 words[2];

    if (self->mTo != 0 && self->mTo != 1) {
        message.mTo = self->mTo;
        message.mWords = words;
        message.mWordCount = 2;
        words[0] = self->mAnswer;
        words[1] = self->mChoice;
        MessageSend(&message);
    }
}

void* fn_7F307504(s32 to, s32 layout, s32 script, s32 isAgain, s32 choice) {
    TitleMenu* self = ActorNew(6, 0x2000, sizeof(TitleMenu), 0);

    if (self != NULL) {
        self->mTo = to;
        self->mScript = script;
        self->mLayout = layout;
        if (!isAgain) {
            self->mNext = 0x5D799C;
        }
        switch (choice) {
        case 0:
            break;
        case 1:
            self->mNext = 0x86E0B0;
            break;
        case 2:
            self->mNext = 0x335DED;
            break;
        case 3:
            self->mNext = 0x7D80DE;
            break;
        case 4:
            self->mNext = 0xE377BB;
            break;
        }
        self->mMoves = 0;
        self->mStep = kStepChoose;
        self->mAnswer = 0;
        self->mChoice = choice;
        if (CardSecrets()) {
            gState->x15b2_ |= 1;
        }
        ActorSetFuncs(self, (ActorFunc)fn_7F30741C, (ActorFunc)fn_7F3074A8);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
    }
    return self;
}
