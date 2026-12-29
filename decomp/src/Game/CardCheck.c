#include "Engine/Actor.h"
#include "Engine/Script.h"
#include "Game/CardMenu.h"
#include "Game/Font.h"
#include "Game/Layout.h"
#include "Game/MemoryCard.h"
#include "Game/PadRepeat.h"
#include "Game/Picture.h"
#include "Game/SoundPlace.h"
#include "Game/StatusSet.h"
#include "Game/TextWindow.h"
#include "Sound/Voice.h"
#include "Sdk/DVD.h"
#include "Sdk/OS.h"

/* When the game starts: looks at both memory cards, says in the box of Game/CardMenu.h what is wrong with them, and notes whether there are saves
   and what finished plays have opened. */

/* CardCheck.mState */
enum {
    kCheckBegins,
    kCheckReads = 4,
    kCheckTells,
    kCheckAsks,
    kCheckEnds
};

typedef struct CardCheck {
    Actor mActor;                   /* 0x00000 */
    s32 mName;                      /* 0x00030 */
    s32 mState;                     /* 0x00034 */
    s32 mIsMoving;                  /* 0x00038 */
    u8 x3c_[4];
    s32 mLayout;                    /* 0x00040 */
    s32 mNext;                      /* 0x00044  the movement that comes next, 0: none */
    s32 x48_;                       /* 0x00048  1; nothing here reads it */
    s32 mScript;                    /* 0x0004C  the function that is called at the end */
    s32 mTextKind;                  /* 0x00050  4 */
    s32 x54_;                       /* 0x00054  60; nothing here reads it */
    u8 x58_[8];
    Card mCard;                     /* 0x00060 */
    PadRepeat mPad;                 /* 0x13740 */
    void* mWindow;                  /* 0x137D0 */
    CardBox mBox;                   /* 0x137D4 */
    u8 x13c14_[0xC];
} CardCheck;
CHECK_OFFSETOF(CardCheck, mPad, 0x13740);
CHECK_OFFSETOF(CardCheck, mBox, 0x137D4);
CHECK_SIZEOF(CardCheck, 0x13C20);


#define BRIGHT(alpha)   ((alpha) << 24 | 0x8C8C8C)
#define DARK(alpha)     ((alpha) << 24 | 0x323232)

static void CheckDrawBox(CardCheck* self) {
    s32 title;
    s32 height;
    s32 width;

    self->mBox.mCursor->mAt.x = 90.0f;
    self->mBox.mCursor->a = self->mBox.mPicture->a;
    if (self->mBox.mHasCursor == 0) {
        self->mBox.mCursor->mFlags |= kPictureUnseen;
    } else if (self->mBox.mHasCursor != 0) {
        self->mBox.mCursor->mFlags &= ~kPictureUnseen;
    }
    if (self->mBox.mChoice == 0) {
        self->mBox.mCursor->mAt.y = 237.0f;
        self->mBox.mColors[0] = BRIGHT(self->mBox.mPicture->a);
        self->mBox.mColors[1] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[2] = DARK(self->mBox.mPicture->a);
    } else if (self->mBox.mChoice == 1) {
        self->mBox.mCursor->mAt.y = 265.0f;
        self->mBox.mColors[0] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[1] = BRIGHT(self->mBox.mPicture->a);
        self->mBox.mColors[2] = DARK(self->mBox.mPicture->a);
    } else if (self->mBox.mChoice == 2) {
        self->mBox.mCursor->mAt.y = 293.0f;
        self->mBox.mColors[0] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[1] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[2] = BRIGHT(self->mBox.mPicture->a);
    }
    switch (GameLanguage) {
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
        title = 210;
        break;
    case 7:
        title = 230;
        break;
    case 6:
    default:
        title = 210;
        break;
    }
    fn_7F314524(self->mWindow, title, 45, 480, 300, 720, 300, 0, 0, self->mBox.mPicture->a << 24);
    switch (self->mBox.mKind) {
    case 2:
        height = 250;
        break;
    default:
        height = 300;
        break;
    }
    switch (self->mBox.mKind) {
    case 2:
    case 5:
        switch (GameLanguage) {
        case 5:
            width = 384;
            break;
        case 2:
        case 3:
        case 4:
            width = 400;
            break;
        default:
            width = 480;
            break;
        }
        break;
    default:
        width = 480;
        break;
    }
    fn_7F314524(self->mBox.mWindows[0], 90, 85, 480, height, 720, 300, 0, 0, BRIGHT(self->mBox.mPicture->a));
    fn_7F314524(self->mBox.mWindows[1], 110, 270, 480, 32, 720, 32, 0, 0, self->mBox.mColors[0]);
    fn_7F314524(self->mBox.mWindows[2], 110, 302, 480, 32, 720, 32, 0, 0, self->mBox.mColors[1]);
    fn_7F314524(self->mBox.mWindows[3], 110, 334, width, 32, 720, 32, 0, 0, self->mBox.mColors[2]);
}

#define LEAVE(state)                \
    self->mNext = 0x73DD5C;         \
    self->mState = state

/* What the player answers in the box, by what it asks. */
static void CheckAnswer(CardCheck* self) {
    CardLook(&self->mCard);
    switch (self->mBox.mKind) {
    case 4:
    case 20:
        if (self->mCard.mIsThere[self->mCard.mSlot] != 1) {
            LEAVE(kCheckBegins);
            break;
        }
        switch (fn_7F315620(&self->mBox, &self->mPad)) {
        case 0:
            LEAVE(kCheckBegins);
            break;
        case 1:
            LEAVE(kCheckReads);
            break;
        }
        break;
    case 0:
    case 2:
        switch (fn_7F315620(&self->mBox, &self->mPad)) {
        case 0:
            LEAVE(kCheckBegins);
            break;
        case 1:
            LEAVE(kCheckReads);
            break;
        case 2:
            OSResetSystem(1, OSGetResetCode(), 1);
            break;
        }
        break;
    case 5:
        if (self->mCard.mIsThere[self->mCard.mSlot] != 1) {
            LEAVE(kCheckBegins);
            break;
        }
        switch (fn_7F315620(&self->mBox, &self->mPad)) {
        case 0:
            LEAVE(kCheckBegins);
            break;
        case 1:
            LEAVE(kCheckReads);
            break;
        case 2:
            self->mBox.mChoice = 0;
            self->mBox.mKind = 6;
            fn_7F314F54(&self->mBox, self->mCard.mSlot);
            break;
        }
        break;
    case 6:
        if (self->mCard.mIsThere[self->mCard.mSlot] != 1) {
            LEAVE(kCheckBegins);
            break;
        }
        switch (fn_7F315620(&self->mBox, &self->mPad)) {
        case 0:
            self->mBox.mKind = 5;
            self->mBox.mChoice = 0;
            fn_7F314F54(&self->mBox, self->mCard.mSlot);
            break;
        case 1:
            self->mBox.mKind = 7;
            self->mBox.mWait = 5;
            fn_7F314F54(&self->mBox, self->mCard.mSlot);
            self->mBox.mChoice = -1;
            break;
        }
        break;
    case 7:
        self->mBox.mWait--;
        if (self->mBox.mWait < 0) {
            switch (CardFormat(&self->mCard)) {
            case 0:
                self->mBox.mKind = 9;
                break;
            default:
                self->mBox.mKind = 8;
                break;
            }
            fn_7F314F54(&self->mBox, self->mCard.mSlot);
        }
        break;
    case 8:
    case 9:
        switch (self->mPad.mPressed & kPadSquare) {
        case kPadSquare:
            SoundPlay(32, 63, 0xF9);
            LEAVE(kCheckBegins);
            break;
        }
        break;
    }
}

static void CheckTell(CardCheck* self) {
    ScriptArgs args;

    if (self->mScript != 0 && self->mScript != 1) {
        s32 values[1] = {0};

        args.mCount = 1;
        args.mValues = values;
        ScriptCall(self->mScript, &args);
    }
}

/* What the box is to say about the cards. */
static void CheckFindKind(Card* card, s32* kind) {
    if (card->mResults[0] == kCardNoCard && card->mResults[1] == kCardNoCard) {
        *kind = 0;
        return;
    }
    card->mSlot = 0;
    switch (card->mResults[0]) {
    case kCardReady:
    case kCardBusy:
    case kCardNoFile:
        break;
    case kCardWrongDevice:
        *kind = 4;
        return;
    case kCardNoSpace:
        *kind = 2;
        return;
    case kCardWrongEncoding:
        *kind = 5;
        return;
    case kCardBroken:
        *kind = 5;
        return;
    case kCardFatal:
    case kCardIoError:
        *kind = 20;
        return;
    }
    card->mSlot = 1;
    switch (card->mResults[1]) {
    case kCardReady:
    case kCardBusy:
    case kCardNoFile:
        break;
    case kCardWrongDevice:
        *kind = 4;
        return;
    case kCardNoSpace:
        *kind = 2;
        return;
    case kCardWrongEncoding:
        *kind = 5;
        return;
    case kCardBroken:
        *kind = 5;
        return;
    case kCardFatal:
    case kCardIoError:
        *kind = 20;
        return;
    }
}

/* 1: the card can be used, 0: something is wrong, -1: the console is still looking. */
static s32 CheckCard(CardCheck* self) {
    self->mCard.mResults[self->mCard.mSlot] = CardLookIn(&self->mCard, self->mCard.mSlot);
    switch (self->mCard.mResults[self->mCard.mSlot]) {
    case kCardReady:
        break;
    case kCardBusy:
        return -1;
    case kCardFatal:
    case kCardNoCard:
    case kCardWrongDevice:
        return 0;
    }
    self->mCard.mResults[self->mCard.mSlot] = CardCheckRoom(&self->mCard, self->mCard.mSlot);
    switch (self->mCard.mResults[self->mCard.mSlot]) {
    case kCardReady:
    case kCardNoFile:
        break;
    case kCardBusy:
        return -1;
    case kCardFatal:
    case kCardWrongEncoding:
    case kCardNoSpace:
    case kCardBroken:
    case kCardIoError:
    case kCardNoCard:
    case kCardWrongDevice:
        return 0;
    }
    return 1;
}

static void CheckStep(CardCheck* self) {
    s32 i;
    DVDDiskID* id = fn_8004DB8C();
    s32 result;
    u8 secrets;

    switch (self->mState) {
    case kCheckBegins:
        self->mState = kCheckTells;
        for (i = 0; i < 2; i++) {
            self->mCard.mSlot = i;
            result = CheckCard(self);
            if (result == 1) {
                self->mState = kCheckReads;
                break;
            }
            if (result == -1) {
                self->mState = kCheckBegins;
                break;
            }
        }
        self->mCard.mSlot = 0;
        break;
    case kCheckReads:
        self->mState = kCheckEnds;
        CardForgetFiles(&self->mCard);
        for (i = 0; i < 2; i++) {
            self->mCard.mSlot = i;
            CardFindFilesIn(&self->mCard, "g", id->mGame, id->mCompany, self->mCard.mSlot);
        }
        if (self->mCard.mCount > 0) {
            secrets = CardSecrets();
            CardSetHasSaves(1);
            for (i = 0; i < self->mCard.mCount; i++) {
                secrets |= self->mCard.mFiles[i].mName[0x1B];
            }
            CardSetSecrets(secrets);
        } else {
            CardSetHasSaves(0);
        }
        break;
    case kCheckTells: {
        u8 channel = 51;

        fn_80051548(&channel, 1, 0, 0, 3, 20, 0, 7);
        self->mBox.mIsShown = 1;
        self->mNext = 0x439E20;
        self->mState = kCheckAsks;
        CheckFindKind(&self->mCard, &self->mBox.mKind);
        fn_7F314F54(&self->mBox, self->mCard.mSlot);
        break;
    }
    case kCheckAsks:
        self->mBox.mIsShown = 1;
        CheckAnswer(self);
        break;
    case kCheckEnds:
        CheckTell(self);
        ActorEnd(self);
        break;
    }
}

static void CheckUpdate(CardCheck* self) {
    CardProbe(0);
    CardProbe(1);
    if (fn_7F2E50A0(self->mLayout) == 0) {
        self->mIsMoving = 0;
        if (self->mNext != 0) {
            fn_7F2E4C98(self->mLayout, self->mNext);
            self->mNext = 0;
            self->mIsMoving = 1;
        }
    } else {
        self->mIsMoving = 1;
    }
    fn_7F306FA4(&self->mPad, 30, 20, self->mIsMoving);
    if (self->mIsMoving == 0) {
        CheckStep(self);
    }
    if (self->mBox.mIsShown != 0) {
        CheckDrawBox(self);
    } else {
        self->mBox.mCursor->mFlags |= kPictureUnseen;
    }
}

static void CheckEnd(CardCheck* self) {
    CardEnd();
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
    fn_7F319298(&self->mBox);
    if (self->mWindow != NULL) {
        ActorEndIfAlive(self->mWindow);
        self->mWindow = NULL;
    }
}

static s32 CheckInit(CardCheck* self) {
    self->mScript = 0;
    self->x48_ = 1;
    self->mTextKind = 4;
    self->mState = kCheckBegins;
    self->x54_ = 60;
    if (ScriptFind('p') != NULL) {
        self->mScript = ScriptNextNumber();
    }
    CardBegin(&self->mCard);
    self->mNext = 0;
    self->mLayout = fn_7F2E4AE4(0x9100D2, 4, 0, 0);
    fn_7F2E57F8(self->mLayout);
    if (fn_7F319320(&self->mBox, &self->mTextKind) < 0) {
        return -1;
    }
    fn_7F319418(self->mLayout, &self->mBox, 0xCA7);
    CardProbe(0);
    CardProbe(1);
    self->mWindow = fn_7F19CE98(0x200, 0x200, 0);
    fn_7F3143B8(self->mWindow, fn_7F314EB4(self->mTextKind, lbl_7F468CC4[GameLanguage - 1], 0), 0, 0, 720, 300);
    return 1;
}

void* NewCardCheck(s32 name) {
    CardCheck* self = ActorNew(6, 0x2000, sizeof(CardCheck), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CheckUpdate, (ActorFunc)CheckEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorEndOn(self, name);
        self->mName = name;
        if (CheckInit(self) == 0) {
            ActorEnd(self);
            return NULL;
        }
        GameStatusSet(0x200);
    }
    return self;
}
