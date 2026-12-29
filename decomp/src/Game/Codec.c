#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/DiscReader.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Thread.h"
#include "Engine/gcn_dgd.h"
#include "Game/CardMenu.h"
#include "Game/Codec.h"
#include "Game/CodecFace.h"
#include "Game/CodecFiles.h"
#include "Game/CodecParts.h"
#include "Game/CodecPlay.h"
#include "Game/CodecPress.h"
#include "Game/CodecScreen.h"
#include "Game/CodecScript.h"
#include "Game/CodecText.h"
#include "Game/CodecTools.h"
#include "Game/DataFiles.h"
#include "Game/DataRead.h"
#include "Game/DemoEffects.h"
#include "Game/Font.h"
#include "Game/HudFlags.h"
#include "Game/Layout.h"
#include "Game/LipSync.h"
#include "Game/MotionStream.h"
#include "Game/PadVibration.h"
#include "Game/Picture.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StreamPlayer.h"
#include "Game/StreamSound.h"
#include "Game/Texts.h"
#include "Sound/Driver.h"
#include "Sound/Voice.h"

/* The codec. The task waits for a call, or for the player to press Select; then it closes in on Snake, opens the screen, finds who answers,
   lets the conversation's script run (Game/CodecScript.c) and does what that asks for, and goes back to the game. What it is doing now is
   a function in mAct, and mStep is how far that has come. Times are 1/300 s, 6 a frame. Most names are guesses. */

typedef struct Codec Codec;
typedef void (*CodecAct)(Codec* self);

enum {                              /* mMode */
    kCodecClosed = 0,
    kCodecByPlayer = 1,
    kCodecOffer = 2,                /* somebody calls: ten seconds to answer */
    kCodecCall = 3,                 /* one second, then it opens by itself */
    kCodecAtOnce = 4
};

enum {                              /* mRing: the sign that somebody calls */
    kRingNone, kRingStart, kRingComes, kRingStays, kRingGo, kRingGoes, kRingClose, kRingSound
};

enum { kFirstFrequency = 14000, kLastFrequency = 14199 };
enum { kBlack = 0x80, kBlackStep = 3, kDarkens = 0x89 };
enum { kSoundPlace = 63 };
enum { kNoLayout = -1 };
enum { kSignPicture = 0x2A4634, kUsualMotions = 0xC13A4E };

struct Codec {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    Pad* mPad;                      /* 0x034 */
    CodecAct mAct;                  /* 0x038 */
    CodecOrder mOrder;              /* 0x03C  what the script wants */
    s32 mStep;                      /* 0x078  of mAct */
    s32 mTime;                      /* 0x07C */
    s8 mMode;                       /* 0x080 */
    s16 mFrequency;                 /* 0x082 */
    s16 mListed;                    /* 0x084  the frequency chosen in the list, -1: none */
    s32 mPlace;                     /* 0x088  of the conversation: where in the file and how long */
    s32 mProc;                      /* 0x08C  the script's function that is called at the end */
    s32 mMotions;                   /* 0x090 */
    s32 mPlayer;                    /* 0x094  see kCodecPlayer */
    s32 mHeld;                      /* 0x098  how long the direction has been held */
    s32 mDirection;                 /* 0x09C  -1, 1 */
    s32 xa0_;
    CodecText mText;                /* 0x0A4 */
    void* mScreen;                  /* 0x16C  Game/CodecScreen.c */
    s32 x170_;
    s32 mMovie;                     /* 0x174  1: it was asked for, 2: it comes, 3: it is over, 4: it goes, 5: it was cut off */
    s32 mWaited;                    /* 0x178 */
    s32 mVoice;                     /* 0x17C  numbers of streams */
    s32 mMovieStream;               /* 0x180 */
    s32 mWasSaid;                   /* 0x184  CodecIsSaid() a frame ago */
    s32 mWait;                      /* 0x188 */
    s32 mAlpha;                     /* 0x18C  of mBlack: 0 is black, 128 the picture */
    void* mFaces[kCodecFaces];      /* 0x190 */
    s8 mLeaves;                     /* 0x198  the player has had enough */
    s32 mSelected;                  /* 0x19C  a line of the list */
    s32 mIsChosen;                  /* 0x1A0 */
    s32 mListCount;                 /* 0x1A4 */
    char* mNext;                    /* 0x1A8  the option "T": the next conversations, a frequency and a place each */
    s32 mIsQuiet;                   /* 0x1AC  the option "C": no sound between them */
    s32 mNextFrequency;             /* 0x1B0 */
    s32 mNextPlace;                 /* 0x1B4 */
    s32 mAnswerCount;               /* 0x1B8 */
    char** mAnswers;                /* 0x1BC */
    s32 mAnswer;                    /* 0x1C0 */
    s32 mAnswerShown;               /* 0x1C4 */
    s32 mDelay;                     /* 0x1C8 */
    MantisPicture* mBlack;          /* 0x1CC  over everything */
    s32 mTargets[kCodecFaces];      /* 0x1D0 */
    s32 mLayout;                    /* 0x1D8  of the sign */
    s32 mRing;                      /* 0x1DC */
    s32 mStays;                     /* 0x1E0  names of its movements */
    s32 mRingTime;                  /* 0x1E4 */
    s32 mRingKind;                  /* 0x1E8 */
    s32 mComes[2];                  /* 0x1EC */
    s32 mGoes[2];                   /* 0x1F4 */
    s32 mIsShown;                   /* 0x1FC  see kCodecShow */
    s32 mStarted;                   /* 0x200  frames, up to 4 */
    s32 mSaveResult;                /* 0x204 */
    s32 mSaveStep;                  /* 0x208 */
    s32 mRings;                     /* 0x20C */
    void* mReserve;                 /* 0x210  memory that is held for a moment, so that there is that much */
    s32 x214_;
    s8 mHasMoving[kCodecFaces];     /* 0x218  its face comes from Game/CodecChange.c */
    s32 mLocks;                     /* 0x21C  no calls while it isn't 0 */
    s8 mWaitsForTalk : 1;           /* 0x220 */
    s8 mBeginsBlack : 1;            /* the option "f": 16 */
    s8 mEndsBlack : 1;              /* 32 */
    s8 mFadesIn : 1;                /* 1 */
    s8 mFadesOut : 1;               /* 2 */
    s8 mOpens : 1;                  /* 4 */
    s8 mCloses : 1;                 /* 8 */
    s8 mIsSkipped : 1;
    s8 mVoicePlays : 1;             /* 0x221 */
    s8 mMoviePlays : 1;
    s8 mWinds : 1;                  /* the talk is wound on */
    s8 mHasPress : 1;               /* the actor of Game/CodecPress.c is there */
    s8 mIsPressOff : 1;
    s8 mSaves : 1;
    s8 mGoesOn : 1;                 /* to mNextFrequency */
    s8 mMarksSound : 1;             /* the option "s" */
    s8 mHasMarked : 1;              /* 0x222 */
    s8 mIsAnswered : 1;
    s8 mIsSilent : 1;               /* the option "f": 64 */
    s8 mHasNoSign : 1;              /* 128 */
    s8 mSignShown : 1;
    s8 mBrightens : 1;
};
CHECK_OFFSETOF(Codec, mText, 0xA4);
CHECK_OFFSETOF(Codec, mBlack, 0x1CC);
CHECK_SIZEOF(Codec, 0x224);

static s32 sFrequency = kFirstFrequency;                    /* 7F47CC90  the last one */
static s32 sTalkedTo = -1;                                  /* 7F47CC94  the one of the last conversation */
static s32 sTalks;                                          /* 80573078  since the codec was opened */
static struct CodecZoom* sZoom;                             /* 8057307C */
static Codec* sCodec;                                       /* 80573080 */

static void CodecActWait(Codec* self);
static void CodecActTalk(Codec* self);
static void CodecActEnd(Codec* self);
static void CodecActScript(Codec* self);
static void CodecSetAct(Codec* self, CodecAct act);
static void CodecBlackNew(Codec* self);
static s32 CodecDarken(Codec* self);
static s32 CodecBrighten(Codec* self);
static void CodecAnswer(Codec* self, s32 result);

static void CodecOpenSave(Codec* self) {
    void* menu;

    if (gState->mFlags & 0x1000) {
        menu = fn_7F319718(0xE63830, 0x9DEED4);
    } else {
        menu = fn_7F319718(0x76372D, 0x9DEED4);
    }
    ActorLink(self, menu);
}

/* The screen goes black and the menu comes, then back. 1: done */
static s32 CodecSave(Codec* self) {
    s32 isDone = 0;

    switch (self->mSaveStep) {
    case 0:
        CodecBlackNew(self);
        CodecTextHide(&self->mText);
        self->mSaveStep = 1;
        break;
    case 1:
        if (CodecDarken(self) == 0) {
            CodecScreenSetShown(0);
            gChannels[2].mFlags = 0;
            gChannels[3].mFlags = 0;
            self->mSaveStep = 2;
            CodecOpenSave(self);
            self->mDelay = 5;
        }
        break;
    case 2:
        if (--self->mDelay == 0) {
            self->mSaveStep = 3;
        }
        break;
    case 3:
        fn_7F2E18D4(self->mBlack);
        self->mBlack = NULL;
        self->mSaveStep = 4;
        break;
    case 4:
        if (!self->mSaves) {
            CodecBlackNew(self);
            self->mAlpha = 0;
            self->mBlack->a = self->mAlpha;
            CodecBrighten(self);
            gChannels[2].mFlags = 1;
            gChannels[3].mFlags = 1;
            CodecScreenSetShown(1);
            self->mSaveStep = 5;
        }
        break;
    case 5:
        if (CodecBrighten(self) == 0) {
            self->mSaveStep = 6;
            fn_7F2E18D4(self->mBlack);
            self->mBlack = NULL;
            CodecTextShow(&self->mText, NULL);
            CodecTextHide(&self->mText);
        }
        break;
    case 6:
        isDone = 1;
        break;
    }
    return isDone;
}

s32 fn_7F18DB28(void) {
    return sTalkedTo;
}

s32 fn_7F18DB38(void) {
    return sTalks;
}

void fn_7F18DB48(s32 side, void* face) {
    sCodec->mFaces[side] = face;
}

static void CodecBlackNew(Codec* self) {
    self->mAlpha = kBlack;
    if (self->mBlack != NULL) {
        fn_7F2E18D4(self->mBlack);
    }
    self->mBlack = fn_7F2E17D4(kPictureTexture, 4, NULL);
    self->mBlack->mAlpha = kDarkens;
    fn_7F2E1578(self->mBlack, 7);
    self->mBlack->mFlags |= 0x2001;
    fn_7F2E1D00(self->mBlack, 512.0f, 384.0f);
    self->mBlack->r = 0x80;
    self->mBlack->g = 0x80;
    self->mBlack->b = 0x80;
    self->mBlack->a = self->mAlpha;
    self->mBlack->mFlags &= ~kPictureUnseen;
    self->mWait = 50;
}

/* These two return 0 when it is done. */
static s32 CodecDarken(Codec* self) {
    self->mAlpha -= kBlackStep;
    if (self->mAlpha < 0) {
        self->mAlpha = 0;
    }
    self->mBlack->mAlpha = kDarkens;
    self->mBlack->a = self->mAlpha;
    return self->mAlpha > 0;
}

static s32 CodecBrighten(Codec* self) {
    self->mAlpha += kBlackStep;
    if (self->mAlpha >= kBlack) {
        self->mAlpha = kBlack;
    }
    self->mBlack->mAlpha = kDarkens;
    self->mBlack->a = self->mAlpha;
    return self->mAlpha < kBlack;
}

static void CodecEndFaces(Codec* self) {
    s32 i;

    ActorSendToChildren(self, 0x70, 0);
    for (i = 0; i < kCodecFaces; i++) {
        if (self->mFaces[i] != NULL) {
            ActorEnd(self->mFaces[i]);
            self->mFaces[i] = NULL;
        }
    }
}

static void CodecEndClosedFaces(Codec* self) {
    s32 i;

    for (i = 0; i < kCodecFaces; i++) {
        if (self->mFaces[i] != NULL && fn_7F19F338(self->mFaces[i])) {
            ActorEnd(self->mFaces[i]);
            self->mFaces[i] = NULL;
        }
    }
}

static void CodecNothing(Codec* self) {
}

static void CodecResetHeld(Codec* self) {
    self->mHeld = 0;
    self->mDirection = 0;
}

/* The list of the saved frequencies */
static void CodecActList(Codec* self) {
    s32 line;

    switch (self->mStep) {
    case 0:
        CodecTextHide(&self->mText);
        CodecScreenShowList(self->mSelected);
        SoundPlay(0, kSoundPlace, 0x8D);
        self->mStep = 1;
        break;
    case 1:
        if (fn_7F194C28() == 0) {
            self->mSelected = gCodecMemoryLine;
            if (self->mSelected < 0) {
                self->mSelected = 0;
            }
            self->mListCount = CodecMemoryCount();
            if (self->mListCount > 0) {
                self->mListed = CodecMemoryFrequency(self->mSelected);
            } else {
                self->mListed = -1;
            }
            self->mStep = 2;
        }
        break;
    case 2:
        if (self->mPad->mPressed & kPadDirections) {
            line = self->mSelected;
            SoundPlay(0, kSoundPlace, 0x5B);
            if (self->mListCount > 0) {
                if (self->mPad->mPressed & (kPadLeft | kPadRight)) {
                    line ^= 1;
                    if (CodecScreenChoose(line) == 0) {
                        self->mSelected = line;
                        self->mListed = CodecMemoryFrequency(line);
                        break;
                    }
                }
                if (self->mPad->mPressed & kPadUp) {
                    line -= 2;
                    line &= 7;
                    while (CodecScreenChoose(line) != 0) {
                        line ^= 1;
                        if (CodecScreenChoose(line) == 0) {
                            break;
                        }
                        line ^= 1;
                        line -= 2;
                        line &= 7;
                    }
                    self->mSelected = line;
                    self->mListed = CodecMemoryFrequency(line);
                    break;
                } else if (self->mPad->mPressed & kPadDown) {
                    line += 2;
                    line &= 7;
                    while (CodecScreenChoose(line) != 0) {
                        line ^= 1;
                        if (CodecScreenChoose(line) == 0) {
                            break;
                        }
                        line ^= 1;
                        line += 2;
                        line &= 7;
                    }
                    self->mSelected = line;
                    self->mListed = CodecMemoryFrequency(line);
                    break;
                }
            }
        }
        if (self->mPad->mPressed & kPadSquare) {
            self->mStep = 3;
            if (self->mListCount > 0) {
                gCodecMemoryLine = self->mSelected;
                self->mIsChosen = 1;
                self->mFrequency = self->mListed;
                CodecScreenSetFrequency(self->mFrequency);
            } else {
                self->mIsChosen = 0;
                SoundPlay(0, kSoundPlace, 0x5A);
            }
            CodecScreenHideList();
        }
        if (self->mPad->mPressed & kPadCircle) {
            if (self->mListCount > 0) {
                gCodecMemoryLine = self->mSelected;
            }
            self->mStep = 3;
            self->mIsChosen = 0;
            CodecScreenHideList();
            SoundPlay(0, kSoundPlace, 0x5A);
        }
        if (self->mPad->mButtons & kPadSelect) {
            CodecScreenHideList();
            self->mStep = 4;
        }
        break;
    case 3:
        if (fn_7F194C28() == 0) {
            CodecTextUnhide(&self->mText);
            CodecSetAct(self, CodecActTalk);
            CodecScreenSetFrequency(self->mFrequency);
            if (self->mIsChosen) {
                self->mStep = 3;
                if (self->mMode != kCodecByPlayer) {
                    SoundPlay(0, kSoundPlace, 0x5D);
                }
                self->mWaited = 0;
            }
        }
        break;
    case 4:
        if (fn_7F194C28() == 0) {
            self->mLeaves = 1;
            CodecTextUnhide(&self->mText);
            CodecScreenSetFrequency(self->mFrequency);
            CodecSetAct(self, CodecActEnd);
        }
        break;
    }
}

static void CodecSetAct(Codec* self, CodecAct act) {
    self->mAct = act;
    self->mStep = 0;
}

enum { kTuneNothing, kTuneCall, kTuneLeave };

static s32 CodecTune(Codec* self) {
    s32 lights = 0;
    s32 direction;

    if (self->mPad->mPressed & kPadDown) {
        CodecSetAct(self, CodecActList);
        return kTuneNothing;
    }
    if (self->mPad->mPressed & (kPadSelect | kPadCircle)) {
        CodecScreenButtons(0);
        return kTuneLeave;
    }
    if (self->mPad->mPressed & (kPadUp | kPadSquare)) {
        CodecScreenButtons(0);
        return kTuneCall;
    }
    if (self->mPad->mButtons & (kPadLeft | kPadRight)) {
        if (self->mPad->mButtons & kPadLeft) {
            lights |= 0x50;
            direction = -1;
        } else {
            direction = 1;
            lights |= 0x60;
        }
        if (self->mDirection == direction) {
            if (self->mHeld >= 30 && direction != 0) {
                SoundPlay(0, kSoundPlace, 0x60);
                self->mFrequency += direction;
            }
            self->mHeld++;
        } else {
            SoundPlay(0, kSoundPlace, 0x60);
            self->mFrequency += direction;
            self->mDirection = direction;
            self->mHeld = 0;
        }
        if (self->mFrequency > kLastFrequency) {
            self->mFrequency = kFirstFrequency;
        } else if (self->mFrequency < kFirstFrequency) {
            self->mFrequency = kLastFrequency;
        }
    } else {
        self->mDirection = 0;
        self->mHeld = 0;
    }
    CodecScreenButtons(lights);
    return kTuneNothing;
}

/* The highest byte of a place is how many times 8 KB, less one; the rest is where it begins, in 16 bytes. */
static void CodecReadScript(Codec* self, s32 place) {
    s32 size;
    s32 offset;
    char* memory;

    sFrequency = self->mFrequency;
    size = (((u32)place >> 24) + 1) << 13;
    memory = CodecAlloc(size);
    self->mOrder.mMemory = memory;
    offset = (place & 0xFFFFFF) << 4;
    self->mOrder.mScript = memory + offset % 2048;
    DataRead(1, offset / 2048, size, memory);
}

static s32 CodecIsScriptRead(Codec* self) {
    return DataReadStatus() <= 0;
}

static void CodecStartScript(Codec* self) {
    self->mOrder.mStack = CodecAlloc(0x4000);
    self->mOrder.mStackSize = 0x4000;
    CodecScriptStart(&self->mOrder);
}

static s32 CodecScriptRuns(Codec* self) {
    return fn_8000D778(self->mOrder.mThread, 0);
}

static void CodecFreeScript(Codec* self) {
    CodecFree(self->mOrder.mStack);
    CodecFree(self->mOrder.mMemory);
}

#define CODEC_RING(self)                                                                                                        \
    if (!(gPause & 2)) {                                                                                                        \
        (self)->mRingTime -= 6;                                                                                                 \
        if ((self)->mRingTime < 0) {                                                                                            \
            (self)->mRingTime = 360;                                                                                            \
            if ((self)->mRings < 4 && !(self)->mIsSilent) {                                                                     \
                SoundPlay(0, kSoundPlace, 0x58);                                                                                \
                (self)->mRings++;                                                                                               \
            }                                                                                                                   \
        }                                                                                                                       \
    }

static void CodecUpdateSign(Codec* self) {
    struct LayoutShape* shape;

    if (gPause & 1) {
        return;
    }
    switch (self->mRing) {
    case kRingNone:
        break;
    case kRingStart:
        self->mRings = 0;
        if (self->mHasNoSign) {
            if (self->mLayout >= 0) {
                fn_7F2E4C28(self->mLayout);
                fn_7F2E4F04(self->mLayout);
                self->mLayout = kNoLayout;
            }
            self->mRing = kRingSound;
            self->mRingTime = 0;
            break;
        }
        if (self->mLayout < 0) {
            self->mLayout = fn_7F2E4A7C(0x3311EC, 4, 0, 0, 3);
            if (self->mLayout < 0) {
                break;
            }
        } else if (fn_7F2E50A0(self->mLayout) == kLayoutMoves) {
            fn_7F2E4C28(self->mLayout);
        }
        fn_7F2E4C98(self->mLayout, self->mComes[self->mRingKind]);
        shape = fn_7F2E5028(self->mLayout, 0x773672);
        if (shape != NULL) {
            fn_7F2E5104(shape, 0x927BC4, 0x927BC4, 1.0f);
        }
        shape = fn_7F2E5028(self->mLayout, kSignPicture);
        if (shape != NULL) {
            fn_7F2E5104(shape, 0x927BC4, 0x927BC4, 1.0f);
        }
        self->mRing = kRingComes;
        self->mRingTime = 0;
        break;
    case kRingComes:
        CODEC_RING(self)
        if (fn_7F2E50A0(self->mLayout) != kLayoutMoves) {
            fn_7F2E4C98(self->mLayout, self->mStays);
            self->mRing = kRingStays;
        }
        break;
    case kRingStays:
        CODEC_RING(self)
        if (fn_7F2E50A0(self->mLayout) != kLayoutMoves) {
            fn_7F2E4C98(self->mLayout, self->mStays);
        }
        break;
    case kRingGo:
        if (self->mLayout >= 0) {
            if (fn_7F2E50A0(self->mLayout) == kLayoutMoves) {
                fn_7F2E4C28(self->mLayout);
            }
            fn_7F2E4C98(self->mLayout, self->mGoes[self->mRingKind]);
        }
        self->mRing = kRingGoes;
        break;
    case kRingGoes:
        if (self->mLayout >= 0) {
            if (fn_7F2E50A0(self->mLayout) == kLayoutMoves) {
                break;
            }
            fn_7F2E4F04(self->mLayout);
        }
        self->mLayout = kNoLayout;
        self->mRing = kRingNone;
        break;
    case kRingClose:
        if (fn_7F2E50A0(self->mLayout) == kLayoutMoves) {
            fn_7F2E4C28(self->mLayout);
        }
        fn_7F2E4F04(self->mLayout);
        self->mLayout = kNoLayout;
        self->mRing = kRingNone;
        break;
    case kRingSound:
        CODEC_RING(self)
        break;
    }
}

static void CodecZoomIn(Codec* self, s32 time) {
    self->mTime = time;
    if ((sZoom = NewCodecZoom(0, self->mFadesIn)) != NULL) {
        ActorLink(self, sZoom);
    }
    lbl_7F4934CC = 0;
}

static void CodecStopGame(Codec* self) {
    PauseSet(1);
    CodecMemoryTake();
}

static void CodecOverlayOn(Codec* self) {
    gChannels[kChannelOverlay].x3a8_ = 0;
    gChannels[kChannelOverlay].x3b0_ = 1;
}

static void CodecOpenParts(Codec* self) {
    fn_7F19F1D8();
    CodecEndFaces(self);
    CodecTextInit(&self->mText, 512, 120);
    CodecTextStart(&self->mText, gChannels[kChannelOverlay].mWidth / 2 - gChannels[kChannelOverlay].mWidth * 512 / 640 / 2,
        gChannels[kChannelOverlay].mHeight * 126 / 224);
    CodecTextHide(&self->mText);
    CodecTextShow(&self->mText, NULL);
}

static void CodecOverlayOff(Codec* self) {
    gChannels[kChannelOverlay].x3a8_ = 0;
    gChannels[kChannelOverlay].x3b0_ = 0;
    fn_7F3AED60(0);
    HudFlagsPop();
    CodecMemoryUsed();
}

static void CodecResumeGame(Codec* self) {
    gState->mCodecFrequency = sFrequency;
    CodecScreenSetShown(0);
    PauseClear(1);
}

void fn_7F18E980(s32 result) {
    CodecAnswer(sCodec, result);
}

/* The script goes on. */
static void CodecAnswer(Codec* self, s32 result) {
    self->mOrder.mResult = result;
    self->mOrder.mWhat = kCodecNothing;
    fn_8000D4C0(self->mOrder.mThread);
}

enum {
    kEndStart, kEndCloseFaces, kEndFacesClose, kEndDarkens = 4, kEndFaces, kEndTalk, kEndScreenCloses, kEndZoom, kEndZooms, kEndHide,
    kEndHideAgain, kEndOverlay, kEndWait, kEndParts, kEndBrightens, kEndGame
};

/* After a conversation: on to the next one, back to choosing a frequency, or back to the game */
static void CodecActEnd(Codec* self) {
    s32 isMoving;
    s32 proc;

    switch (self->mStep) {
    case kEndStart:
        fn_7F194CAC(-1);
        sTalkedTo = sFrequency;
        if (self->mMode == kCodecByPlayer && self->mLeaves) {
            CodecScreenClose();
            self->mStep = kEndScreenCloses;
            self->mLeaves = 0;
        } else if (self->mCloses || self->mNext != NULL) {
            self->mStep = kEndCloseFaces;
        } else if (self->mFadesOut) {
            self->mStep = kEndDarkens;
            CodecBlackNew(self);
        } else {
            self->mStep = kEndFaces;
        }
        break;
    case kEndCloseFaces:
        self->mStep = kEndFacesClose;
        fn_7F19F300(self->mFaces[0]);
        fn_7F19F300(self->mFaces[1]);
        fn_7F194DE0();
        SoundPlay(0, kSoundPlace, 0x62);
        break;
    case kEndFacesClose:
        CodecEndClosedFaces(self);
        isMoving = fn_7F194C68();
        if (self->mFaces[0] == NULL && self->mFaces[1] == NULL && isMoving == 0) {
            ActorSendToChildren(self, kCodecStopNoise, 0);
            if (!self->mFadesOut || self->mNext != NULL) {
                self->mStep = kEndFaces;
            } else {
                self->mStep = kEndDarkens;
                CodecBlackNew(self);
            }
        }
        break;
    case kEndDarkens:
        if (CodecDarken(self)) {
            break;
        }
        self->mStep = kEndFaces;
    case kEndFaces:
        CodecEndFaces(self);
        self->mStep = kEndTalk;
        break;
    case kEndTalk:
        CodecFilesFree();
        if (self->mMode == kCodecByPlayer && !self->mLeaves) {
            CodecSetAct(self, CodecActTalk);
            break;
        }
        if (self->mNext != NULL) {
            ScriptGoOnAt(self->mNext);
            self->mNextFrequency = ScriptNextNumber();
            self->mNextPlace = ScriptNextNumber();
            self->mNext = ScriptMore();
            self->mGoesOn = 1;
            CodecSetAct(self, CodecActTalk);
            break;
        }
        if (self->mFadesOut) {
            CodecTextFree(&self->mText);
            self->mStep = kEndHideAgain;
            break;
        }
        if (!self->mCloses) {
            CodecScreenSetShown(0);
            self->mStep = kEndZoom;
            break;
        }
        CodecScreenClose();
        self->mStep = kEndScreenCloses;
    case kEndScreenCloses:
        if (CodecScreenIsClosing() == 1) {
            break;
        }
        self->mStep = kEndZoom;
    case kEndZoom:
        CodecTextFree(&self->mText);
        self->mStep = kEndZooms;
        CodecZoomBack(sZoom, 0);
    case kEndZooms:
        if (!CodecZoomIsOut()) {
            break;
        }
        self->mStep = kEndHide;
    case kEndHide:
        self->mStep = kEndHideAgain;
        CodecScreenSetShown(0);
        break;
    case kEndHideAgain:
        CodecScreenSetShown(0);
        self->mStep = kEndOverlay;
        break;
    case kEndOverlay:
        CodecOverlayOff(self);
        self->mStep = kEndWait;
        lbl_7F4934CC = 4;
        break;
    case kEndWait:
        if (fn_7F1935BC() == 0) {
            self->mStep = kEndParts;
        }
        break;
    case kEndParts:
        ActorSendToChildren(self, 0xFF01, 0);
        fn_7F19F27C();
        lbl_7F4934CC = 1;
        fn_7F399934();
        fn_7F39A0F4(5, 1);
        if (!self->mFadesOut) {
            self->mStep = kEndGame;
            break;
        }
        self->mStep = kEndBrightens;
        self->mAlpha = 0;
        self->mBlack->a = self->mAlpha;
    case kEndBrightens:
        if (!self->mEndsBlack && CodecBrighten(self)) {
            break;
        }
        fn_7F2E18D4(self->mBlack);
        self->mBlack = NULL;
        self->mStep = kEndGame;
    case kEndGame:
        CodecResumeGame(self);
        self->mMode = kCodecClosed;
        CodecSetAct(self, CodecActWait);
        HudFlagsClear(0x400);
        proc = self->mProc;
        if (proc != 0) {
            self->mProc = 0;
            ScriptCall(proc, NULL);
        }
        if (self->mMarksSound && self->mHasMarked) {
            StreamSoundMark(1, 0);
        }
        break;
    }
}

/* What a face shows when a movement comes from the script: the lowest 256 of its fourth number are how long the picture fades, with more
   the script doesn't wait for it. */
enum { kNoWait = 0x100 };

enum {                              /* mStep of CodecActScript; most have the name of the order */
    kDoBegin, kDoNext, kDoSay, kDoAnswer, kDoRead, kDoVox, kDoLoad, kDoMotion, kDoMotionStart, kDoMotionAlone, kDoPose, kDoObject,
    kDoTarget, kDoOpen, kDoBrighten, kDoOpened, kDoShow, kDoShowBrightens, kDoPlayer, kDoPress, kDoSelect, kDoSelecting, kDoSave,
    kDoGoOn, kDoMovie, kDoMoviePlays, kDoMovieGoes, kDoFrequency, kDoWait, kDoShake, kDoVibrate, kDoVibPlay, kDoPicture, kDoNoise,
    kDoEyes, kDoOver
};

/* While the script runs */
static void CodecActScript(Codec* self) {
    s32 person;
    void* actor;
    s32 said, i;

    CodecNothing(self);
    switch (self->mStep) {
    case kDoBegin:
        if (self->mOrder.mWhat == -1) {
            break;
        }
        if (!self->mMarksSound) {
            ActorLink(self, NewCodecPress());
            self->mHasPress = 1;
        } else {
            self->mHasPress = 0;
        }
        fn_7F194E08(0);
        self->mHasMoving[0] = 0;
        self->mHasMoving[1] = 0;
        self->mWaitsForTalk = 0;
        self->mMovie = 0;
        self->mPlayer = -1;
        self->mVoicePlays = 0;
        self->mMoviePlays = 0;
        self->mIsSkipped = 0;
        self->mWasSaid = 0;
        self->mIsPressOff = 0;
        self->mSaves = 0;
        self->mIsShown = 0;
        self->mStarted = 0;
        self->mBrightens = 0;
        self->mGoesOn = 0;
        self->mStep = kDoNext;
        fn_7F194CAC(-1);
        break;
    case kDoNext:
        switch (self->mOrder.mWhat) {
        case kCodecSay:
            person = self->mOrder.mValues[0];
            if (self->mIsSkipped) {
                person = -1;
            }
            fn_7F19EDC0(0, person);
            fn_7F19EDC0(1, person);
            if (self->mOrder.mValues[0] == self->mPlayer) {
                CodecPressOff();
            } else if (!self->mIsPressOff) {
                CodecPressOn();
            }
            CodecTextHide(&self->mText);
            CodecTextShow(&self->mText, NULL);
            self->mStep = kDoSay;
            break;
        case kCodecOver:
            if (CodecScriptRuns(self) == 0) {
                StreamStop(self->mVoice);
                sTalkedTo = sFrequency;
                CodecFreeScript(self);
                self->mStep = kDoOver;
                self->mWait = 0;
            }
            break;
        case kCodecVox:
            if (self->mIsSkipped) {
                self->mStep = kDoAnswer;
                break;
            }
            if (fn_800569E4() || !fn_80051D14()) {
                break;
            }
            self->mVoice = StreamPlayVoice(self->mOrder.mValues[0], 0, 0x10);
            for (person = 0; person < kCodecFaces; person++) {
                actor = fn_7F18D1A8(person, 2, 40);
                if (actor != NULL) {
                    ActorLink(self, actor);
                }
            }
            self->mStep = kDoVox;
            self->mWasSaid = 0;
            self->mVoicePlays = 1;
            fn_7F194CAC(0);
            break;
        case kCodecBlock:
            if (DiscStatus() == 0) {
                CodecFilesRead(self->mOrder.mValues[0]);
                self->mStep = kDoLoad;
            }
            break;
        case kCodecMotion:
            self->mStep = kDoMotion;
            break;
        case kCodecMotionAlone:
            self->mStep = kDoMotionAlone;
            break;
        case kCodecPose:
            self->mStep = kDoPose;
            break;
        case kCodecObject:
            self->mStep = kDoObject;
            break;
        case kCodecTarget:
            self->mStep = kDoTarget;
            break;
        case kCodecShow:
            self->mStep = kDoShow;
            break;
        case kCodecPlayer:
            self->mStep = kDoPlayer;
            break;
        case kCodecPress:
            self->mStep = kDoPress;
            break;
        case kCodecSelect:
            self->mStep = kDoSelect;
            break;
        case kCodecSaveMode:
            self->mSaves = 1;
            self->mSaveStep = 0;
            CodecPressOff();
            self->mStep = kDoSave;
            break;
        case kCodecGoOn:
            self->mStep = kDoGoOn;
            break;
        case kCodecMovie:
            if (self->mIsSkipped) {
                self->mStep = kDoAnswer;
                break;
            }
            ActorLink(self, NewCodecMovie(CodecScreenPicture(0xCB372C)));
            self->mMovie = 1;
            self->mMovieStream = fn_7F1905F8(self->mOrder.mValues[0], 0x10);
            self->mStep = kDoMovie;
            self->mWasSaid = 0;
            self->mMoviePlays = 1;
            break;
        case kCodecSetFrequency:
            self->mStep = kDoFrequency;
            break;
        case kCodecWait:
            self->mStep = kDoWait;
            self->mDelay = self->mOrder.mValues[0];
            break;
        case kCodecShake:
            self->mStep = kDoShake;
            break;
        case kCodecVibrate:
            self->mStep = kDoVibrate;
            break;
        case kCodecVibPlay:
            self->mStep = kDoVibPlay;
            break;
        case kCodecPicture:
            self->mStep = kDoPicture;
            break;
        case kCodecNoise:
            self->mStep = kDoNoise;
            break;
        case kCodecEyes:
            self->mStep = kDoEyes;
            break;
        }
        break;
    case kDoSay:
        CodecTextShow(&self->mText, (char*)self->mOrder.mValues[1]);
        CodecTextUnhide(&self->mText);
        self->mStep = kDoRead;
        if (self->mVoicePlays) {
            self->mStep = kDoVox;
        }
        if (self->mMoviePlays) {
            self->mStep = kDoMoviePlays;
        }
        if (self->mStep == kDoRead) {
            self->mWaitsForTalk = 1;
        }
        if (!self->mVoicePlays && !self->mMoviePlays) {
            CodecPressLeave();
        }
        break;
    case kDoAnswer:
        CodecAnswer(self, 0);
        self->mStep = kDoNext;
        break;
    case kDoRead:
        if (self->mPad->mPressed & (kPadTriangle | kPadSquare)) {
            self->mWinds ^= 1;
            if (self->mWinds) {
                ActorSendToChildren(self, kCodecStopAll, 0);
                actor = fn_7F18D1A8(0, kCodecNoiseSkip, 0);
                if (actor != NULL) {
                    ActorLink(self, actor);
                }
                actor = fn_7F18D1A8(1, kCodecNoiseSkip, 0);
                if (actor != NULL) {
                    ActorLink(self, actor);
                }
            } else {
                ActorSendToChildren(self, kCodecStopSkip, 0);
            }
        }
        if (self->mPad->mPressed & (kPadCircle | kPadSquare) || self->mWinds) {
            CodecAnswer(self, 0);
            self->mStep = kDoNext;
            fn_7F194CAC(0);
        }
        break;
    case kDoLoad:
        self->mWaited += 6;
        if (CodecFilesStatus() == 0) {
            CodecFilesLoad();
            self->mStep = kDoOpen;
        }
        break;
    case kDoMotion:
        if (!self->mFadesIn || self->mOpens || self->mFaces[self->mOrder.mValues[0]] != NULL) {
            actor = fn_7F18D1A8(self->mOrder.mValues[0], 0, 24);
            if (actor != NULL) {
                ActorLink(self, actor);
            }
        }
        ActorSendToChildren(self, 0x70, 0);
        self->mStep = kDoMotionStart;
        break;
    case kDoMotionStart: {
        s32 person, side, fade;
        s32 tells = 1;
        s32 texture;

        fade = self->mOrder.mValues[3];
        side = self->mOrder.mValues[0];
        texture = self->mOrder.mValues[1];
        person = self->mOrder.mValues[2];
        if (fade > kNoWait) {
            tells = 0;
            fade -= kNoWait;
        }
        fn_7F19D5AC(side, person, texture, fade, tells);
        actor = fn_7F1A02F4(0, self->mMotions, side, texture, person);
        self->mHasMoving[side] = 0;
        fn_7F18DB48(side, actor);
        self->mOrder.mWhat = kCodecNothing;
        self->mStep = kDoNext;
        break;
    }
    case kDoMotionAlone: {
        s32 side = self->mOrder.mValues[0];
        s32 fade = self->mOrder.mValues[3];
        s32 texture = self->mOrder.mValues[1];
        s32 tells = 1;
        s32 person = self->mOrder.mValues[2];

        if (fade > kNoWait) {
            tells = 0;
            fade -= kNoWait;
        }
        fn_7F19D5AC(side, person, texture, fade, tells);
        actor = fn_7F1A02F4(0, self->mMotions, side, texture, person);
        self->mHasMoving[side] = 0;
        fn_7F18DB48(side, actor);
        self->mOrder.mWhat = kCodecNothing;
        self->mStep = kDoNext;
        break;
    }
    case kDoPose: {
        void* motion = CodecFileFindE(self->mOrder.mValues[1]);
        void* file = lbl_805730EC < 0 ? NULL : CodecFileFind(lbl_805730EC, 'k');

        if (!self->mHasMoving[self->mOrder.mValues[0]]) {
            fn_7F19F1D4(self->mOrder.mValues[0], (s32)motion, self->mOrder.mValues[2], (s32)file, lbl_805730E8, lbl_805730E4,
                self->mOrder.mValues[3]);
        } else {
            CodecChangeAdd(self->mOrder.mValues[0], (s32)motion, self->mOrder.mValues[2], (s32)file, lbl_805730E8, lbl_805730E4,
                self->mOrder.mValues[3]);
        }
        CodecAnswer(self, 0);
        self->mStep = kDoNext;
        break;
    }
    case kDoObject:
        CodecAnswer(self, 0);
        self->mStep = kDoNext;
        break;
    case kDoTarget:
        self->mTargets[self->mOrder.mValues[0]] = self->mOrder.mValues[1];
        ActorSendToChildren(self, 0x71, self->mOrder.mValues[0] << 24 | self->mOrder.mValues[1] & 0xFFFFFF);
        CodecAnswer(self, 0);
        self->mStep = kDoNext;
        break;
    case kDoOpen:
        self->mWaited += 6;
        if (self->mWaited >= 300) {
            fn_7F194E1C(0);
            CodecScreenSetShown(1);
            if (self->mFadesIn && self->mOpens) {
                CodecBlackNew(self);
                self->mStep = kDoBrighten;
            } else {
                self->mStep = kDoOpened;
            }
        }
        break;
    case kDoBrighten:
        if (CodecBrighten(self) == 0) {
            fn_7F2E18D4(self->mBlack);
            self->mBlack = NULL;
            self->mStep = kDoOpened;
            self->mBrightens = 0;
        }
        break;
    case kDoOpened:
        if (fn_7F194C68() == 0) {
            if (self->mMode == kCodecByPlayer || !self->mFadesIn && self->mOpens) {
                SoundPlay(0, kSoundPlace, 0x5C);
            }
            CodecAnswer(self, 0);
            self->mStep = kDoNext;
        }
        break;
    case kDoVox:
        said = CodecIsSaid();
        if (self->mPad->mPressed & (kPadTriangle | kPadCircle | kPadCross | kPadSquare)) {
            StreamStop(self->mVoice);
            fn_7F19EEF0(0);
            fn_7F19EEF0(1);
            CodecPressLeave();
            fn_7F194E08(0);
            self->mVoicePlays = 0;
            self->mWinds = 0;
            self->mIsSkipped = 1;
            if (!said) {
                CodecAnswer(self, 0);
            }
            self->mStep = kDoNext;
            break;
        }
        if (said ^ self->mWasSaid) {
            CodecTextShow(&self->mText, NULL);
            CodecTextHide(&self->mText);
            if (said) {
                CodecAnswer(self, 0);
                self->mStep = kDoNext;
            }
        }
        self->mWasSaid = said;
        if (StreamState(self->mVoice) == 3) {
            StreamStop(self->mVoice);
            CodecAnswer(self, 0);
            CodecTextShow(&self->mText, NULL);
            CodecTextHide(&self->mText);
            self->mVoicePlays = 0;
            self->mStep = kDoNext;
        }
        break;
    case kDoShow:
        if (self->mIsShown == self->mOrder.mValues[0]) {
            self->mStep = kDoNext;
            CodecAnswer(self, 0);
            break;
        }
        if (self->mFadesIn) {
            if (self->mBlack == NULL) {
                CodecBlackNew(self);
                self->mAlpha = 0;
                self->mBlack->a = self->mAlpha;
                break;
            }
            CodecScreenSetShown(1);
            self->mStep = kDoNext;
            self->mBrightens = 0;
        } else {
            self->mStep = kDoNext;
            CodecAnswer(self, 0);
        }
        self->mIsShown = self->mOrder.mValues[0];
        break;
    case kDoShowBrightens:
        self->mAlpha += kBlackStep;
        self->mBlack->a = self->mAlpha;
        if (self->mAlpha < kBlack) {
            self->mBlack->mAlpha = kDarkens;
        } else {
            fn_7F2E18D4(self->mBlack);
            self->mBlack = NULL;
            self->mStep = kDoNext;
            CodecAnswer(self, 0);
        }
        break;
    case kDoPlayer:
        self->mPlayer = self->mOrder.mValues[0];
        self->mStep = kDoNext;
        CodecAnswer(self, 0);
        break;
    case kDoPress:
        self->mIsPressOff = self->mOrder.mValues[0] != 0;
        if (self->mIsPressOff) {
            CodecPressOff();
        } else {
            CodecPressOn();
        }
        self->mStep = kDoNext;
        CodecAnswer(self, 0);
        break;
    case kDoSelect:
        self->mAnswerCount = self->mOrder.mValues[0];
        self->mAnswer = self->mOrder.mValues[1];            /* not used: the second one is chosen at first */
        self->mAnswers = (char**)self->mOrder.mValues[2];
        self->mAnswerShown = -1;
        self->mAnswer = 1;
        CodecTextShow(&self->mText, NULL);
        CodecTextHide(&self->mText);
        ActorSendToChildren(self, kCodecStopSkip, 0);
        self->mWinds = 0;
        if (self->mIsSkipped) {
            ActorLink(self, NewCodecPress());
            self->mHasPress = 1;
        }
        self->mIsSkipped = 0;
        fn_7F194DB8();
        fn_7F19EE00(0, 0);
        fn_7F19EE00(1, 0);
        CodecPressOff();
        self->mStep = kDoSelecting;
        break;
    case kDoSelecting:
        if (self->mPad->mPressed & kPadSquare) {
            SoundPlay(0, kSoundPlace, 0xF9);
            fn_7F19EE00(0, 1);
            fn_7F19EE00(1, 1);
            CodecPressOn();
            self->mOrder.mChoice = self->mAnswer;
            self->mStep = kDoNext;
            CodecAnswer(self, 0);
            break;
        }
        if (self->mPad->mPressed & kPadCircle) {
            SoundPlay(0, kSoundPlace, 0xF7);
            fn_7F19EE00(0, 1);
            fn_7F19EE00(1, 1);
            CodecPressOn();
            self->mStep = kDoNext;
            CodecAnswer(self, -1);
            break;
        }
        if (self->mPad->mPressed & kPadUp) {
            if (--self->mAnswer < 0) {
                self->mAnswer += self->mAnswerCount;
            }
        }
        if (self->mPad->mPressed & kPadDown) {
            if (++self->mAnswer >= self->mAnswerCount) {
                self->mAnswer -= self->mAnswerCount;
            }
        }
        if (self->mAnswerShown != self->mAnswer) {
            f32 lower;
            s32 height, width;

            SoundPlay(0, kSoundPlace, 0xF8);
            CodecTextShow(&self->mText, NULL);
            for (i = 0; i < self->mAnswerCount; i++) {
                s32 isChosen = i == self->mAnswer;

                if (i == self->mAnswerCount - 1) {
                    width = CodecTextLine(&self->mText, isChosen, self->mAnswerCount, i, self->mAnswers[i], 1);
                } else {
                    width = CodecTextLine(&self->mText, isChosen, self->mAnswerCount, i, self->mAnswers[i], 0);
                }
                CodecTextUnhide(&self->mText);
            }
            if (GameLanguage == 7) {
                height = 50;
                lower = 0.7f;
            } else {
                height = 40;
                lower = 0.6f;
            }
            if (self->mAnswer == 0) {
                CodecTextDrawPart(&self->mText, width, 0, 40, 1, 0.0f, 0.0f, 1.0f, 0.3f);
                CodecTextDrawPart(&self->mText, width, 40, height, 0, 0.0f, 0.3f, 1.0f, lower);
            } else {
                CodecTextDrawPart(&self->mText, width, 0, 40, 0, 0.0f, 0.0f, 1.0f, 0.3f);
                CodecTextDrawPart(&self->mText, width, 40, height, 1, 0.0f, 0.3f, 1.0f, lower);
            }
            self->mAnswerShown = self->mAnswer;
        }
        break;
    case kDoSave:
        if (CodecSave(self)) {
            CodecPressOn();
            CodecAnswer(self, self->mSaveResult);
            self->mStep = kDoNext;
        }
        break;
    case kDoGoOn:
        self->mNextFrequency = self->mOrder.mValues[0];
        self->mNextPlace = self->mOrder.mValues[1];
        self->mGoesOn = 1;
        self->mStep = kDoNext;
        CodecAnswer(self, 0);
        break;
    case kDoMovie:
        if (self->mMovie == 2 && fn_7F194B54() == 0) {
            CodecMovieShow(1);
            self->mStep = kDoMoviePlays;
        }
        break;
    case kDoMoviePlays:
        said = CodecIsSaid();
        if (self->mPad->mPressed & (kPadTriangle | kPadCircle | kPadCross | kPadSquare)) {
            StreamStop(self->mMovieStream);
            CodecPressLeave();
            CodecMovieEnd();
            self->mMovie = 5;
            fn_7F194E08(0);
            self->mMoviePlays = 0;
            self->mWinds = 0;
            self->mIsSkipped = 1;
            if (!said) {
                CodecAnswer(self, 0);
            }
            self->mStep = kDoMovieGoes;
            break;
        }
        if (said ^ self->mWasSaid) {
            CodecTextShow(&self->mText, NULL);
            CodecTextHide(&self->mText);
            if (said) {
                CodecAnswer(self, 0);
                self->mStep = kDoNext;
            }
        }
        self->mWasSaid = said;
        if (StreamState(self->mMovieStream) == 3) {
            self->mMovie = 3;
            StreamStop(self->mMovieStream);
            CodecMovieEnd();
            CodecAnswer(self, 0);
            CodecTextShow(&self->mText, NULL);
            CodecTextHide(&self->mText);
            self->mMoviePlays = 0;
            self->mStep = kDoNext;
        }
        break;
    case kDoMovieGoes:
        if (fn_7F194B54() == 0) {
            self->mStep = kDoNext;
        }
        break;
    case kDoFrequency: {
        s32 side;

        self->mFrequency = self->mOrder.mValues[0];
        CodecScreenSetFrequency(self->mFrequency);
        sFrequency = self->mFrequency;
        for (side = 0; side < kCodecFaces; side++) {
            actor = fn_7F18D1A8(side, 1, 20);
            if (actor != NULL) {
                ActorLink(self, actor);
            }
        }
        self->mStep = kDoNext;
        SoundPlay(0, kSoundPlace, 0x5C);
        CodecAnswer(self, 0);
        break;
    }
    case kDoWait:
        self->mDelay -= 6;
        if (self->mDelay <= 0) {
            self->mStep = kDoNext;
            CodecAnswer(self, 0);
        }
        break;
    case kDoShake:
        CodecScreenShake(self->mOrder.mValues[0], self->mOrder.mValues[1], self->mOrder.mValues[2]);
        self->mStep = kDoNext;
        CodecAnswer(self, 0);
        break;
    case kDoVibrate:
        if (self->mOrder.mValues[0] < 0) {
            ActorSendToChildren(self, kCodecStopVibration, 0);
        } else {
            ActorLink(self, NewCodecVibration(self->mOrder.mValues[0], self->mOrder.mValues[1]));
        }
        self->mStep = kDoNext;
        CodecAnswer(self, 0);
        break;
    case kDoVibPlay:
        actor = NewPadVibrationInPause(self->mOrder.mValues[0]);
        if (actor != NULL) {
            ActorLink(self, actor);
        }
        CodecAnswer(self, 0);
        self->mStep = kDoNext;
        break;
    case kDoPicture: {
        struct CodecChange* change;
        s32 side;

        side = self->mOrder.mValues[0] >> 24;
        change = NewCodecChange(side, self->mMotions, self->mOrder.mValues[0] & 0xFFFFFF, self->mOrder.mValues[2], self->mOrder.mValues[3],
            (s32*)self->mOrder.mValues[1]);
        self->mHasMoving[side] = 1;
        ActorLink(self, change);
        fn_7F18DB48(side, CodecChangeFace(change));
        CodecAnswer(self, 0);
        self->mStep = kDoNext;
        break;
    }
    case kDoNoise:
        if (self->mOrder.mValues[1]) {
            actor = fn_7F18D1A8(self->mOrder.mValues[0], 0, self->mOrder.mValues[2]);
            if (actor != NULL) {
                ActorLink(self, actor);
            }
        } else if (!self->mWinds) {
            ActorSendToChildren(self, kCodecStopNoise, 0);
        } else {
            ActorSendToChildren(self, kCodecStopOthers, 0);
        }
        self->mStep = kDoNext;
        CodecAnswer(self, 0);
        break;
    case kDoEyes:
        fn_7F19ED94(self->mOrder.mValues[0], self->mOrder.mValues[1]);
        CodecAnswer(self, 0);
        self->mStep = kDoNext;
        break;
    case kDoOver:
        if (self->mWait <= 0) {
            if (self->mMovie == 0) {
                ActorSendToChildren(self, kCodecQuiet, 0);
                CodecTextShow(&self->mText, NULL);
                CodecPressLeave();
                CodecMovieEnd();
                CodecSetAct(self, CodecActEnd);
            }
        } else {
            self->mWait -= 6;
        }
        break;
    }
    if (self->mFadesIn && !self->mOpens && self->mBrightens) {
        self->mAlpha += kBlackStep;
        self->mBlack->a = self->mAlpha;
        if (self->mAlpha < kBlack) {
            self->mBlack->mAlpha = kDarkens;
        } else {
            fn_7F2E18D4(self->mBlack);
            self->mBlack = NULL;
            self->mBrightens = 0;
        }
    }
    if (self->mStarted == 0) {
        if (self->mFadesIn && !self->mOpens) {
            self->mBrightens = 1;
        }
        actor = NewCodecStatic(0);
        if (actor != NULL) {
            ActorLink(self, actor);
        }
        actor = NewCodecStatic(1);
        if (actor != NULL) {
            ActorLink(self, actor);
        }
        if (!self->mOpens || self->mIsSkipped) {
            fn_7F194D80(1);
        } else {
            fn_7F194D80(0);
        }
        if (self->mOpens) {
            SoundPlay(0, kSoundPlace, 0x61);
        }
        self->mStarted = 1;
    }
    if (self->mStarted != 0 && self->mStarted < 3) {
        self->mStarted++;
    }
    if (self->mStarted == 3) {
        s32 isBlack = 0;

        if (self->mFadesIn && !self->mOpens) {
            isBlack = 1;
        }
        fn_7F19F600(0, 1, isBlack);
        fn_7F19F600(1, 1, isBlack);
        self->mStarted = 4;
    }
    if (self->mWaitsForTalk && fn_7F194D1C()) {
        fn_7F194CAC(1);
        self->mWaitsForTalk = 0;
    }
    switch (self->mMovie) {
    case 0:
        break;
    case 1:
        if (self->mIsShown) {
            self->mMovie = 2;
            fn_7F194AF8(1);
        }
        break;
    case 3:
        self->mMovie = 4;
        fn_7F194AF8(0);
        break;
    case 4:
        if (fn_7F194B54() == 0) {
            CodecMovieShow(0);
            self->mMovie = 0;
        }
        break;
    case 5:
        fn_7F194AF8(2);
        CodecMovieShow(0);
        self->mMovie = 0;
        break;
    }
}

s32 fn_7F1905F8(s32 movie, s32 flags) {
    s32 place = DataFilePlace(3, movie);

    if (place < 0) {
        return -1;
    }
    return NewStream((struct StreamBuffer*)place, lbl_7F46B400 / 4, flags, movie);
}

enum {
    kTalkStart, kTalkTune, kTalkRead = 3, kTalkReads, kTalkScript = 6, kTalkNobody, kTalkNobodyText, kTalkNobodyWaits, kTalkBrightens
};

/* The screen is open: which frequency, who is there, his script */
static void CodecActTalk(Codec* self) {
    s32 value;
    s32 place;
    s32 what;
    char* text;

    CodecNothing(self);
    switch (self->mStep) {
    case kTalkStart:
        CodecEndFaces(self);
        if (fn_7F194C68() != 0) {
            break;
        }
        if (self->mGoesOn) {
            self->mFrequency = self->mNextFrequency;
            self->mPlace = self->mNextPlace;
            CodecScreenSetFrequency(self->mFrequency);
            self->mStep = kTalkRead;
            break;
        }
        if (self->mMode == kCodecByPlayer) {
            self->mStep = kTalkTune;
            CodecResetHeld(self);
        } else if (self->mFadesIn && self->mOpens) {
            self->mStep = kTalkBrightens;
        } else {
            self->mStep = kTalkRead;
        }
        CodecScreenSetFrequency(self->mFrequency);
        break;
    case kTalkTune:
        if (!self->mHasPress) {
            what = CodecTune(self);
            CodecScreenSetFrequency(self->mFrequency);
            switch (what) {
            case kTuneCall:
                self->mStep = kTalkRead;
                self->mWaited = 0;
                break;
            case kTuneLeave:
                self->mLeaves = 1;
                CodecSetAct(self, CodecActEnd);
                break;
            }
        }
        break;
    case kTalkRead:
        if (self->mMode == kCodecByPlayer) {
            SoundPlay(0, kSoundPlace, 0x5D);
            fn_7F194E1C(1);
            place = CodecCallFind(self->mFrequency, &value);
            if (place < 0) {
                self->mStep = kTalkNobody;
                self->mWaited = 0;
                break;
            }
            self->mProc = value;
        } else {
            place = self->mPlace;
            self->mWaited = 0;
            if (self->mGoesOn) {
                if (!self->mIsQuiet) {
                    SoundPlay(0, kSoundPlace, 0x5D);
                }
            } else if (self->mMode == kCodecAtOnce && self->mOpens) {
                SoundPlay(0, kSoundPlace, 0x5D);
            }
        }
        sTalks++;
        CodecReadScript(self, place);
        self->mStep = kTalkReads;
        break;
    case kTalkReads:
        if (CodecIsScriptRead(self)) {
            self->mStep = kTalkScript;
        }
        break;
    case kTalkScript:
        CodecStartScript(self);
        CodecSetAct(self, CodecActScript);
        break;
    case kTalkNobody:
        self->mWaited += 6;
        CodecTextHide(&self->mText);
        if (self->mWaited >= 300) {
            self->mStep = kTalkNobodyText;
        }
        break;
    case kTalkNobodyText:
        text = TextGet(3, 0);
        CodecTextShow(&self->mText, text);
        CodecTextUnhide(&self->mText);
        fn_7F194E1C(0);
        self->mStep = kTalkNobodyWaits;
        break;
    case kTalkNobodyWaits:
        if (self->mPad->mPressed & (kPadTriangle | kPadCircle | kPadCross | kPadSquare)) {
            CodecTextShow(&self->mText, NULL);
            CodecTextHide(&self->mText);
            self->mStep = kTalkTune;
        }
        break;
    case kTalkBrightens:
        if (CodecBrighten(self) == 0) {
            self->mStep = kTalkRead;
        }
        break;
    }
}

/* -1: it can't open now */
static s32 CodecOpen(Codec* self) {
    s32 byPlayer;
    s32 name;

    if ((self->mReserve = GV_AllocMemory(0x20000)) == NULL) {
        return -1;
    }
    byPlayer = self->mMode == kCodecByPlayer;
    name = NameHash("codec");
    self->mScreen = NewCodecScreen(name, byPlayer);
    if (self->mScreen == NULL) {
        GV_FreeMemory(self->mReserve);
        return -1;
    }
    ActorLink(self, self->mScreen);
    if (self->mMode == kCodecByPlayer) {
        self->mFadesIn = self->mFadesOut = 0;
    }
    HudFlagsPush();
    HudFlagsSet(0xF);
    CodecStopGame(self);
    fn_7F3AED60(1);
    GV_FreeMemory(self->mReserve);
    self->mReserve = NULL;
    self->mWait = 2;
    self->mBlack = NULL;
    if (self->mFadesIn && self->mMode != kCodecByPlayer) {
        CodecBlackNew(self);
    }
    self->mHasPress = 0;
    if (self->mFadesIn && self->mBeginsBlack) {
        self->mAlpha = 0;
        self->mBlack->a = self->mAlpha;
        self->mBlack->mAlpha = kDarkens;
    }
    return 0;
}

static void CodecBegin(Codec* self) {
    ObjectsDropAll();
    sTalkedTo = -1;
    sTalks = 0;
    CodecOverlayOn(self);
    CodecMemoryStart();
    CodecZoomIn(self, 50);
    CodecScreenOpen();
    CodecOpenParts(self);
    if (!self->mFadesIn && self->mOpens) {
        CodecScreenSetShown(1);
    }
    CodecScreenSetFrequency(self->mFrequency);
    fn_7F39991C();
    SoundCommandNow(0xFF807FF1);
    fn_7F399F58(3, 1);
}

enum { kMayNot, kMay, kMayLater };

static s32 CodecMayOpen(Codec* self, s32 mode) {
    s32 streams, sounds;

    self->mHasMarked = 0;
    streams = HudFlagsGet(0x100000);
    sounds = HudFlagsGet(0x200000);
    switch (mode) {
    case kCodecByPlayer:
        if (HudFlagsGet(0x40000)) {
            return kMayNot;
        }
        if (gPause != 0) {
            return kMayNot;
        }
        if (GameStatus(0x78000000)) {
            return kMayNot;
        }
        if (lbl_7F4934CC != 0) {
            return kMayNot;
        }
        if (streams) {
            return kMayNot;
        }
        if (sounds) {
            if (!self->mMarksSound) {
                return kMayNot;
            }
            StreamSoundMark(1, 1);
            self->mHasMarked = 1;
            return kMay;
        }
        break;
    case kCodecOffer:
        if (HudFlagsGet(0x40000)) {
            return kMayNot;
        }
        if (gPause != 0) {
            return kMayLater;
        }
        if (streams) {
            return kMayLater;
        }
        if (sounds) {
            if (!self->mMarksSound) {
                return kMayLater;
            }
            StreamSoundMark(1, 1);
            self->mHasMarked = 1;
            return kMay;
        }
        break;
    case kCodecCall:
    case kCodecAtOnce:
        if (streams || sounds) {
            StreamsStop();
        }
        return kMay;
    }
    return kMay;
}

enum { kWaitNothing, kWaitCall, kWaitDarkens, kWaitZoom };

static void CodecActWait(Codec* self) {
    s32 mode;

    switch (self->mStep) {
    case kWaitCall:
        if (gPause & 2) {
            break;
        }
        if (self->mLocks != 0) {
            break;
        }
        if (PlayHasStopped()) {
            self->mMode = kCodecClosed;
            self->mStep = kWaitNothing;
            if (self->mLayout >= 0) {
                fn_7F2E4F04(self->mLayout);
            }
            self->mLayout = kNoLayout;
            self->mRing = kRingNone;
            self->mIsAnswered = 0;
            break;
        }
        if (self->mMode != kCodecAtOnce && self->mRing == kRingNone) {
            self->mRing = kRingStart;
            self->mRingKind = self->mMode != kCodecCall;
        }
        self->mTime -= 6;
        switch (self->mMode) {
        case kCodecOffer:
            if (self->mPad->mButtons & kPadSelect) {
                self->mIsAnswered = 1;
            }
            break;
        case kCodecCall:
            if (self->mPad->mButtons & kPadSelect) {
                self->mIsAnswered = 1;
            }
        case kCodecAtOnce:
            if (self->mTime < 0) {
                self->mIsAnswered = 1;
            }
            break;
        }
        if (!self->mIsAnswered && self->mTime < 0) {
            self->mStep = kWaitNothing;
            if (self->mRing != kRingNone) {
                self->mRing = kRingGo;
            }
            self->mMode = kCodecClosed;
            self->mProc = 0;
        } else if (self->mIsAnswered) {
            if (self->mLayout >= 0) {
                fn_7F2E4F04(self->mLayout);
            }
            self->mLayout = kNoLayout;
            self->mRing = kRingNone;
            self->mTime = 0;
            switch (CodecMayOpen(self, self->mMode)) {
            case kMayLater:
                break;
            case kMayNot:
                self->mStep = kWaitNothing;
                if (self->mRing != kRingNone) {
                    self->mRing = kRingGo;
                }
                self->mMode = kCodecClosed;
                self->mProc = 0;
                break;
            case kMay:
                if (self->mLayout >= 0 || self->mRing == kRingSound) {
                    self->mRing = kRingClose;
                }
                if (CodecOpen(self) == 0) {
                    self->mStep = kWaitDarkens;
                }
                break;
            }
        }
        break;
    case kWaitNothing:
        self->mIsAnswered = 0;
        self->mIsShown = 0;
        self->mGoesOn = 0;
        if (PlayHasStopped()) {
            self->mMode = kCodecClosed;
            break;
        }
        if (self->mLocks != 0) {
            break;
        }
        if (self->mMode == kCodecClosed && self->mPad->mButtons & kPadSelect && CodecMayOpen(self, kCodecByPlayer) == kMay) {
            self->mMode = kCodecByPlayer;
            self->mLeaves = 0;
            self->mOpens = 1;
            self->mCloses = 1;
            self->mFadesIn = 0;
            self->mFadesOut = 0;
        }
        if (PictureFadeIsOn()) {
            break;
        }
        if (self->mMode == kCodecClosed) {
            break;
        }
        mode = self->mMode;
        if (mode == kCodecByPlayer) {
            if (CodecOpen(self) == 0) {
                self->mStep = kWaitDarkens;
            } else {
                self->mMode = kCodecClosed;
            }
            break;
        }
        if (mode == kCodecOffer && GameStatus(0x78000000)) {
            break;
        }
        self->mStep = kWaitCall;
        switch (mode) {
        case kCodecOffer:
            self->mTime = 3000;
            break;
        case kCodecCall:
            self->mTime = 300;
            break;
        case kCodecAtOnce:
            self->mTime = 1;
            break;
        }
        break;
    case kWaitDarkens:
        if (self->mWait == 0) {
            self->mStep = kWaitZoom;
            CodecBegin(self);
        } else {
            self->mWait--;
            if (self->mFadesIn && self->mMode != kCodecByPlayer) {
                if (self->mBeginsBlack) {
                    self->mAlpha = 0;
                    self->mBlack->a = self->mAlpha;
                }
                if (CodecDarken(self) == 0) {
                    self->mWait = 0;
                }
            }
        }
        break;
    case kWaitZoom:
        if (CodecZoomIsIn()) {
            HudFlagsSet(0x400);
            CodecSetAct(self, CodecActTalk);
            if (lbl_7F4934CC > 0) {
                lbl_7F4934CC = 0;
            }
        }
        break;
    }
}

/* 1: the sign isn't to be seen now, it stands still */
static s32 CodecHideSign(Codec* self) {
    MantisPicture* sign;

    if (self->mLayout < 0) {
        return 0;
    }
    sign = fn_7F2E4FB0(self->mLayout, kSignPicture);
    if (sign == NULL) {
        return 0;
    }
    if (!self->mSignShown) {
        sign->mFlags |= kPictureUnseen;
        return 1;
    }
    sign->mFlags &= ~kPictureUnseen;
    return 0;
}

void fn_7F1912FC(s32 on) {
    if (sCodec == NULL) {
        return;
    }
    sCodec->mSignShown = on != 0;
}

void fn_7F191328(s32 on) {
    if (sCodec == NULL) {
        return;
    }
    if (on) {
        sCodec->mLocks++;
    } else if (sCodec->mLocks >= 1) {
        sCodec->mLocks--;
    }
}

/* The script's: no calls, or calls again. It returns nothing, though a command should. */
void CodecLockCommand(char* at) {
    fn_7F191328(ScriptNextNumber());
}

static void CodecUpdate(Codec* self) {
    s32 isCalled;

    fn_7F1935B8();
    if (CodecHideSign(self) == 0) {
        CodecUpdateSign(self);
    }
    isCalled = 0;
    if (self->mMode == kCodecAtOnce || self->mMode == kCodecOffer || self->mMode == kCodecCall) {
        isCalled = 1;
    }
    self->mPad = isCalled ? GvPads : gPads;
    self->mAct(self);
}

static void CodecEnd(Codec* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
    if (self->mBlack != NULL) {
        fn_7F2E18D4(self->mBlack);
    }
    if (sCodec == self) {
        sCodec = NULL;
    }
    DrawCallHide(self->mText.mDraw);
    if (self->mText.mDraw != NULL) {
        DrawCallFree(self->mText.mDraw);
        self->mText.mDraw = NULL;
    }
    fn_7F2EA3DC(&self->mText.mLists);
}

/* 1: the actor of Game/CodecPress.c has gone, 2: the menu that saves has */
static s32 CodecMessage(void* actor, s32 message, s32 value) {
    Codec* self = actor;
    s32 result = 0;

    switch (message) {
    case 1:
        self->mHasPress = 0;
        break;
    case 2:
        self->mSaves = 0;
        self->mSaveResult = value;
        break;
    default:
        result = ActorDefaultMessage(self, message, value);
        break;
    }
    return result;
}

void* NewCodec(void) {
    Codec* self;

    CodecFilesForget();
    if (gState->mCodecFrequency > kLastFrequency || gState->mCodecFrequency < kFirstFrequency) {
        gState->mCodecFrequency = kFirstFrequency;
    }
    sFrequency = gState->mCodecFrequency;
    self = CodecActorNew(1, sizeof(Codec), 0xF0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CodecUpdate, (ActorFunc)CodecEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        fn_7F2EA328(&self->mText.mLists, 24);
        fn_7F2EA428(&self->mText.mLists);
        self->mName = 0x691D07;
        self->mFrequency = sFrequency;
        self->mFaces[0] = NULL;
        self->mFaces[1] = NULL;
        self->mBlack = NULL;
        self->mMotions = kUsualMotions;
        if (ScriptFind('p') != NULL) {
            self->mMotions = ScriptNextNumber();
        }
        CodecSetAct(self, CodecActWait);
        MotionStreamInit();
        CodecLinesInit();
        LipSyncAddKind();
        CodecCallsReset();
        self->mLayout = kNoLayout;
        self->mStays = 0x7673CA;
        self->mComes[0] = 0x94E76B;
        self->mGoes[0] = 0x4E8C63;
        self->mComes[1] = 0x656404;
        self->mGoes[1] = 0x5E1F7D;
        if (self->mMotions != kUsualMotions) {
            self->mComes[0] = 0x94E76F;
            self->mGoes[0] = 0x4E8C67;
            self->mComes[1] = 0x656408;
            self->mGoes[1] = 0x5E1F81;
        }
        ActorSetMessage(self, CodecMessage);
        self->mMarksSound = 0;
        self->mRing = kRingNone;
        self->mHasPress = 0;
        self->mLocks = 0;
        self->mSignShown = 1;
    }
    sCodec = self;
    return self;
}

#define CODEC_FORGET_CALL()                                                                                                     \
    if (sCodec->mLayout >= 0) {                                                                                                 \
        if (fn_7F2E50A0(sCodec->mLayout) == kLayoutMoves) {                                                                     \
            fn_7F2E4C28(sCodec->mLayout);                                                                                       \
        }                                                                                                                       \
        fn_7F2E4F04(sCodec->mLayout);                                                                                           \
        sCodec->mLayout = kNoLayout;                                                                                            \
    }                                                                                                                           \
    sCodec->mRing = kRingNone;                                                                                                  \
    sCodec->mProc = 0;                                                                                                          \
    CodecSetAct(sCodec, CodecActWait);

/* Somebody calls. An offer gives way to a call that opens by itself; one of those only to another one of them. */
static s32 CodecCallComes(s32 mode, s32 frequency, s32 place, s32 proc) {
    Codec* self = sCodec;

    if (self->mMode != kCodecClosed) {
        if (self->mMode == kCodecOffer && (mode == kCodecCall || mode == kCodecAtOnce)
            || (self->mMode == kCodecCall || self->mMode == kCodecAtOnce) && (mode == kCodecCall || mode == kCodecAtOnce)
                && (self->mFrequency != frequency || self->mPlace != place || self->mProc != proc)) {
            CODEC_FORGET_CALL()
        } else {
            return 0;
        }
    }
    self->mMode = mode;
    self->mFrequency = frequency;
    self->mPlace = place;
    self->mProc = proc;
    return 0;
}

/* The script's saved frequencies. "r": none any more, "a": which one, "f": its frequency, "n": the number of its name */
s32 CodecMemoryCommand(char* at) {
    s32 number = -1;
    s32 frequency = -1;
    s8 text = -1;

    if (ScriptFind('r') != NULL) {
        CodecMemoryClear();
    }
    if (ScriptFind('a') != NULL) {
        number = ScriptNextNumber();
    }
    if (ScriptFind('f') != NULL) {
        frequency = ScriptNextNumber();
    }
    if (ScriptFind('n') != NULL) {
        text = ScriptNextNumber();
    }
    if (number < 0 || frequency < 0 || text < 0) {
        gScript.mResult = -1;
        return -1;
    }
    gScript.mResult = CodecMemorySet(number, frequency, text);
    return 0;
}

/* The script's codec. "b": who answers at a frequency, "o": who answers there first, on or off, "c": somebody calls, "r": he doesn't any
   more, "a": nobody answers, "f": how it opens and closes, "d": the picture stands still until it opens, "T": more conversations. */
s32 CodecCommand(char* at) {
    if (ScriptFind('b') != NULL) {
        s32 frequency = ScriptNextNumber();
        s32 place = ScriptNextNumber();
        s32 proc = ScriptMore() != NULL ? ScriptNextNumber() : 0;

        CodecCallSet(frequency, place, proc);
    }
    if (ScriptFind('o') != NULL) {
        s32 on = ScriptNextNumber();
        s32 frequency = ScriptNextNumber();
        s32 place = ScriptNextNumber();

        if (on == 0x88DD18 || on == 1) {                    /* two names not found, for on and off (a guess) */
        } else if (on == 0x346D94 || on == 0) {
            place |= kCodecCallRemove;
        }
        CodecCallSetFirst(frequency, place);
    }
    if (ScriptFind('c') != NULL) {
        s32 frequency, place, mode, proc;

        sCodec->mFadesIn = 0;
        sCodec->mFadesOut = 0;
        sCodec->mOpens = 1;
        sCodec->mCloses = 1;
        sCodec->mBeginsBlack = 0;
        sCodec->mEndsBlack = 0;
        sCodec->mIsSilent = 0;
        sCodec->mHasNoSign = 0;
        frequency = ScriptNextNumber();
        place = ScriptNextNumber();
        mode = ScriptNextNumber();
        proc = ScriptMore() != NULL ? ScriptNextNumber() : 0;
        CodecCallComes(mode, frequency, place, proc);
    }
    if (ScriptFind('r') != NULL) {
        if (sCodec->mMode == kCodecCall || sCodec->mMode == kCodecAtOnce) {
            return 0;
        }
        sCodec->mMode = kCodecClosed;
        CODEC_FORGET_CALL()
    }
    if (ScriptFind('a') != NULL) {
        CodecCallsReset();
    }
    if (ScriptFind('f') != NULL) {
        s32 flags = ScriptNextNumber();

        if (flags & 1) {
            sCodec->mFadesIn = 1;
        }
        if (flags & 2) {
            sCodec->mFadesOut = 1;
        }
        if (!(flags & 4)) {
            sCodec->mOpens = 0;
        }
        if (!(flags & 8)) {
            sCodec->mCloses = 0;
        }
        if (flags & 0x10 && sCodec->mFadesIn) {
            sCodec->mBeginsBlack = 1;
        }
        if (flags & 0x20 && sCodec->mFadesOut) {
            sCodec->mEndsBlack = 1;
        }
        if (flags & 0x40) {
            sCodec->mIsSilent = 1;
        }
        if (flags & 0x80) {
            sCodec->mHasNoSign = 1;
        }
    }
    if (ScriptFind('d') != NULL && sCodec->mMode == kCodecAtOnce) {
        lbl_7F4934CC = 0x7FFF0000;
    }
    sCodec->mNext = ScriptFind('T');
    sCodec->mIsQuiet = 0;
    if (ScriptFind('C') != NULL) {
        sCodec->mIsQuiet = 1;
    }
    if (ScriptFind('s') != NULL) {
        sCodec->mMarksSound = ScriptNextNumber() != 0;
    }
    return 0;
}

/* -1: there is no codec */
s32 fn_7F191DD8(void) {
    if (sCodec == NULL) {
        return -1;
    }
    return sCodec->mMode;
}

void CodecDraw(void* unused) {
    if (sCodec != NULL) {
        fn_7F2EA6CC(&sCodec->mText.mLists);
    }
}
