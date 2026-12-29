#include "Game/Title.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/GameOver.h"
#include "Game/Layout.h"
#include "Game/MemoryCard.h"
#include "Game/NewGameMenu.h"
#include "Game/StatusSet.h"
#include "Game/TitleMenu.h"
#include "Sdk/DVD.h"

/* What is open, or is to be opened. */
enum {
    kNothing = 0,
    kMainMenu = 1,
    kNewGame = 2,
    kScreens = 3,                   /* 3 to 6 are opened by the script: the main menu's other choices */
    kNewGameSpecial = 7
};

/* What a menu ended with, besides kMenuChosen and kMenuBack. */
enum { kMenuSpecial = 3 };

typedef struct Title {
    Actor mActor;                   /* 0x00000 */
    s32 mName;                      /* 0x00030 */
    s32 mLayoutName;                /* 0x00034 */
    s32 mLayout;                    /* 0x00038  -1: closed */
    s32 mOpen;                      /* 0x0003C */
    s32 mNext;                      /* 0x00040  what is to be opened */
    s32 mChoice;                    /* 0x00044  of the main menu */
    s32 mScript;                    /* 0x00048 */
    s32 mIsAgain;                   /* 0x0004C  the main menu is there already */
    s32 x50_;                       /* 0x00050 */
    s32 mNewGameScript;             /* 0x00054 */
    u8 x58_[8];
    Card mCard;                     /* 0x00060 */
} Title;
CHECK_SIZEOF(Title, 0x13740);

static void fn_7F30765C(Title* self, s32 what) {
    ScriptArgs args;
    s32 values[6];

    if (self->mScript != 0 && self->mScript != 1) {
        args.mCount = 6;            /* only two are set */
        args.mValues = values;
        values[0] = what;
        values[1] = self->mOpen - kNewGame;
        ScriptCall(self->mScript, &args);
    }
}

static void fn_7F3076B8(Title* self) {
    self->mNext = kMainMenu;
    self->mIsAgain = 1;
    if (self->mLayout < 0) {
        self->mLayout = fn_7F2E4AE4(self->mLayoutName, 4, 0, 0);
        fn_7F2E57F8(self->mLayout);
    }
}

static void fn_7F307718(Title* self) {
    static const u8 kOpens[5] = {kNewGame, kScreens, kScreens + 1, kScreens + 2, kScreens + 3};
    Message* message;
    s32 count;

    for (count = MessagesFor(self->mName, &message); count > 0; count--, message++) {
        s32 kind = message->mWords[0];
        s32 value = message->mWords[1];

        switch (kind) {
        case kMenuChosen:
            switch (self->mOpen) {
            case kMainMenu:
                self->mChoice = value;
                self->mNext = kOpens[value];
                break;
            case kNewGame:
            case kScreens:
                ActorEnd(self);
                break;
            case kScreens + 1:
                fn_7F3076B8(self);
                break;
            case kScreens + 2:
                fn_7F3076B8(self);
                self->mIsAgain = 0;
                break;
            case kScreens + 3:
                ActorEnd(self);
                break;
            }
            break;
        case kMenuBack:
            switch (self->mOpen) {
            case kMainMenu:
                fn_7F30765C(self, -1);
                ActorEnd(self);
                break;
            case kScreens:
            case kScreens + 2:
                fn_7F3076B8(self);
                self->mIsAgain = 0;
                break;
            case kNewGameSpecial:
                self->mNext = kScreens;
                break;
            case kNothing:
            case kNewGame:
            case kScreens + 1:
            case kScreens + 3:
            default:
                fn_7F3076B8(self);
                break;
            }
            break;
        case kMenuSpecial:
            switch (self->mOpen) {
            case kScreens:
                fn_7F3076B8(self);
                self->mNext = kNewGameSpecial;
                break;
            }
            break;
        }
    }
}

/* What the saves on both cards have opened. */
static void fn_7F3078A8(Title* self) {
    DVDDiskID* disk = fn_8004DB8C();
    s32 i = 1000;
    u8 secrets;

    while (CardProbe(0) != -1 && CardProbe(1) != -1) {
        if (--i < 0) {
            break;
        }
    }
    CardBegin(&self->mCard);
    CardForgetFiles(&self->mCard);
    for (i = 0; i < 2; i++) {
        self->mCard.mSlot = i;
        CardFindFilesIn(&self->mCard, "g", disk->mGame, disk->mCompany, self->mCard.mSlot);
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
    CardEnd();
    if (CardSecrets() & 1) {
        gState->x15b2_ |= 1;
    }
}

static void fn_7F3079D8(Title* self) {
    fn_7F307718(self);
    switch (self->mNext) {
    case kMainMenu:
        ActorLink(self, fn_7F307504(self->mName, self->mLayout, self->mScript, self->mIsAgain, self->mChoice));
        self->mOpen = self->mNext;
        self->mNext = kNothing;
        break;
    case kNewGame:
        ActorLink(self, fn_7F309330(self->mName, self->mLayout, self->mScript, self->mNewGameScript, 0));
        self->mOpen = self->mNext;
        self->mNext = kNothing;
        fn_7F30765C(self, 0);
        break;
    case kScreens:
    case kScreens + 1:
    case kScreens + 2:
    case kScreens + 3:
        fn_7F3078A8(self);
        if (fn_7F2E50A0(self->mLayout) == 0) {
            fn_7F2E4F04(self->mLayout);
            self->mLayout = -1;
            self->mOpen = self->mNext;
            self->mNext = kNothing;
            fn_7F30765C(self, 0);
        }
        break;
    case kNewGameSpecial:
        ActorLink(self, fn_7F309330(self->mName, self->mLayout, self->mScript, self->mNewGameScript, 1));
        self->mOpen = self->mNext;
        self->mNext = kNothing;
        break;
    }
}

static void fn_7F307B28(Title* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
        self->mLayout = -1;
    }
}

static void fn_7F307B68(Title* self) {
    self->mLayoutName = 0;
    self->mLayout = -1;
    self->mScript = 0;
    self->mNewGameScript = 0;
    if (CardHasSaves() == 0) {
        self->mChoice = 0;
    } else {
        self->mChoice = 1;
    }
    self->mOpen = kMainMenu;
    self->mNext = kMainMenu;
    self->mIsAgain = 0;
    if (ScriptFind('d') != NULL) {
        self->mLayoutName = ScriptNextNumber();
    }
    if (ScriptFind('p') != NULL) {
        self->mScript = ScriptNextNumber();
    }
    if (ScriptFind('b') != NULL) {
        self->mNewGameScript = ScriptNextNumber();
    }
    if (ScriptFind('s') != NULL) {
        switch (ScriptNextNumber()) {
        case 1:
            self->mOpen = kScreens + 2;
            self->mNext = kNothing;
            self->mChoice = 4;
            break;
        case 2:
            self->mOpen = kScreens + 3;
            self->mNext = kNothing;
            self->mChoice = 3;
            break;
        case 3:
            self->mOpen = kMainMenu;
            self->mNext = kMainMenu;
            self->mChoice = 3;
            break;
        }
    }
}

static s32 fn_7F307CA8(Title* self) {
    fn_7F307B68(self);
    self->mLayout = fn_7F2E4AE4(self->mLayoutName, 4, 0, 0);
    fn_7F2E57F8(self->mLayout);
    return 1;
}

void* fn_7F307CF8(s32 name) {
    Title* self = ActorNew(6, 0x2000, sizeof(Title), 0);

    lbl_8057F918 = 0;
    if (self != NULL) {
        self->mName = name;
        ActorSetFuncs(self, (ActorFunc)fn_7F3079D8, (ActorFunc)fn_7F307B28);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorEndOn(self, name);
        if (!fn_7F307CA8(self)) {
            ActorEnd(self);
            return NULL;
        }
        GameStatusSet(0x200);
    }
    return self;
}
