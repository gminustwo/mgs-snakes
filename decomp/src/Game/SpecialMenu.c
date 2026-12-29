#include "Engine/Actor.h"
#include "Engine/Display.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/CardMenu.h"
#include "Game/Effects.h"
#include "Game/Font.h"
#include "Game/GameOver.h"
#include "Game/Layout.h"
#include "Game/MenuFont.h"
#include "Game/MerylAlly.h"
#include "Game/OptionMenu.h"
#include "Game/PadRepeat.h"
#include "Game/PhotoSave.h"
#include "Game/Picture.h"
#include "Game/PlayCode.h"
#include "Game/SoundPlace.h"
#include "Game/SpecialMenu.h"
#include "Game/StageTexts.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/TextWindow.h"
#include "Game/TitleScreen.h"
#include "Lib/WaveCoder.h"
#include "Runtime/String.h"
#include "Sdk/DVD.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"
#include "Sdk/VI.h"

/* The title's menu of extras, with a page for each: the dog tags that the saves on a memory card have, the album of the photos on it, the times
   of a fight against ten bosses with a code of them, a question with two answers, and a choice of up to four things. What the last two are for
   isn't known; the names of the pages are guesses from what they show. */

/* SpecialMenu.mPage */
enum { kPageMain, kPageTags, kPageAlbum, kPageTimes, kPageAsk, kPagePick, kPageLeaves };

/* SpecialMenu.mLayouts: which one shows a page */
enum { kLayoutMain, kLayoutTimes, kLayoutTags, kLayouts };

enum { kBosses = 10, kTagLists = 5, kTagRows = 12, kTagPictures = 5, kPlaces = 75, kPhotos = 10, kCodeLetters = 42, kTitleSize = 32,
       kPixelsSize = 0xE0000, kMostFrames = 0x1FFFF };

/* A place that a photo is recognized by. */
typedef struct PhotoPlace {
    TextureImage mImage;            /* 0x00  shown beside the photo */
    s32 mRadius;                    /* 0x34 */
    Vec mPlace;                     /* 0x38 */
    Angles mAngles;                 /* 0x44  where the camera has to look */
    s16 mStory;                     /* 0x4C */
} PhotoPlace;
CHECK_SIZEOF(PhotoPlace, 0x50);

/* Album.mState */
enum {
    kAlbumBegins,
    kAlbumChoosesCard,
    kAlbumShowsCard,
    kAlbumReadsFiles,
    kAlbumChoosesFile,
    kAlbumLoads,
    kAlbumOpens,
    kAlbumNoFiles,
    kAlbumPhoto,                    /* one photo, and what can be done with it */
    kAlbumTitle,                    /* its title is changed, */
    kAlbumColor,                    /* its color, */
    kAlbumForgets,                  /* or its place forgotten: the question, */
    kAlbumForgetsAsks,
    kAlbumForgotten,
    kAlbumSavesAsks,                /* is it to be saved? */
    kAlbumSaves,
    kAlbumWrites,
    kAlbumWritten,
    kAlbumFailed,
    kAlbumNameTaken,
    kAlbumCardError,
    kAlbumAsks,
    kAlbumAnswers,
    kAlbumLeaves,
    kAlbumEnds
};

typedef struct Album {
    PhotoPlace mPlaces[kPlaces];    /* 0x00000 */
    s32 mPlaceCount;                /* 0x01770 */
    u32 mState;                     /* 0x01774  kAlbum... */
    s32 x1778_[3];                  /* 0x01778  only set to 0 */
    s32 mChoice;                    /* 0x01784 */
    s32 mPlace;                     /* 0x01788  the photo's; 0: none */
    s32 mShown;                     /* 0x0178C  which of mPhotos */
    s32 mPlaceBefore;               /* 0x01790 */
    u8 mIsBroken[kPhotos];          /* 0x01794  its sum is wrong */
    u8 x179e_[2];
    Photo mPhotos[kPhotos];         /* 0x017A0  those of the page that is shown */
    PhotoHead mHead;                /* 0x297A0  the chosen one's, as it is being changed */
    char mTitle[kTitleSize];        /* 0x297C4 */
    char mStory[4];                 /* 0x297E4  the two digits from the file's name */
    /* pictures */
    Picture* mTitleLine;            /* 0x297E8 */
    Picture* mTitleShade;           /* 0x297EC */
    Picture* x297f0_;               /* 0x297F0 */
    Picture* mTitleBox;             /* 0x297F4 */
    Picture* mPlaceFrame;           /* 0x297F8  hidden when the place isn't known, as the next (guesses) */
    Picture* mPlacePicture;         /* 0x297FC */
    Picture* mRed;                  /* 0x29800  numbers */
    Picture* mGreen;                /* 0x29804 */
    Picture* mBlue;                 /* 0x29808 */
    Picture* mFileParts[4];         /* 0x2980C  hidden when there are no files */
    TextureImage mBrokenImage;      /* 0x2981C  in place of a broken photo */
} Album;
CHECK_OFFSETOF(Album, mPlaceCount, 0x1770);
CHECK_OFFSETOF(Album, mPhotos, 0x17A0);
CHECK_OFFSETOF(Album, mTitleLine, 0x297E8);
CHECK_SIZEOF(Album, 0x29850);

typedef struct DogTag {
    s32 x0_;
    struct DogTag* mNext;           /* 0x04 */
    char* mName;                    /* 0x08 */
    char* xc_;                      /* 0x0C */
    s32 x10_;                       /* 0x10 */
    s32 mMonth, mDay;               /* 0x14  the birthday */
    s32 mBloodType;                 /* 0x1C  kBloodTypes' */
    s32 mNumber;                    /* 0x20  in its list */
    s32 mIsFound;                   /* 0x24 */
    s32 mId;                        /* 0x28 */
    u8 mColor[4];                   /* 0x2C  only set */
} DogTag;
CHECK_SIZEOF(DogTag, 0x30);

/* DogTags.mState */
enum {
    kTagsBegins,
    kTagsChoosesCard,
    kTagsShowsCard,
    kTagsReadsFiles,
    kTagsAsksFile,
    kTagsChoosesFile,
    kTagsWarns,
    kTagsWaits,
    kTagsLoads,
    kTagsUnused,
    kTagsNoFiles,
    kTagsLoaded,
    kTagsList,
    kTagsLeaves,
    kTagsEnds,
    kTagsFailed,
    kTagsCardError,
    kTagsAsks,
    kTagsAnswers
};

typedef struct DogTags {
    u32 mState;                     /* 0x00  kTags... */
    s32 x04_;                       /* 0x04  only set to 0 */
    s32 mHasHardest;                /* 0x08  the last list can be seen */
    s32 mList;                      /* 0x0C  one for each level of difficulty (a guess) */
    s32 mFirst;                     /* 0x10  the first that is shown, */
    s32 mChosen;                    /* 0x14  and the one that is marked */
    DogTag* mLists[kTagLists];      /* 0x18 */
    s32 mFound[kTagLists];          /* 0x2C */
    s32 mCounts[kTagLists];         /* 0x40 */
    s32 mPercents[kTagLists];       /* 0x54 */
    Picture* mPercent;              /* 0x68 */
    Picture* mRows[kTagRows][kTagPictures];     /* 0x6C  what the others hang on; number, name, birthday, blood type */
} DogTags;
CHECK_SIZEOF(DogTags, 0x15C);

/* BossTimes.mState */
enum { kTimesShown, kTimesAsks, kTimesBegins, kTimesLeaves, kTimesResult, kTimesEnds };

typedef struct BossTimes {
    s32 mState;                     /* 0x00  kTimes... */
    s32 mLevel;                     /* 0x04  0 to 2 */
    s32 mIsNo;                      /* 0x08  the answer that is marked */
    s32 mHasCode;                   /* 0x0C  all bosses are beaten */
    s32 mBeaten;                    /* 0x10  how many of them, when there is no code */
    char mCode[44];                 /* 0x14 */
} BossTimes;
CHECK_SIZEOF(BossTimes, 0x40);

/* The states of the last two pages */
enum { kSmallChooses, kSmallChosen, kSmallLeaves };

typedef struct AskPage {
    s32 mState;                     /* 0x0  kSmall... */
    s32 mChoice;                    /* 0x4 */
    s32 x8_;                        /* 0x8  only set to 0 */
} AskPage;

typedef struct PickPage {
    s32 mState;                     /* 0x0  kSmall... */
    s32 mChoice;                    /* 0x4  0 to 3; which are there: CardSecrets */
} PickPage;

typedef struct SpecialMenu {
    Actor mActor;                   /* 0x00000 */
    s32 mName;                      /* 0x00030 */
    u8 mHasNoFiles;                 /* 0x00034  the album shows no file's pictures */
    s32 mScript;                    /* 0x00038  the script's function that is told what was chosen; 0, 1: none */
    s32 mTextKind;                  /* 0x0003C  CardMenu's: 0: saves, 3: photos */
    s32 mIsMoving;                  /* 0x00040  mLayout is */
    s32 mLayout;                    /* 0x00044  the one that is shown */
    s32 mQueue[10];                 /* 0x00048  movements that wait */
    s32 mQueueWrite;                /* 0x00070 */
    s32 mQueueRead;                 /* 0x00074 */
    s32 mLayouts[kLayouts];         /* 0x00078 */
    s32 mWait;                      /* 0x00084  frames */
    u8 x88_[4];
    u8 mIsCardGone;                 /* 0x0008C */
    Picture* x90_[kLayouts];        /* 0x00090  two pictures of each layout that show the second row of their texture when */
    Picture* x9c_[kLayouts];        /* 0x0009C  the game was won (a guess) */
    s32 mPage;                      /* 0x000A8  kPage... */
    Album mAlbum;                   /* 0x000AC */
    DogTags mTags;                  /* 0x298FC */
    BossTimes mTimes;               /* 0x29A58 */
    AskPage mAsk;                   /* 0x29A98 */
    PickPage mPick;                 /* 0x29AA4 */
    PadRepeat mPad;                 /* 0x29AAC */
    CardMenu mTagsMenu;             /* 0x29B3C */
    CardMenu mAlbumMenu;            /* 0x29D54 */
    u8 x29f6c_[0x14];
    Card mCard;                     /* 0x29F80 */
    s32 mHasHelp;                   /* 0x3D660  the lower line is shown */
    u8 mHasText;                    /* 0x3D664  and the upper one */
    void* mWindow;                  /* 0x3D668  the text of both */
    s32 mChoice;                    /* 0x3D66C  of the main page */
    s32 mLeaveWait;                 /* 0x3D670 */
    u8 x3d674_[0x34];
    void* mPixels;                  /* 0x3D6A8  the photo unpacked */
    u8 x3d6ac_[4];
    s32 x3d6b0_;                    /* 0x3D6B0  only set to 0 */
    s32 mRegion;                    /* 0x3D6B4  of the game, for the code */
    CardBox mBox;                   /* 0x3D6B8 */
    u8 x3daf8_[4];
    void* mPortWindow;              /* 0x3DAFC  the text about the other controller */
    s32 mPortX;                     /* 0x3DB00 */
    u8 x3db04_;                     /* 0x3DB04  only set to 0 */
    u8 x3db05_[0x1B];
} SpecialMenu;
CHECK_OFFSETOF(SpecialMenu, mAlbum, 0xAC);
CHECK_OFFSETOF(SpecialMenu, mTags, 0x298FC);
CHECK_OFFSETOF(SpecialMenu, mPad, 0x29AAC);
CHECK_OFFSETOF(SpecialMenu, mAlbumMenu, 0x29D54);
CHECK_OFFSETOF(SpecialMenu, mCard, 0x29F80);
CHECK_OFFSETOF(SpecialMenu, mWindow, 0x3D668);
CHECK_OFFSETOF(SpecialMenu, mBox, 0x3D6B8);
CHECK_OFFSETOF(SpecialMenu, mPortWindow, 0x3DAFC);
CHECK_SIZEOF(SpecialMenu, 0x3DB20);


/* Frames for each boss, 0: not beaten, and what its bit in the code says: from the script. */
static u32 sTimes[kBosses];
static s32 sFlags[kBosses];

#define MOVE(name)      fn_7F31435C(name, self->mQueue, &self->mQueueWrite, &self->mQueueRead)
#define BRIGHT(alpha)   ((alpha) << 24 | 0x8C8C8C)
#define DARK(alpha)     ((alpha) << 24 | 0x323232)

#define TEXT(number) \
    text = fn_7F314F14(self->mTextKind, number); \
    fn_7F3143B8(self->mWindow, text, 0, 0, 720, gFontMargin + 38)

#define SOUND_YES()     SoundPlay(0x20, 0x3F, 0xF9)
#define SOUND_NO()      SoundPlay(0x20, 0x3F, 0xF7)
#define SOUND_MOVE()    SoundPlay(0x20, 0x3F, 0xF8)
#define SOUND_WRONG()   SoundPlay(0x20, 0x3F, 0x23)

/* Movements of the layouts, by where the cursor is. */
static const s32 kTagUp[kTagRows] = {0x4767BC, 0x4867BD, 0x4967BE, 0x4A67BF, 0x4B67C0, 0x4C67C1, 0x4D67C2, 0x4E67C3, 0x4F67DA, 0x6667DB,
                                     0x6767DC, 0x6867BB};
static const s32 kTagDown[kTagRows] = {0x4867BB, 0x4967BC, 0x4A67BD, 0x4B67BE, 0x4C67BF, 0x4D67C0, 0x4E67C1, 0x4F67C2, 0x6667C3, 0x6767DA,
                                       0x6867DB, 0x4767DC};
static const s32 kLevelShown[3] = {0xB8F31D, 0xABD382, 0xBA72E8};

s32 fn_7F30B6A4(void) {
    if (GameLanguage <= 5) {
        return GameLanguage - 1;
    }
    return 5;
}

static void SpecialDrawBox(SpecialMenu* self) {
    s32 width;

    self->mBox.mCursor->mAt.x = 25.0f;
    self->mBox.mCursor->a = self->mBox.mPicture->a;
    if (self->mBox.mHasCursor == 0) {
        self->mBox.mCursor->mFlags |= kPictureUnseen;
    } else if (self->mBox.mHasCursor != 0) {
        self->mBox.mCursor->mFlags &= ~kPictureUnseen;
    }
    if (self->mBox.mChoice == 0) {
        self->mBox.mCursor->mAt.y = 183.0f;
        self->mBox.mColors[0] = BRIGHT(self->mBox.mPicture->a);
        self->mBox.mColors[1] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[2] = DARK(self->mBox.mPicture->a);
    } else if (self->mBox.mChoice == 1) {
        self->mBox.mCursor->mAt.y = 211.0f;
        self->mBox.mColors[0] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[1] = BRIGHT(self->mBox.mPicture->a);
        self->mBox.mColors[2] = DARK(self->mBox.mPicture->a);
    } else if (self->mBox.mChoice == 2) {
        self->mBox.mCursor->mAt.y = 239.0f;
        self->mBox.mColors[0] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[1] = DARK(self->mBox.mPicture->a);
        self->mBox.mColors[2] = BRIGHT(self->mBox.mPicture->a);
    }
    switch (self->mBox.mKind) {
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
    fn_7F314524(self->mBox.mWindows[0], 120, 55, 480, 300, 720, 300, 0, 0, BRIGHT(self->mBox.mPicture->a));
    fn_7F314524(self->mBox.mWindows[1], 150, 250, 480, 32, 720, 32, 0, 0, self->mBox.mColors[0]);
    fn_7F314524(self->mBox.mWindows[2], 150, 282, 480, 32, 720, 32, 0, 0, self->mBox.mColors[1]);
    fn_7F314524(self->mBox.mWindows[3], 150, 314, width, 32, 720, 32, 0, 0, self->mBox.mColors[2]);
}

#define BOX_FRAME() \
    fn_7F315A30(&self->mCard, &self->mBox, &self->mPad, self->mQueue, &self->mQueueWrite, &self->mQueueRead, menu)

/* The same state of the two pages has not always the same number. */
#define GO_ON(tags, album) \
    switch (self->mPage) { \
    case kPageTags: \
        *state = tags; \
        break; \
    case kPageAlbum: \
        *state = album; \
        break; \
    }

/* What the player answers in the box, by what it asks. */
static void SpecialAnswer(SpecialMenu* self) {
    u32* state;
    CardMenu* menu;

    switch (self->mPage) {
    case kPageTags:
        state = &self->mTags.mState;
        menu = &self->mTagsMenu;
        break;
    case kPageAlbum:
        state = &self->mAlbum.mState;
        menu = &self->mAlbumMenu;
        break;
    }
    CardLook(&self->mCard);
    switch (self->mBox.mKind) {
    case 4:
    case 20:
        switch (BOX_FRAME()) {
        case 0:
            GO_ON(kTagsReadsFiles, kAlbumReadsFiles);
            break;
        case 1:
        case 3:
            GO_ON(kTagsChoosesCard, kAlbumChoosesCard);
            break;
        case 2:
            break;
        }
        break;
    case 0:
        switch (BOX_FRAME()) {
        case 0:
            GO_ON(kTagsChoosesCard, kAlbumChoosesCard);
            break;
        case 1:
            GO_ON(kTagsLeaves, kAlbumLeaves);
            break;
        }
        break;
    case 5:
        switch (BOX_FRAME()) {
        case 0:
            GO_ON(kTagsReadsFiles, kAlbumReadsFiles);
            break;
        case 1:
        case 3:
            GO_ON(kTagsChoosesCard, kAlbumChoosesCard);
            break;
        case 2:
            break;
        }
        break;
    case 6:
        switch (BOX_FRAME()) {
        case 2:
            GO_ON(kTagsChoosesCard, kAlbumChoosesCard);
            break;
        }
        break;
    case 7:
        BOX_FRAME();
        break;
    case 8:
    case 9:
        if (self->mPad.mPressed & kPadSquare) {
            SOUND_YES();
            GO_ON(kTagsReadsFiles, kAlbumReadsFiles);
            MOVE(0x43AC4F);
        }
        break;
    case 12:
        switch (self->mPage) {
        case kPageTags:
            switch (BOX_FRAME()) {
            case 0:
                *state = kTagsWarns;
                break;
            case 1:
                *state = kTagsAsksFile;
                break;
            case 3:
                *state = kTagsChoosesCard;
                break;
            case 2:
                break;
            }
            break;
        case kPageAlbum:
            if (self->mCard.mIsThere[self->mCard.mSlot] != 1) {
                *state = kAlbumChoosesCard;
                MOVE(lbl_7F468BD8[self->mCard.mSlot]);
                MOVE(0x43AC4F);
            } else {
                switch (fn_7F315620(&self->mBox, &self->mPad)) {
                case 0:
                    MOVE(0x43AC4F);
                    *state = kAlbumLoads;
                    break;
                case 1:
                    MOVE(0x43AC4F);
                    fn_7F317840(menu);
                    *state = kAlbumChoosesFile;
                    break;
                case 2:
                    self->mBox.mChoice = 0;
                    self->mBox.mKind = 13;
                    fn_7F314F54(&self->mBox, self->mCard.mSlot);
                    break;
                }
            }
            break;
        }
        break;
    case 13:
        switch (self->mPage) {
        case kPageTags:
            switch (BOX_FRAME()) {
            case 2:
                *state = kTagsChoosesCard;
                break;
            }
            break;
        case kPageAlbum:
            if (self->mCard.mIsThere[self->mCard.mSlot] != 1) {
                *state = kAlbumChoosesCard;
                MOVE(lbl_7F468BD8[self->mCard.mSlot]);
                MOVE(0x43AC4F);
            } else {
                switch (fn_7F315620(&self->mBox, &self->mPad)) {
                case 0:
                    self->mBox.mChoice = 0;
                    self->mBox.mKind = 12;
                    fn_7F314F54(&self->mBox, self->mCard.mSlot);
                    break;
                case 1:
                    self->mBox.mChoice = -1;
                    self->mBox.mWait = 5;
                    self->mBox.mKind = 14;
                    fn_7F314F54(&self->mBox, self->mCard.mSlot);
                    break;
                }
            }
            break;
        }
        break;
    case 14:
        BOX_FRAME();
        break;
    case 15:
    case 16:
        switch (self->mPage) {
        case kPageTags:
            switch (BOX_FRAME()) {
            case 0:
                *state = kTagsReadsFiles;
                break;
            }
            break;
        case kPageAlbum:
            if (self->mPad.mPressed & kPadSquare) {
                *state = kAlbumReadsFiles;
                MOVE(lbl_7F468BD8[self->mCard.mSlot]);
                MOVE(0x43AC4F);
            }
            break;
        }
        break;
    case 17:
    case 18:
    case 19:
    case 22:
        if (self->mPad.mPressed & kPadSquare) {
            SOUND_YES();
            MOVE(0x43AC4F);
            GO_ON(kTagsBegins, kAlbumBegins);
        }
        break;
    }
}

/* The script is told what was chosen. */
static void SpecialTell(SpecialMenu* self, s32 what, s32 value) {
    ScriptArgs args;
    s32 values[2];

    if (self->mScript == 0) {
        return;
    }
    if (self->mScript == 1) {
        return;
    }
    args.mCount = 2;
    args.mValues = values;
    values[0] = what;
    values[1] = value;
    ScriptCall(self->mScript, &args);
}

/* All three are -1 for no time at all. */
static void FramesToTime(u32 frames, s32* minutes, s32* seconds, s32* hundredths) {
    u32 all = 100.0f * frames / 60.0f;
    s32 rest = all <= 0x927BF ? all : 0x927BF;
    s32 m, s, h;

    m = rest / 60 / 100;
    rest -= m * 6000;
    s = rest / 100;
    h = rest - s * 100;
    if (m < 0) {
        m = 0;
    }
    if (s < 0) {
        s = 0;
    }
    if (h < 0) {
        h = 0;
    }
    if (all == 0) {
        m = -1;
        s = -1;
        h = -1;
    }
    *minutes = m;
    *seconds = s;
    *hundredths = h;
}

static const s32 kMainLeaves[5] = {0xCB7E35, 0x155927, 0xB9C744, 0xAD578B, 0xBA9E80};
static const s32 kMainUp[5] = {0x29C85F, 0x37921A, 0xE566D7, 0x3BBB2B, 0x51B130};
static const s32 kMainDown[5] = {0x273327, 0x728D96, 0x50D9F4, 0x3F181B, 0x53B048};

/* The main page; 1: the player leaves. */
static s32 MainRun(SpecialMenu* self) {
    switch (self->mPad.mPressed) {
    case kPadCircle:
        MOVE(kMainLeaves[self->mChoice]);
        self->mLeaveWait = 4;
        TitleSend(kTitleFadeIn);
        SOUND_NO();
        return 1;
    case kPadSquare:
        switch (self->mChoice) {
        case 0:
            self->mLayout = self->mLayouts[kLayoutTags];
            MOVE(0xB2A7B8);
            self->mPage = kPageTags;
            self->mTextKind = 0;
            fn_7F319418(self->mLayout, &self->mBox, 0xA40277);
            fn_7F31922C(&self->mTagsMenu, self->mTextKind, self->mBox.mKind);
            self->mTags.mState = kTagsBegins;
            SOUND_YES();
            break;
        case 1:
            MOVE(0x8B6873);
            self->mPage = kPageAlbum;
            self->mTextKind = 3;
            fn_7F319418(self->mLayout, &self->mBox, 0xA40277);
            fn_7F31922C(&self->mAlbumMenu, self->mTextKind, self->mBox.mKind);
            self->mAlbum.x1778_[0] = 0;
            self->mAlbum.x1778_[1] = 0;
            self->mAlbum.x1778_[2] = 0;
            self->mAlbum.mChoice = 0;
            self->mAlbum.mState = kAlbumBegins;
            SOUND_YES();
            break;
        case 2:
            if (gState->x15b2_ & 1) {
                self->mPage = kPageTimes;
                self->mTimes.mState = kTimesShown;
                self->mLayout = self->mLayouts[kLayoutTimes];
                MOVE(kLevelShown[self->mTimes.mLevel]);
                MOVE(0x4DA336);
                SOUND_YES();
            } else {
                SOUND_WRONG();
            }
            break;
        case 3:
            self->mPage = kPageAsk;
            self->mAsk.mState = kSmallChooses;
            self->mAsk.mChoice = 0;
            self->mLayout = self->mLayouts[kLayoutTimes];
            MOVE(0xA97125);
            SOUND_YES();
            break;
        case 4:
            if (gState->x15b2_ & 1) {
                self->mPick.mState = kSmallChooses;
                self->mPage = kPagePick;
                MOVE(0xB70AB7);
                if (CardSecrets() & 0x10) {
                    self->mPick.mChoice = 0;
                    MOVE(0xC76459);
                } else {
                    self->mPick.mChoice = 2;
                    MOVE(0x95012E);
                }
                SOUND_YES();
            } else {
                SOUND_WRONG();
            }
            break;
        }
        break;
    default:
        switch (self->mPad.mRepeated & (kPadLeft | kPadRight)) {
        case kPadLeft:
            MOVE(kMainUp[self->mChoice]);
            self->mChoice--;
            if (self->mChoice < 0) {
                self->mChoice = 4;
            }
            SOUND_MOVE();
            break;
        case kPadRight:
            MOVE(kMainDown[self->mChoice]);
            self->mChoice++;
            if (self->mChoice >= 5) {
                self->mChoice = 0;
            }
            SOUND_MOVE();
            break;
        }
        break;
    }
    return 0;
}

static void AlbumShowPhoto(SpecialMenu* self) {
    Album* album = &self->mAlbum;

    if (album->mIsBroken[album->mShown] == 0) {
        fn_7F31912C(&self->mAlbumMenu, self->mPixels);
    } else {
        fn_7F3191E4(&self->mAlbumMenu, &album->mBrokenImage.mTexture);
    }
    fn_7F319208(&self->mAlbumMenu, &album->mPlaces[album->mPlace].mImage.mTexture);
}

static Vec4 kAhead = {0.0f, 0.0f, 1.0f, 1.0f};

/* Which place a photo was taken at: near enough, and looking the same way by 15 degrees. 0: none. */
static s32 FindPlace(PhotoPlace* places, s32 count, s16 story, Vec4* eye, Angles* angles) {
    Vec away;
    Vec4 wanted, ahead;
    s32 found = 0;
    s32 i;

    fn_7F0B9990(0, 450, 150, 1);
    for (i = 0; i < count; i++) {
        if (story == places[i].mStory) {
            PSVECSubtract(&places[i].mPlace, eye, &away);
            if ((s32)PSVECMag(&away) <= places[i].mRadius) {
                TransformMake(&lbl_7F493220, &places[i].mAngles);
                TransformPoints(&kAhead, &wanted, 1);
                TransformMake(&lbl_7F493220, angles);
                TransformPoints(&kAhead, &ahead, 1);
                if (PSVECDotProduct(&ahead, &wanted) >= 0.9659258f) {
                    found = i;
                    break;
                }
            }
        }
    }
    return found;
}

/* Unpacks one of the page; 0: it is broken. */
static s32 AlbumOpenPhoto(SpecialMenu* self, s32 row) {
    u8* pixels;
    s32 isGood;
    Album* album = &self->mAlbum;

    pixels = fn_8004C45C(4);
    album->mHead = album->mPhotos[self->mCard.mChosen - self->mAlbumMenu.mFirst].mHead;
    album->mShown = row;
    if (album->mIsBroken[row] == 0) {
        if (album->mPhotos[row].mHead.x1d_ == 0) {
            album->mPlace = FindPlace(album->mPlaces, album->mPlaceCount, album->mHead.mStory, &album->mHead.mEye, &album->mHead.mAngles);
        } else if (self->mAlbum.mPhotos[row].mHead.x1d_ != -1) {        /* always */
            album->mPlace = 0;
        }
        fn_8004C788();
        VIWaitForRetrace();
        WaveUnpack(pixels, album->mPhotos[row].mPicture, kPhotoSize);
        fn_8004CD08(pixels, self->mPixels);
        isGood = 1;
    } else {
        isGood = 0;
        album->mPlace = 0;
    }
    if (album->mPlace != 0) {
        self->mAlbum.mPlaceFrame->mFlags &= ~kPictureUnseen;
        self->mAlbum.mPlacePicture->mFlags &= ~kPictureUnseen;
        self->mAlbum.mFileParts[1]->mFlags &= ~kPictureUnseen;
    } else {
        self->mAlbum.mPlaceFrame->mFlags |= kPictureUnseen;
        self->mAlbum.mPlacePicture->mFlags |= kPictureUnseen;
        self->mAlbum.mFileParts[1]->mFlags |= kPictureUnseen;
    }
    AlbumShowPhoto(self);
    return isGood;
}

static void AlbumShowTitle(SpecialMenu* self) {
    Album* album = &self->mAlbum;

    album->mTitle[29] = 0;
    PictureSetText(album->mTitleLine, album->mTitle, &lbl_7F4685A0, 3);
    if (album->mPlace > 0) {
        PictureFade(album->mTitleShade, 1.0f, 0.5f, 0.5f, 1.0f);
        self->mAlbum.mTitleBox->mLine.mColors[0].g *= 0.5f;
        self->mAlbum.mTitleBox->mLine.mColors[0].b *= 0.5f;
    } else {
        PictureSpreadColor(album->mTitleLine);
        self->mAlbum.mTitleBox->mLine.mColors[0].g = self->mAlbum.mTitleBox->mLine.mColors[0].b = self->mAlbum.mTitleBox->mLine.mColors[0].r;
        album->x297f0_->mFlags |= kPictureUnseen;
        album->mPlaceFrame->mFlags |= kPictureUnseen;
        album->mPlacePicture->mFlags |= kPictureUnseen;
    }
    PictureSpreadAlpha(album->mTitleLine);
    if (self->mHasNoFiles != 0) {
        self->mAlbum.mFileParts[3]->mFlags |= kPictureUnseen;
    }
}

static void AlbumShowColor(SpecialMenu* self) {
    s32 shown = self->mAlbum.mShown;
    Picture* photo = self->mAlbumMenu.mPhoto;
    Picture* place = self->mAlbumMenu.x70_;
    GXColor color;

    PictureSetNumber(self->mAlbum.mRed, self->mAlbum.mHead.r, &lbl_7F4685A0, 1);
    PictureSetNumber(self->mAlbum.mGreen, self->mAlbum.mHead.g, &lbl_7F4685A0, 1);
    PictureSetNumber(self->mAlbum.mBlue, self->mAlbum.mHead.b, &lbl_7F4685A0, 1);
    color = *(GXColor*)&photo->r;
    if (self->mAlbum.mIsBroken[shown] == 0) {
        color.r = self->mAlbum.mHead.r;
        color.g = self->mAlbum.mHead.g;
        color.b = self->mAlbum.mHead.b;
    } else {
        color.r = 0x80;
        color.g = 0x80;
        color.b = 0x80;
    }
    *(GXColor*)&photo->r = color;
    *(GXColor*)&place->r = color;
    photo->mFlags |= kPictureBright;
    place->mFlags |= kPictureBright;
}

/* Reads the photos of a page; 0: one couldn't be read. */
static s32 AlbumLoadPage(SpecialMenu* self) {
    u32 sum;
    s32 file = self->mAlbumMenu.mFirst;
    u32 i;
    s32 count = self->mCard.mCount;
    s32 chosen = self->mCard.mChosen;

    for (i = 0; i < kPhotos; i++, file++) {
        if (file < count) {
            self->mCard.mChosen = file;
            self->mCard.mData = &self->mAlbum.mPhotos[i];
            DCFlushRange(&self->mAlbum.mPhotos[i], kPhotoFile);
            switch (CardRead(&self->mCard, kCardPhoto)) {
            case 0:
                DCFlushRange(&self->mAlbum.mPhotos[i], kPhotoFile);
                sum = fn_7F314128(self->mAlbum.mPhotos[i].mPicture, kPhotoSize - 1);
                if (sum != self->mAlbum.mPhotos[i].mHead.mSum) {
                    self->mAlbum.mIsBroken[i] = 1;
                } else {
                    self->mAlbum.mIsBroken[i] = 0;
                }
                break;
            default:
                self->mAlbum.mPhotos[i].mHead.x1d_ = 0xFF;
                return 0;
            }
        } else {
            self->mAlbum.mPhotos[i].mHead.x1d_ = 0xFF;
        }
    }
    self->mCard.mChosen = chosen;
    return 1;
}

/* 1: the card was taken out or changed. */
static s32 AlbumCardIsGone(SpecialMenu* self) {
    if (self->mIsCardGone == 1) {
        return 1;
    }
    if (CardProbe(self->mCard.mSlot) != 0) {
        self->mCard.mWasRemoved = 0;
        self->mIsCardGone = 1;
        return 1;
    }
    if (CardIsSame(&self->mCard, self->mCard.mSlot) == 0) {
        self->mIsCardGone = 1;
        return 1;
    }
    return 0;
}

static s32 AlbumLoad(SpecialMenu* self, Album* album) {
    if (self->mAlbumMenu.mIsNewPage != 0) {
        self->mAlbumMenu.mIsNewPage = 0;
        if (AlbumLoadPage(self) == 0) {
            album->mState = kAlbumBegins;
            self->mAlbum.mPlaceFrame->mFlags |= kPictureUnseen;
            self->mAlbum.mPlacePicture->mFlags |= kPictureUnseen;
            fn_7F31435C(lbl_7F468BD8[self->mCard.mSlot], self->mAlbumMenu.mQueue, self->mAlbumMenu.mQueueWrite, self->mAlbumMenu.mQueueRead);
            return 0;
        }
    }
    if (AlbumOpenPhoto(self, self->mCard.mChosen - self->mAlbumMenu.mFirst) == 0) {
        self->mHasHelp = 0;
        self->mBox.mChoice = 0;
        self->mBox.mIsShown = 1;
        album->mState = kAlbumAnswers;
        fn_7F31733C(&self->mAlbumMenu, 1);
        fn_7F3177EC(&self->mAlbumMenu);
        MOVE(0x49CACD);
        self->mBox.mKind = 12;
        fn_7F314F54(&self->mBox, self->mCard.mSlot);
        /* the game's mistake: the row instead of the file */
        sprintf(self->mCard.mSaveName, "%s", self->mCard.mFiles[self->mCard.mChosen - self->mAlbumMenu.mFirst].mName);
    } else {
        album->mState = kAlbumChoosesFile;
        AlbumShowColor(self);
    }
    return 0;
}

static const s32 kPhotoUp[4] = {0x8999FB, 0x367E43, 0xA7C9CB, 0x41031E};
static const s32 kPhotoDown[4] = {0x4D7071, 0xB8FB92, 0xD5C542, 0xEEFEBB};
static const s32 kLetterLeft[11] = {0x4CE83F, 0x4CE844, 0x4CE849, 0x4CE84E, 0x4CE853, 0x4CE858, 0x4CE85D, 0x4CE862, 0x9D0BF9, 0x8D874D,
                                    0x8D87CE};
static const s32 kLetterRight[11] = {0x4CE842, 0x4CE847, 0x4CE84C, 0x4CE851, 0x4CE856, 0x4CE85B, 0x4CE860, 0x4CE865, 0xE46C40, 0x8D87CC,
                                     0x8D884D};
static const s32 kLetterDone[12] = {0x992869, 0x99286A, 0x99286B, 0x99286C, 0x99286D, 0x99286E, 0x99286F, 0x992870, 0x992871, 0x250D63,
                                    0x250D64, 0x250D65};
static const s32 kColorUp[3] = {0xCB5CFD, 0xCBDCF2, 0xCB84ED};
static const s32 kColorDown[3] = {0xCB84FD, 0xCB5CF2, 0xCBDCED};

#define ALBUM_HIDE_PLACE() \
    self->mAlbum.mPlaceFrame->mFlags |= kPictureUnseen; \
    self->mAlbum.mPlacePicture->mFlags |= kPictureUnseen

/* Back from a photo to the list. */
#define ALBUM_SHOW_LIST() \
    MOVE(lbl_7F468C08[self->mCard.mChosen - self->mAlbumMenu.mFirst]); \
    if (self->mCard.mCount > 1) { \
        MOVE(0x2995F9); \
        self->mAlbumMenu.mIsNoFiles = 1; \
    } \
    if (self->mCard.mSlot == 0) { \
        MOVE(0xC8D7F4); \
    } else { \
        MOVE(0xC8D7F5); \
    }

#define ALBUM_NOT_FORGOTTEN() \
    MOVE(0x124C8C); \
    MOVE(0x227304)

#define ASK_BOX(menu) \
    fn_7F31733C(menu, 1); \
    fn_7F3177EC(menu); \
    MOVE(0x49CACD)

static void AlbumRun(SpecialMenu* self) {
    Album* album = &self->mAlbum;
    char* text;

    switch (self->mAlbum.mState) {
    case kAlbumBegins:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mCard.mSlot = -1;
        album->mState = kAlbumChoosesCard;
        break;
    case kAlbumChoosesCard:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mIsCardGone = 0;
        switch (fn_7F317894(&self->mAlbumMenu)) {
        case -1:
            break;
        case 0:
            fn_7F317840(&self->mAlbumMenu);
            album->mState = kAlbumShowsCard;
            break;
        case -2:
            album->mState = kAlbumCardError;
            break;
        case -3:
            album->mState = kAlbumChoosesCard;
            break;
        }
        break;
    case kAlbumShowsCard:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F3179F0(&self->mAlbumMenu)) {
        case 0:
            break;
        case 1:
            album->mState = kAlbumReadsFiles;
            break;
        case -1:
            album->mState = kAlbumLeaves;
            break;
        case -2:
            album->mState = kAlbumCardError;
            break;
        }
        break;
    case kAlbumReadsFiles:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mHasNoFiles = 0;
        switch (fn_7F316FB0(&self->mAlbumMenu)) {
        case 0:
            break;
        case 1:
            if (self->mCard.mChosen > self->mAlbumMenu.mRows) {
                self->mAlbumMenu.mFirst = self->mAlbumMenu.mRows * (self->mCard.mChosen / self->mAlbumMenu.mRows);
            }
            MOVE(lbl_7F468C60[self->mCard.mSlot]);
            if (self->mCard.mCount > 0) {
                MOVE(lbl_7F468BE0[self->mCard.mChosen - self->mAlbumMenu.mFirst]);
            }
            self->mAlbumMenu.mIsNewPage = 1;
            AlbumLoad(self, album);
            break;
        case 2:
            TEXT(1);
            album->mState = kAlbumNoFiles;
            self->mHasNoFiles = 1;
            self->mHasHelp = 0;
            if (self->mAlbumMenu.mIsNoFiles != 0) {
                MOVE(0xBF671);
                self->mAlbumMenu.mIsNoFiles = 0;
            }
            break;
        case -1:
            album->mState = kAlbumCardError;
            break;
        case -2:
            album->mState = kAlbumReadsFiles;
            break;
        }
        break;
    case kAlbumChoosesFile:
        if (self->mIsCardGone != 0) {
            ALBUM_HIDE_PLACE();
            fn_7F31435C(lbl_7F468BD8[self->mCard.mSlot], self->mAlbumMenu.mQueue, self->mAlbumMenu.mQueueWrite, self->mAlbumMenu.mQueueRead);
            album->mState = kAlbumChoosesCard;
            self->mIsCardGone = 0;
            break;
        }
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F3169AC(&self->mAlbumMenu)) {
        case 0:
            break;
        case 1:
            self->mHasHelp = 0;
            self->mBox.mChoice = 0;
            self->mBox.mIsShown = 1;
            if (self->mAlbum.mIsBroken[self->mCard.mChosen - self->mAlbumMenu.mFirst] != 0) {
                album->mState = kAlbumAnswers;
                self->mBox.mKind = 12;
                fn_7F314F54(&self->mBox, self->mCard.mSlot);
                ASK_BOX(&self->mAlbumMenu);
            } else {
                self->mWait = 90;
                album->mState = kAlbumOpens;
                self->mBox.mKind = 21;
                fn_7F314F54(&self->mBox, self->mCard.mSlot);
                MOVE(0x265FB5);
            }
            break;
        case 2:
            album->mState = kAlbumLoads;
            break;
        case -1:
            TEXT(1);
            album->mState = kAlbumNoFiles;
            break;
        case -2:
            ALBUM_HIDE_PLACE();
            album->mState = kAlbumChoosesCard;
            break;
        }
        break;
    case kAlbumLoads:
        AlbumLoad(self, album);
        break;
    case kAlbumOpens:
        self->mWait--;
        if (self->mWait < 0) {
            char* from = &self->mCard.mFiles[self->mCard.mChosen].mName[3];
            char* to = album->mTitle;
            s32 i;

            MOVE(0x9EC033);
            memset(album->mStory, 0, 2);
            album->mStory[0] = self->mCard.mFiles[self->mCard.mChosen].mName[1];
            album->mStory[1] = self->mCard.mFiles[self->mCard.mChosen].mName[2];
            memset(album->mTitle, 0, kTitleSize);
            for (i = 0; i < kTitleSize; i++) {
                char letter = *from;

                if ((letter >= '0' && letter <= '9') || (letter >= 'A' && letter <= 'Z')) {
                    *to = letter;
                } else {
                    *to = ' ';
                }
                if (letter != 0) {
                    from++;
                }
                to++;
            }
            if (self->mAlbumMenu.mIsNoFiles != 0) {
                MOVE(0xBF671);
                self->mAlbumMenu.mIsNoFiles = 0;
            }
            if (self->mCard.mSlot == 0) {
                MOVE(0xDBDBB3);
            } else {
                MOVE(0xDBDBB4);
            }
            MOVE(0x890F42);
            album->mState = kAlbumPhoto;
            album->mChoice = 0;
            self->mIsCardGone = 0;
        }
        break;
    case kAlbumNoFiles:
        self->mHasText = 1;
        self->mBox.mIsShown = 0;
        switch (fn_7F314D8C(&self->mAlbumMenu)) {
        case 0:
            break;
        default:
            MOVE(lbl_7F468BD8[self->mCard.mSlot]);
            album->mState = kAlbumShowsCard;
            break;
        }
        break;
    case kAlbumLeaves:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        fn_7F3175D0(&self->mAlbumMenu);
        fn_7F317238(&self->mAlbumMenu);
        MOVE(0x673B5B);
        album->mState = kAlbumEnds;
        break;
    case kAlbumEnds:
        self->mLayout = self->mLayouts[kLayoutMain];
        self->mPage = kPageMain;
        break;
    case kAlbumPhoto:
        self->mHasHelp = 0;
        self->mBox.mIsShown = 0;
        if (AlbumCardIsGone(self)) {
            MOVE(0x678C);
            self->mHasHelp = 0;
            album->mState = kAlbumChoosesFile;
            album->mChoice = 2;
            ALBUM_SHOW_LIST();
            break;
        }
        switch (self->mPad.mPressed) {
        case kPadCircle:
            MOVE(0x678C);
            MOVE(0xF394B1);
            album->mState = kAlbumSavesAsks;
            album->mChoice = 0;
            TEXT(0x25);
            SOUND_NO();
            break;
        case kPadSquare:
            switch (album->mChoice) {
            default:
                MOVE(0xE8F659);
                album->mState = kAlbumTitle;
                album->mChoice = 0;
                break;
            case 1:
                MOVE(0xBC82A4);
                album->mState = kAlbumColor;
                album->mChoice = 0;
                break;
            case 2:
                MOVE(0x7CA34C);
                album->mState = kAlbumForgets;
                break;
            case 3:
                MOVE(0x678C);
                MOVE(0xF394B1);
                album->mState = kAlbumSavesAsks;
                album->mChoice = 0;
                TEXT(0x25);
                self->mHasHelp = 1;
                break;
            }
            SOUND_YES();
            break;
        default:
            switch (self->mPad.mRepeated & (kPadLeft | kPadRight)) {
            case kPadLeft:
                album->mChoice--;
                if (album->mPlace == 0 && album->mChoice == 2) {
                    MOVE(0xB4D721);
                    album->mChoice = 1;
                } else {
                    if (album->mChoice < 0) {
                        album->mChoice = 3;
                    }
                    MOVE(kPhotoUp[album->mChoice]);
                }
                SOUND_MOVE();
                break;
            case kPadRight:
                album->mChoice++;
                if (album->mPlace == 0 && album->mChoice == 2) {
                    MOVE(0x776179);
                    album->mChoice = 3;
                } else {
                    if (album->mChoice > 3) {
                        album->mChoice = 0;
                    }
                    MOVE(kPhotoDown[album->mChoice]);
                }
                SOUND_MOVE();
                break;
            }
            break;
        }
        break;
    case kAlbumTitle: {
        s32 at = album->mChoice;
        char letter = album->mTitle[at];

        self->mHasHelp = 0;
        self->mBox.mIsShown = 0;
        if (AlbumCardIsGone(self)) {
            MOVE(kLetterDone[album->mChoice]);
            album->mState = kAlbumPhoto;
            break;
        }
        switch (self->mPad.mPressed) {
        case kPadSquare:
            SOUND_YES();
            break;
        case kPadCircle:
            SOUND_NO();
            break;
        }
        switch (self->mPad.mPressed) {
        case kPadSquare:
        case kPadCircle:
            MOVE(kLetterDone[album->mChoice]);
            album->mState = kAlbumPhoto;
            album->mChoice = 0;
            break;
        default:
            switch (self->mPad.mRepeated & kPadDirections) {
            case kPadLeft:
                if (album->mChoice != 0) {
                    album->mChoice--;
                    MOVE(kLetterLeft[album->mChoice]);
                    SOUND_MOVE();
                }
                break;
            case kPadRight:
                if ((u32)album->mChoice < 8) {
                    MOVE(kLetterRight[album->mChoice]);
                    album->mChoice++;
                    SOUND_MOVE();
                }
                break;
            case kPadUp:
                switch (letter) {
                case 0:
                case ' ':
                    album->mTitle[at] = 'A';
                    break;
                case 'Z':
                    album->mTitle[at] = '0';
                    break;
                case '9':
                    album->mTitle[at] = ' ';
                    break;
                default:
                    album->mTitle[at]++;
                    break;
                }
                AlbumShowTitle(self);
                SOUND_MOVE();
                break;
            case kPadDown:
                switch (letter) {
                case 0:
                case ' ':
                    album->mTitle[at] = '9';
                    break;
                case 'A':
                    album->mTitle[at] = ' ';
                    break;
                case '0':
                    album->mTitle[at] = 'Z';
                    break;
                default:
                    album->mTitle[at]--;
                    break;
                }
                AlbumShowTitle(self);
                SOUND_MOVE();
                break;
            }
            break;
        }
        break;
    }
    case kAlbumColor: {
        u8* colors = &album->mHead.r;

        if (AlbumCardIsGone(self)) {
            MOVE(0x5BF1F0);
            album->mState = kAlbumPhoto;
            break;
        }
        switch (self->mPad.mPressed) {
        case kPadSquare:
            MOVE(0x5BF1F0);
            album->mState = kAlbumPhoto;
            album->mChoice = 1;
            SOUND_NO();
            break;
        case kPadCircle:
            MOVE(0x5BF1F0);
            album->mState = kAlbumPhoto;
            album->mChoice = 1;
            SOUND_YES();
            break;
        default:
            switch (self->mPad.mRepeated & kPadDirections) {
            case kPadLeft:
                if (colors[album->mChoice] > 0) {
                    colors[album->mChoice]--;
                    AlbumShowColor(self);
                }
                SOUND_MOVE();
                break;
            case kPadRight:
                if (colors[album->mChoice] < 0xFF) {
                    colors[album->mChoice]++;
                    AlbumShowColor(self);
                }
                SOUND_MOVE();
                break;
            case kPadUp:
                MOVE(kColorUp[album->mChoice]);
                album->mChoice--;
                if (album->mChoice < 0) {
                    album->mChoice = 2;
                }
                SOUND_MOVE();
                break;
            case kPadDown:
                MOVE(kColorDown[album->mChoice]);
                album->mChoice++;
                if (album->mChoice > 2) {
                    album->mChoice = 0;
                }
                SOUND_MOVE();
                break;
            }
            break;
        }
        break;
    }
    case kAlbumForgets:
        TEXT(0x1D);
        album->mChoice = 0;
        MOVE(0xF394B1);
        album->mState = kAlbumForgetsAsks;
        break;
    case kAlbumForgetsAsks:
        self->mHasHelp = 1;
        if (AlbumCardIsGone(self)) {
            self->mHasHelp = 0;
            album->mState = kAlbumPhoto;
            ALBUM_NOT_FORGOTTEN();
            break;
        }
        switch (self->mPad.mPressed) {
        case kPadCircle:
            album->mState = kAlbumPhoto;
            album->mChoice = 2;
            ALBUM_NOT_FORGOTTEN();
            self->mHasHelp = 0;
            SOUND_NO();
            break;
        case kPadSquare:
            if (album->mChoice == 0) {
                album->mChoice ^= 1;
                album->mState = kAlbumForgotten;
                MOVE(0x124C8C);
                MOVE(0xFAF544);
                self->mHasHelp = 0;
            } else {
                album->mState = kAlbumPhoto;
                album->mChoice = 2;
                ALBUM_NOT_FORGOTTEN();
                self->mHasHelp = 0;
            }
            SOUND_YES();
            break;
        case kPadRight:
        case kPadLeft:
            if (album->mChoice == 0) {
                MOVE(0x5FF838);
            } else {
                MOVE(0x5A5685);
            }
            album->mChoice ^= 1;
            SOUND_MOVE();
            break;
        }
        break;
    case kAlbumForgotten:
        self->mHasHelp = 0;
        self->mBox.mIsShown = 0;
        album->mState = kAlbumPhoto;
        MOVE(0xA405FC);
        album->mChoice = 0;
        album->mPhotos[self->mCard.mChosen - self->mAlbumMenu.mFirst].mHead.x1d_ = 1;
        album->mHead.x1d_ = 1;
        album->mPlaceBefore = album->mPlace;
        album->mPlace = 0;
        fn_7F319208(&self->mAlbumMenu, &album->mPlaces[0].mImage.mTexture);
        break;
    case kAlbumSavesAsks:
        self->mHasHelp = 1;
        self->mBox.mIsShown = 0;
        if (AlbumCardIsGone(self)) {
            self->mHasHelp = 0;
            album->mState = kAlbumChoosesFile;
            album->mChoice = 2;
            MOVE(0x124C8C);
            ALBUM_SHOW_LIST();
        }
        switch (self->mPad.mPressed) {
        case kPadCircle:
            self->mHasHelp = 0;
            album->mState = kAlbumChoosesFile;
            album->mChoice = 2;
            MOVE(0x124C8C);
            ALBUM_SHOW_LIST();
            self->mHasHelp = 0;
            SOUND_NO();
            break;
        case kPadSquare:
            self->mHasHelp = 0;
            album->mState = kAlbumChoosesFile;
            MOVE(0x124C8C);
            ALBUM_SHOW_LIST();
            if (album->mChoice == 0) {
                album->mState = kAlbumSaves;
            }
            SOUND_YES();
            break;
        case kPadRight:
        case kPadLeft:
            if (album->mChoice == 0) {
                MOVE(0x5FF838);
            } else {
                MOVE(0x5A5685);
            }
            album->mChoice ^= 1;
            SOUND_MOVE();
            break;
        }
        break;
    case kAlbumSaves:
        self->mHasHelp = 0;
        self->mBox.mIsShown = 1;
        self->mBox.mKind = 10;
        fn_7F314F54(&self->mBox, self->mCard.mSlot);
        album->mState = kAlbumWrites;
        MOVE(0x265FB5);
        break;
    case kAlbumWrites:
        self->mHasHelp = 0;
        self->mBox.mIsShown = 1;
        if (AlbumCardIsGone(self)) {
            album->mState = kAlbumFailed;
            MOVE(lbl_7F468BD8[self->mCard.mSlot]);
            fn_7F3175D0(&self->mAlbumMenu);
        } else {
            char name[32];
            char* old = self->mCard.mFiles[self->mCard.mChosen].mName;
            s32 row = self->mCard.mChosen - self->mAlbumMenu.mFirst;

            memset(name, 0, sizeof(name));
            album->mPhotos[row].mHead = album->mHead;
            sprintf(name, "p%s%9s", album->mStory, album->mTitle);
            name[12] = 0;
            if (strcmp(name, old) != 0) {
                self->mCard.mResults[self->mCard.mSlot] = CardRename(&self->mCard, old, name);
            } else {
                self->mCard.mResults[self->mCard.mSlot] = kCardReady;
            }
            switch (self->mCard.mResults[self->mCard.mSlot]) {
            case kCardExists:
                album->mState = kAlbumNameTaken;
                MOVE(lbl_7F468BD8[self->mCard.mSlot]);
                fn_7F3175D0(&self->mAlbumMenu);
                break;
            case 1:
            case -1:
            case -2:
            case -3:
            case -4:
            case -5:
            case -6:
            case -8:
            case -9:
            case -10:
            case -11:
            case -12:
            case -13:
            case -14:
            case -128:
            case kCardOtherVersion:
            case kCardWrongSum:
                album->mState = kAlbumFailed;
                MOVE(lbl_7F468BD8[self->mCard.mSlot]);
                fn_7F3175D0(&self->mAlbumMenu);
                break;
            case kCardReady:
            default:
                sprintf(self->mCard.mFiles[self->mCard.mChosen].mName, "%s", name);
                strcpy(self->mCard.mSaveName, name);
                self->mCard.mData = &self->mAlbum.mPhotos[row];
                self->mCard.mResults[self->mCard.mSlot] = CardWrite(&self->mCard, kCardPhoto);
                switch (self->mCard.mResults[self->mCard.mSlot]) {
                case 1:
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
                case kCardOtherVersion:
                case kCardWrongSum:
                    album->mState = kAlbumFailed;
                    MOVE(lbl_7F468BD8[self->mCard.mSlot]);
                    fn_7F3175D0(&self->mAlbumMenu);
                    break;
                case kCardReady:
                default:
                    TEXT(0x16);
                    album->mState = kAlbumWritten;
                    break;
                }
                break;
            }
        }
        MOVE(0x9EC033);
        break;
    case kAlbumWritten:
        self->mHasText = 1;
        self->mBox.mIsShown = 0;
        if (AlbumCardIsGone(self)) {
            self->mHasHelp = 0;
            album->mState = kAlbumChoosesFile;
            album->mChoice = 2;
        }
        switch (fn_7F314D8C(&self->mAlbumMenu)) {
        case 0:
            break;
        default:
            album->mState = kAlbumChoosesFile;
            break;
        }
        break;
    case kAlbumNameTaken:
        self->mHasHelp = 0;
        self->mBox.mIsShown = 0;
        album->mState = kAlbumAsks;
        self->mBox.mKind = 19;
        break;
    case kAlbumFailed:
        self->mHasHelp = 0;
        self->mBox.mIsShown = 0;
        album->mState = kAlbumAsks;
        self->mBox.mKind = 18;
        break;
    case kAlbumCardError:
        self->mHasHelp = 0;
        self->mBox.mIsShown = 0;
        album->mState = kAlbumAsks;
        fn_7F315530(&self->mCard, &self->mBox.mKind);
        break;
    case kAlbumAsks:
        self->mHasHelp = 0;
        self->mBox.mChoice = 0;
        self->mBox.mIsShown = 1;
        album->mState = kAlbumAnswers;
        ASK_BOX(&self->mAlbumMenu);
        fn_7F314F54(&self->mBox, self->mCard.mSlot);
        break;
    case kAlbumAnswers:
        self->mBox.mIsShown = 1;
        SpecialAnswer(self);
        break;
    }
}

/* Nothing is found. */
static void TagsClear(DogTags* tags) {
    DogTag* tag;
    s32 i;

    for (i = 0; i < kTagLists; i++) {
        tag = tags->mLists[i];
        tags->mFound[i] = 0;
        tags->mCounts[i] = 0;
        tags->mPercents[i] = 0;
        while (tag != NULL) {
            tag->mIsFound = 0;
            tag = tag->mNext;
        }
    }
}

/* Counts those that the save has. */
static void TagsCount(DogTags* tags) {
    s32 i;
    DogTag* tag;

    TagsClear(tags);
    for (i = 0; i < kTagLists; i++) {
        tag = tags->mLists[i];
        while (tag != NULL) {
            tag->mIsFound = fn_7F37CE98(tag->mId);
            if (tag->mIsFound != 0) {
                tags->mFound[i]++;
            }
            tags->mCounts[i]++;
            tag = tag->mNext;
        }
    }
    for (i = 0; i < kTagLists; i++) {
        if (tags->mCounts[i] != 0) {
            tags->mPercents[i] = tags->mFound[i] * 100 / tags->mCounts[i];
        }
    }
}

/* Reads the lists from the stage's texts; -1: no memory. */
static s32 TagsRead(DogTags* tags) {
    char* at;
    DogTag* tag;
    DogTag* last;
    s32 id;
    s32 list;

    ScriptGoOnAt(StageText(0x6E4D93, 0));
    while ((at = ScriptMore()) != NULL) {
        id = ScriptValue(at);
        if (id >= 0) {
            tag = GV_AllocMemory(sizeof(DogTag));
            if (tag == NULL) {
                return -1;
            }
            MemClear(tag, sizeof(DogTag));
            tag->mId = id;
            tag->x10_ = ScriptNextNumber();
            tag->mName = ScriptNextString();
            tag->mMonth = ScriptNextNumber();
            tag->mDay = ScriptNextNumber();
            tag->xc_ = ScriptNextString();
            ScriptNextNumber();
            list = ScriptNextNumber();
            tag->mBloodType = ScriptNextNumber();
            tag->mColor[0] = 0x50;
            tag->mColor[1] = 0x5A;
            tag->mColor[2] = 0x55;
            tag->mColor[3] = 0;
            last = tags->mLists[list];
            if (last != NULL) {
                while (last->mNext != NULL) {
                    last = last->mNext;
                }
                last->mNext = tag;
            } else {
                tags->mLists[list] = tag;
            }
            tag->mNumber = tags->mCounts[list];
            tags->mCounts[list]++;
            tag->mIsFound = 0;
            tags->mFound[list] = 0;
        } else {
            ScriptNextNumber();
            ScriptNextString();
            ScriptNextNumber();
            ScriptNextNumber();
            ScriptNextString();
            ScriptNextNumber();
            ScriptNextNumber();
            ScriptNextNumber();
        }
    }
    for (list = 0; list < kTagLists; list++) {
        if (tags->mCounts[list] != 0) {
            tags->mPercents[list] = tags->mFound[list] * 100 / tags->mCounts[list];
        }
    }
    return 0;
}

static char* kBloodTypes[5] = {"A", "B", "O", "AB", "--"};

/* The rows of the list that are seen. */
static void TagsShow(SpecialMenu* self) {
    DogTags* tags = &self->mTags;
    DogTag* tag = tags->mLists[tags->mList];
    s32 i;

    for (i = 0; i < tags->mFirst; i++) {
        if (tag != NULL) {
            tag = tag->mNext;
        }
    }
    PictureSetNumber(tags->mPercent, tags->mPercents[tags->mList], &lbl_7F4685A0, 1);
    for (i = 0; i < kTagRows; i++) {
        Picture* row = tags->mRows[i][0];

        if (tag != NULL) {
            Picture* number = tags->mRows[i][1];
            Picture* name = tags->mRows[i][2];
            Picture* birthday = tags->mRows[i][3];
            Picture* bloodType = tags->mRows[i][4];

            row->mFlags &= ~kPictureUnseen;
            PictureSpreadAlpha(row);
            PictureSetNumber(number, tag->mNumber, &lbl_7F468460, 1);
            PictureSpreadAlpha(number);
            PictureSpreadAlpha(name);
            PictureSpreadAlpha(birthday);
            PictureSpreadAlpha(bloodType);
            if (tag->mIsFound != 0) {
                s32 day = tag->mMonth * 100 + tag->mDay;

                PictureSetText(name, tag->mName, &lbl_7F468460, 0);
                if (day >= 1300) {
                    PictureSetText(birthday, "----", &lbl_7F468460, 1);
                } else {
                    PictureSetNumber(birthday, day, &lbl_7F468460, 1);
                }
                PictureSetText(bloodType, kBloodTypes[tag->mBloodType], &lbl_7F468460, 1);
            } else {
                PictureSetText(name, "------------", &lbl_7F468460, 1);
                PictureSetText(birthday, "----", &lbl_7F468460, 1);
                PictureSetText(bloodType, "--", &lbl_7F468460, 1);
            }
            tag = tag->mNext;
        } else {
            row->mFlags |= kPictureUnseen;
        }
    }
}

static const s32 kListLeft[kTagLists] = {0x2909C, 0xDD3D03, 0x43758B, 0x52B501, 0x2742BF};
static const s32 kListRight[kTagLists] = {0xAB64AB, 0x513536, 0x4025A3, 0x682EC9, 0x9010D1};

static void TagsRun(SpecialMenu* self) {
    DogTags* tags = &self->mTags;
    char* text;

    switch (tags->mState) {
    case kTagsBegins:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        self->mCard.mSlot = -1;
        tags->mState = kTagsChoosesCard;
        break;
    case kTagsChoosesCard:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F317894(&self->mTagsMenu)) {
        case -1:
            break;
        case 0:
            fn_7F317840(&self->mTagsMenu);
            tags->mState = kTagsShowsCard;
            break;
        case -2:
            tags->mState = kTagsCardError;
            break;
        case -3:
            tags->mState = kTagsChoosesCard;
            break;
        }
        break;
    case kTagsShowsCard:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F3179F0(&self->mTagsMenu)) {
        case 0:
            break;
        case 1:
            tags->mState = kTagsReadsFiles;
            break;
        case -1:
            tags->mState = kTagsLeaves;
            break;
        case -2:
            tags->mState = kTagsCardError;
            break;
        }
        break;
    case kTagsReadsFiles:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F316FB0(&self->mTagsMenu)) {
        case 0:
            break;
        case 1:
            tags->mState = kTagsAsksFile;
            tags->x04_ = 0;
            if (self->mCard.mCount == 1 && self->mTagsMenu.mIsNoFiles != 0) {
                MOVE(0xBF671);
                self->mTagsMenu.mIsNoFiles = 0;
            } else if (self->mCard.mCount > 1 && self->mAlbumMenu.mIsNoFiles == 0) {       /* the game's mistake: the other menu */
                MOVE(0x2995F9);
                self->mTagsMenu.mIsNoFiles = 1;
            }
            break;
        case 2:
            TEXT(1);
            tags->mState = kTagsNoFiles;
            if (self->mTagsMenu.mIsNoFiles != 0) {
                MOVE(0xBF671);
                self->mTagsMenu.mIsNoFiles = 0;
            }
            break;
        case -1:
            tags->mState = kTagsCardError;
            break;
        case -2:
            tags->mState = kTagsReadsFiles;
            break;
        }
        break;
    case kTagsAsksFile:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (fn_7F3169AC(&self->mTagsMenu)) {
        case 0:
            break;
        case 1:
            TEXT(0x18);
            tags->mState = kTagsChoosesFile;
            break;
        case -1:
            TEXT(1);
            tags->mState = kTagsNoFiles;
            break;
        case -2:
            tags->mState = kTagsChoosesCard;
            break;
        }
        break;
    case kTagsChoosesFile:
        self->mHasText = 1;
        self->mBox.mIsShown = 0;
        switch (fn_7F31676C(&self->mTagsMenu)) {
        case 1:
            fn_7F3143B8(self->mWindow, "", 0, 0, 720, gFontMargin + 38);
            tags->mState = kTagsWarns;
            break;
        case -2:
            tags->mState = kTagsAsksFile;
            break;
        }
        break;
    case kTagsWarns:
        self->mHasText = 0;
        self->mBox.mIsShown = 1;
        self->mBox.mKind = 11;
        tags->mState = kTagsWaits;
        self->mWait = 30;
        fn_7F314F54(&self->mBox, self->mCard.mSlot);
        MOVE(0x265FB5);
        break;
    case kTagsWaits:
        self->mWait--;
        if (self->mWait < 0) {
            tags->mState = kTagsLoads;
        }
        break;
    case kTagsLoads:
        self->mHasText = 1;
        self->mBox.mIsShown = 1;
        switch (fn_7F316694(&self->mTagsMenu)) {
        case 0:
            break;
        case 1:
            TEXT(0x1F);
            MOVE(0x9EC033);
            TagsCount(tags);
            tags->mState = kTagsLoaded;
            tags->mList = 2;
            if (self->mCard.mSaveName[27] & 1) {
                tags->mHasHardest = 1;
            } else {
                tags->mHasHardest = 0;
            }
            tags->mFirst = 0;
            tags->mChosen = 0;
            if (self->mTagsMenu.mIsNoFiles == 0) {
                MOVE(0x2995F9);
                self->mTagsMenu.mIsNoFiles = 1;
            }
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
                tags->mState = kTagsFailed;
                MOVE(lbl_7F468C08[self->mCard.mChosen - self->mTagsMenu.mFirst]);
                MOVE(lbl_7F468BD8[self->mCard.mSlot]);
                fn_7F3175D0(&self->mTagsMenu);
                MOVE(0x9EC033);
                break;
            case kCardOtherVersion:
            case kCardWrongSum:
                tags->mState = kTagsCardError;
                MOVE(0x9EC033);
                break;
            }
            break;
        }
        break;
    case kTagsNoFiles:
        self->mHasText = 1;
        self->mBox.mIsShown = 0;
        switch (fn_7F314D8C(&self->mTagsMenu)) {
        case 0:
            break;
        default:
            MOVE(lbl_7F468BD8[self->mCard.mSlot]);
            tags->mState = kTagsShowsCard;
            break;
        }
        break;
    case kTagsLoaded:
        self->mHasText = 1;
        self->mBox.mIsShown = 0;
        if (self->mPad.mPressed & kPadSquare) {
            SOUND_YES();
            self->mHasText = 0;
            if (self->mCard.mSlot == 0) {
                MOVE(0xDBDBB3);
            } else {
                MOVE(0xDBDBB4);
            }
            MOVE(0x5027E5);
            tags->mState = kTagsList;
        }
        break;
    case kTagsList:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        switch (self->mPad.mPressed) {
        case kPadCircle: {
            s32 move;

            tags->mState = kTagsAsksFile;
            if (self->mCard.mCount == 1 && self->mTagsMenu.mIsNoFiles != 0) {
                MOVE(0xBF671);
                self->mTagsMenu.mIsNoFiles = 0;
            }
            move = self->mCard.mSlot == 0 ? 0xC8D7F4 : 0xC8D7F5;
            MOVE(0xF5F79C);
            MOVE(move);
            MOVE(lbl_7F468C08[self->mCard.mChosen - self->mTagsMenu.mFirst]);
            SOUND_NO();
            break;
        }
        case kPadSquare:
            SOUND_YES();
            break;
        default:
            switch (self->mPad.mRepeated & kPadDirections) {
            case kPadLeft: {
                s32 move = kListLeft[tags->mList];

                tags->mFirst = 0;
                tags->mChosen = 0;
                tags->mList--;
                if (tags->mList < 0) {
                    if (tags->mHasHardest == 0) {
                        tags->mList = 3;
                        move = 0xB76303;
                    } else {
                        tags->mList = 4;
                    }
                }
                MOVE(move);
                SOUND_MOVE();
                break;
            }
            case kPadRight: {
                s32 move = kListRight[tags->mList];

                tags->mFirst = 0;
                tags->mChosen = 0;
                tags->mList++;
                if (tags->mList == 4 && tags->mHasHardest == 0) {
                    tags->mList = 0;
                    move = 0xDEBCCE;
                } else if (tags->mList > 4) {
                    tags->mList = 0;
                }
                MOVE(move);
                SOUND_MOVE();
                break;
            }
            case kPadUp:
                tags->mChosen--;
                if (tags->mChosen < tags->mFirst) {
                    tags->mFirst = tags->mChosen;
                    TagsShow(self);
                } else {
                    MOVE(kTagUp[tags->mChosen - tags->mFirst]);
                }
                SOUND_MOVE();
                break;
            case kPadDown:
                if (tags->mChosen < tags->mCounts[tags->mList] - 1) {
                    if (tags->mChosen - tags->mFirst < kTagRows - 1) {
                        MOVE(kTagDown[tags->mChosen - tags->mFirst]);
                    } else {
                        tags->mFirst++;
                        TagsShow(self);
                    }
                    tags->mChosen++;
                }
                SOUND_MOVE();
                break;
            }
            break;
        }
        break;
    case kTagsLeaves:
        self->mHasText = 0;
        self->mBox.mIsShown = 0;
        fn_7F3175D0(&self->mTagsMenu);
        fn_7F317238(&self->mTagsMenu);
        MOVE(0x6FD636);
        tags->mState = kTagsEnds;
        break;
    case kTagsEnds:
        self->mLayout = self->mLayouts[kLayoutMain];
        self->mPage = kPageMain;
        break;
    case kTagsFailed:
        self->mHasHelp = 0;
        self->mBox.mIsShown = 0;
        tags->mState = kTagsAsks;
        self->mBox.mKind = 22;
        break;
    case kTagsCardError:
        self->mHasText = 0;
        self->mBox.mChoice = 0;
        self->mBox.mIsShown = 0;
        tags->mState = kTagsAsks;
        fn_7F315530(&self->mCard, &self->mBox.mKind);
        break;
    case kTagsAsks:
        self->mHasHelp = 0;
        self->mBox.mIsShown = 1;
        self->mBox.mChoice = 0;
        ASK_BOX(&self->mTagsMenu);
        self->x3db04_ = 0;
        tags->mState = kTagsAnswers;
        fn_7F314F54(&self->mBox, self->mCard.mSlot);
        break;
    case kTagsAnswers:
        self->mHasText = 0;
        self->mBox.mIsShown = 1;
        SpecialAnswer(self);
        break;
    }
}

/* The code has 17 bits for a time. */
static u32 CodeFrames(u32 frames) {
    return frames <= kMostFrames ? frames : kMostFrames;
}

/* Pictures: a boss's row, its minutes, seconds and hundredths; the last is all together. */
static const s32 kTimeRows[kBosses + 1] = {0x686E19, 0x4B4377, 0x4B4376, 0x4B4375, 0x4B4374, 0x4B4373, 0x4B4372, 0x4B4371, 0x4B4370, 0x4B436F,
                                           0x6792CF};
static const s32 kTimeMinutes[kBosses + 1] = {0x84D077, 0x3C268A, 0x3C2689, 0x3C2688, 0x3C2687, 0x3C2686, 0x3C2685, 0x3C2684, 0x3C2683,
                                              0x3C2682, 0x2C4F08};
static const s32 kTimeSeconds[kBosses + 1] = {0xAB01DE, 0x755815, 0x755814, 0x755813, 0x755812, 0x755811, 0x755810, 0x75580F, 0x75580E,
                                              0x75580D, 0x8F1D54};
static const s32 kTimeHundredths[kBosses + 1] = {0x1FD074, 0x20FE8A, 0x20FE89, 0x20FE88, 0x20FE87, 0x20FE86, 0x20FE85, 0x20FE84, 0x20FE83,
                                                 0x20FE82, 0x2C483E};

static void TimesShow(SpecialMenu* self) {
    Picture* level;
    Picture* without;
    Picture* withCode;
    s32 i;
    s32 allMinutes, allSeconds, allHundredths;

    withCode = fn_7F2E4FB0(self->mLayouts[kLayoutTimes], 0xDDD23);
    without = fn_7F2E4FB0(self->mLayouts[kLayoutTimes], 0xB96C7A);
    allMinutes = 0;
    allSeconds = 0;
    allHundredths = 0;
    level = fn_7F2E4FB0(self->mLayouts[kLayoutTimes], 0x433EA);
    for (i = 0; i <= kBosses; i++) {
        Picture* row = fn_7F2E4FB0(self->mLayouts[kLayoutTimes], kTimeRows[i]);
        Picture* minutes = fn_7F2E4FB0(self->mLayouts[kLayoutTimes], kTimeMinutes[i]);
        Picture* seconds = fn_7F2E4FB0(self->mLayouts[kLayoutTimes], kTimeSeconds[i]);
        Picture* hundredths = fn_7F2E4FB0(self->mLayouts[kLayoutTimes], kTimeHundredths[i]);

        PictureSpreadAlpha(row);
        if (i < kBosses) {
            if (sTimes[i] != 0) {
                s32 m, s, h;

                FramesToTime(sTimes[i], &m, &s, &h);
                allMinutes += m;
                allSeconds += s;
                allHundredths += h;
                PictureSetNumber(minutes, m, &lbl_7F4685A0, 1);
                PictureSetNumber(seconds, s, &lbl_7F4685A0, 1);
                PictureSetNumber(hundredths, h, &lbl_7F4685A0, 1);
            }
        } else {
            allSeconds += allHundredths / 100;
            allHundredths %= 100;
            allMinutes += allSeconds / 60;
            allSeconds %= 60;
            if (allMinutes > 99) {
                allMinutes = 99;
                allSeconds = 59;
                allHundredths = 99;
            }
            PictureSetNumber(minutes, allMinutes, &lbl_7F4685A0, 1);
            PictureSetNumber(seconds, allSeconds, &lbl_7F4685A0, 1);
            PictureSetNumber(hundredths, allHundredths, &lbl_7F4685A0, 1);
        }
    }
    if (level != NULL) {
        level->mPart.mTop = level->mPart.mHeight * self->mTimes.mLevel;
    }
    if (self->mTimes.mHasCode != 0) {
        Picture* code = fn_7F2E4FB0(self->mLayouts[kLayoutTimes], 0x77CE70);

        without->mFlags |= kPictureUnseen;
        withCode->mFlags &= ~kPictureUnseen;
        PictureSetText(code, self->mTimes.mCode, &lbl_7F468460, 1);
        PictureSpreadAlpha(code);
    } else {
        withCode->mFlags |= kPictureUnseen;
        without->mFlags &= ~kPictureUnseen;
    }
}

static const s32 kLevelUp[3] = {0x3C7C32, 0xD37578, 0xE2B4EE};
static const s32 kLevelDown[3] = {0xE13523, 0xD02590, 0x37FCD1};
static const s32 kTimesOther[2] = {0x27F82F, 0x22567C};

static void TimesRun(SpecialMenu* self) {
    BossTimes* times = &self->mTimes;

    switch (times->mState) {
    case kTimesShown:
        if (self->mPad.mPressed & kPadCircle) {
            MOVE(0x8C81CD);
            times->mState = kTimesLeaves;
            SOUND_NO();
        } else if (self->mPad.mPressed & kPadSquare) {
            MOVE(0x64329E);
            times->mState = kTimesAsks;
            SOUND_YES();
        } else {
            switch (self->mPad.mPressed & (kPadUp | kPadDown)) {
            case kPadUp:
                MOVE(kLevelUp[times->mLevel]);
                times->mLevel--;
                if (times->mLevel < 0) {
                    times->mLevel = 2;
                }
                SOUND_MOVE();
                break;
            case kPadDown:
                MOVE(kLevelDown[times->mLevel]);
                times->mLevel++;
                if (times->mLevel > 2) {
                    times->mLevel = 0;
                }
                SOUND_MOVE();
                break;
            }
        }
        break;
    case kTimesAsks:
        switch (self->mPad.mPressed) {
        case kPadCircle:
            MOVE(0xDE8F99);
            times->mState = kTimesShown;
            SOUND_NO();
            break;
        case kPadSquare:
            if (times->mIsNo == 0) {
                MOVE(0x399240);
                times->mState = kTimesBegins;
            } else {
                MOVE(0xDE8F99);
                times->mState = kTimesShown;
            }
            SOUND_YES();
            break;
        case kPadRight:
        case kPadLeft:
            MOVE(kTimesOther[times->mIsNo]);
            times->mIsNo ^= 1;
            SOUND_MOVE();
            break;
        }
        break;
    case kTimesBegins:
        lbl_8057F918 = 2;
        SpecialTell(self, 3, times->mLevel);
        ActorEnd(self);
        break;
    case kTimesLeaves:
        self->mLayout = self->mLayouts[kLayoutMain];
        self->mPage = kPageMain;
        break;
    case kTimesEnds:
        fn_7F2E57A0(self->mLayout, 0);
        self->mLayout = self->mLayouts[kLayoutMain];
        fn_7F2E57A0(self->mLayout, 1);
        self->mPage = kPageMain;
        break;
    case kTimesResult:
        if (times->mBeaten == 3) {
            fn_7F07BB50(&self->mPortWindow, &self->mPortX, 1);
        }
        if (self->mPad.mPressed & (kPadSquare | kPadCircle)) {
            fn_7F2E4C98(self->mLayouts[kLayoutMain], 0x26677F);
            MOVE(kLevelShown[self->mTimes.mLevel]);
            MOVE(0x3ABC0F);
            times->mState = kTimesShown;
            SOUND_YES();
        }
        break;
    }
}

static const s32 kAskOther[2] = {0x59562D, 0x5FC832};

static void AskRun(SpecialMenu* self) {
    AskPage* ask = &self->mAsk;

    switch (ask->mState) {
    case kSmallChooses:
        switch (self->mPad.mPressed) {
        case kPadCircle:
            MOVE(0xF51094);
            ask->mState = kSmallLeaves;
            SOUND_NO();
            break;
        case kPadSquare:
            ask->x8_ = 0;
            if (ask->mChoice == 0) {
                MOVE(0x81677E);
                ask->mState = kSmallChosen;
            } else {
                MOVE(0x9E0037);
                ask->mState = kSmallChosen;
            }
            SOUND_YES();
            break;
        case kPadUp:
        case kPadDown:
            MOVE(kAskOther[ask->mChoice]);
            ask->mChoice ^= 1;
            SOUND_MOVE();
            break;
        }
        break;
    case kSmallChosen:
        SpecialTell(self, 4, ask->mChoice);
        ActorEnd(self);
        break;
    case kSmallLeaves:
        self->mLayout = self->mLayouts[kLayoutMain];
        self->mPage = kPageMain;
        break;
    }
}

static const s32 kPickChosen[4] = {0x3EEE71, 0x5DA4B6, 0x7CE816, 0x2E2B0};

/* The bits of CardSecrets for the four are 0x10, 0x20, 0x40, 0x80. */
static void PickRun(SpecialMenu* self) {
    PickPage* pick = &self->mPick;

    switch (pick->mState) {
    case kSmallChooses:
        switch (self->mPad.mPressed) {
        case kPadCircle:
            MOVE(0x3B5243);
            MOVE(0x3167B3);
            pick->mState = kSmallLeaves;
            SOUND_NO();
            break;
        case kPadSquare:
            MOVE(kPickChosen[pick->mChoice]);
            pick->mState = kSmallChosen;
            SOUND_YES();
            break;
        default: {
            u8 secrets = CardSecrets();
            s32 move = 0;

            switch (self->mPad.mRepeated & (kPadLeft | kPadRight)) {
            case kPadLeft:
                switch (pick->mChoice) {
                case 0:
                    if (secrets & 0x80) {
                        pick->mChoice = 3;
                        move = 0x3DC264;
                    } else if (secrets & 0x40) {
                        pick->mChoice = 2;
                        move = 0x9E77D3;
                    } else if (secrets & 0x20) {
                        pick->mChoice = 1;
                        move = 0xA7CD18;
                    }
                    break;
                case 1:
                    pick->mChoice = 0;
                    move = 0x5F97FB;
                    break;
                case 2:
                    if (secrets & 0x20) {
                        pick->mChoice = 1;
                        move = 0x66368D;
                    } else if (secrets & 0x10) {
                        pick->mChoice = 0;
                        move = 0x25E959;
                    } else if (secrets & 0x80) {
                        pick->mChoice = 3;
                        move = 0xC2E637;
                    }
                    break;
                case 3:
                    pick->mChoice = 2;
                    move = 0xCBCD36;
                    break;
                }
                if (move != 0) {
                    MOVE(move);
                    SOUND_MOVE();
                }
                break;
            case kPadRight:
                switch (pick->mChoice) {
                case 0:
                    if (secrets & 0x20) {
                        pick->mChoice = 1;
                        move = 0xA7CD18;
                    } else if (secrets & 0x40) {
                        pick->mChoice = 2;
                        move = 0x692136;
                    }
                    break;
                case 1:
                    if (secrets & 0x40) {
                        pick->mChoice = 2;
                        move = 0xF58D46;
                    } else {
                        pick->mChoice = 0;
                        move = 0x5F97FB;
                    }
                    break;
                case 2:
                    if (secrets & 0x80) {
                        pick->mChoice = 3;
                        move = 0xC2E637;
                    } else if (secrets & 0x10) {
                        pick->mChoice = 0;
                        move = 0x93E35F;
                    }
                    break;
                case 3:
                    if (secrets & 0x10) {
                        pick->mChoice = 0;
                        move = 0x6F1D8C;
                    } else {
                        pick->mChoice = 2;
                        move = 0xCBCD36;
                    }
                    break;
                }
                if (move != 0) {
                    MOVE(move);
                    SOUND_MOVE();
                }
                break;
            }
            break;
        }
        }
        break;
    case kSmallChosen:
        SpecialTell(self, 5, pick->mChoice);
        break;
    case kSmallLeaves:
        self->mPage = kPageMain;
        break;
    }
}

static void DrawText(void* window) {
    s32 height = gFontMargin + 38;

    fn_7F19C9BC(window, 131, 355, 611, height * 16 / 24 + 355, 0, 0, 720, height, 0x80909090);
}

static void DrawHelp(void* window) {
    s32 height = gFontMargin + 38;

    fn_7F19C9BC(window, 44, 375, 524, height * 16 / 24 + 375, 0, 0, 720, height, 0x80909090);
}

static void SpecialRun(SpecialMenu* self) {
    if (self->mIsMoving == 0) {
        self->mHasHelp = 0;
        switch (self->mPage) {
        case kPageMain:
            if (MainRun(self) != 0) {
                self->mPage = kPageLeaves;
            }
            break;
        case kPageTags:
            TagsRun(self);
            break;
        case kPageAlbum:
            AlbumRun(self);
            break;
        case kPageTimes:
            TimesRun(self);
            break;
        case kPageAsk:
            AskRun(self);
            break;
        case kPagePick:
            PickRun(self);
            break;
        case kPageLeaves:
            self->mLeaveWait--;
            if (self->mLeaveWait <= 0) {
                SpecialTell(self, 0, 0);
                ActorEnd(self);
            }
            break;
        }
    }
    switch (self->mPage) {
    case kPageMain:
        break;
    case kPageTags:
        if (self->mHasText != 0) {
            DrawText(self->mWindow);
        }
        if (self->mHasHelp != 0) {
            DrawHelp(self->mWindow);
        }
        break;
    case kPageAlbum:
        if (self->mHasText != 0) {
            DrawText(self->mWindow);
        }
        if (self->mHasHelp != 0) {
            DrawHelp(self->mWindow);
        }
        break;
    case kPageTimes:
    case kPageAsk:
    case kPagePick:
    case kPageLeaves:
        break;
    }
}

static void SpecialUpdate(SpecialMenu* self) {
    CardProbe(0);
    CardProbe(1);
    if (self->mLayout >= 0) {
        if (fn_7F2E50A0(self->mLayout) == 0) {
            self->mIsMoving = 0;
            if (self->mQueueWrite != self->mQueueRead) {
                fn_7F2E4C98(self->mLayout, fn_7F31438C(self->mQueue, &self->mQueueRead));
                self->mIsMoving = 1;
            }
        } else {
            fn_7F2E57A0(self->mLayouts[0], 0);
            fn_7F2E57A0(self->mLayouts[1], 0);
            fn_7F2E57A0(self->mLayouts[2], 0);
            fn_7F2E57A0(self->mLayout, 1);
            self->mIsMoving = 1;
        }
    } else {
        self->mIsMoving = 0;
    }
    fn_7F306FA4(&self->mPad, 30, 20, self->mIsMoving);
    SpecialRun(self);
    switch (self->mPage) {
    case kPageTags:
    case kPageAlbum:
        if (self->mBox.mIsShown != 0) {
            SpecialDrawBox(self);
        } else {
            self->mBox.mCursor->mFlags |= kPictureUnseen;
        }
        break;
    }
}

#define SECOND_ROW(picture) (picture)->mPart.mTop = (picture)->mPart.mHeight

/* What the movements of the three layouts change is written after every step of them. */
static void TagsLayoutEvent(void* data, s32 move) {
    SpecialMenu* self = data;
    s32 i;

    if (self->x90_[kLayoutTags] != NULL) {
        SECOND_ROW(self->x90_[kLayoutTags]);
    }
    if (self->x9c_[kLayoutTags] != NULL) {
        SECOND_ROW(self->x9c_[kLayoutTags]);
    }
    if (fn_8004DB8C()->mGame[3] == 'J') {
        for (i = 0; i < 4; i++) {
            SECOND_ROW(self->mTagsMenu.x78_[i]);
        }
    }
    switch (self->mPage) {
    case kPageMain:
        break;
    case kPageTags:
        switch (move) {
        case 0x5A7E60:
        case 0x5A7E61:
            fn_7F3147A8(&self->mTagsMenu);
            break;
        case 0x5027E5:
        case 0xDBDBB3:
        case 0xDBDBB4:
        case 0xF5F79C:
            fn_7F3147A8(&self->mTagsMenu);
            TagsShow(self);
            break;
        default:
            switch (self->mTags.mState) {
            case kTagsAsksFile:
            case kTagsChoosesFile:
            case kTagsLoads:
            case kTagsUnused:
            case kTagsNoFiles:
                fn_7F3147A8(&self->mTagsMenu);
                break;
            case kTagsList:
                TagsShow(self);
                break;
            case kTagsBegins:
                break;
            }
            break;
        }
        break;
    case kPageAlbum:
    case kPagePick:
    case kPageLeaves:
        break;
    }
}

#define HIDE_FILE() \
    self->mAlbum.mFileParts[0]->mFlags |= kPictureUnseen; \
    self->mAlbum.mFileParts[1]->mFlags |= kPictureUnseen; \
    self->mAlbum.mFileParts[2]->mFlags |= kPictureUnseen; \
    self->mAlbum.mFileParts[3]->mFlags |= kPictureUnseen
#define SHOW_FILE() \
    self->mAlbum.mFileParts[0]->mFlags &= ~kPictureUnseen; \
    self->mAlbum.mFileParts[1]->mFlags &= ~kPictureUnseen; \
    self->mAlbum.mFileParts[2]->mFlags &= ~kPictureUnseen; \
    self->mAlbum.mFileParts[3]->mFlags &= ~kPictureUnseen

static void MainLayoutEvent(void* data, s32 move) {
    SpecialMenu* self = data;

    if (self->x90_[kLayoutMain] != NULL) {
        SECOND_ROW(self->x90_[kLayoutMain]);
    }
    if (self->x9c_[kLayoutMain] != NULL) {
        SECOND_ROW(self->x9c_[kLayoutMain]);
    }
    switch (self->mPage) {
    case kPageMain:
    case kPageTags:
        break;
    case kPageAlbum:
        switch (move) {
        case 0x5BF1F0:
            AlbumShowColor(self);
            AlbumShowTitle(self);
            break;
        case 0x890F42:
        case 0x9D2784:
        case 0xA4E93A:
        case 0xA4E93B:
        case 0xA4E93C:
        case 0xA4E93D:
        case 0xA4E93E:
        case 0xA4E93F:
        case 0xA4E940:
        case 0xA4E941:
        case 0xA4E942:
        case 0xBB0F14:
        case 0xBB0F15:
            AlbumShowColor(self);
            /* fall through */
        case 0x678C:
        case 0x860A90:
            AlbumShowTitle(self);
            /* fall through */
        case 0x5A7E60:
        case 0x5A7E61:
            if (self->mHasNoFiles != 0) {
                HIDE_FILE();
            } else {
                SHOW_FILE();
            }
            fn_7F314578(&self->mAlbumMenu);
            break;
        default:
            switch (self->mAlbum.mState) {
            case kAlbumShowsCard:
                if (self->mHasNoFiles != 0) {
                    HIDE_FILE();
                }
                break;
            case kAlbumChoosesFile:
                SHOW_FILE();
                fn_7F314578(&self->mAlbumMenu);
                break;
            case kAlbumNoFiles:
                HIDE_FILE();
                break;
            case kAlbumColor:
                PictureSetNumber(self->mAlbum.mRed, self->mAlbum.mHead.r, &lbl_7F4685A0, 1);
                PictureSetNumber(self->mAlbum.mGreen, self->mAlbum.mHead.g, &lbl_7F4685A0, 1);
                PictureSetNumber(self->mAlbum.mBlue, self->mAlbum.mHead.b, &lbl_7F4685A0, 1);
                /* fall through */
            case kAlbumPhoto:
            case kAlbumTitle:
            case kAlbumForgets:
            case kAlbumForgetsAsks:
            case kAlbumForgotten:
                AlbumShowTitle(self);
                break;
            case kAlbumSaves:
            case kAlbumWritten:
                fn_7F314578(&self->mAlbumMenu);
                break;
            }
            break;
        }
        break;
    case kPagePick:
    case kPageLeaves:
        break;
    }
}

static void TimesLayoutEvent(void* data, s32 move) {
    SpecialMenu* self = data;

    if (self->x90_[kLayoutTimes] != NULL) {
        SECOND_ROW(self->x90_[kLayoutTimes]);
    }
    if (self->x9c_[kLayoutTimes] != NULL) {
        SECOND_ROW(self->x9c_[kLayoutTimes]);
    }
    switch (self->mPage) {
    case kPageTimes:
        switch (move) {
        case 0x399240:
        case 0x64329E:
        case 0xDE8F99:
            if (self->mTimes.mIsNo == 0) {
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0xA2E269, 0x649DC0);
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0x5C4C9A, 0x6B2394);
            } else {
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0xA2E269, 0x6B2394);
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0x5C4C9A, 0x649DC0);
            }
            /* fall through */
        case 0x3ABC0F:
        case 0x7D8D91:
            TimesShow(self);
            /* fall through */
        case 0x4DA336:
        case 0x8C81CD:
        case 0xABD382:
        case 0xB8F31D:
        case 0xBA72E8:
            switch (self->mTimes.mLevel) {
            case 0:
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0x3519FC, 0x89A885);
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0xA33EEC, 0x8172C5);
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0xA33EEC, 0x8B2850);
                break;
            case 1:
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0xA33EEC, 0x89A885);
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0x3519FC, 0x8172C5);
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0xA33EEC, 0x8B2850);
                break;
            case 2:
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0xA33EEC, 0x89A885);
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0xA33EEC, 0x8172C5);
                fn_7F30ADE8(self->mLayouts[kLayoutTimes], 0x3519FC, 0x8B2850);
                break;
            }
            break;
        }
        break;
    case kPageAsk:
        break;
    }
}

static void SpecialEnd(SpecialMenu* self) {
    s32 i;
    DogTag* tag;
    DogTag* next;

    fn_7F2E4F04(self->mLayouts[0]);
    fn_7F2E4F04(self->mLayouts[1]);
    fn_7F2E4F04(self->mLayouts[2]);
    self->mLayout = -1;
    self->mLayouts[0] = -1;
    self->mLayouts[1] = -1;
    self->mLayouts[2] = -1;
    CardEnd();
    if (self->mPixels != NULL) {
        MemoryFreeLater(self->mPixels);
    }
    if (self->mWindow != NULL) {
        ActorEndIfAlive(self->mWindow);
    }
    for (i = 0; i < kTagLists; i++) {
        tag = self->mTags.mLists[i];
        while (tag != NULL) {
            next = tag->mNext;
            GV_FreeMemory(tag);
            tag = next;
        }
    }
    fn_7F319298(&self->mBox);
}

static const s32 kPickShown[4] = {0x28617E, 0x6A8C39, 0x491BBC, 0xA8AEE3};

/* The page to begin with: the option c, and what is chosen there. */
static void SpecialBegin(SpecialMenu* self) {
    s32 value = 0;

    if (ScriptFind('c') != NULL) {
        self->mPage = ScriptNextNumber();
        value = ScriptNextNumber();
    }
    switch (self->mPage) {
    case kPageMain:
        self->mChoice = 0;
        self->mLayout = self->mLayouts[kLayoutMain];
        MOVE(0x51213A);
        break;
    case kPageTags:
        self->mChoice = 0;
        self->mLayout = self->mLayouts[kLayoutTags];
        MOVE(0x51213A);
        self->mTextKind = 0;
        fn_7F319418(self->mLayout, &self->mBox, 0xA40277);
        break;
    case kPageAlbum:
        self->mChoice = 1;
        self->mLayout = self->mLayouts[kLayoutMain];
        MOVE(0x51213A);
        self->mTextKind = 3;
        fn_7F319418(self->mLayout, &self->mBox, 0xA40277);
        break;
    case kPageTimes: {
        s32 i;

        self->mChoice = 2;
        self->mTimes.mState = kTimesResult;
        self->mTimes.mLevel = value;
        self->mLayout = self->mLayouts[kLayoutTimes];
        MOVE(0x7D8D91);
        PadWatchOther(1, 0);
        fn_7F07B92C(&self->mPortWindow, &self->mPortX);
        self->mTimes.mHasCode = 1;
        for (i = 0; i < kBosses; i++) {
            if (sTimes[i] == 0) {
                self->mTimes.mBeaten = i;
                self->mTimes.mHasCode = 0;
                break;
            }
        }
        if (self->mTimes.mHasCode != 0) {
            u32 times[kBosses];
            s32 flags[kBosses];
            u32 words[7];
            s64 level;
            s32 boss;

            switch (fn_8004DB8C()->mGame[3]) {
            case 'E':
                self->mRegion = 0;
                self->x3d6b0_ = 0;
                break;
            case 'P':
                self->mRegion = 1;
                self->x3d6b0_ = 0;
                break;
            case 'J':
                self->mRegion = 1;
                self->x3d6b0_ = 0;
                break;
            case 'W':
                self->mRegion = 3;
                self->x3d6b0_ = 0;
                break;
            }
            level = self->mTimes.mLevel;
            for (boss = 0; boss < kBosses; boss++) {
                times[boss] = CodeFrames(sTimes[boss]);
                flags[boss] = sFlags[boss] & 1;
            }
            SnakeStatus(0x2000000000ULL, 0);
            words[0] = times[0] | times[1] << 17;
            words[1] = times[1] >> 15 | times[2] << 2 | times[3] << 19;
            words[2] = times[3] >> 13 | times[4] << 4 | times[5] << 21;
            words[3] = times[5] >> 11 | times[6] << 6 | times[7] << 23;
            words[4] = times[7] >> 9 | times[8] << 8 | times[9] << 25;
            words[5] = times[9] >> 7 | flags[0] << 10 | flags[1] << 11 | flags[2] << 12 | flags[3] << 13 | flags[4] << 14 | flags[5] << 15 |
                       flags[6] << 16 | flags[7] << 17 | flags[8] << 18 | flags[9] << 19 | self->mRegion << 20 | (u32)(level + 1 << 22);
            PlayCodeScramble7(words);
            PlayCodeToText(words, self->mTimes.mCode, 13, kCodeLetters);
            self->mTimes.mCode[kCodeLetters] = 0;
            PlayCodeNoVowels((u8*)self->mTimes.mCode, kCodeLetters);
        }
        break;
    }
    case kPageAsk:
        self->mChoice = 3;
        self->mLayout = self->mLayouts[kLayoutTimes];
        self->mAsk.mChoice = value;
        switch (value) {
        case 0:
            MOVE(0xCD06ED);
            break;
        case 1:
            MOVE(0x1BBD66);
            break;
        }
        break;
    case kPagePick:
        self->mChoice = 4;
        self->mPick.mState = kSmallChooses;
        self->mPick.mChoice = value;
        self->mLayout = self->mLayouts[kLayoutMain];
        MOVE(kPickShown[value]);
        break;
    }
}

static const s32 kTagPictureNames[kTagRows][kTagPictures] = {
    {0xFB8F7E, 0x13D2D0, 0x191AD0, 0x99C2D8, 0x56D2D8},
    {0x3E01BF, 0x4B4622, 0x68C6E1, 0xB683B, 0x4B672D},
    {0x3E01C0, 0x4B4623, 0x68C6E2, 0xB683C, 0x4B672E},
    {0x3E01C1, 0x4B4624, 0x68C6E3, 0xB683D, 0x4B672F},
    {0x3E01C2, 0x4B4625, 0x68C6E4, 0xB683E, 0x4B6730},
    {0x3E01C3, 0x4B4626, 0x68C6E5, 0xB683F, 0x4B6731},
    {0x3E01C4, 0x4B4627, 0x68C6E6, 0xB6840, 0x4B6732},
    {0x3E01C5, 0x4B4628, 0x68C6FD, 0x6D0731, 0x4B6733},
    {0x3E01C6, 0x68C439, 0x68C6FE, 0x6D0732, 0x4B6734},
    {0x3E01C7, 0x68C43A, 0x68C6FF, 0x6D0733, 0x6CE5B9},
    {0xC03817, 0x68C43B, 0x68C700, 0x6D0734, 0x6CE5BA},
    {0xC03818, 0x68C43C, 0x68C701, 0x6D0735, 0x6CE5BB}
};

static s32 SpecialInit(SpecialMenu* self) {
    s32 i, k;

    self->mLayout = -1;
    self->mTimes.mLevel = 1;
    self->mWait = 0;
    self->mIsCardGone = 0;
    if (ScriptFind('d') != NULL) {
        self->mLayouts[0] = fn_7F2E4AE4(ScriptNextNumber(), 4, 0, 0);
        self->mLayouts[1] = fn_7F2E4AE4(ScriptNextNumber(), 4, 0, 0);
        self->mLayouts[2] = fn_7F2E4AE4(ScriptNextNumber(), 4, 0, 0);
    }
    fn_7F2E57F8(self->mLayouts[0]);
    fn_7F2E57F8(self->mLayouts[1]);
    fn_7F2E57F8(self->mLayouts[2]);
    fn_7F2E4B6C(self->mLayouts[kLayoutMain], self, MainLayoutEvent);
    fn_7F2E4B6C(self->mLayouts[kLayoutTimes], self, TimesLayoutEvent);
    fn_7F2E4B6C(self->mLayouts[kLayoutTags], self, TagsLayoutEvent);
    self->mScript = ScriptNumber('p', 0);
    self->mTags.mPercent = fn_7F2E4FB0(self->mLayouts[kLayoutTags], 0x8406D7);
    for (i = 0; i < kTagRows; i++) {
        for (k = 0; k < kTagPictures; k++) {
            self->mTags.mRows[i][k] = fn_7F2E4FB0(self->mLayouts[kLayoutTags], kTagPictureNames[i][k]);
        }
    }
    if (gState->x15b2_ & 1) {
        self->x90_[0] = fn_7F2E4FB0(self->mLayouts[0], 0xFF7464);
        self->x90_[1] = fn_7F2E4FB0(self->mLayouts[1], 0xFF7464);
        self->x90_[2] = fn_7F2E4FB0(self->mLayouts[2], 0xFF7464);
        self->x9c_[0] = fn_7F2E4FB0(self->mLayouts[0], 0x94A81D);
        self->x9c_[1] = fn_7F2E4FB0(self->mLayouts[1], 0x94A81D);
        self->x9c_[2] = fn_7F2E4FB0(self->mLayouts[2], 0x94A81D);
    }
    self->mAlbum.mTitleLine = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0x9FE481);
    self->mAlbum.mTitleShade = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0x61013C);
    self->mAlbum.x297f0_ = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0xD51E18);
    self->mAlbum.mTitleBox = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0xBC2874);
    self->mAlbum.mPlaceFrame = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0x490C68);
    self->mAlbum.mPlacePicture = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0xD67DF2);
    self->mAlbum.mRed = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0x3716F2);
    self->mAlbum.mGreen = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0x4C3074);
    self->mAlbum.mBlue = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0x5D3432);
    self->mAlbum.mFileParts[0] = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0xBC2874);
    self->mAlbum.mFileParts[1] = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0x949711);
    self->mAlbum.mFileParts[2] = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0xBB3B70);
    self->mAlbum.mFileParts[3] = fn_7F2E4FB0(self->mLayouts[kLayoutMain], 0xDDF125);
    self->mHasNoFiles = 0;
    return fn_7F319320(&self->mBox, &self->mTextKind);
}

/* The places that photos can show, from the stage's texts; how many there are. */
static s32 PlacesRead(PhotoPlace* places, s32 withImages) {
    PhotoPlace* place = places;
    s32 count = 0;
    char* at = StageText(0x6F289C, 0);

    if (at != NULL) {
        ScriptGoOnAt(at);
        while ((at = ScriptMore()) != NULL) {
            s32 image = ScriptValue(at);

            if (withImages != 0) {
                TextureFindImageIn(0xA5CADA, image, &place->mImage);
            }
            place->mStory = ScriptNextNumber();
            place->mPlace.x = ScriptNextNumber();
            place->mPlace.y = ScriptNextNumber();
            place->mPlace.z = ScriptNextNumber();
            place->mAngles.x = ScriptNextNumber();
            place->mAngles.y = ScriptNextNumber();
            place->mAngles.z = ScriptNextNumber();
            place->mAngles.w = 1;
            place->mRadius = ScriptNextNumber();
            place++;
            count++;
        }
    }
    return count;
}

void* NewSpecialMenu(s32 name) {
    SpecialMenu* self = ActorNew(6, 0x2000, sizeof(SpecialMenu), 0);

    if (self != NULL) {
        self->mName = name;
        ActorSetFuncs(self, (ActorFunc)SpecialUpdate, (ActorFunc)SpecialEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorEndOn(self, name);
        SpecialInit(self);
        fn_7F318E44(&self->mTagsMenu, &self->mCard, &self->mPad, 'g');
        fn_7F318E70(&self->mTagsMenu, self->mLayouts[kLayoutTags], self->mQueue, &self->mQueueWrite, &self->mQueueRead, &lbl_7F468460, 1, 9, 1);
        fn_7F318EE8(&self->mTagsMenu, fn_7F3147A8, 1);
        fn_7F318E44(&self->mAlbumMenu, &self->mCard, &self->mPad, 'p');
        fn_7F318E70(&self->mAlbumMenu, self->mLayouts[kLayoutMain], self->mQueue, &self->mQueueWrite, &self->mQueueRead, &lbl_7F4685A0, 1, 10, 10);
        fn_7F318EE8(&self->mAlbumMenu, fn_7F314578, 0);
        SpecialBegin(self);
        if ((self->mWindow = fn_7F19CF4C()) == NULL) {
            ActorEnd(self);
            return NULL;
        }
        CardBegin(&self->mCard);
        self->mPixels = GV_AllocMemory(kPixelsSize);
        GameStatusSet(0x200);
        TagsRead(&self->mTags);
        self->mAlbum.mPlaceCount = PlacesRead(self->mAlbum.mPlaces, 1);
        TextureFindImageIn(0xA5CADA, 0xFD94A3, &self->mAlbum.mBrokenImage);
        TitleSend(kTitleFadeOut);
    }
    return self;
}

void BossTimesSet(char* at) {
    s32 i;

    for (i = 0; i < kBosses; i++) {
        sTimes[i] = ScriptNumber('a' + i, 0);
        sFlags[i] = ScriptNumber('k' + i, 0);
    }
}
