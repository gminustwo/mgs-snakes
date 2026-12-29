#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Game/Layout.h"
#include "Game/Picture.h"
#include "Game/PlayCode.h"
#include "Game/SoundPlace.h"
#include "Game/SpecialMenu.h"
#include "Game/StatusSet.h"
#include "Sdk/DVD.h"

/* What the game shows when it is won: how long it took, what was used up, the rank that gives, and a code with all of that. (What the
   counts are is guessed from the rules for the ranks.) */

/* PlayResult.mState */
enum {
    kResultShown,                   /* waits for a button */
    kResultNext,
    kResultSecond,                  /* waits again */
    kResultAsks,
    kResultChoice,                  /* the player chooses between two answers */
    kResultDone
};

enum { kAnswerYes = 0, kAnswerNo = 1 };     /* a guess which is which */

/* names of the layout and its movements */
enum {
    kResultLayout = 0x7BBE5,
    kMoveBegin = 0xB68EF8,
    kMoveLeave = 0x55FE44,
    kMoveNext = 0x622B5E,
    kMoveAsk = 0x1C2253,
    kMoveChoice = 0x9DAD47,
    kMoveChosen = 0xFAA8C1,
    kMoveToYes = 0x5A5685,
    kMoveToNo = 0x5FF838
};

enum { kCodeLetters = 27, kPrizeCount = 3 };

typedef struct PlayResult {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mScript;                    /* 0x34  the script's function that is told the answer; 0, 1: none */
    s32 mLayout;                    /* 0x38 */
    s32 mMove;                      /* 0x3C  the movement that comes next, or 0 */
    s32 mIsMoving;                  /* 0x40 */
    s32 mState;                     /* 0x44 */
    s32 x48_;
    u32 mCode[4];                   /* 0x4C  from the script */
    char mText[kCodeLetters + 1];   /* 0x5C  the same to read */
    s32 mPrizes;                    /* 0x78  bits: the things that were won (a guess) */
    s32 mAnswer;                    /* 0x7C */
    s32 mRank;                      /* 0x80 */
    s32 mDifficulty;                /* 0x84  0 the easiest, 4 */
    s32 mHours;                     /* 0x88 */
    s32 mMinutes;                   /* 0x8C */
    s32 mSeconds;                   /* 0x90 */
    s32 mSaves;                     /* 0x94 */
    s32 mContinues;                 /* 0x98 */
    s32 mAlerts;                    /* 0x9C */
    s32 mKills;                     /* 0xA0 */
    s32 mRations;                   /* 0xA4 */
} PlayResult;
CHECK_SIZEOF(PlayResult, 0xA8);

enum { kRankKinds = 17 };

/* By difficulty: the two easiest have the same ones. */
static const s8 kRanks[4][kRankKinds] = {
    {-1, 0, 4, 24, 8, 12, 16, 20, 28, 36, 40, 32, 36, 44, 32, 36, 44},
    {-1, 1, 5, 25, 9, 13, 17, 21, 29, 37, 41, 33, 37, 45, 33, 37, 45},
    {-1, 2, 6, 26, 10, 14, 18, 22, 30, 38, 42, 34, 38, 46, 34, 38, 46},
    {3, 2, 7, 27, 11, 15, 19, 23, 31, 39, 43, 35, 39, 47, 35, 39, 47}
};

s32 fn_7F2F86CC(void);

/* 0xF5FFEF in gAllActors, though it is only a number for the script: the option's value in units of 900. */
s32 fn_7F2F86CC(void) {
    return ScriptNextNumber() / 900;
}

static void ResultFindRank(PlayResult* self) {
    s32 kind;

    if (self->mHours <= 2 && self->mContinues == 0 && (gState->mFlags & 0x800) && self->mKills <= 0 && self->mRations <= 1 &&
        gState->mDifficulty == 50) {
        kind = 0;
    } else if (self->mHours <= 2 && self->mContinues == 0 && self->mAlerts <= 10 && self->mKills <= 0 && self->mRations <= 1) {
        kind = 1;
    } else if (self->mHours == 2 && self->mMinutes <= 29 || self->mHours <= 1) {
        kind = 2;
    } else if (self->mKills >= 250) {
        if (self->mHours >= 18 && self->mSaves >= 80 && self->mRations >= 130) {
            kind = 3;
        } else {
            kind = 4;
        }
    } else if (self->mRations >= 130) {
        kind = 5;
    } else if (self->mSaves >= 80) {
        kind = 6;
    } else if (self->mHours >= 18) {
        kind = 7;
    } else if (self->mAlerts <= 30) {
        if (self->mKills >= 62) {
            kind = 8;
        } else if (self->mKills >= 18) {
            kind = 9;
        } else {
            kind = 10;
        }
    } else if (self->mAlerts <= 55) {
        if (self->mKills >= 162) {
            kind = 11;
        } else if (self->mKills >= 52) {
            kind = 12;
        } else {
            kind = 13;
        }
    } else {
        if (self->mKills >= 93) {
            kind = 14;
        } else if (self->mKills >= 59) {
            kind = 15;
        } else {
            kind = 16;
        }
    }
    self->mRank = kRanks[self->mDifficulty > 0 ? self->mDifficulty - 1 : 0][kind];
}

static void ResultTell(s32 function, s32 answer) {
    s32 values[1];
    ScriptArgs args;

    if (function == 0) {
        return;
    }
    if (function == 1) {
        return;
    }
    values[0] = answer;
    args.mCount = 1;
    args.mValues = values;
    ScriptCall(function, &args);
}

static void ResultRun(PlayResult* self) {
    switch (self->mState) {
    case kResultShown:
        if (GvPads[0].mPressed & (0x100000 | kPadSquare)) {
            self->mMove = kMoveLeave;
            if (self->mPrizes != 0) {
                self->mState = kResultNext;
            } else {
                self->mState = kResultDone;
            }
        }
        break;
    case kResultNext:
        self->mMove = kMoveNext;
        self->mState = kResultSecond;
        break;
    case kResultSecond:
        if (GvPads[0].mPressed & (0x100000 | kPadSquare)) {
            self->mMove = kMoveAsk;
            self->mState = kResultAsks;
        }
        break;
    case kResultAsks:
        self->mMove = kMoveChoice;
        self->mState = kResultChoice;
        break;
    case kResultChoice:
        switch (GvPads[0].mPressed & (0x100000 | kPadSquare | kPadLeft | kPadRight)) {
        case kPadSquare:
        case 0x100000:
            SoundPlay(0x20, 0x3F, 0xF9);
            self->mMove = kMoveChosen;
            self->mState = kResultDone;
            break;
        case kPadLeft:
            SoundPlay(0x20, 0x3F, 0xF8);
            if (self->mAnswer != kAnswerYes) {
                self->mMove = kMoveToYes;
                self->mAnswer = kAnswerYes;
            }
            break;
        case kPadRight:
            SoundPlay(0x20, 0x3F, 0xF8);
            if (self->mAnswer != kAnswerNo) {
                self->mMove = kMoveToNo;
                self->mAnswer = kAnswerNo;
            }
            break;
        }
        break;
    case kResultDone:
        ActorEnd(self);
        ResultTell(self->mScript, self->mAnswer);
        break;
    }
}

static void ResultUpdate(PlayResult* self) {
    if (self->mLayout >= 0) {
        if (fn_7F2E50A0(self->mLayout) == 0) {
            self->mIsMoving = 0;
            if (self->mMove != 0) {
                fn_7F2E4C98(self->mLayout, self->mMove);
                self->mMove = 0;
                self->mIsMoving = 1;
            }
        } else {
            self->mIsMoving = 1;
        }
    } else {
        self->mIsMoving = 0;
    }
    if (self->mIsMoving == 0) {
        ResultRun(self);
    }
}

static const s32 kPrizes[kPrizeCount] = {0x881D5F, 0x881D60, 0x881D61};

/* The pictures of the layout get what they show: the parts of a texture with all the pictures of one kind side by side or below each other. */
static void ResultFill(void* data, s32 event) {
    PlayResult* self = data;
    Picture* picture;
    s32 language;
    s32 i, k;

    picture = fn_7F2E4FB0(self->mLayout, 0x7D317D);
    PictureSetText(picture, self->mText, &lbl_7F468460, 1);
    PictureSpreadAlpha(picture);
    picture = fn_7F2E4FB0(self->mLayout, 0x1B214E);
    picture->mPart.mTop = picture->mPart.mHeight * (self->mDifficulty + (fn_8004DB8C()->mGame[3] == 'J' ? 5 : 0));
    PictureSetNumber(fn_7F2E4FB0(self->mLayout, 0xC81B1F), self->mHours, &lbl_7F4685A0, 1);
    PictureSetNumber(fn_7F2E4FB0(self->mLayout, 0xC81B21), self->mMinutes, &lbl_7F4685A0, 1);
    PictureSetNumber(fn_7F2E4FB0(self->mLayout, 0xC81B23), self->mSeconds, &lbl_7F4685A0, 1);
    PictureSetNumber(fn_7F2E4FB0(self->mLayout, 0xE10444), self->mSaves, &lbl_7F4685A0, 1);
    PictureSetNumber(fn_7F2E4FB0(self->mLayout, 0x7B2514), self->mContinues, &lbl_7F4685A0, 1);
    PictureSetNumber(fn_7F2E4FB0(self->mLayout, 0x4E988), self->mAlerts, &lbl_7F4685A0, 1);
    PictureSetNumber(fn_7F2E4FB0(self->mLayout, 0x2CD07B), self->mKills, &lbl_7F4685A0, 1);
    PictureSetNumber(fn_7F2E4FB0(self->mLayout, 0xB61A13), self->mRations, &lbl_7F4685A0, 1);
    for (i = 0x2C4F5B; i <= 0x2C4F5E; i++) {
        picture = fn_7F2E4FB0(self->mLayout, i);
        picture->mPart.mTop = picture->mPart.mHeight * self->mRank;
    }
    language = fn_7F30B6A4();
    picture = fn_7F2E4FB0(self->mLayout, 0x84C3FD);
    picture->mPart.mTop = picture->mPart.mHeight * language;
    picture = fn_7F2E4FB0(self->mLayout, 0x6131DC);
    picture->mPart.mTop = picture->mPart.mHeight * language;
    picture = fn_7F2E4FB0(self->mLayout, 0x2113AE);
    picture->mPart.mTop = picture->mPart.mHeight * language;
    for (i = 0, k = 0; i < kPrizeCount; i++) {
        if (self->mPrizes & 1 << i) {
            picture = fn_7F2E4FB0(self->mLayout, kPrizes[k]);
            k++;
            picture->mPart.mTop = picture->mChild->mPart.mTop = picture->mPart.mHeight * (i + language * 3);
        }
    }
    for (; k < kPrizeCount; k++) {
        fn_7F2E4FB0(self->mLayout, kPrizes[k])->mFlags |= kPictureUnseen;
    }
}

static void ResultEnd(PlayResult* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static void ResultInit(PlayResult* self) {
    s32 seconds;
    s32 i;

    seconds = gState->mFrames / 60;
    seconds = seconds < 359999 ? seconds : 359999;
    self->mScript = ScriptNumber('p', 0);
    if (ScriptFind('c') != NULL) {
        for (i = 0; i < 4; i++) {
            self->mCode[i] = ScriptNextNumber();
        }
    }
    if (ScriptFind('i') != NULL) {
        for (i = 0; i < kPrizeCount; i++) {
            if (ScriptNextNumber() != 0) {
                self->mPrizes |= 1 << i;
            }
        }
    }
    self->mLayout = fn_7F2E4AE4(kResultLayout, 4, 0, 0);
    fn_7F2E4B6C(self->mLayout, self, ResultFill);
    fn_7F2E57F8(self->mLayout);
    self->mMove = kMoveBegin;
    self->mDifficulty = gState->mDifficulty / 10 - 1;
    self->mSeconds = seconds % 60;
    self->mMinutes = seconds / 60 % 60;
    self->mHours = seconds / 3600;
    self->mSaves = gState->mSaves <= 99 ? gState->mSaves : 99;
    self->mContinues = gState->x158_ <= 99 ? gState->x158_ : 99;
    self->mAlerts = gState->x16a_ <= 99 ? gState->x16a_ : 99;
    self->mKills = gState->x16c_ <= 999 ? gState->x16c_ : 999;
    self->mRations = gState->x15b8_[0] <= 999 ? gState->x15b8_[0] : 999;
    ResultFindRank(self);
}

void* NewPlayResult(s32 name) {
    PlayResult* self = ActorNew(6, 0x2000, sizeof(PlayResult), 0);

    if (self != NULL) {
        self->mName = name;
        ActorSetFuncs(self, (ActorFunc)ResultUpdate, (ActorFunc)ResultEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorEndOn(self, name);
        ResultInit(self);
        PlayCodeScramble4(self->mCode);
        PlayCodeToText(self->mCode, self->mText, 8, kCodeLetters);
        self->mText[kCodeLetters] = 0;
        PlayCodeNoVowels((u8*)self->mText, kCodeLetters);
        GameStatusSet(0x200);
    }
    return self;
}
