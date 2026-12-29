#include "Engine/Actor.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/GameTask.h"
#include "Game/HudFlags.h"
#include "Game/Layout.h"
#include "Game/MenuFont.h"
#include "Game/Picture.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"

/* "TIME LEFT": a countdown on a dark panel. At 0 it calls a function of the script. Game/TimeCounter.c has the same panel for a time that
 * counts up. */

typedef struct TimeLeft {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mSet;                       /* 0x34  of textures */
    s32 mZeroScript;                /* 0x38  "p": called at 0, */
    s32 mEndScript;                 /* 0x3C  "l": and when the actor goes */
    s32 x40_;
    s32 mY;                         /* 0x44  "y" */
    s32 mStays;                     /* 0x48  "n": it is still seen at 0 */
    MantisPicture* mRoot;           /* 0x4C */
    s32 x50_[8];
    MantisPicture* mShade;          /* 0x70  a dark texture's */
    MantisPicture* mPanel;          /* 0x74 */
    Pair mAt;                       /* 0x78 */
    s32 mState;                     /* 0x80  kTimeGrows */
    s32 mShown;                     /* 0x84  the time that is seen, frames */
    s32 mMode;                      /* 0x88  "m" */
    Pair mSize;                     /* 0x8C */
} TimeLeft;
CHECK_SIZEOF(TimeLeft, 0x94);

enum {                              /* sFlags */
    kTimeStands = 1,
    kTimeHidden = 2,
    kTimeEnds = 4,
    kTimeGoesOn = 8                 /* it isn't hidden at 0 */
};

enum { kTimeGrows = 1 };            /* mState: time was added, and mShown goes up to it */

enum { kModeMinutes = 0, kModeSeconds = 1, kModeBombs = 2 };

enum { kSecond = 60, kMinute = 60 * kSecond };

static s32 sPlaceY = 39;            /* 7F4924C0 */
static s32 sFlags;                  /* 80581710 */
static s32 sBombs;                  /* 80581714 */
static s32 sTime;                   /* 80581718  frames */

static s32 TimeLeftIsHidden(TimeLeft* self) {
    if (HudFlagsGet(0x700) || (gPause & 0x1F) || (sFlags & kTimeHidden) || GameStatus(0x28000000)) {
        return 1;
    }
    return 0;
}

static s32 TimeLeftMakePictures(TimeLeft* self) {
    self->mRoot = fn_7F2E17D4(kPicturePlace, 4, NULL);
    if (self->mRoot == NULL) {
        return -1;
    }
    self->mShade = fn_7F2E17D4(kPictureTexture, 4, self->mRoot);
    self->mPanel = fn_7F2E17D4(kPictureTexture, 4, self->mRoot);
    *(u32*)&self->mPanel->r = 0x60606080;       /* all four bytes of the color at once */
    self->mPanel->mFlags &= ~kPictureUnseen;
    fn_7F2E1D00(self->mPanel, 105.0f, 1.0f);
    fn_7F2E1D00(self->mShade, 121.0f, 30.5f);
    self->mAt.x = 6.0f;
    self->mAt.y = 15.0f;
    fn_7F2E1CD4(self->mPanel, &self->mAt);
    self->mSize.x = 121.0f;
    self->mSize.y = 30.5f;
    self->mShade->mAlpha = 0x44;
    self->mShade->mFlags |= kPictureBlends;
    *(u32*)&self->mShade->r = 0x40;
    self->mShade->mFlags &= ~kPictureUnseen;
    self->mRoot->mFlags &= ~kPictureUnseen;
    self->mAt.x = 375.0f;
    self->mAt.y = sPlaceY;
    fn_7F2E19C4(self->mRoot, &self->mAt);
    self->mAt.y = self->mAt.x = 0.0f;
    fn_7F2E1CD4(self->mShade, &self->mAt);
    return 0;
}

static void TimeLeftReadMessages(TimeLeft* self) {
    Message* message;
    s32 i, count;

    count = MessagesFor(self->mName, &message);
    if (count > 0) {
        for (i = 0; i < count; i++) {
            switch (message->mWords[0]) {
            case 0:
                sFlags |= kTimeStands;
                break;
            case 1:
                sFlags &= ~kTimeStands;
                break;
            case 2:
                self->mState |= kTimeGrows;
                sTime += message->mWords[1];
                break;
            case 3:
                if (message->mWords[1] == 0) {
                    sFlags |= kTimeHidden;
                } else if (message->mWords[1] == 1) {
                    sFlags &= ~kTimeHidden;
                }
                break;
            }
            message++;
        }
    }
}

static void TimeLeftUpdate(TimeLeft* self) {
    s32 tens, ones, secondTens, secondOnes, partTens, partOnes, part;

    if ((gGameStatus & 0x80000000) || (sFlags & kTimeEnds)) {
        ActorEnd(self);
        return;
    }
    TimeLeftReadMessages(self);
    if (TimeLeftIsHidden(self)) {
        self->mRoot->mFlags |= kPictureUnseen;
        return;
    }
    self->mRoot->mFlags &= ~kPictureUnseen;
    if (~sFlags & kTimeStands) {
        if (self->mState & kTimeGrows) {
            if (self->mShown + 19 < sTime) {
                self->mShown += 19;
                if (gVBlankTotal % 3 == 0) {
                    SoundCommandNow(0xD0);
                }
            } else if (self->mShown < sTime) {
                self->mShown = sTime;
            } else {
                self->mState &= ~kTimeGrows;
            }
        } else if (sTime > 0) {
            sTime--;
        }
    }
    if (sTime == 0) {
        if (!(gGameStatus & 0x80000000) && self->mZeroScript != 0) {
            GameScriptCallInPlay(self->mZeroScript, NULL);
        }
        self->mZeroScript = 0;
    }
    if (!(self->mState & kTimeGrows)) {
        self->mShown = sTime;
    }
    if (!(sFlags & kTimeGoesOn) && sTime == 0 && self->mStays == 0) {
        sFlags |= kTimeHidden;
        return;
    }
    switch (self->mMode) {
    case kModeMinutes:
    default: {
        s32 minutes, seconds;

        minutes = self->mShown / kMinute;
        tens = minutes / 10;
        ones = minutes % 10;
        seconds = self->mShown / kSecond;
        seconds %= 60;
        secondTens = seconds / 10;
        secondOnes = seconds % 10;
        break;
    }
    case kModeSeconds:
    case kModeBombs: {
        s32 seconds = self->mShown / kSecond;

        tens = seconds / 1000;
        ones = seconds % 1000 / 100;
        secondTens = seconds % 100 / 10;
        secondOnes = seconds % 10;
        break;
    }
    }
    part = self->mShown % kSecond * 100 / kSecond;
    partTens = part / 10;
    partOnes = part % 10;
    if ((sTime < 10 * kSecond || self->mMode == kModeBombs) && (part > 50 || part == 0) && (~self->mState & kTimeGrows)
        && (~sFlags & kTimeStands)) {
        if (sTime < 10 * kSecond) {
            MenuTextColorCommon(0, 140, 12, 18, 128);
            if (part == 0 && sTime != 0) {
                SoundCommandNow(0xCF);
            }
        } else {
            MenuTextColorCommon(0, 180, 180, 180, 128);
            if (part == 0 && sTime != 0) {
                SoundCommandNow(0x585);
            }
        }
    } else {
        MenuTextColorCommon(0, 180, 180, 180, 128);
    }
    switch (self->mMode) {
    case kModeMinutes:
    default:
        fn_7F0B9990(0, 382, self->mY + 1, 0);
        MenuTextPrint("TIME LEFT");
        fn_7F0B9990(0, 382, self->mY + 18, 0);
        MenuTextPrint("%d%d '%d%d ''%d%d", tens, ones, secondTens, secondOnes, partTens, partOnes);
        break;
    case kModeSeconds:
        fn_7F0B9990(0, 382, self->mY + 1, 0);
        MenuTextPrint("TIME LEFT");
        fn_7F0B9990(0, 382, self->mY + 18, 0);
        MenuTextPrint("%d%d%d%d''%d%d", tens, ones, secondTens, secondOnes, partTens, partOnes);
        break;
    case kModeBombs:
        fn_7F0B9990(0, 382, self->mY + 1, 0);
        MenuTextPrint("%d%d BOMBS", sBombs / 10, sBombs % 10);
        fn_7F0B9990(0, 382, self->mY + 18, 0);
        MenuTextPrint("%d%d%d%d''%d%d", tens, ones, secondTens, secondOnes, partTens, partOnes);
        break;
    }
}

static void TimeLeftEnd(TimeLeft* self) {
    if (self->mEndScript != 0) {
        GameScriptCallInPlay(self->mEndScript, NULL);
    }
    fn_7F2E18D4(self->mRoot);
    fn_7F2E4330(self->mSet);
}

/* The script's options: t the time in frames, s sFlags; the others are in the struct. */
static s32 TimeLeftInit(TimeLeft* self, s32 name) {
    sBombs = 0;
    sFlags = 0;
    self->mSet = fn_7F2E425C(0x715D80);
    self->mName = name;
    self->mShown = sTime = ScriptNumber('t', 0);
    self->mZeroScript = 0;
    if (ScriptFind('p') != NULL) {
        if (ScriptMore() != NULL) {
            self->mZeroScript = ScriptNextNumber();
        }
    }
    self->mEndScript = 0;
    if (ScriptFind('l') != NULL) {
        if (ScriptMore() != NULL) {
            self->mEndScript = ScriptNextNumber();
        }
    }
    if (ScriptFind('s') != NULL) {
        if (ScriptMore() != NULL) {
            sFlags = ScriptNextNumber();
        }
    } else {
        sFlags = 0;
    }
    if (ScriptFind('m') != NULL) {
        if (ScriptMore() != NULL) {
            self->mMode = ScriptNextNumber();
        }
    } else {
        self->mMode = 0;
    }
    if (ScriptFind('y') != NULL) {
        if (ScriptMore() != NULL) {
            self->mY = ScriptNextNumber();
        }
    } else {
        self->mY = 163;
    }
    if (ScriptFind('n') != NULL) {
        if (ScriptMore() != NULL) {
            self->mStays = ScriptNextNumber();
        }
    } else {
        self->mStays = 0;
    }
    if (TimeLeftMakePictures(self) < 0) {
        return -1;
    }
    self->mState = 0;
    return 0;
}

void* NewTimeLeft(s32 name, s32 script) {
    TimeLeft* self = ActorNew(10, 0x4000, sizeof(TimeLeft), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TimeLeftUpdate, (ActorFunc)TimeLeftEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TimeLeftInit(self, name) != 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* A command of the script: the time that is left. */
s32 TimeLeftCommand(void) {
    return sTime;
}
