#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Display.h"
#include "Engine/GameState.h"
#include "Engine/Object.h"
#include "Engine/System.h"
#include "Engine/gcn_dgd.h"
#include "Game/Camera.h"
#include "Game/CardMenu.h"
#include "Game/Font.h"
#include "Game/Layout.h"
#include "Game/PadRepeat.h"
#include "Game/PhotoSave.h"
#include "Game/Picture.h"
#include "Game/SoundPlace.h"
#include "Game/TextWindow.h"
#include "Lib/PhotoPack.h"
#include "Runtime/String.h"
#include "Sdk/DVD.h"
#include "Sdk/OS.h"

/* The screen that saves a photo to a memory card: the picture on the television is packed (Lib/PhotoPack.c), the player chooses a card and a file, and
   questions are asked in a box. */

enum { kPhotoWidth = 512, kPhotoHeight = 368, kMostPhotos = 1000 };

/* PhotoSave.mState */
enum {
    kPhotoBegins,
    kPhotoChoosesCard,
    kPhotoShowsCard,
    kPhotoReadsFiles,
    kPhotoShowsFiles,
    kPhotoAsksFile,
    kPhotoChoosesFile,
    kPhotoWarns,
    kPhotoWrites,
    kPhotoUnused,
    kPhotoWritten,
    kPhotoFailed,
    kPhotoCardError,
    kPhotoAsks,
    kPhotoAnswers,
    kPhotoLeaves,
    kPhotoEnds
};

typedef struct PhotoSave {
    Actor mActor;                   /* 0x00000 */
    s32 mChannelFlags[2];           /* 0x00030  gChannels' before */
    u8 x38_[4];
    u32 mState;                     /* 0x0003C  kPhoto... */
    s32 mHasText;                   /* 0x00040  the line at the bottom is shown */
    s32 mIsMoving;                  /* 0x00044  the layout is */
    s32 mLayout;                    /* 0x00048 */
    s32 mQueue[10];                 /* 0x0004C  movements that wait */
    s32 mQueueWrite;                /* 0x00074 */
    s32 mQueueRead;                 /* 0x00078 */
    s32 mIsTwoLines;                /* 0x0007C  that line */
    s32 mMark;                      /* 0x00080  0xBEEF; nothing reads it */
    s32 mTextKind;                  /* 0x00084  1 */
    void* mWindow;                  /* 0x00088  its text */
    PadRepeat mPad;                 /* 0x0008C */
    Photo mPhoto;                   /* 0x0011C */
    CardMenu mMenu;                 /* 0x0411C */
    u8 x4334_[0xC];
    Card mCard;                     /* 0x04340 */
    CardBox mBox;                   /* 0x17A20 */
    u8 x17e60_[0x20];
} PhotoSave;
CHECK_OFFSETOF(PhotoSave, mMenu, 0x411C);
CHECK_OFFSETOF(PhotoSave, mBox, 0x17A20);
CHECK_SIZEOF(PhotoSave, 0x17E80);


#define MOVE(name)      fn_7F31435C(name, self->mQueue, &self->mQueueWrite, &self->mQueueRead)

/* The story's number in the last save. */
#define SAVED_STORY()   (*(s16*)((char*)GameStateSaved() + ((char*)&gState->x15b0_ - (char*)gState)) & 0xFF)

#define BRIGHT(alpha)   ((alpha) << 24 | 0x8C8C8C)
#define DARK(alpha)     ((alpha) << 24 | 0x323232)

static void PhotoDrawBox(PhotoSave* self) {
    s32 height;
    s32 width;

    self->mBox.mCursor->mAt.x = 25.0f;
    self->mBox.mCursor->a = self->mBox.mPicture->a;
    if (self->mBox.mHasCursor == 0) {
        self->mBox.mCursor->mFlags |= kPictureUnseen;
    } else if (self->mBox.mHasCursor != 0) {
        self->mBox.mCursor->mFlags &= ~kPictureUnseen;
    }
    if (self->mBox.mChoice == 0) {
        self->mBox.mCursor->mAt.y = 200.0f;
        self->mBox.mColors[0] = BRIGHT(self->mBox.mPicture->a);
        self->mBox.mColors[1] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[2] = DARK(self->mBox.mPicture->a);
    } else if (self->mBox.mChoice == 1) {
        self->mBox.mCursor->mAt.y = 227.0f;
        self->mBox.mColors[0] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[1] = BRIGHT(self->mBox.mPicture->a);
        self->mBox.mColors[2] = DARK(self->mBox.mPicture->a);
    } else if (self->mBox.mChoice == 2) {
        self->mBox.mCursor->mAt.y = 255.0f;
        self->mBox.mColors[0] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[1] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[2] = BRIGHT(self->mBox.mPicture->a);
    }
    if (self->mBox.mKind == 2 || self->mBox.mKind == 3) {
        height = 265;
    } else {
        height = 300;
    }
    switch (self->mBox.mKind) {
    case 2:
    case 3:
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
    case 4:
    default:
        width = 480;
        break;
    }
    fn_7F314524(self->mBox.mWindows[0], 120, 55, 480, height, 720, 300, 0, 0, BRIGHT(self->mBox.mPicture->a));
    fn_7F314524(self->mBox.mWindows[1], 150, 270, 480, 32, 720, 32, 0, 0, self->mBox.mColors[0]);
    fn_7F314524(self->mBox.mWindows[2], 150, 302, 480, 32, 720, 32, 0, 0, self->mBox.mColors[1]);
    fn_7F314524(self->mBox.mWindows[3], 150, 334, width, 32, 720, 32, 0, 0, self->mBox.mColors[2]);
}

/* What the player answers in the box, by what it asks. */
static void PhotoAnswer(PhotoSave* self) {
    CardLook(&self->mCard);
    switch (self->mBox.mKind) {
    case 4:
    case 20:
        switch (fn_7F315A30(&self->mCard, &self->mBox, &self->mPad, self->mQueue, &self->mQueueWrite, &self->mQueueRead, &self->mMenu)) {
        case 0:
            self->mState = kPhotoReadsFiles;
            break;
        case 1:
        case 3:
            self->mState = kPhotoChoosesCard;
            break;
        case 2:
            break;
        }
        break;
    case 2:
    case 3:
        switch (fn_7F315A30(&self->mCard, &self->mBox, &self->mPad, self->mQueue, &self->mQueueWrite, &self->mQueueRead, &self->mMenu)) {
        case 0:
            self->mState = kPhotoReadsFiles;
            break;
        case 1:
            if (self->mCard.mCount > 0) {
                self->mState = kPhotoShowsFiles;
                self->mCard.mChosen = 0;
            } else {
                self->mState = kPhotoChoosesCard;
            }
            break;
        case 2:
            OSResetSystem(1, OSGetResetCode(), 1);
            break;
        }
        break;
    case 0:
        switch (fn_7F315A30(&self->mCard, &self->mBox, &self->mPad, self->mQueue, &self->mQueueWrite, &self->mQueueRead, &self->mMenu)) {
        case 0:
            self->mState = kPhotoChoosesCard;
            break;
        case 1:
            self->mState = kPhotoLeaves;
            break;
        }
        break;
    case 5:
        switch (fn_7F315A30(&self->mCard, &self->mBox, &self->mPad, self->mQueue, &self->mQueueWrite, &self->mQueueRead, &self->mMenu)) {
        case 0:
            self->mState = kPhotoReadsFiles;
            break;
        case 1:
            self->mState = kPhotoChoosesCard;
            break;
        case 2:
            break;
        case 3:
            self->mState = kPhotoChoosesCard;
            break;
        }
        break;
    case 6:
        switch (fn_7F315A30(&self->mCard, &self->mBox, &self->mPad, self->mQueue, &self->mQueueWrite, &self->mQueueRead, &self->mMenu)) {
        case 2:
            self->mState = kPhotoChoosesCard;
            break;
        }
        break;
    case 7:
        fn_7F315A30(&self->mCard, &self->mBox, &self->mPad, self->mQueue, &self->mQueueWrite, &self->mQueueRead, &self->mMenu);
        break;
    case 8:
    case 9:
        if (self->mPad.mPressed & 0x80) {
            SoundPlay(0x20, 0x3F, 0xF9);
            MOVE(0x43AC4F);
            self->mState = kPhotoChoosesCard;
        }
        break;
    case 17:
    case 18:
        if (self->mPad.mPressed & 0x80) {
            SoundPlay(0x20, 0x3F, 0xF9);
            MOVE(0x43AC4F);
            self->mState = kPhotoBegins;
        }
        break;
    }
}

/* Makes the file of what is on the television. */
static void PhotoTake(PhotoSave* self) {
    u8* pixels = fn_8004C964(kPhotoHeight);
    Camera* camera = ViewCamera(0);

    self->mPhoto.mHead.mEye = camera->mEye;
    self->mPhoto.mHead.mAngles = camera->mAngles;
    self->mPhoto.mHead.mStory = gState->x15b0_;
    self->mPhoto.mHead.r = 0x80;
    self->mPhoto.mHead.g = 0x80;
    self->mPhoto.mHead.b = 0x80;
    self->mPhoto.mHead.x1d_ = 0;
    self->mMark = 0xBEEF;
    ObjectsDropAll();
    PhotoPack(pixels, kPhotoWidth, kPhotoHeight, self->mPhoto.mPicture, kPhotoSize);
    self->mPhoto.mHead.mSum = fn_7F314128(self->mPhoto.mPicture, kPhotoSize - 1);
}

/* The stage is drawn again. */
static void PhotoShowStage(PhotoSave* self) {
    s32 i;

    for (i = 0; i < 2; i++) {
        gChannels[i].mFlags = self->mChannelFlags[i];
    }
    lbl_7F4934CC = 1;
    SoundCommandNow(0x1FFFF02);
}

/* A name with the first number that no photo on the card has. */
static void PhotoNewName(Card* card, char* name) {
    u8 used[kMostPhotos];
    s32 story;
    s32 i;
    s32 count;
    DVDDiskID* disk = fn_8004DB8C();

    CardForgetFiles(card);
    switch (CardFindFiles(card, "p", disk->mGame, disk->mCompany)) {
    case 0:
        memset(used, 0, kMostPhotos);
        count = card->mCount;
        for (i = 0; i < count; i++) {
            u32 number = fn_80014B84(&card->mFiles[i].mName[9]);

            if (lbl_8027DFB8 != 0x22 && number < kMostPhotos) {
                used[number] = 1;
            }
        }
        break;
    default:
        return;
    }
    story = SAVED_STORY();
    for (i = 0; i < kMostPhotos; i++) {
        if (used[i] == 0) {
            sprintf(name, "p%02dPHOTO %0.3i", story, i);
            return;
        }
    }
}

/* Writes it: 1: done, -1: an error. */
static s32 PhotoWrite(CardMenu* menu, void* data) {
    char name[32];
    Card* card;
    s32 story;

    memset(name, 0, sizeof(name));
    card = menu->mCard;
    story = SAVED_STORY();
    card->mData = data;
    if (card->mChosen == card->mCount) {
        PhotoNewName(card, name);
    } else {
        sprintf(name, "p%02d%9s", story, &card->mFiles[card->mChosen].mName[3]);
    }
    strcpy(card->mSaveName, name);
    switch (CardWrite(card, kCardPhoto)) {
    case 0:
        return 1;
    default:
        return -1;
    }
}

static void PhotoRun(PhotoSave* self) {
    char* text;
    DVDDiskID* disk;

    switch (self->mState) {
    case kPhotoBegins:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mCard.mSlot = -1;
        self->mState = kPhotoChoosesCard;
        self->mMenu.x53_ = 0;
        break;
    case kPhotoChoosesCard:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F317894(&self->mMenu)) {
        case -1:
            break;
        case 0:
            fn_7F317840(&self->mMenu);
            self->mState = kPhotoShowsCard;
            break;
        case -2:
            self->mState = kPhotoCardError;
            break;
        case -3:
            self->mState = kPhotoChoosesCard;
            break;
        }
        break;
    case kPhotoShowsCard:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F3179F0(&self->mMenu)) {
        case 0:
            break;
        case 1:
            self->mState = kPhotoReadsFiles;
            break;
        case -1:
            self->mState = kPhotoLeaves;
            break;
        case -2:
            self->mState = kPhotoCardError;
            break;
        }
        break;
    case kPhotoReadsFiles:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F316FB0(&self->mMenu)) {
        case 0:
            break;
        case 1:
            if (self->mCard.mChosen >= self->mMenu.mRows) {
                self->mMenu.mFirst = self->mMenu.mRows * (self->mCard.mChosen / self->mMenu.mRows);
            }
            MOVE(lbl_7F468C60[self->mCard.mSlot]);
            if (self->mCard.mCount > 0) {
                MOVE(lbl_7F468BE0[self->mCard.mChosen - self->mMenu.mFirst]);
            } else {
                MOVE(lbl_7F468BE0[0]);
            }
            if (self->mMenu.mIsNoFiles != 0 && self->mCard.mCount == 0) {
                MOVE(0xBF671);
                self->mMenu.mIsNoFiles = 0;
            } else if (self->mMenu.mIsNoFiles == 0 && self->mCard.mCount >= 0) {
                MOVE(0x2995F9);
                self->mMenu.mIsNoFiles = 1;
            }
            self->mState = kPhotoAsksFile;
            break;
        case -1:
            self->mState = kPhotoCardError;
            break;
        case -2:
            self->mState = kPhotoReadsFiles;
            break;
        }
        break;
    case kPhotoShowsFiles:
        self->mBox.mIsShown = 0;
        MOVE(lbl_7F468C60[self->mCard.mSlot]);
        MOVE(lbl_7F468BE0[self->mCard.mChosen - self->mMenu.mFirst]);
        self->mState = kPhotoAsksFile;
        break;
    case kPhotoAsksFile:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mIsTwoLines = 0;
        switch (fn_7F3169AC(&self->mMenu)) {
        case 1:
            if (self->mCard.mChosen < self->mCard.mCount) {
                text = fn_7F314EB4(self->mTextKind, lbl_7F468CC4[GameLanguage - 1], 0x20);
                self->mIsTwoLines = fn_7F317C5C(1);
            } else {
                text = fn_7F314EB4(self->mTextKind, lbl_7F468CC4[GameLanguage - 1], 0x13);
                self->mIsTwoLines = fn_7F317C5C(2);
            }
            fn_7F3143B8(self->mWindow, text, 0, 0, 720, gFontMargin + 38);
            self->mState = kPhotoChoosesFile;
            break;
        case -2:
            self->mState = kPhotoChoosesCard;
            break;
        }
        break;
    case kPhotoChoosesFile:
        self->mHasText = 1;
        self->mBox.mIsShown = 0;
        switch (fn_7F31676C(&self->mMenu)) {
        case 1:
            self->mState = kPhotoWarns;
            break;
        case -2:
            self->mHasText = 0;
            self->mState = kPhotoAsksFile;
            break;
        }
        break;
    case kPhotoWarns:
        self->mHasText = 0;
        self->mBox.mIsShown = 1;
        self->mBox.mKind = 10;
        fn_7F314F54(&self->mBox, self->mCard.mSlot);
        self->mState = kPhotoWrites;
        MOVE(0x265FB5);
        break;
    case kPhotoWrites:
        self->mHasText = 0;
        self->mBox.mIsShown = 1;
        switch (PhotoWrite(&self->mMenu, &self->mPhoto)) {
        case 0:
            break;
        case 1:
            disk = fn_8004DB8C();
            fn_7F316F60(&self->mCard, self->mMenu.mPrefix, disk->mGame, disk->mCompany);
            self->mMenu.x53_ = 1;
            text = fn_7F314EB4(self->mTextKind, lbl_7F468CC4[GameLanguage - 1], 0x16);
            fn_7F3143B8(self->mWindow, text, 0, 0, 720, gFontMargin + 38);
            self->mState = kPhotoWritten;
            MOVE(0x9EC033);
            break;
        case -1:
        case -2:
            switch (self->mCard.mResults[self->mCard.mSlot]) {
            case 1:
            case 0:
            case -1:
            case -2:
            case -3:
            case -4:
            case -5:
            case -6:
            case -7:
            case -8:
            case -9:
            case -10:
            case -11:
            case -12:
            case -13:
            case -14:
            case -128:
                self->mState = kPhotoFailed;
                MOVE(lbl_7F468BD8[self->mCard.mSlot]);
                fn_7F3175D0(&self->mMenu);
                MOVE(0x9EC033);
                break;
            }
            break;
        }
        break;
    case kPhotoWritten:
        self->mHasText = 1;
        switch (fn_7F314D8C(&self->mMenu)) {
        case 0:
            break;
        default:
            self->mHasText = 0;
            MOVE(lbl_7F468BD8[self->mCard.mSlot]);
            self->mState = kPhotoLeaves;
            break;
        }
        break;
    case kPhotoFailed:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mState = kPhotoAsks;
        self->mBox.mKind = 18;
        break;
    case kPhotoCardError:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mState = kPhotoAsks;
        fn_7F315530(&self->mCard, &self->mBox.mKind);
        if (self->mBox.mKind == 2) {
            self->mBox.mKind = 3;
        }
        break;
    case kPhotoAsks:
        self->mHasText = 0;
        self->mBox.mIsShown = 1;
        self->mBox.mChoice = 0;
        self->mState = kPhotoAnswers;
        fn_7F31733C(&self->mMenu, 1);
        fn_7F3177EC(&self->mMenu);
        MOVE(0x49CACD);
        fn_7F314F54(&self->mBox, self->mCard.mSlot);
        break;
    case kPhotoAnswers:
        self->mHasText = 0;
        self->mBox.mIsShown = 1;
        PhotoAnswer(self);
        break;
    case kPhotoLeaves:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mState = kPhotoEnds;
        fn_7F3175D0(&self->mMenu);
        fn_7F317238(&self->mMenu);
        MOVE(0xDFFC32);
        break;
    case kPhotoEnds:
        self->mHasText = 0;
        gChannels[kChannelMain].mFlags = kChannelOn;
        ActorEnd(self);
        break;
    }
}

static void PhotoUpdate(PhotoSave* self) {
    CardProbe(0);
    CardProbe(1);
    if (fn_7F2E50A0(self->mLayout) == 0) {
        self->mIsMoving = 0;
        if (self->mQueueWrite != self->mQueueRead) {
            fn_7F2E4C98(self->mLayout, fn_7F31438C(self->mQueue, &self->mQueueRead));
            self->mIsMoving = 1;
        }
    } else {
        self->mIsMoving = 1;
    }
    fn_7F306FA4(&self->mPad, 30, 20, self->mIsMoving);
    if (self->mIsMoving == 0) {
        PhotoRun(self);
    }
    if (self->mBox.mIsShown != 0) {
        PhotoDrawBox(self);
    } else {
        self->mBox.mCursor->mFlags |= kPictureUnseen;
    }
    if (self->mHasText != 0) {
        if (self->mIsTwoLines != 0) {
            fn_7F314524(self->mWindow, 131, 350, 480, 52, 720, 80, 0, 0, 0x80909090);
        } else {
            s32 height = gFontMargin + 38;

            fn_7F314524(self->mWindow, 131, 360, 480, height * 16 / 24, 720, height, 0, 0, 0x80909090);
        }
    }
}

static void PhotoEnd(PhotoSave* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
    CardEnd();
    PauseClear(1);
    fn_7F319298(&self->mBox);
}

/* The names in the list are written when a movement of it ends. */
static void PhotoLayoutEvent(void* data, s32 event) {
    PhotoSave* self = data;

    switch (event) {
    case 0x5A7E60:
    case 0x5A7E61:
    case 0xBB0F14:
    case 0xBB0F15:
        fn_7F314578(&self->mMenu);
        break;
    default:
        switch (self->mState) {
        case kPhotoAsksFile:
        case kPhotoChoosesFile:
        case kPhotoWrites:
        case kPhotoWritten:
            fn_7F314578(&self->mMenu);
            break;
        case kPhotoBegins:
        case kPhotoChoosesCard:
        case kPhotoShowsCard:
        case kPhotoReadsFiles:
        case kPhotoShowsFiles:
        case kPhotoWarns:
        case kPhotoUnused:
        case kPhotoFailed:
        case kPhotoCardError:
        case kPhotoAsks:
        case kPhotoAnswers:
        case kPhotoLeaves:
        case kPhotoEnds:
            break;
        }
        break;
    }
}

static s32 PhotoInit(PhotoSave* self) {
    self->mTextKind = 1;
    self->mIsTwoLines = 0;
    lbl_7F4934CC = 1;
    PauseSet(1);
    self->mLayout = fn_7F2E4AE4(0x9E6FD4, 4, 0, 0x2000);
    CardBegin(&self->mCard);
    if ((self->mWindow = fn_7F19D118()) == NULL) {
        return -1;
    }
    ActorLink(self, self->mWindow);
    fn_7F318E44(&self->mMenu, &self->mCard, &self->mPad, 'p');
    self->mMenu.x54_ = 1;
    fn_7F318E70(&self->mMenu, self->mLayout, self->mQueue, &self->mQueueWrite, &self->mQueueRead, &lbl_7F4685A0, 1, 10, 10);
    fn_7F318EE8(&self->mMenu, fn_7F314578, 0);
    fn_7F31922C(&self->mMenu, self->mTextKind, self->mBox.mKind);
    fn_7F2E57F8(self->mLayout);
    fn_7F2E4B6C(self->mLayout, self, PhotoLayoutEvent);
    MOVE(0xA11D9B);
    if (fn_7F319320(&self->mBox, &self->mTextKind) < 0) {
        return -1;
    }
    fn_7F319418(self->mLayout, &self->mBox, 0xA40277);
    gChannels[kChannelMain].mFlags = 0;
    return 0;
}

void* fn_7F279D40(s32 r3, s32 r4, s32 r5, s32 r6) {
    s32 i;
    PhotoSave* self = ActorNew(1, 0x4000, sizeof(PhotoSave), 0xFF);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PhotoUpdate, (ActorFunc)PhotoEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        for (i = 0; i < 2; i++) {
            self->mChannelFlags[i] = gChannels[i].mFlags;
            gChannels[i].mFlags = 0;
        }
        PhotoTake(self);
        SoundCommandNow(0x1FFFF01);
        PhotoShowStage(self);
        if (PhotoInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
