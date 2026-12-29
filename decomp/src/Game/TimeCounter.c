#include "Engine/Actor.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Game/HudFlags.h"
#include "Game/Layout.h"
#include "Game/MenuFont.h"
#include "Game/Picture.h"
#include "Game/Status.h"

/* The time that a stage's script shows in a corner of the screen, on a dark panel. It counts up from where the script says. */

typedef struct TimeCounter {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mSet;                       /* 0x34  of textures */
    MantisPicture* mRoot;           /* 0x38 */
    s32 x3c_[8];
    MantisPicture* mShade;          /* 0x5C  a dark texture's */
    MantisPicture* mPanel;          /* 0x60 */
    Pair mAt;                       /* 0x64 */
    s32 mIsHidden;                  /* 0x6C */
    s32 mTime;                      /* 0x70  frames */
    s32 mMode;                      /* 0x74  1: seconds only, else minutes and seconds */
    Pair mSize;                     /* 0x78 */
} TimeCounter;
CHECK_SIZEOF(TimeCounter, 0x80);

enum {                              /* sFlags, set by the script */
    kCounterStands = 1,
    kCounterHidden = 2,
    kCounterEnds = 4
};

enum { kSecond = 60, kMinute = 60 * kSecond, kTimeMost = 100 * kMinute - 1 };

static s32 sFlags;                  /* 80581720 */
static s32 sTimeShown;              /* 80581724  counted since it was made */
static s32 sTime;                   /* 80581728 */

static s32 TimeCounterIsHidden(TimeCounter* self) {
    if (HudFlagsGet(0x300) || (gPause & 0x1F) || (sFlags & kCounterHidden) || (self->mIsHidden & 1)) {
        return 1;
    }
    return 0;
}

static void TimeCount(void) {
    if (gPads[0].mFlags & (kPadOff | kPadOffByScript | kPadOffInPause)) {
        return;
    }
    if (~sFlags & kCounterStands) {
        if (sTime < kTimeMost) {
            sTime++;
        }
        if (sTimeShown < kTimeMost) {
            sTimeShown++;
        }
    }
}

static s32 TimeCounterMakePictures(TimeCounter* self) {
    self->mRoot = fn_7F2E17D4(kPicturePlace, 4, NULL);
    if (self->mRoot == NULL) {
        return -1;
    }
    self->mShade = fn_7F2E17D4(kPictureTexture, 4, self->mRoot);
    self->mPanel = fn_7F2E17D4(kPictureTexture, 4, self->mRoot);
    *(u32*)&self->mPanel->r = 0x60606080;       /* all four bytes of the color at once */
    self->mPanel->mFlags &= ~kPictureUnseen;
    fn_7F2E1D00(self->mPanel, 98.0f, 1.0f);
    fn_7F2E1D00(self->mShade, 110.0f, 30.5f);
    self->mAt.x = 6.0f;
    self->mAt.y = 15.0f;
    fn_7F2E1CD4(self->mPanel, &self->mAt);
    self->mSize.x = 110.0f;
    self->mSize.y = 30.5f;
    self->mShade->mAlpha = 0x44;
    self->mShade->mFlags |= kPictureBlends;
    *(u32*)&self->mShade->r = 0x64;
    self->mShade->mFlags &= ~kPictureUnseen;
    self->mRoot->mFlags &= ~kPictureUnseen;
    self->mAt.x = 15.0f;
    self->mAt.y = 140.0f;
    fn_7F2E19C4(self->mRoot, &self->mAt);
    self->mAt.y = self->mAt.x = 0.0f;
    fn_7F2E1CD4(self->mShade, &self->mAt);
    return 0;
}

/* Nothing came of it. */
static void TimeCounterPause(TimeCounter* self) {
    if (gPause & 0x1F) {
        return;
    }
}

static void TimeCounterUpdate(TimeCounter* self) {
    s32 tens, ones, secondTens, secondOnes, partTens, partOnes;

    if ((gGameStatus & 0x80000000) || (sFlags & kCounterEnds)) {
        ActorEnd(self);
        return;
    }
    TimeCounterPause(self);
    if (TimeCounterIsHidden(self)) {
        self->mRoot->mFlags |= kPictureUnseen;
        if (!(gPause & 0x1B)) {
            TimeCount();
        }
        return;
    }
    self->mRoot->mFlags &= ~kPictureUnseen;
    TimeCount();
    self->mTime = sTime;
    if (self->mMode != 1) {
        s32 minutes, seconds;

        minutes = self->mTime / kMinute;
        tens = minutes / 10;
        ones = minutes % 10;
        seconds = self->mTime / kSecond;
        seconds %= 60;
        secondTens = seconds / 10;
        secondOnes = seconds % 10;
    } else {
        s32 seconds = self->mTime / kSecond;

        tens = seconds / 1000;
        ones = seconds % 1000 / 100;
        secondTens = seconds % 100 / 10;
        secondOnes = seconds % 10;
    }
    {
        s32 part = self->mTime % kSecond * 100 / kSecond;

        partTens = part / 10;
        if (self->mTime == kTimeMost) {
            partOnes = 9;
        } else {
            partOnes = part % 10;
        }
    }
    MenuTextColorCommon(0, 180, 180, 180, 128);
    if (self->mMode != 1) {
        fn_7F0B9990(0, 22, 164, 0);
        MenuTextPrint("TIME");
        fn_7F0B9990(0, 22, 181, 0);
        MenuTextPrint("%d%d '%d%d ''%d%d", tens, ones, secondTens, secondOnes, partTens, partOnes);
    } else {
        fn_7F0B9990(0, 22, 164, 0);
        MenuTextPrint("TIME");
        fn_7F0B9990(0, 22, 181, 0);
        MenuTextPrint("%d%d%d%d''%d%d", tens, ones, secondTens, secondOnes, partTens, partOnes);
    }
}

static void TimeCounterEnd(TimeCounter* self) {
    fn_7F2E18D4(self->mRoot);
    fn_7F2E4330(self->mSet);
}

/* The script's options: t the time it begins with, s sFlags, m the mode. */
static s32 TimeCounterInit(TimeCounter* self, s32 name) {
    sFlags = 0;
    self->mSet = fn_7F2E425C(0x715D80);
    self->mName = name;
    self->mTime = sTime = ScriptNumber('t', 0);
    sTimeShown = 0;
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
    if (TimeCounterMakePictures(self) < 0) {
        return -1;
    }
    self->mIsHidden = 0;
    return 0;
}

void* NewTimeCounter(s32 name, s32 script) {
    TimeCounter* self = ActorNew(10, 0x4000, sizeof(TimeCounter), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TimeCounterUpdate, (ActorFunc)TimeCounterEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TimeCounterInit(self, name) != 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* The script's commands. The first two only have a result. */

s32 TimeCounterCommand(void) {
    return sTime;
}

s32 TimeShownCommand(void) {
    return sTimeShown;
}

void TimeCounterSetCommand(void) {
    if (ScriptFind('s') != NULL) {
        sFlags |= ScriptNextNumber();
    }
}

void TimeCounterClearCommand(void) {
    if (ScriptFind('s') != NULL) {
        sFlags &= ~ScriptNextNumber();
    }
}

void TimeCounterEndCommand(void) {
    sFlags |= kCounterEnds;
}
