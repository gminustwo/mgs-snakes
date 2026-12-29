#include "Game/NewGameMenu.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/Layout.h"
#include "Game/PadRepeat.h"
#include "Game/Picture.h"
#include "Game/SoundPlace.h"
#include "Game/StageTexts.h"
#include "Game/TextWindow.h"
#include "Game/TitleMenu.h"
#include "Game/TitleScreen.h"
#include "Sdk/DVD.h"

const s32 kTitleTexts[7] = {0x5E09C9, 0x273C2A, 0x575DE, 0x5496C9, 0x7A26D1, 0, 0xE06F4A};

enum { kLevels = 5, kRadars = 3 };

/* the four questions, one after the other */
enum {
    kStepOpen = 0,
    kStepOpenRadar = 1,
    kStepOpenLast = 2,
    kStepLevel = 3,
    kStepRadar = 4,
    kStepAlarm = 5,                 /* only for the two highest levels, and only with a secret */
    kStepSure = 6,
    kStepEnd = 7,
    kStepWaits = 0x10               /* after a message for kMenuName: nothing more happens here */
};

enum { kMenuName = 0x952656, kMenuMessage = 0x5F6796 };

typedef struct NewGameMenu {
    Actor mActor;                   /* 0x000 */
    s32 mTo;                        /* 0x030  who gets the answer, 0 or 1: nobody */
    s32 mName;                      /* 0x034  kMenuName */
    s32 mMoves;                     /* 0x038  1: a movement runs */
    u8 x3c_[4];
    s32 mLayout;                    /* 0x040 */
    s32 mNext;                      /* 0x044  the movement that is to come, 0: none */
    s32 mScript;                    /* 0x048 */
    s32 mStep;                      /* 0x04C */
    PadRepeat mPad;                 /* 0x050 */
    s32 mAnswer;                    /* 0x0E0  kMenu... */
    s16 mLevel;                     /* 0x0E4  how hard it is */
    s16 mRadar;                     /* 0x0E6  0, 1: none, 2 */
    s16 mIsNo;                      /* 0x0E8  the last question's answer */
    s16 xea_;                       /* 0x0EA  what a message for kMenuName said, -1: none */
    s16 mEndsOnAlarm;               /* 0x0EC  (a guess, from what the game does with GameState.mFlags & 0x800) */
    Picture* mLevels[kLevels];      /* 0x0F0 */
    Picture* mShown;                /* 0x104  the levels take their alpha from it */
    Picture* mRadars[kRadars];      /* 0x108 */
    Picture* mRadarChosen;          /* 0x114  the chosen one takes its alpha from this, */
    Picture* mRadarOther;           /* 0x118  the others from this */
    Picture* mSure[2];              /* 0x11C */
    Picture* mSureChosen;           /* 0x124 */
    Picture* mSureOther;            /* 0x128 */
    Picture* mAlarm[2];             /* 0x12C */
    Picture* mAlarmChosen;          /* 0x134 */
    Picture* mAlarmOther;           /* 0x138 */
    void* mWindow;                  /* 0x13C  the text below */
    u8 x140_[0x6C];
    s32 mShowsText;                 /* 0x1AC */
    s32 mLines;                     /* 0x1B0  of the text; nothing uses it */
    s32 mIsSpecial;                 /* 0x1B4 */
} NewGameMenu;
CHECK_SIZEOF(NewGameMenu, 0x1B8);

/* The secret opens the highest level. */
#define HAS_SECRET() (gState->x15b2_ & 1)

static void fn_7F307DC4(NewGameMenu* self) {
    char* text = StageText(kTitleTexts[GameLanguage - 1], self->mRadar + 2);

    self->mLines = 1;
    fn_7F19C738(self->mWindow);
    fn_7F19C814(self->mWindow, 0, 0, 720, gFontMargin + 109, 0, 0, text);
    self->mShowsText = 1;
}

static void fn_7F307E5C(NewGameMenu* self) {
    if (self->mShowsText) {
        s32 left = 40;
        s32 height;

        switch (self->mStep) {
        case kStepAlarm:
            left = 47;
            break;
        }
        height = gFontMargin + 109;
        fn_7F19C9BC(self->mWindow, left, 378, left + 480, 378 + height * 16 / 24, 0, 0, 720, height, 0x80909090);
    }
}

static void fn_7F307EE4(NewGameMenu* self) {
    char* at = StageText(kTitleTexts[GameLanguage - 1], self->mEndsOnAlarm + 20);
    char* text = at;

    self->mLines = 1;
    for (; *at != '\0'; at++) {
        if (*at == '|') {
            self->mLines++;
        }
    }
    fn_7F19C738(self->mWindow);
    fn_7F19C814(self->mWindow, 0, 0, 720, gFontMargin + 109, 0, 0, text);
    self->mShowsText = 1;
}

/* The script begins the game. */
static void fn_7F307FA8(NewGameMenu* self) {
    ScriptArgs args;
    s32 values[6];

    args.mCount = 6;                /* the last one isn't set */
    args.mValues = values;
    values[0] = kMenuChosen;
    values[1] = 0;
    values[2] = self->mLevel;
    values[3] = self->mIsNo;
    values[4] = self->xea_;
    ScriptCall(self->mScript, &args);
}

static void fn_7F308008(NewGameMenu* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);
    s32 i;

    for (i = 0; i < count; i++, message++) {
        s32 kind = message->mWords[0];
        s32 value = message->mWords[1];

        if (kind == kMenuMessage) {
            self->xea_ = value;
            self->mStep = kStepWaits;
        }
    }
}

static void fn_7F3087FC(NewGameMenu* self);
static void fn_7F30884C(NewGameMenu* self);
static void fn_7F30886C(NewGameMenu* self);

/* movements */
static const s32 kRadarUp[kRadars] = {0x89D4F1, 0xB7B830, 0x2CE142};
static const s32 kRadarDown[kRadars] = {0x2CE143, 0x7CC08, 0x89D570};
static const s32 kAlarmSwitch[2] = {0xE6A9A0, 0x3EB6B1};
static const s32 kLevelUp[kLevels - 1] = {0xB76303, 0xDD3D03, 0x43758B, 0x52B501};
static const s32 kLevelUpSecret[kLevels] = {0xB28BE6, 0xD3D263, 0x6E3578, 0x7D74EE, 0x7F4064};
static const s32 kLevelDown[kLevels - 1] = {0xAB64AB, 0x513536, 0x4025A3, 0xDEBCCE};
static const s32 kLevelDownSecret[kLevels] = {0xA1FA0B, 0x7BF523, 0x6AE590, 0xC02C6E, 0x400C1C};
static const s32 kOpen[kLevels - 1] = {0x1D42A3, 0xF40801, 0xFF646E, 0xF587CC};
static const s32 kOpenSecret[kLevels] = {0xA3EEDA, 0xB75E1D, 0x57D37C, 0xB8DDE8, 0x1CFDE2};

static void fn_7F308080(NewGameMenu* self) {
    if (self->mMoves == 0) {
        switch (self->mStep) {
        case kStepOpen:
            self->xea_ = -1;
            if (HAS_SECRET()) {
                self->mNext = kOpenSecret[self->mLevel];
            } else {
                self->mNext = kOpen[self->mLevel];
            }
            self->mStep = kStepOpenRadar;
            break;
        case kStepOpenRadar:
            switch (self->mRadar) {
            case 1:
            default:
                self->mNext = 0xADA447;
                break;
            case 2:
                self->mNext = 0xEAD387;
                break;
            case 0:
                self->mNext = 0xEAD388;
                break;
            }
            self->mStep = kStepOpenLast;
            break;
        case kStepOpenLast:
            if (self->mIsSpecial) {
                self->mNext = 0x9C2386;
            } else {
                self->mNext = 0xC5ADF1;
            }
            self->mStep = kStepLevel;
            break;
        case kStepLevel:
            switch (self->mPad.mPressed) {
            case kPadCircle:
                if (self->mIsSpecial) {
                    self->mNext = 0x979DE3;
                } else {
                    self->mNext = 0x114D61;
                }
                self->mStep = kStepEnd;
                self->mAnswer = kMenuBack;
                SoundPlay(0x20, 0x3F, 0xF7);
                break;
            case kPadSquare:
                fn_7F30884C(self);
                self->mNext = 0x76B436;
                self->mStep = kStepRadar;
                self->xea_ = -1;
                fn_7F307DC4(self);
                SoundPlay(0x20, 0x3F, 0xF9);
                break;
            default:
                switch (self->mPad.mRepeated & (kPadUp | kPadDown)) {
                case kPadUp:
                    if (HAS_SECRET()) {
                        self->mNext = kLevelUpSecret[self->mLevel];
                        self->mLevel--;
                        if (self->mLevel < 0) {
                            self->mLevel = kLevels - 1;
                        }
                    } else {
                        self->mNext = kLevelUp[self->mLevel];
                        self->mLevel--;
                        if (self->mLevel < 0) {
                            self->mLevel = kLevels - 2;
                        }
                    }
                    SoundPlay(0x20, 0x3F, 0xF8);
                    break;
                case kPadDown:
                    if (HAS_SECRET()) {
                        self->mNext = kLevelDownSecret[self->mLevel];
                        self->mLevel++;
                        if (self->mLevel > kLevels - 1) {
                            self->mLevel = 0;
                        }
                    } else {
                        self->mNext = kLevelDown[self->mLevel];
                        self->mLevel++;
                        if (self->mLevel > kLevels - 2) {
                            self->mLevel = 0;
                        }
                    }
                    SoundPlay(0x20, 0x3F, 0xF8);
                    break;
                }
                break;
            }
            break;
        case kStepRadar:
            switch (self->mPad.mPressed) {
            case kPadCircle:
                self->mNext = 0xB592CD;
                self->mStep = kStepLevel;
                self->mShowsText = 0;
                SoundPlay(0x20, 0x3F, 0xF7);
                break;
            case kPadSquare:
                fn_7F30886C(self);
                if (HAS_SECRET() && self->mLevel >= 3) {
                    self->mNext = 0x5A036B;
                    self->mStep = kStepAlarm;
                    fn_7F307EE4(self);
                } else {
                    self->mNext = 0x569D5F;
                    self->mStep = kStepSure;
                    self->mIsNo = 0;
                    self->mShowsText = 0;
                }
                SoundPlay(0x20, 0x3F, 0xF9);
                break;
            default:
                switch (self->mPad.mRepeated & (kPadUp | kPadDown)) {
                case kPadUp:
                    self->mNext = kRadarUp[self->mRadar];
                    self->mRadar--;
                    if (self->mRadar < 0) {
                        self->mRadar = kRadars - 1;
                    }
                    fn_7F307DC4(self);
                    SoundPlay(0x20, 0x3F, 0xF8);
                    break;
                case kPadDown:
                    self->mNext = kRadarDown[self->mRadar];
                    self->mRadar++;
                    if (self->mRadar >= kRadars) {
                        self->mRadar = 0;
                    }
                    fn_7F307DC4(self);
                    SoundPlay(0x20, 0x3F, 0xF8);
                    break;
                }
                break;
            }
            break;
        case kStepAlarm:
            switch (self->mPad.mPressed) {
            case kPadCircle:
                self->mNext = 0x11A93B;
                self->mStep = kStepRadar;
                fn_7F307DC4(self);
                SoundPlay(0x20, 0x3F, 0xF7);
                break;
            case kPadSquare:
                self->mNext = 0xE5D8D;
                self->mStep = kStepSure;
                self->mShowsText = 0;
                SoundPlay(0x20, 0x3F, 0xF9);
                break;
            case kPadUp:
            case kPadDown:
                self->mNext = kAlarmSwitch[self->mEndsOnAlarm];
                self->mEndsOnAlarm ^= 1;
                fn_7F307EE4(self);
                SoundPlay(0x20, 0x3F, 0xF8);
                break;
            }
            break;
        case kStepSure:
            switch (self->mPad.mPressed) {
            case kPadCircle:
                if (HAS_SECRET() && self->mLevel >= 3) {
                    self->mNext = 0x31784;
                    self->mStep = kStepAlarm;
                    fn_7F307EE4(self);
                } else {
                    self->mNext = 0x957BF6;
                    self->mStep = kStepRadar;
                    fn_7F307DC4(self);
                }
                SoundPlay(0x20, 0x3F, 0xF7);
                break;
            case kPadSquare:
                fn_7F3087FC(self);
                if (self->mIsNo == 0) {
                    if (HAS_SECRET() && self->mLevel >= 3) {
                        self->mNext = 0x22F963;
                    } else {
                        self->mNext = 0x53E44B;
                    }
                    self->mStep = kStepEnd;
                    self->mAnswer = kMenuChosen;
                } else {
                    self->mNext = 0x957BF6;
                    self->mStep = kStepRadar;
                    fn_7F307DC4(self);
                }
                SoundPlay(0x20, 0x3F, 0xF9);
                break;
            case kPadLeft:
                if (self->mIsNo != 0) {
                    self->mNext = 0x5A5685;
                    self->mIsNo = 0;
                    SoundPlay(0x20, 0x3F, 0xF8);
                }
                break;
            case kPadRight:
                if (self->mIsNo != 1) {
                    self->mNext = 0x5FF838;
                    self->mIsNo = 1;
                    SoundPlay(0x20, 0x3F, 0xF8);
                }
                break;
            }
            break;
        case kStepEnd:
            ActorEnd(self);
            if (self->mWindow != NULL) {
                ActorEndIfAlive(self->mWindow);
                self->mWindow = NULL;
            }
            break;
        }
    }
    fn_7F307E5C(self);
}

static void fn_7F3087FC(NewGameMenu* self) {
    if (HAS_SECRET() && self->mLevel >= 3 && self->mEndsOnAlarm != 0) {
        gState->mFlags |= 0x800;
    } else {
        gState->mFlags &= ~0x800;
    }
}

static void fn_7F30884C(NewGameMenu* self) {
    gState->mDifficulty = (self->mLevel + 1) * 10;
}

/* GameState.mFlags: 4: no radar, 0x20: another one (Game/Radar.c) */
static void fn_7F30886C(NewGameMenu* self) {
    switch (self->mRadar) {
    case 2:
        gState->mFlags &= ~(0x20 | 4);
        break;
    case 0:
        gState->mFlags |= 0x20;
        gState->mFlags &= ~4;
        break;
    case 1:
        gState->mFlags &= ~0x20;
        gState->mFlags |= 4;
        break;
    }
}

static void fn_7F308904(NewGameMenu* self) {
    switch (gState->mFlags & (0x20 | 4)) {
    case 0:
        self->mRadar = 2;
        break;
    case 0x20:
        self->mRadar = 0;
        break;
    case 4:
    case 0x20 | 4:
        self->mRadar = 1;
        break;
    }
}

static void fn_7F30896C(NewGameMenu* self) {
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
    fn_7F308008(self);
    fn_7F306FA4(&self->mPad, 30, 20, self->mMoves);
    fn_7F308080(self);
}

static void fn_7F308A00(NewGameMenu* self) {
    fn_7F2E4B6C(self->mLayout, self, NULL);
    if (self->mAnswer == kMenuChosen) {
        if (self->mIsSpecial) {
            TitleSend(kTitleGameOther);
        } else {
            TitleSend(kTitleGame);
        }
    }
    if (self->mScript != 0 && self->mScript != 1 && self->mAnswer == kMenuChosen) {
        fn_7F307FA8(self);
    }
    if (self->mTo != 0 && self->mTo != 1) {
        s32 words[6];
        Message message;

        message.mTo = self->mTo;
        message.mWords = words;
        message.mWordCount = 5;
        words[0] = self->mAnswer;
        words[1] = 0;
        words[2] = self->mLevel;
        words[3] = self->mIsNo;
        words[4] = self->xea_;
        MessageSend(&message);
    }
}

static void fn_7F308AE4(NewGameMenu* self) {
    self->mLevels[0] = fn_7F2E4FB0(self->mLayout, 0x9D5851);
    self->mLevels[1] = fn_7F2E4FB0(self->mLayout, 0x3412D9);
    self->mLevels[2] = fn_7F2E4FB0(self->mLayout, 0x2AC16F);
    self->mLevels[3] = fn_7F2E4FB0(self->mLayout, 0x3592A4);
    self->mLevels[4] = fn_7F2E4FB0(self->mLayout, 0x7ABC3C);
    self->mShown = fn_7F2E4FB0(self->mLayout, 0xB515AC);
    self->mRadars[1] = fn_7F2E4FB0(self->mLayout, 0x1C926);
    self->mRadars[2] = fn_7F2E4FB0(self->mLayout, 0xC9A100);
    self->mRadars[0] = fn_7F2E4FB0(self->mLayout, 0xC9A101);
    self->mRadarChosen = fn_7F2E4FB0(self->mLayout, 0xD07263);
    self->mRadarOther = fn_7F2E4FB0(self->mLayout, 0xE4BE0);
    self->mAlarm[1] = fn_7F2E4FB0(self->mLayout, 0xDCF505);
    self->mAlarm[0] = fn_7F2E4FB0(self->mLayout, 0xA7D43E);
    self->mAlarmChosen = fn_7F2E4FB0(self->mLayout, 0x502371);
    self->mAlarmOther = fn_7F2E4FB0(self->mLayout, 0x46D90);
    self->mSure[0] = fn_7F2E4FB0(self->mLayout, 0x1F113);
    self->mSure[1] = fn_7F2E4FB0(self->mLayout, 0xE2F);
    self->mSureChosen = fn_7F2E4FB0(self->mLayout, 0x954FD3);
    self->mSureOther = fn_7F2E4FB0(self->mLayout, 0xA9F9D8);
    if (fn_8004DB8C()->mGame[3] == 'J') {
        self->mLevel = 1;
    } else {
        self->mLevel = 2;
    }
    fn_7F308904(self);
    self->mIsNo = 0;
    self->xea_ = -1;
}

#define ABS(x) ((x) < 0.0f ? -(x) : (x))

/* The layout tells what moves; the pictures' alpha isn't part of the movements. */
static void fn_7F308CC0(void* data, s32 move) {
    NewGameMenu* self = data;
    GXColor color;
    s32 i;

    switch (move) {
    case 0x8A3FB:
    case 0x1D42A3:
    case 0xF40801:
    case 0xFF646E:
    case 0xF587CC:
    case 0xA3EEDA:
    case 0xB75E1D:
    case 0x57D37C:
    case 0xB8DDE8:
    case 0x1CFDE2:
    case 0xADA447:
    case 0xEAD387:
    case 0xEAD388:
        for (i = 0; i < kRadars; i++) {
            self->mRadars[i]->mFlags |= kPictureUnseen;
        }
        for (i = 0; i < kLevels; i++) {
            self->mLevels[i]->mFlags |= kPictureUnseen;
        }
        break;
    default:
        for (i = 0; i <= kLevels - 1; i++) {
            Picture* picture = self->mLevels[i];
            f32 steps = ((s32)ABS(58.0f - picture->mAt.y) < 0 ? 0 : (s32)ABS(58.0f - picture->mAt.y)) / 20.0f;
            f32 part = 1.0f / powf(2.0f, steps) < 0.0f ? 0.0f
                       : 1.0f / powf(2.0f, steps) > 1.0f ? 1.0f : 1.0f / powf(2.0f, steps);

            picture->a = self->mShown->a * part;
            if (fn_8004DB8C()->mGame[3] == 'J' && i != 4) {
                picture->mPart.mTop = picture->mPart.mHeight;       /* the other half of the texture: its Japanese name */
            }
            picture->mFlags &= ~kPictureUnseen;
        }
        break;
    }
    switch (move) {
    case 0x76B436:
    case 0xB592CD:
    case 0x5A036B:
    case 0x569D5F:
    case 0x11A93B:
    case 0x957BF6:
    case 0x22F963:
    case 0x53E44B:
        color = *(GXColor*)&self->mRadarOther->r;
        for (i = 0; i < kRadars; i++) {
            self->mRadars[i]->a = color.a;
            self->mRadars[i]->mFlags &= ~kPictureUnseen;
        }
        self->mRadars[self->mRadar]->a = self->mRadarChosen->a;
        break;
    }
    switch (move) {
    case 0x569D5F:
    case 0xE5D8D:
    case 0x31784:
    case 0x957BF6:
        color = *(GXColor*)&self->mSureOther->r;
        for (i = 0; i < 2; i++) {
            self->mSure[i]->a = color.a;
            self->mSure[i]->mFlags &= ~kPictureUnseen;
        }
        self->mSure[self->mIsNo]->a = self->mSureChosen->a;
        break;
    }
    if (HAS_SECRET() && self->mLevel >= 3) {
        switch (move) {
        case 0x5A036B:
        case 0x11A93B:
        case 0xE5D8D:
        case 0x31784:
        case 0x22F963:
        case 0x53E44B:
            color = *(GXColor*)&self->mAlarmOther->r;
            for (i = 0; i < 2; i++) {
                self->mAlarm[i]->a = color.a;
                self->mAlarm[i]->mFlags &= ~kPictureUnseen;
            }
            self->mAlarm[self->mEndsOnAlarm]->a = self->mAlarmChosen->a;
            break;
        }
    } else {
        self->mAlarm[0]->mFlags |= kPictureUnseen;
        self->mAlarm[1]->mFlags |= kPictureUnseen;
        if (!HAS_SECRET()) {
            self->mLevels[4]->mFlags |= kPictureUnseen;
        }
    }
}

void* fn_7F309330(s32 to, s32 layout, s32 script, s32 r6, s32 isSpecial) {
    NewGameMenu* self = ActorNew(6, 0x2000, sizeof(NewGameMenu), 0);        /* nobody looks whether there was memory */

    self->mTo = to;
    self->mName = kMenuName;
    self->mScript = script;
    self->mLayout = layout;
    self->mIsSpecial = isSpecial;
    fn_7F2E4B6C(self->mLayout, self, fn_7F308CC0);
    ActorSetFuncs(self, (ActorFunc)fn_7F30896C, (ActorFunc)fn_7F308A00);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if ((self->mWindow = fn_7F19CF4C()) == NULL) {
        ActorEnd(self);
        return NULL;
    }
    fn_7F308AE4(self);
    return self;
}
