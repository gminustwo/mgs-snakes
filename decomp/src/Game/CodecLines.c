#include "Engine/Actor.h"
#include "Engine/ByteOrder.h"
#include "Game/CodecParts.h"
#include "Game/Font.h"
#include "Game/Stream.h"
#include "Game/StreamSound.h"
#include "Runtime/String.h"
#include "Sound/Voice.h"

/* When something is said in a stream of the codec: blocks of the kind 6 with the times of its lines. They look like those of the subtitles
   (Game/Subtitles.c), but nothing is shown here. Times are 1/300 s. */

typedef struct CodecLine {
    s32 mFrom, mTo;                 /* 0x0 */
    s32 x8_;
    s32 mNext;                      /* 0xC  how far the next one is */
} CodecLine;
CHECK_SIZEOF(CodecLine, 0x10);

typedef struct CodecLines {
    Actor mActor;                   /* 0x00 */
    Stream* mStream;                /* 0x30 */
    s32 mKind;                      /* 0x34  the language in the upper half, 0: any */
    s32 mIsSaid;                    /* 0x38 */
    CodecLine* mLine;               /* 0x3C  NULL: all were said */
    CodecLine* mLinesEnd;           /* 0x40 */
    s32 x44_;
    s32 mTime;                      /* 0x48 */
    s32 mSize;                      /* 0x4C  the block: how long its lines are */
    u8 mLines[0xFFC];               /* 0x50 */
} CodecLines;
CHECK_SIZEOF(CodecLines, 0x104C);

extern CodecLines* lbl_80573088;    /* the newest */

static void CodecLineFix(CodecLine* line) {
    ByteOrderFix4(&line->mFrom);
    ByteOrderFix4(&line->mTo);
    ByteOrderFix4(&line->x8_);
    ByteOrderFix4(&line->mNext);
}

static void CodecLineNothing(CodecLine* line) {
}

static void CodecLinesGetTime(CodecLines* self) {
    if (fn_800569E4()) {
        s32 time = fn_80051AF0(StreamSoundVoice(), 0);

        if (time < 0) {
            time = 0;
        }
        self->mTime = time * 300 / 1000;
    } else {
        self->mTime = self->mStream->mTime;
    }
}

static void CodecLinesTake(CodecLines* self) {
    s32 size = self->mSize;

    ByteOrderFix4(&size);
    self->mLine = (CodecLine*)self->mLines;
    CodecLineFix(self->mLine);
    CodecLineNothing(self->mLine);
    self->mLinesEnd = (CodecLine*)((u8*)self->mLine + size);
    self->mIsSaid = 0;
}

static void CodecLinesNext(CodecLines* self) {
    self->mLine = (CodecLine*)((u8*)self->mLine + self->mLine->mNext);
    CodecLineFix(self->mLine);
    CodecLineNothing(self->mLine);
    if (self->mLine >= self->mLinesEnd) {
        self->mLine = NULL;
    }
}

static void CodecLinesUpdate(CodecLines* self) {
    do {
        if (self->mLine == NULL) {
            void* block;
            struct StreamBuffer* buffer = self->mStream->mBuffer;

            block = fn_7F0FEA64(buffer, self->mKind);
            if (block != NULL) {
                memcpy(&self->mSize, block, fn_7F0FEC74(buffer, block));
                fn_7F0FEBD4(buffer, block);
                CodecLinesTake(self);
            } else if (StreamIsOver(self->mStream)) {
                ActorEnd(self);
                return;
            }
        }
        CodecLinesGetTime(self);
        if (self->mLine == NULL) {
            break;
        }
        switch (self->mIsSaid) {
        case 0:
            if (self->mLine->mFrom <= self->mTime) {
                self->mIsSaid = 1;
            }
            break;
        case 1:
            if (self->mLine->mTo <= self->mTime) {
                self->mIsSaid = 0;
                CodecLinesNext(self);
            }
            break;
        }
    } while (self->mLine == NULL);
}

static void CodecLinesEnd(CodecLines* self) {
    if (self == lbl_80573088) {
        lbl_80573088 = NULL;
    }
}

s32 CodecIsSaid(void) {
    s32 result = 0;

    if (lbl_80573088 != NULL && lbl_80573088->mLine != NULL) {
        switch (lbl_80573088->mIsSaid) {
        case 0:
            result = 0;
            break;
        case 1:
            result = 1;
            break;
        }
    }
    return result;
}

static void* NewCodecLines(Stream* stream, s32 kind) {
    CodecLines* self;

    if ((kind & 0xFFFF0000) && kind >> 16 != GameLanguage) {
        return NULL;
    }
    self = ActorNew(1, 0x2000, sizeof(CodecLines), 0xF2);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CodecLinesUpdate, (ActorFunc)CodecLinesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mStream = stream;
        self->mLine = NULL;
        self->mKind = kind;
        self->x44_ = 0;
    }
    lbl_80573088 = self;
    return self;
}

static StreamKind sKind = {NULL, 0, NewCodecLines};

s32 CodecLinesInit(void) {
    fn_7F018020(&sKind, 6);
    return 0;
}
