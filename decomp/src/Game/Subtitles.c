#include "Engine/Actor.h"
#include "Engine/ByteOrder.h"
#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Game/Caption.h"
#include "Game/Font.h"
#include "Game/StreamSound.h"
#include "Game/Subtitles.h"
#include "Runtime/String.h"
#include "Sound/Voice.h"

/* The lines that go with speech from the disk. A block has texts, each with the time from which to which it is shown, a list of times at which
 * the script is told something, and a font of its own. */

typedef struct SubtitleText {
    s32 mFrom;                      /* 0x0 */
    s32 mTo;                        /* 0x4 */
    s32 x8_;                        /* 0x8 */
    s32 mNext;                      /* 0xC  how far the next one is */
    char mText[4];                  /* 0x10 */
} SubtitleText;

typedef struct SubtitleEvent {
    s32 mTime;                      /* 0x0 */
    s32 mValues[2];                 /* 0x4 */
    s32 xc_;                        /* 0xC */
} SubtitleEvent;
CHECK_SIZEOF(SubtitleEvent, 0x10);

typedef struct Subtitles {
    Actor mActor;                   /* 0x00 */
    s32 mKind;                      /* 0x30  the language in the upper half, 0: any */
    Stream* mStream;                /* 0x34 */
    s32 mIsShown;                   /* 0x38 */
    SubtitleText* mText;            /* 0x3C  NULL: all were shown */
    SubtitleText* mTextsEnd;        /* 0x40 */
    SubtitleEvent* mEvent;          /* 0x44  the next one */
    SubtitleEvent* mEventsEnd;      /* 0x48  the font follows */
    s32 mTime;                      /* 0x4C */
    s32 mFontOffset;                /* 0x50  the block: where the font begins, from mTexts on */
    u8 mTexts[0x13FC];              /* 0x54 */
} Subtitles;
CHECK_SIZEOF(Subtitles, 0x1450);

extern Subtitles* gSubtitles;       /* 80557600  NULL: none */

static void SubtitleTextFix(SubtitleText* text) {
    ByteOrderFix4(&text->mFrom);
    ByteOrderFix4(&text->mTo);
    ByteOrderFix4(&text->x8_);
    ByteOrderFix4(&text->mNext);
}

static void SubtitlesTake(Subtitles* self, s32 events) {
    s32 offset = self->mFontOffset;

    ByteOrderFix4(&offset);
    self->mText = (SubtitleText*)self->mTexts;
    SubtitleTextFix(self->mText);
    self->mEventsEnd = (SubtitleEvent*)((u8*)self->mText + offset);
    if (events > 0) {
        self->mEvent = (SubtitleEvent*)((u8*)self->mText + offset - events);
        self->mTextsEnd = (SubtitleText*)self->mEvent;
    } else {
        self->mEvent = NULL;
        self->mTextsEnd = (SubtitleText*)self->mEventsEnd;
    }
    if (self->mText == self->mTextsEnd) {
        self->mText = NULL;
    }
    FontSet(3, (u8*)self->mEventsEnd + 4);
    self->mIsShown = 0;
}

static void SubtitlesNext(Subtitles* self) {
    self->mText = (SubtitleText*)((u8*)self->mText + self->mText->mNext);
    SubtitleTextFix(self->mText);
    if (self->mText >= self->mTextsEnd) {
        self->mText = NULL;
    }
}

/* In 1/300 s: from the sound itself while it plays. */
static void SubtitlesGetTime(Subtitles* self) {
    s32 time;

    if (fn_800569E4()) {
        time = fn_80051AF0(StreamSoundVoice(), 0);
        if (time < 0) {
            time = 0;
        }
        self->mTime = time * 300 / 1000;
    } else {
        self->mTime = self->mStream->mTime;
    }
}

static void SubtitlesUpdate(Subtitles* self) {
    do {
        if (self->mText == NULL && self->mEvent == NULL) {
            StreamBlockHead* block;
            struct StreamBuffer* buffer = self->mStream->mBuffer;

            block = fn_7F0FEA64(buffer, self->mKind);
            if (block != NULL) {
                memcpy(&self->mFontOffset, block, fn_7F0FEC74(buffer, block));
                SubtitlesTake(self, block[-1].mBytes);
                fn_7F0FEBD4(buffer, block);
            } else if (StreamIsOver(self->mStream)) {
                ActorEnd(self);
                return;
            }
        }
        SubtitlesGetTime(self);
        if (self->mText == NULL) {
            break;
        }
        switch (self->mIsShown) {
        case 0:
            if (self->mText->mFrom <= self->mTime) {
                self->mIsShown = 1;
                lbl_80557604 = self->mStream->mName;
                lbl_80557608 = self->mText->x8_;
                if (!(gState->mFlags & 2)) {
                    CaptionShow(self->mStream->mName, self->mText->mText);
                }
            }
            break;
        case 1:
            if (self->mText->mTo <= self->mTime) {
                CaptionHide();
                self->mIsShown = 0;
                lbl_80557604 = self->mStream->mName;
                lbl_80557608 = 0;
                SubtitlesNext(self);
            }
            break;
        }
    } while (self->mText == NULL);
    if (self->mEvent != NULL && self->mEvent->mTime <= self->mTime) {
        s32 name = (u32)self->mStream->mCallback >> 8;

        if (name != 0) {
            s32 values[3];
            ScriptArgs args;

            values[0] = self->mStream->mName;
            values[1] = self->mEvent->mValues[0];
            values[2] = self->mEvent->mValues[1];
            args.mCount = 3;
            args.mValues = values;
            ScriptCall(name, &args);
        }
        self->mEvent++;
        if (self->mEvent >= self->mEventsEnd) {
            self->mEvent = NULL;
        }
    }
}

static void SubtitlesEnd(Subtitles* self) {
    lbl_80557604 = 0;
    lbl_80557608 = 0;
    if (self->mIsShown == 1) {
        CaptionHide();
    }
    if (gSubtitles == self) {
        gSubtitles = NULL;
    }
}

void* NewSubtitles(Stream* stream, s32 kind) {
    Subtitles* self;

    if ((kind & 0xFFFF0000) && kind >> 16 != GameLanguage) {
        return NULL;
    }
    if (gSubtitles != NULL) {
        if (stream->mPriority >= gSubtitles->mStream->mPriority) {
            ActorSetUpdate(gSubtitles, (ActorFunc)StreamSkipUpdate);
            gSubtitles = NULL;
        } else {
            return NULL;
        }
    }
    self = ActorNew(1, 0x8000, sizeof(Subtitles), 0xF2);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SubtitlesUpdate, (ActorFunc)SubtitlesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mStream = stream;
        self->mText = NULL;
        self->mKind = kind;
        gSubtitles = self;
    }
    return self;
}

static StreamKind sKind = {NULL, 0, NewSubtitles};

s32 SubtitlesInit(void) {
    NewCaption();
    fn_7F018020(&sKind, 4);
    gSubtitles = NULL;
    return 0;
}

s32 StreamIsOver(Stream* stream) {
    return stream->mState == 2;
}
