#include "Engine/Actor.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Game/Codec.h"
#include "Game/Font.h"
#include "Game/Layout.h"
#include "Game/PadRepeat.h"
#include "Game/Picture.h"
#include "Game/SoundPlace.h"
#include "Game/StageTexts.h"
#include "Game/StatusSet.h"
#include "Game/TextWindow.h"

/* A text of the stage in pages of seven lines, with a picture beside it (a guess), and up to three answers below it. The answer goes to a function of
   the script. */

enum { kPageLines = 7 };

/* TextPages.mState */
enum {
    kPagesWait,
    kPagesNext,                     /* a movement runs; the other page is written when it is over */
    kPagesBefore,
    kPagesDone
};

typedef struct TextPages {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 mIsMoving;                  /* 0x034 */
    s32 mScript;                    /* 0x038  the function that gets the answer */
    s32 mTextName;                  /* 0x03C */
    s32 mTextNumber;                /* 0x040 */
    s32 mPages;                     /* 0x044 */
    s32 mPage;                      /* 0x048  from 1 */
    u8 mKept;                       /* 0x04C  the character that a 0 stands for at the page's end */
    u8 x4d_[7];
    s32 mLayout;                    /* 0x054 */
    s32 mNext;                      /* 0x058  the movement that comes next, 0: none */
    s32 mState;                     /* 0x05C */
    s32 mChoice;                    /* 0x060  0: leave, 1: the page before, 2: the next page, 3 */
    s32 mFirstChoice;               /* 0x064 */
    s32 mKind;                      /* 0x068  0, 2: "leave" can't be chosen; 1: it can */
    s32 mArchive;                   /* 0x06C  the picture's texture, -1: none */
    s32 mTexture;                   /* 0x070 */
    PadRepeat mPad;                 /* 0x074 */
    s32 mIsPlaced;                  /* 0x104  the layout has said where the text is */
    u32 mColor;                     /* 0x108 */
    s32 mLeft, mTop;                /* 0x10C */
    s32 mWidth, mHeight;            /* 0x114 */
    void* mWindow;                  /* 0x11C */
    char* mText;                    /* 0x120 */
} TextPages;
CHECK_OFFSETOF(TextPages, mPad, 0x74);
CHECK_SIZEOF(TextPages, 0x124);

static void PagesAnswer(TextPages* self) {
    ScriptArgs args;
    s32 value;

    if (self->mScript > 0) {
        args.mCount = 1;
        args.mValues = &value;
        value = self->mChoice;
        fn_7F191328(0);
        ScriptCall(self->mScript, &args);
    }
}

/* Where a page of a text begins; a 0 is written at its end, and "kept" gets the character that was there. With "end" NULL the pages are only
   counted. */
static char* PagesFind(char* text, char** end, s32 page, s32* pages, u8* kept) {
    s32 code;
    char* start = text;
    char* at = text;
    s32 lines = 0;
    s32 n = 0;
    char* next;

    if (end != NULL) {
        *end = NULL;
    }
    next = (char*)TextRead(&code, (u8*)text);
    while ((code & ~0x8000) != 0) {
        if (code == 0x800A) {
            lines++;
            if (lines >= kPageLines) {
                n++;
                lines = 0;
                if (page == n) {
                    if (end != NULL) {
                        *kept = *at;
                        *end = at;
                        **end = 0;
                    }
                    break;
                }
                start = at + 1;
            }
        }
        at = next;
        next = (char*)TextRead(&code, (u8*)next);
    }
    if (pages != NULL) {
        *pages = n + 1;
    }
    return start;
}

static void PagesWrite(TextPages* self) {
    char* end;
    char* text = PagesFind(self->mText, &end, self->mPage, NULL, &self->mKept);

    fn_7F19C738(self->mWindow);
    fn_7F19C814(self->mWindow, 0, 24, 700, 238, 0, 0, text);
    if (end != NULL) {
        *end = self->mKept;
    }
}

static void PagesDraw(TextPages* self) {
    if (self->mIsPlaced != 0) {
        fn_7F19CB2C(self->mWindow, self->mLeft, self->mTop - 24, self->mLeft + self->mWidth, self->mTop + self->mHeight, 0, 0, 601, 266,
                    self->mColor);
    }
}

static const s32 sLeft[3] = {0xEE7B8F, 0xFE1C9D, 0x6883AD};
static const s32 sRight[3] = {0xACFA2, 0x6BB74D, 0x644C9C};

static void PagesChoose(TextPages* self) {
    switch (self->mState) {
    case kPagesWait:
        switch (self->mPad.mPressed) {
        case kPadCircle:
            self->mChoice = 0;
            self->mState = kPagesDone;
            self->mNext = 0x67CACB;
            SoundPlay(32, 63, 0xF7);
            /* and on: the game's mistake (a guess), it sounds twice */
        case kPadSquare:
            switch (self->mChoice) {
            case 1:
                if (self->mPage > 1) {
                    self->mNext = 0x21E5A0;
                    self->mState = kPagesBefore;
                    SoundPlay(32, 63, 0x883);
                }
                break;
            case 2:
                if (self->mPage < self->mPages) {
                    self->mNext = 0x5DFF15;
                    self->mState = kPagesNext;
                    SoundPlay(32, 63, 0x883);
                }
                break;
            case 0:
            case 3:
                self->mNext = 0x67CACB;
                self->mState = kPagesDone;
                SoundPlay(32, 63, 0xF9);
                break;
            }
            break;
        case kPadLeft:
            if (self->mChoice > self->mFirstChoice) {
                self->mChoice--;
                self->mNext = sLeft[self->mChoice];
                SoundPlay(32, 63, 0xF8);
            }
            break;
        case kPadRight:
            if (self->mChoice < 3) {
                self->mNext = sRight[self->mChoice];
                self->mChoice++;
                SoundPlay(32, 63, 0xF8);
            }
            break;
        case kPadL2:
            if (self->mPage > 1) {
                self->mNext = 0x21E5A0;
                self->mState = kPagesBefore;
                SoundPlay(32, 63, 0x883);
            }
            break;
        case kPadR2:
            if (self->mPage < self->mPages) {
                self->mNext = 0x5DFF15;
                self->mState = kPagesNext;
                SoundPlay(32, 63, 0x883);
            }
            break;
        }
        break;
    case kPagesNext:
        self->mPage++;
        PagesWrite(self);
        self->mNext = 0xC15293;
        self->mState = kPagesWait;
        break;
    case kPagesBefore:
        self->mPage--;
        PagesWrite(self);
        self->mNext = 0x8C556C;
        self->mState = kPagesWait;
        break;
    case kPagesDone:
        PagesAnswer(self);
        ActorEnd(self);
        break;
    }
}

static void PagesUpdate(TextPages* self) {
    if (self->mLayout != -1) {
        if (fn_7F2E50A0(self->mLayout) == 0) {
            self->mIsMoving = 0;
            if (self->mNext != 0) {
                fn_7F2E4C98(self->mLayout, self->mNext);
                self->mNext = 0;
                self->mIsMoving = 1;
            }
        } else {
            self->mIsMoving = 1;
        }
    }
    fn_7F306FA4(&self->mPad, 30, 20, self->mIsMoving);
    if (self->mIsMoving == 0) {
        PagesChoose(self);
    }
    PagesDraw(self);
}

static void PagesEnd(TextPages* self) {
    fn_7F191328(0);
    if (self->mWindow != NULL) {
        ActorEndIfAlive(self->mWindow);
        self->mWindow = NULL;
    }
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

/* after every step of a movement: the text goes where a picture of the layout is, the numbers of the page and of the pages are written */
static void PagesLayoutStep(void* data, s32 move) {
    TextPages* self = data;
    Picture* place = fn_7F2E4FB0(self->mLayout, 0x3BA374);
    GXColor color;

    color = *(GXColor*)&place->r;
    self->mColor = color.r | color.g << 8 | color.b << 16 | color.a << 24;
    self->mIsPlaced = 1;
    self->mLeft = place->mAt.x;
    self->mTop = 448.0f * place->mAt.y / 384.0f;
    self->mWidth = place->mWidth;
    self->mHeight = 448.0f * place->mHeight / 384.0f;
    place->mFlags |= kPictureUnseen;
    PictureSetNumber(fn_7F2E4FB0(self->mLayout, 0x5E0E7A), self->mPage, &lbl_7F4685A0, 1);
    PictureSetNumber(fn_7F2E4FB0(self->mLayout, 0xBA85A7), self->mPages, &lbl_7F4685A0, 1);
}

/* The script's options: p: the function that gets the answer; m: mKind; b: a texture's archive and name; t: the text's name and number. */
static void PagesInit(TextPages* self) {
    Picture* picture;

    fn_7F191328(1);
    GameStatusSet(0x200);
    self->mScript = ScriptNumber('p', 0);
    self->mKind = ScriptNumber('m', 1);
    if (ScriptFind('b') != NULL) {
        self->mArchive = ScriptNextNumber();
        self->mTexture = ScriptNextNumber();
    } else {
        self->mArchive = -1;
        self->mTexture = -1;
    }
    if (ScriptFind('t') != NULL) {
        self->mTextName = ScriptNextNumber();
        self->mTextNumber = ScriptNextNumber();
        self->mText = StageText(self->mTextName, self->mTextNumber);
        PagesFind(self->mText, NULL, -1, &self->mPages, NULL);
    }
    self->mLayout = fn_7F2E4AE4(0x92EC05, 4, 0, 0);
    fn_7F2E4B6C(self->mLayout, self, PagesLayoutStep);
    fn_7F2E57F8(self->mLayout);
    if (self->mArchive != -1 && self->mTexture != -1) {
        picture = fn_7F2E4FB0(self->mLayout, 0xFD9581);
        picture->mFound = TextureFindImageIn(self->mArchive, self->mTexture, &picture->mImage);
        fn_7F2E4010(picture, &picture->mTexture);
    }
    switch (self->mKind) {
    case 2:
        self->mNext = 0xD29466;
        self->mFirstChoice = 1;
        break;
    case 0:
        self->mNext = 0x790642;
        self->mFirstChoice = 1;
        break;
    case 1:
        self->mNext = 0x394D0E;
        self->mFirstChoice = 0;
        break;
    }
    self->mChoice = 2;
}

void* NewTextPages(s32 name) {
    TextPages* self = ActorNew(6, 0x2000, sizeof(TextPages), 0);

    if (self != NULL) {
        self->mName = name;
        ActorSetFuncs(self, (ActorFunc)PagesUpdate, (ActorFunc)PagesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorEndOn(self, name);
        PagesInit(self);
        if ((self->mWindow = fn_7F19CDDC(768, 512, 0, 4)) == NULL) {
            ActorEnd(self);
            return NULL;
        }
        self->mPage = 1;
        PagesWrite(self);
    }
    return self;
}
