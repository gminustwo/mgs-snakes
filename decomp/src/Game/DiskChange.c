#define DVD_BOOL u8         /* the module's: see Sdk/DVD.h */
#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Script.h"
#include "Game/DataFiles.h"
#include "Game/DataRead.h"
#include "Game/GameTask.h"
#include "Game/Layout.h"
#include "Game/Picture.h"
#include "Game/StageLoad.h"
#include "Game/StageTexts.h"
#include "Game/TextWindow.h"
#include "Sdk/DVD.h"

/* The screen that asks for the other disk, waits until it is in the drive, and then calls a function of the script. */

enum {                              /* DiskChange.mState */
    kStateDone,
    kStateFadeIn,
    kStateFadeOut,
    kStateAsk,                      /* tells the drive which disk it is to wait for */
    kStateWait,
    kStateChange
};

typedef struct DiskChange {
    Actor mActor;                   /* 0x00 */
    s32 mLayout;                    /* 0x30  the picture */
    s32 mMovement;                  /* 0x34  the one that was started last */
    s32 mScript;                    /* 0x38 */
    u8 x3c_[4];
    s32 mDisk;                      /* 0x40  from 0 */
    s32 mIsWrong;                   /* 0x44  it is another disk */
    s32 mIsEmpty;                   /* 0x48  there is none; only set */
    s32 mAsks;                      /* 0x4C */
    s32 mState;                     /* 0x50 */
    s32 mStatus;                    /* 0x54  the drive's */
    DVDCommandBlock mCommand;        /* 0x58  DVDChangeDiskAsync's */
    DVDDiskID mId;                  /* 0x88 */
    TextWindow* mWindow;            /* 0xA8 */
    s32 mWrongWidth;                /* 0xAC  half of the texts' widths, as they are on the screen */
    s32 mAskWidth;                  /* 0xB0 */
} DiskChange;
CHECK_SIZEOF(DiskChange, 0xB4);

void fn_80006A50(s32 kind);         /* these two go together: switched for 5, 4, 6 before and after the change (guesses) */
void fn_80006A70(s32 kind);
void fn_80006B08(void);

/* The text file's parts by GameLanguage - 1. */
static const s32 kTexts[] = {0x166C70, 0x46D109, 0x20C026, 0x9667B6, 0x9A7A7E, 0, 0xD72DA2};

enum { kTextColor = 0x90909080 };

static void DiskChangeUpdate(DiskChange* self) {
    s32 moves;

    gPauseStays = 2;
    self->mStatus = DVDGetDriveStatus();
    self->mIsWrong = 0;
    self->mIsEmpty = 0;
    self->mAsks = 0;
    moves = fn_7F2E50A0(self->mLayout);
    switch (self->mState) {
    case kStateDone:
        fn_80006A70(5);
        fn_80006A70(4);
        fn_80006A70(6);
        ScriptCall(self->mScript, NULL);
        ActorEnd(self);
        break;
    case kStateFadeIn:
        if (moves == 0) {
            if (self->mMovement != NameHash("title_fade_in")) {
                self->mMovement = NameHash("title_fade_in");
                fn_7F2E4C98(self->mLayout, self->mMovement);
            } else {
                self->mState = kStateAsk;
                fn_80006A50(5);
                fn_80006A50(4);
                fn_80006A50(6);
            }
        }
        break;
    case kStateFadeOut:
        if (moves == 0) {
            if (self->mMovement != NameHash("title_fade_out")) {
                self->mMovement = NameHash("title_fade_out");
                fn_7F2E4C98(self->mLayout, self->mMovement);
            } else {
                self->mState = kStateDone;
            }
        }
        break;
    case kStateAsk:
        self->mState = kStateWait;
        self->mStatus = 1;
        while (!DVDChangeDiskAsync(&self->mCommand, &self->mId, NULL)) {
        }
        break;
    case kStateWait:
        switch (self->mStatus) {
        case 0:
        case 4:
        case 5:
        case 6:
        case 7:
            self->mState = kStateChange;
            break;
        }
        break;
    case kStateChange:
        switch (self->mStatus) {
        case 5:
        case 7:
            self->mAsks = 1;
            break;
        case 6:
            self->mAsks = 1;
            self->mIsWrong = 1;
            break;
        case 4:
            self->mAsks = 1;
            self->mIsEmpty = 1;
            break;
        case 0:
            fn_80006B08();
            fn_80006A70(5);
            fn_80006A70(4);
            fn_80006A70(6);
            DiscOpenAll((DiscName*)gDataFiles);
            StagesFind();
            self->mState = kStateFadeOut;
            break;
        }
        if (self->mIsWrong) {
            s32 height = (gFontMargin + 73) * 16 / 24;
            s32 top = height + 240;

            fn_7F19C9BC(self->mWindow, 256 - self->mWrongWidth, top, 736 - self->mWrongWidth, height + top,
                        0, 0, 720, gFontMargin + 73, kTextColor);
        } else if (self->mAsks) {
            s32 size = gFontMargin + 181;
            s32 top = gFontMargin + 77;

            fn_7F19C9BC(self->mWindow, 256 - self->mAskWidth, 245, 736 - self->mAskWidth, size * 16 / 24 + 245,
                        0, top, 720, top + size, kTextColor);
        }
        break;
    }
}

static void DiskChangeEnd(DiskChange* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
        self->mLayout = -1;
    }
    if (self->mWindow != NULL) {
        ActorEndIfAlive(self->mWindow);
        self->mWindow = NULL;
    }
    fn_80006A70(5);
    fn_80006A70(4);
    fn_80006A70(6);
}

static s32 DiskChangeInit(DiskChange* self) {
    s32 language = GameLanguage - 1;
    char* text;

    self->mLayout = 0;
    self->mMovement = -1;
    self->mLayout = fn_7F2E4AE4(NameHash("changedisk"), 0, 0, 0);
    fn_7F2E4FB0(self->mLayout, 0x2A4634)->mFlags &= ~0x8000;
    self->mState = kStateFadeIn;
    self->mId = *fn_8004DB8C();
    self->mId.mDisk = self->mDisk;
    if (DVDCompareDiskID(&self->mId, DVDGetCurrentDiskID())) {
        self->mState = kStateDone;
    } else {
        DiscCloseAll((DiscName*)gDataFiles);
    }
    if ((self->mWindow = fn_7F19CF4C()) == NULL) {
        return -1;
    }
    fn_7F19C738(self->mWindow);
    text = StageText(kTexts[language], self->mDisk);
    fn_7F19CC40(self->mWindow, 0);
    self->mAskWidth = fn_7F19C814(self->mWindow, 0, gFontMargin + 77, 720, gFontMargin + 181, 0, 0, text);
    self->mAskWidth >>= 1;
    self->mAskWidth = self->mAskWidth * 16 / 24;
    text = StageText(kTexts[language], self->mDisk + 2);
    fn_7F19CC40(self->mWindow, 1);
    self->mWrongWidth = fn_7F19C814(self->mWindow, 0, 0, 720, gFontMargin + 73, 0, 0, text);
    self->mWrongWidth >>= 1;
    self->mWrongWidth = self->mWrongWidth * 16 / 24;
    return 0;
}

/* Options: p the function, d the disk, s: if d is 0, the disk that the game was started from. */
static void DiskChangeOptions(DiskChange* self) {
    s32 isNumber = 1;
    DVDDiskID id = *fn_8004DB8C();

    self->mScript = ScriptNumber('p', 0);
    self->mDisk = ScriptNumber('d', -1);
    if (ScriptFind('s') != NULL) {
        isNumber = 0;
    }
    if (isNumber) {
        self->mDisk--;
    } else if (!isNumber) {
        if (self->mDisk == 0) {
            self->mDisk = id.mDisk;
        } else {
            self->mDisk--;
        }
    }
}

void* NewDiskChange(void) {
    DiskChange* self = ActorNew(10, 0x2000, sizeof(DiskChange), 0xFE);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DiskChangeUpdate, (ActorFunc)DiskChangeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        DiskChangeOptions(self);
        if (DiskChangeInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
