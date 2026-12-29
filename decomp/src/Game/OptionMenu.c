#include "Game/OptionMenu.h"
#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Engine/gcn_dgd.h"
#include "Game/Layout.h"
#include "Game/NewGameMenu.h"
#include "Game/PadRepeat.h"
#include "Game/Picture.h"
#include "Game/SoundPlace.h"
#include "Game/StageTexts.h"
#include "Game/StatusSet.h"
#include "Game/TextWindow.h"
#include "Game/TitleMenu.h"
#include "Sdk/DVD.h"
#include "Sdk/OS.h"
#include "Sound/Playing.h"

/* The choices, from the top. The first nine have a value each; those without a name here are bits of GameState.mFlags. */
enum {
    kRadar = 1,
    kSound = 3,
    kLanguage = 4,
    kOption5 = 5,
    kValues = 9,
    kScreen = 9,                    /* where the picture sits on the television */
    kText = 10,                     /* a page with a text, the 19th of the menu's */
    kDone = 11,
    kChoices = 12
};

/* mPage */
enum {
    kPageMain = 0,
    kPageOther = 1,                 /* nothing opens it */
    kPageScreen = 2,
    kPageText = 3,
    kPageEnd = 0x10
};

enum { kSoundTwo = 0, kSoundSurround = 1, kSoundMono = 2 };     /* the values of kSound, by fn_8004F038's modes */

enum { kMostOffset = 20 };

typedef struct OptionMenu {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 x34_;
    s32 mMoves;                     /* 0x038  1: a movement runs */
    s32 mLayoutName;                /* 0x03C */
    s32 mLayout;                    /* 0x040  -1: closed */
    s32 mNext;                      /* 0x044  the movement that is to come, 0: none */
    s32 mPageMoves;                 /* 0x048  the same three for the page in front */
    s32 mPageLayout;                /* 0x04C */
    s32 mPageNext;                  /* 0x050 */
    s32 mScript;                    /* 0x054 */
    s32 x58_;                       /* 0x058  nothing sets it, but fn_7F309418 looks here for mTellsOwner: the game's mistake */
    s32 mPage;                      /* 0x05C */
    s32 mStep;                      /* 0x060  of the page */
    PadRepeat mPad;                 /* 0x064 */
    s32 mEvery;                     /* 0x0F4  frames until a button counts again */
    s32 mWait;                      /* 0x0F8 */
    s32 mAnswer;                    /* 0x0FC  kMenu... */
    s32 mChoice;                    /* 0x100 */
    s32 mValues[kValues];           /* 0x104 */
    s32 mXBefore, mYBefore;         /* 0x128 */
    s32 mX, mY;                     /* 0x130  GameState.mScreenX and .mScreenY */
    s32 mShowsText;                 /* 0x138 */
    Picture* mXPictures[3];         /* 0x13C  its sign and two digits */
    Picture* mYPictures[3];         /* 0x148 */
    void* mWindow;                  /* 0x154 */
    s32 mTellsOwner;                /* 0x158 */
    s32 x15c_;                      /* 0x15C  1: it was opened (a guess) */
    s32 mTextLanguage;              /* 0x160 */
    s32 mLanguageBefore;            /* 0x164  the value */
} OptionMenu;
CHECK_SIZEOF(OptionMenu, 0x168);

/* GameState.mFlags' bit for each value. The radar has two, see fn_7F309494. */
static const s32 kBits[kValues] = {1, 4, 8, 0x10, 2, 0x8000, 0x40, 0x80, 0x200};

/* the movements from each choice up and down */
static const s32 kMoves[kChoices][2] = {
    {0x4C7AF2, 0x125B60}, {0xA118EB, 0xA54740}, {0xD41C6E, 0x76E57A}, {0xBC8CD2, 0x21BFD3}, {0x447035, 0x82DC54}, {0x6B948A, 0x8AA7E9},
    {0x4AA7E4, 0xEA27E4}, {0x568BDE, 0xC0E45F}, {0x420EED, 0xA5A3DE}, {0x3D6B0A, 0xF98C82}, {0x3990D2, 0xA54F65}, {0x810C72, 0xC6E576},
};

static void fn_7F30AF28(void* data, s32 move);

static void fn_7F309418(OptionMenu* self) {
    ScriptArgs args;
    s32 values[6];

    if (self->mScript != 0 && self->mScript != 1) {
        args.mCount = 6;            /* none is set */
        args.mValues = values;
        ScriptCall(self->mScript, &args);
    }
    if (self->x58_ != 0 && self->mAnswer == kMenuChosen) {
        ActorSendToOwner(self, 0, 0);
    }
}

static void fn_7F309494(OptionMenu* self) {
    s32 i;

    for (i = 0; i <= kValues - 1; i++) {
        switch (i) {
        case kRadar:
            switch (gState->mFlags & (0x20 | 4)) {
            case 0:
                self->mValues[kRadar] = 1;
                break;
            case 0x20:
                self->mValues[kRadar] = 2;
                break;
            default:
                self->mValues[kRadar] = 0;
                break;
            }
            break;
        case kLanguage:
            if (gState->mFlags & kBits[kLanguage]) {
                self->mValues[kLanguage] = 0;
            } else {
                self->mValues[kLanguage] = GameLanguage;
            }
            self->mTextLanguage = GameLanguage;
            break;
        case kSound:
            if (OSGetSoundMode() == 0) {
                gState->mFlags |= 0x10;
                gState->mFlags &= ~0x400;
                self->mValues[kSound] = kSoundMono;
            } else {
                gState->mFlags &= ~0x10;
                if (gState->mFlags & 0x400) {
                    self->mValues[kSound] = kSoundSurround;
                } else {
                    self->mValues[kSound] = kSoundTwo;
                }
            }
            break;
        default:
            self->mValues[i] = (gState->mFlags & kBits[i]) != 0;
            break;
        }
    }
    self->mLanguageBefore = self->mValues[kLanguage];
    self->mX = self->mXBefore = gState->mScreenX;
    self->mY = self->mYBefore = gState->mScreenY;
}

static void fn_7F309674(OptionMenu* self) {
    s32 clear = 0;
    s32 set = 0;
    s32 i;
    s32 before = gState->mFlags;

    for (i = 0; i <= kValues - 1; i++) {
        switch (i) {
        case kRadar:
            switch (self->mValues[kRadar]) {
            case 1:
                clear |= 0x20 | 4;
                break;
            case 2:
                clear |= 4;
                set |= 0x20;
                break;
            default:
                set |= 0x20 | 4;
                break;
            }
            break;
        case kLanguage:
            if (self->mValues[kLanguage] == 0) {
                set |= kBits[kLanguage];
            } else {
                clear |= kBits[kLanguage];
                GameLanguage = self->mTextLanguage;
            }
            break;
        case kSound:
            switch (self->mValues[kSound]) {
            case kSoundMono:
                set |= 0x10;
                clear |= 0x400;
                fn_8004F038(1, 1, 1);
                break;
            case kSoundSurround:
                set |= 0x400;
                clear |= 0x10;
                fn_8004F038(4, 1, 1);
                break;
            case kSoundTwo:
                clear |= 0x400 | 0x10;
                fn_8004F038(2, 1, 1);
                break;
            }
            break;
        default:
            if (self->mValues[i] != 0) {
                set |= kBits[i];
            } else {
                clear |= kBits[i];
            }
            break;
        }
    }
    gState->mFlags &= ~clear;
    gState->mFlags |= set;
    gState->mScreenX = self->mX;
    gState->mScreenY = self->mY;
    if (before != gState->mFlags) {
        gState->x15b2_ |= 0x100;
    }
    if (self->mLanguageBefore != self->mValues[kLanguage]) {
        gState->x15b2_ |= 0x100;
    }
}

/* The text that explains the choice. */
static void fn_7F309888(OptionMenu* self) {
    s32 number = self->mValues[self->mChoice];
    char* text;

    switch (self->mChoice) {
    case 0:
        number = self->mValues[self->mChoice];
        break;
    case kRadar:
        switch (number) {
        default:
            number = 3;
            break;
        case 1:
            number = 4;
            break;
        case 2:
            number = 2;
            break;
        }
        break;
    case 2:
        number = 5;
        break;
    case kSound:
        number = 6;
        break;
    case kLanguage:
        if (fn_8004DB8C()->mGame[3] != 'E') {
            number = 8;
        } else {
            number = 7;
        }
        break;
    case kOption5:
        number += 9;
        break;
    case 6:
        number += 11;
        break;
    case 7:
        number += 13;
        break;
    case 8:
        number += 15;
        break;
    case kScreen:
        number = 17;
        break;
    case kText:
        number = 18;
        break;
    default:
        number = -1;
        break;
    }
    if (number >= 0) {
        text = StageText(kTitleTexts[self->mTextLanguage - 1], number);
        fn_7F19C738(self->mWindow);
        fn_7F19C814(self->mWindow, 0, 0, 720, gFontMargin + 110, 0, 0, text);
        self->mShowsText = 1;
    } else {
        self->mShowsText = 0;
    }
}

static void fn_7F3099E4(OptionMenu* self) {
    if (self->mShowsText) {
        s32 height = gFontMargin + 110;

        fn_7F19C9BC(self->mWindow, 27, 378, 507, 378 + height * 16 / 24, 0, 0, 720, height, 0x80909090);
    }
}

static void fn_7F309A58(OptionMenu* self) {
    char* text = StageText(kTitleTexts[self->mTextLanguage - 1], 19);

    fn_7F19C738(self->mWindow);
    fn_7F19C814(self->mWindow, 0, 0, 720, gFontMargin + 361, 0, 0, text);
}

static void fn_7F309ADC(OptionMenu* self) {
    s32 height = gFontMargin + 361;

    fn_7F19C9BC(self->mWindow, 17, 286, 497, 286 + height * 16 / 24, 0, 0, 720, height, 0x80909090);
}

/* 1: done, -1: back without the changes, 2, 3, 4: opens a page, 0: goes on */
static s32 fn_7F309B48(OptionMenu* self) {
    if (self->mMoves == 0) {
        switch (self->mStep) {
        case 0:
            switch (self->mChoice) {
            case kScreen:
                self->mNext = 0xBA4369;
                break;
            default:
                self->mNext = 0x879827;
                break;
            case kText:
                break;
            }
            self->mStep++;
            self->x15c_ = 1;
            fn_7F309888(self);
            break;
        case 1:
            switch (self->mPad.mPressed) {
            case kPadCircle:
                self->mNext = 0x44C6A5;
                self->mShowsText = 0;
                SoundPlay(0x20, 0x3F, 0xF7);
                return -1;
            case kPadLeft:
            case kPadRight:
            case kPadSquare:
                switch (self->mChoice) {
                case kRadar:
                    if (self->mPad.mPressed & kPadLeft) {
                        self->mValues[self->mChoice]--;
                        if (self->mValues[self->mChoice] < 0) {
                            self->mValues[self->mChoice] = 2;
                        }
                    } else {
                        self->mValues[self->mChoice]++;
                        if (self->mValues[self->mChoice] >= 3) {
                            self->mValues[self->mChoice] = 0;
                        }
                    }
                    SoundPlay(0x20, 0x3F, 0xF4);
                    break;
                case kOption5:
                    self->mValues[self->mChoice] ^= 1;
                    SoundPlay(0x20, 0x3F, 0xF4);
                    break;
                case 0:
                case 2:
                case 6:
                case 7:
                case 8:
                    self->mValues[self->mChoice] ^= 1;
                    SoundPlay(0x20, 0x3F, 0xF4);
                    break;
                case kSound:
                    if (self->mPad.mPressed == kPadLeft) {
                        self->mValues[kSound]--;
                        if (self->mValues[kSound] < 0) {
                            self->mValues[kSound] = 2;
                        }
                    } else {
                        self->mValues[kSound]++;
                        if (self->mValues[kSound] > 2) {
                            self->mValues[kSound] = 0;
                        }
                    }
                    switch (self->mValues[kSound]) {
                    case kSoundTwo:
                        SoundCommandNow(0xFF000006);
                        fn_8004F038(2, 0, 1);
                        break;
                    case kSoundSurround:
                        SoundCommandNow(0xFF000006);
                        fn_8004F038(4, 0, 1);
                        break;
                    case kSoundMono:
                        SoundCommandNow(0xFF000005);
                        fn_8004F038(1, 0, 1);
                        break;
                    }
                    SoundPlay(0x20, 0x3F, 0xF4);
                    break;
                case kLanguage:             /* which there are, the disk's region says */
                    if (self->mPad.mPressed == kPadLeft) {
                        self->mValues[kLanguage]--;
                        if (self->mValues[kLanguage] < 0) {
                            switch (fn_8004DB8C()->mGame[3]) {
                            default:
                                self->mValues[kLanguage] = 1;
                                break;
                            case 'P':
                                self->mValues[kLanguage] = 5;
                                break;
                            case 'J':
                                self->mValues[kLanguage] = 7;
                                break;
                            }
                        } else if (self->mValues[kLanguage] == 6) {
                            self->mValues[kLanguage] = 1;
                        }
                    } else {
                        switch (fn_8004DB8C()->mGame[3]) {
                        default:
                            if (self->mValues[kLanguage] == 1) {
                                self->mValues[kLanguage] = 0;
                            } else {
                                self->mValues[kLanguage] = 1;
                            }
                            break;
                        case 'P':
                            self->mValues[kLanguage]++;
                            if (self->mValues[kLanguage] > 5) {
                                self->mValues[kLanguage] = 0;
                            }
                            break;
                        case 'J':
                            switch (self->mValues[kLanguage]) {
                            case 7:
                                self->mValues[kLanguage] = 0;
                                break;
                            case 1:
                                self->mValues[kLanguage] = 7;
                                break;
                            default:
                                self->mValues[kLanguage] = 1;
                                break;
                            }
                            break;
                        }
                    }
                    if (self->mValues[kLanguage] == 0) {
                        self->mTextLanguage = GameLanguage;
                    } else {
                        self->mTextLanguage = self->mValues[kLanguage];
                    }
                    SoundPlay(0x20, 0x3F, 0xF4);
                    break;
                case kScreen:
                    if (self->mPad.mPressed == kPadSquare) {
                        self->mNext = 0x44C6A5;
                        SoundPlay(0x20, 0x3F, 0xF9);
                        return 3;
                    }
                    break;
                case kText:
                    if (self->mPad.mPressed == kPadSquare) {
                        SoundPlay(0x20, 0x3F, 0xF9);
                        return 4;
                    }
                    break;
                case kDone:
                    if (self->mPad.mPressed == kPadSquare) {
                        self->mNext = 0x44C6A5;
                        SoundPlay(0x20, 0x3F, 0xF7);
                        return 1;
                    }
                    break;
                }
                fn_7F309888(self);
                break;
            default:
                switch (self->mPad.mRepeated & (kPadUp | kPadDown)) {
                case kPadUp:
                    self->mNext = kMoves[self->mChoice][0];
                    self->mChoice--;
                    if (self->mChoice < 0) {
                        self->mChoice = kChoices - 1;
                    }
                    fn_7F309888(self);
                    SoundPlay(0x20, 0x3F, 0xF8);
                    break;
                case kPadDown:
                    self->mNext = kMoves[self->mChoice][1];
                    self->mChoice++;
                    if (self->mChoice >= kChoices) {
                        self->mChoice = 0;
                    }
                    fn_7F309888(self);
                    SoundPlay(0x20, 0x3F, 0xF8);
                    break;
                }
                break;
            }
            break;
        }
    }
    fn_7F3099E4(self);
    return 0;
}

static void fn_7F30A0DC(OptionMenu* self, s32 layout, s32 r5) {
    if (self->mPageLayout < 0) {
        self->mPageLayout = fn_7F2E4AE4(layout, 4, 0, 0);
        fn_7F2E57F8(self->mPageLayout);
        self->mPageNext = 0;
        self->mPageMoves = 1;
    }
}

static void fn_7F30A140(OptionMenu* self) {
    self->mXPictures[0] = fn_7F2E4FB0(self->mPageLayout, 0x665D8);
    self->mXPictures[1] = fn_7F2E4FB0(self->mPageLayout, 0x311070);
    self->mXPictures[2] = fn_7F2E4FB0(self->mPageLayout, 0x311051);
    self->mYPictures[0] = fn_7F2E4FB0(self->mPageLayout, 0x66618);
    self->mYPictures[1] = fn_7F2E4FB0(self->mPageLayout, 0x319070);
    self->mYPictures[2] = fn_7F2E4FB0(self->mPageLayout, 0x319051);
}

/* The digits are 14 texels wide each, the signs behind them. */
static void fn_7F30A1E0(OptionMenu* self) {
    s32 x = self->mX;
    s32 y = self->mY;

    if (x < 0) {
        self->mXPictures[0]->mPart.mLeft = 154 * 16;
        x = -x;
    } else {
        self->mXPictures[0]->mPart.mLeft = 140 * 16;
    }
    self->mXPictures[1]->mPart.mLeft = 16.0f * (x / 10 % 10 * 14);
    self->mXPictures[2]->mPart.mLeft = 16.0f * (x % 10 * 14);
    if (y < 0) {
        self->mYPictures[0]->mPart.mLeft = 154 * 16;
        y = -y;
    } else {
        self->mYPictures[0]->mPart.mLeft = 140 * 16;
    }
    self->mYPictures[1]->mPart.mLeft = 16.0f * (y / 10 % 10 * 14);
    self->mYPictures[2]->mPart.mLeft = 16.0f * (y % 10 * 14);
}

static void fn_7F30A36C(OptionMenu* self) {
    if (self->mPageLayout >= 0) {
        fn_7F2E4F04(self->mPageLayout);
        self->mPageLayout = -1;
    }
}

/* The pages. 1: done, -1: back, 0: they go on. */

static s32 fn_7F30A3AC(OptionMenu* self) {
    switch (self->mStep) {
    case 0:
        if (self->mMoves == 0) {
            self->mStep++;
        }
        break;
    case 1:
        if (self->mPageMoves == 0) {
            self->mStep++;
        }
        break;
    case 2:
        if (self->mPad.mPressed & kPadCircle) {
            SoundPlay(0x20, 0x3F, 0xF7);
            self->mStep = 0x20;
        } else if (self->mPad.mPressed & kPadSquare) {
            SoundPlay(0x20, 0x3F, 0xF9);
            self->mStep = 0x10;
        }
        break;
    case 0x10:
        if (self->mPageMoves == 0) {
            fn_7F30A36C(self);
            return 1;
        }
        break;
    case 0x20:
        if (self->mPageMoves == 0) {
            fn_7F30A36C(self);
            return -1;
        }
        break;
    }
    return 0;
}

static s32 fn_7F30A4C4(OptionMenu* self) {
    switch (self->mStep) {
    case 0:
        if (self->mMoves == 0) {
            self->mWait--;
            if (self->mWait <= 0) {
                self->mStep++;
                fn_7F30A0DC(self, 0xD2D315, 0);
                fn_7F30A140(self);
                self->mXBefore = self->mX;
                self->mYBefore = self->mY;
                self->mPageNext = 0xCA26EA;
            }
        }
        break;
    case 1:
        fn_7F30A1E0(self);
        if (self->mPageMoves == 0) {
            self->mStep++;
        }
        break;
    case 2:
        fn_7F30A1E0(self);
        if (self->mPad.mPressed & kPadCircle) {
            self->mStep = 0x20;
            self->mWait = 6;
            SoundPlay(0x20, 0x3F, 0xF7);
        } else if (self->mPad.mPressed & kPadSquare) {
            self->mStep = 0x10;
            self->mWait = 6;
            SoundPlay(0x20, 0x3F, 0xF9);
        } else {
            switch (self->mPad.mRepeated & (kPadUp | kPadDown)) {
            case kPadUp:
                self->mY--;
                if (self->mY < -kMostOffset) {
                    self->mY = -kMostOffset;
                } else {
                    SoundPlay(0x20, 0x3F, 0x60);
                }
                break;
            case kPadDown:
                self->mY++;
                if (self->mY > kMostOffset) {
                    self->mY = kMostOffset;
                } else {
                    SoundPlay(0x20, 0x3F, 0x60);
                }
                break;
            }
            switch (self->mPad.mRepeated & (kPadLeft | kPadRight)) {
            case kPadLeft:
                self->mX--;
                if (self->mX < -kMostOffset) {
                    self->mX = -kMostOffset;
                } else {
                    SoundPlay(0x20, 0x3F, 0x60);
                }
                break;
            case kPadRight:
                self->mX++;
                if (self->mX > kMostOffset) {
                    self->mX = kMostOffset;
                } else {
                    SoundPlay(0x20, 0x3F, 0x60);
                }
                break;
            }
            ScreenSetOffset(self->mX, self->mY, 0);
        }
        break;
    case 0x10:
        fn_7F30A1E0(self);
        if (self->mWait > 0) {
            self->mWait--;
        } else {
            self->mPageNext = 0x699636;
            self->mStep++;
            self->mWait = 2;
        }
        break;
    case 0x11:
        fn_7F30A1E0(self);
        if (self->mPageMoves == 0) {
            self->mWait--;
            if (self->mWait <= 0) {
                fn_7F30A36C(self);
                return 1;
            }
        }
        break;
    case 0x20:                      /* the picture goes back to where it was */
        fn_7F30A1E0(self);
        if (self->mWait > 0) {
            self->mX += (self->mXBefore - self->mX) / self->mWait;
            self->mY += (self->mYBefore - self->mY) / self->mWait;
            ScreenSetOffset(self->mX, self->mY, 0);
            self->mWait--;
        } else {
            self->mPageNext = 0x699636;
            self->mStep++;
            self->mWait = 2;
        }
        break;
    case 0x21:
        fn_7F30A1E0(self);
        if (self->mPageMoves == 0) {
            self->mWait--;
            if (self->mWait <= 0) {
                fn_7F30A36C(self);
                return -1;
            }
        }
        break;
    }
    return 0;
}

static s32 fn_7F30A868(OptionMenu* self) {
    switch (self->mStep) {
    case 0:
        if (self->mMoves == 0) {
            self->mWait--;
            if (self->mWait <= 0) {
                self->mStep++;
                fn_7F30A0DC(self, 0xE77512, 1);
                fn_7F309A58(self);
            }
        }
        break;
    case 1:
        if (self->mPageMoves == 0) {
            self->mPageNext = 0xDBD872;
            self->mStep++;
            self->mWait = 12;
        }
        break;
    case 2:
        if (self->mWait > 0) {
            self->mWait--;
            if (self->mWait == 0) {
                SoundPlay(0x20, 0x3F, 0xED);
            }
        }
        if (self->mPageMoves == 0) {
            self->mStep++;
        }
        break;
    case 3:
        fn_7F309ADC(self);
        if (self->mPad.mPressed & (kPadCircle | kPadSquare)) {
            self->mPageNext = 0x38D3ED;
            self->mStep = 0x10;
            self->mWait = 2;
            SoundPlay(0x20, 0x3F, 0xF9);
        }
        break;
    case 0x10:
        if (self->mPageMoves == 0) {
            self->mWait--;
            if (self->mWait <= 0) {
                fn_7F30A36C(self);
                return 1;
            }
        }
        break;
    }
    return 0;
}

static void fn_7F30AA00(OptionMenu* self) {
    switch (self->mPage) {
    case kPageMain:
        switch (fn_7F309B48(self)) {
        case -1:
            self->mAnswer = kMenuBack;
            self->mPage = kPageEnd;
            break;
        case 0:
            fn_7F30AF28(self, -1);
            break;
        case 1:
            self->mAnswer = kMenuChosen;
            self->mPage = kPageEnd;
            gState->x15b2_ |= 0x100;
            break;
        case 2:
            self->mPage = kPageOther;
            self->mStep = 0;
            break;
        case 3:
            self->mPage = kPageScreen;
            self->mStep = 0;
            self->mEvery = 3;
            self->mWait = 16;
            break;
        case 4:
            self->mPage = kPageText;
            self->mStep = 0;
            self->mWait = 16;
            break;
        }
        break;
    case kPageOther:
        switch (fn_7F30A3AC(self)) {
        case 0:
            break;
        case 1:
        case -1:
            self->mPage = kPageMain;
            self->mStep = 0;
            break;
        }
        break;
    case kPageScreen:
        switch (fn_7F30A4C4(self)) {
        case 0:
            break;
        case 1:
            gState->x15b2_ |= 0x200;
        case -1:
            self->mPage = kPageMain;
            self->mStep = 0;
            self->mEvery = 20;
            break;
        }
        break;
    case kPageText:
        switch (fn_7F30A868(self)) {
        case 0:
            break;
        case 1:
        case -1:
            self->mPage = kPageMain;
            self->mStep = 0;
            break;
        }
        break;
    case kPageEnd:
        if (self->mMoves == 0) {
            fn_7F309674(self);
            if (self->mLayout >= 0) {
                fn_7F2E4F04(self->mLayout);
                self->mLayout = -1;
            }
            fn_7F309418(self);
            if (self->mWindow != NULL) {
                ActorEndIfAlive(self->mWindow);
                self->mWindow = NULL;
            }
            ActorEnd(self);
        }
        break;
    }
}

static void fn_7F30AC44(OptionMenu* self) {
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
    if (self->mPageLayout < 0) {
        self->mPageMoves = 0;
    } else if (fn_7F2E50A0(self->mPageLayout) == 0) {
        self->mPageMoves = 0;
        if (self->mPageNext != 0) {
            fn_7F2E4C98(self->mPageLayout, self->mPageNext);
            self->mPageNext = 0;
            self->mPageMoves = 1;
        }
    } else {
        self->mPageMoves = 1;
    }
    fn_7F306FA4(&self->mPad, 30, self->mEvery, self->mMoves | self->mPageMoves);
    fn_7F30AA00(self);
}

static void fn_7F30AD34(OptionMenu* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static void fn_7F30AD60(OptionMenu* self) {
    self->mLayoutName = 0;
    self->mLayout = -1;
    self->mScript = 0;
    self->mTellsOwner = 0;
    if (ScriptFind('d') != NULL) {
        self->mLayoutName = ScriptNextNumber();
    }
    if (ScriptFind('p') != NULL) {
        self->mScript = ScriptNextNumber();
    }
    if (ScriptFind('b') != NULL) {
        self->mTellsOwner = ScriptNextNumber();
    }
}

void fn_7F30ADE8(s32 layout, s32 from, s32 to) {
    Picture* first = fn_7F2E4FB0(layout, from);
    Picture* second = fn_7F2E4FB0(layout, to);

    if (first != NULL && second != NULL) {
        *(s32*)&second->r = *(s32*)&first->r;
    }
}

/* The same, and it is shown only where the first is. */
static void fn_7F30AE40(s32 layout, s32 from, s32 to) {
    Picture* first = fn_7F2E4FB0(layout, from);
    Picture* second = fn_7F2E4FB0(layout, to);

    if (first != NULL && second != NULL) {
        *(s32*)&second->r = *(s32*)&first->r;
        if (first->mFlags & kPictureUnseen) {
            second->mFlags |= kPictureUnseen;
        } else {
            second->mFlags &= ~kPictureUnseen;
        }
    }
}

static void fn_7F30AEC0(s32 layout, s32 name) {
    Picture* picture = fn_7F2E4FB0(layout, name);

    if (picture != NULL) {
        picture->mFlags |= kPictureUnseen;
    }
}

static void fn_7F30AEF4(s32 layout, s32 name) {
    Picture* picture = fn_7F2E4FB0(layout, name);

    if (picture != NULL) {
        picture->mFlags &= ~kPictureUnseen;
    }
}

/* The layout has a picture for every value a choice can have, and one more whose color the movements change. */
static void fn_7F30AF28(void* data, s32 move) {
    OptionMenu* self = data;

    if (self->mValues[0] == 0) {
        fn_7F30AE40(self->mLayout, 0x8816D0, 0x69CE59);
        fn_7F30AEC0(self->mLayout, 0x39CA93);
    } else {
        fn_7F30AE40(self->mLayout, 0x8816D0, 0x39CA93);
        fn_7F30AEC0(self->mLayout, 0x69CE59);
    }
    if (self->mValues[kRadar] == 0) {
        fn_7F30AE40(self->mLayout, 0xD02B9D, 0xC66AEF);
        fn_7F30AEC0(self->mLayout, 0xAE7D11);
        fn_7F30AEC0(self->mLayout, 0xAE7D12);
    } else if (self->mValues[kRadar] == 1) {
        fn_7F30AE40(self->mLayout, 0xD02B9D, 0xAE7D11);
        fn_7F30AEC0(self->mLayout, 0xC66AEF);
        fn_7F30AEC0(self->mLayout, 0xAE7D12);
    } else {
        fn_7F30AE40(self->mLayout, 0xD02B9D, 0xAE7D12);
        fn_7F30AEC0(self->mLayout, 0xC66AEF);
        fn_7F30AEC0(self->mLayout, 0xAE7D11);
    }
    if (self->mValues[2] == 0) {
        fn_7F30AE40(self->mLayout, 0x57CA4A, 0x26B633);
        fn_7F30AEC0(self->mLayout, 0xD6C5CA);
    } else {
        fn_7F30AE40(self->mLayout, 0x57CA4A, 0xD6C5CA);
        fn_7F30AEC0(self->mLayout, 0x26B633);
    }
    switch (self->mValues[kSound]) {
    case kSoundTwo:
        fn_7F30AEC0(self->mLayout, 0x4FD92E);
        fn_7F30AE40(self->mLayout, 0x69622B, 0x7455FC);
        fn_7F30AEC0(self->mLayout, 0x4AA30F);
        break;
    case kSoundSurround:
        fn_7F30AEC0(self->mLayout, 0x4FD92E);
        fn_7F30AEC0(self->mLayout, 0x7455FC);
        fn_7F30AE40(self->mLayout, 0x69622B, 0x4AA30F);
        break;
    case kSoundMono:
        fn_7F30AE40(self->mLayout, 0x69622B, 0x4FD92E);
        fn_7F30AEC0(self->mLayout, 0x7455FC);
        fn_7F30AEC0(self->mLayout, 0x4AA30F);
        break;
    }
    fn_7F30AEC0(self->mLayout, 0x55710E);
    fn_7F30AEC0(self->mLayout, 0x42AB8D);
    fn_7F30AEC0(self->mLayout, 0x2D0769);
    fn_7F30AEC0(self->mLayout, 0x486F6F);
    fn_7F30AEC0(self->mLayout, 0x7EEB36);
    fn_7F30AEC0(self->mLayout, 0xCD063A);
    fn_7F30AEC0(self->mLayout, 0xCE0AEC);
    fn_7F30AEC0(self->mLayout, 0xF35BBB);
    switch (self->mValues[kLanguage]) {
    case 0:
        fn_7F30AE40(self->mLayout, 0x427E82, 0x55710E);
        fn_7F30AEF4(self->mLayout, 0x55710E);
        break;
    case 1:
        switch (fn_8004DB8C()->mGame[3]) {
        default:
            fn_7F30AE40(self->mLayout, 0x427E82, 0x42AB8D);
            fn_7F30AEF4(self->mLayout, 0x42AB8D);
            break;
        case 'P':
        case 'J':
            fn_7F30AE40(self->mLayout, 0x427E82, 0x2D0769);
            fn_7F30AEF4(self->mLayout, 0x2D0769);
            break;
        }
        break;
    case 2:
        fn_7F30AE40(self->mLayout, 0x427E82, 0x486F6F);
        fn_7F30AEF4(self->mLayout, 0x486F6F);
        break;
    case 3:
        fn_7F30AE40(self->mLayout, 0x427E82, 0x7EEB36);
        fn_7F30AEF4(self->mLayout, 0x7EEB36);
        break;
    case 4:
        fn_7F30AE40(self->mLayout, 0x427E82, 0xCD063A);
        fn_7F30AEF4(self->mLayout, 0xCD063A);
        break;
    case 5:
        fn_7F30AE40(self->mLayout, 0x427E82, 0xCE0AEC);
        fn_7F30AEF4(self->mLayout, 0xCE0AEC);
        break;
    case 7:
        fn_7F30AE40(self->mLayout, 0x427E82, 0xF35BBB);
        fn_7F30AEF4(self->mLayout, 0xF35BBB);
        break;
    }
    if (self->mValues[kOption5] == 0) {
        fn_7F30AE40(self->mLayout, 0x5C53F0, 0x8F5F1C);
        fn_7F30AEC0(self->mLayout, 0x252AD4);
    } else {
        fn_7F30AE40(self->mLayout, 0x5C53F0, 0x252AD4);
        fn_7F30AEC0(self->mLayout, 0x8F5F1C);
    }
    if (self->mValues[6] == 0) {
        fn_7F30AE40(self->mLayout, 0x5C53F1, 0x2AC16F);
        fn_7F30AEC0(self->mLayout, 0x947416);
    } else {
        fn_7F30AE40(self->mLayout, 0x5C53F1, 0x947416);
        fn_7F30AEC0(self->mLayout, 0x2AC16F);
    }
    if (self->mValues[7] == 0) {
        fn_7F30AE40(self->mLayout, 0xB120BE, 0xAACB16);
        fn_7F30AEC0(self->mLayout, 0xC8A170);
    } else {
        fn_7F30AE40(self->mLayout, 0xB120BE, 0xC8A170);
        fn_7F30AEC0(self->mLayout, 0xAACB16);
    }
    if (self->mValues[8] == 0) {
        fn_7F30AE40(self->mLayout, 0x38F033, 0x8A7FB2);
        fn_7F30AEC0(self->mLayout, 0x99E864);
    } else {
        fn_7F30AE40(self->mLayout, 0x38F033, 0x99E864);
        fn_7F30AEC0(self->mLayout, 0x8A7FB2);
    }
}

static s32 fn_7F30B54C(OptionMenu* self) {
    fn_7F30AD60(self);
    self->mLayout = fn_7F2E4AE4(self->mLayoutName, 4, 0, 0);
    fn_7F2E4B6C(self->mLayout, self, fn_7F30AF28);
    fn_7F2E57F8(self->mLayout);
    return 1;
}

void* fn_7F30B5B0(s32 name) {
    OptionMenu* self = ActorNew(6, 0x2000, sizeof(OptionMenu), 0);

    if (self != NULL) {
        self->mName = name;
        self->mPageLayout = -1;
        self->mEvery = 20;
        ActorSetFuncs(self, (ActorFunc)fn_7F30AC44, (ActorFunc)fn_7F30AD34);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorEndOn(self, name);
        if (!fn_7F30B54C(self)) {
            ActorEnd(self);
            return NULL;
        }
        if ((self->mWindow = fn_7F19CF4C()) == NULL) {
            ActorEnd(self);
            return NULL;
        }
        fn_7F309494(self);
        GameStatusSet(0x200);
    }
    return self;
}
