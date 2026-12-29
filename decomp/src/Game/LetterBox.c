#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/ViewClear.h"
#include "Game/LetterBox.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"

/* The black bars of scenes: they fade in, then the picture itself is made lower, and the other way round. */

enum {                              /* mState & kBoxState */
    kBoxGone = 0,
    kBoxGoes = 1,
    kBoxComes = 2,
    kBoxThere = 3,
    kBoxState = 3
};

typedef struct LetterBox {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mScript;                    /* 0x34 */
    s32 mTop, mBottom;              /* 0x38  the bars' heights, of 448 */
    s32 mFrames;                    /* 0x40  how long they take */
    s32 mUsualFrames;               /* 0x44 */
    s32 mTime;                      /* 0x48  -1: about to start */
    s32 mState;                     /* 0x4C */
    f32 mSpeed;                     /* 0x50 */
    f32 mShown;                     /* 0x54  0 to 256: for the first half the outer edges get darker, then the inner ones */
    DrawCall* mDraw;                /* 0x58 */
    DisplayLists mLists;            /* 0x5C */
} LetterBox;
CHECK_SIZEOF(LetterBox, 0x78);

extern LetterBox* gLetterBox;       /* 8057F6D8 */

static s32 LetterBoxMessages(LetterBox* self) {
    Channel* channel;
    s32 count;
    Message* message;

    count = MessagesFor(self->mName, &message);
    channel = &gChannels[0];
    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            if ((self->mState & kBoxState) == kBoxGone) {
                self->mState = kBoxComes;
                self->mTime = -1;
                self->mFrames = message->mWords[1];
            } else if ((self->mState & kBoxState) == kBoxGoes) {
                self->mState = kBoxComes;
                self->mFrames = self->mTime;
                self->mTime = -1;
            }
            break;
        case 1:
            if ((self->mState & kBoxState) == kBoxThere) {
                self->mState = kBoxGoes;
                self->mTime = -1;
                self->mFrames = message->mWords[1];
                ChannelSetScreen(&gChannels[0], channel->mX, channel->mY, channel->mWidth, channel->mHeight);
            } else if ((self->mState & kBoxState) == kBoxComes) {
                self->mState = kBoxGoes;
                self->mFrames = self->mTime;
                self->mTime = -1;
                ChannelSetScreen(&gChannels[0], channel->mX, channel->mY, channel->mWidth, channel->mHeight);
            }
            break;
        case 2:
            self->mDraw->mFlags |= 0x100;
            ActorEnd(self);
            return -1;
        }
        message--;
    }
    return 0;
}

/* The picture is 0x2000 wide and 0x1C00 high here. */
#define BOX_Y(line) ((line) * 0x1C00 / 448)
#define BOX_CORNER(x, y, color)                        \
    GXPosition2s16(x, y);                              \
    GXColor4u8(color[0], color[1], color[2], color[3]); \
    GXTexCoord2u16(0, 0)

static void LetterBoxMake(LetterBox* self) {
    s32 outer, inner;
    DisplayLists* before;

    self->mShown += self->mSpeed;
    if (self->mShown > 256.0f) {
        self->mShown = 256.0f;
    }
    if (self->mShown < 0.0f) {
        self->mShown = 0.0f;
    }
    outer = self->mShown;
    inner = outer - 128;
    if (outer > 128) {
        outer = 128;
    }
    if (inner > 128) {
        inner = 128;
    }
    if (inner < 0) {
        inner = 0;
    }
    {
        s8 inside[4] = {0, 0, 0, 0};
        s8 outside[4] = {0, 0, 0, 0};

        if (outer != 0) {
            outside[3] = outer * 2 - 1;
        }
        if (inner != 0) {
            inside[3] = inner * 2 - 1;
        }
        before = fn_7F2EA4A0(&self->mLists);
        fn_7F2EA87C();
        fn_7F2EA990();
        GXBegin(0x80, 4, 8);
        BOX_CORNER(0, 0, outside);
        BOX_CORNER(0x2000, 0, outside);
        BOX_CORNER(0x2000, BOX_Y(self->mTop), inside);
        BOX_CORNER(0, BOX_Y(self->mTop), inside);
        BOX_CORNER(0, BOX_Y(448 - self->mBottom), inside);
        BOX_CORNER(0x2000, BOX_Y(448 - self->mBottom), inside);
        BOX_CORNER(0x2000, 0x1C00, outside);
        BOX_CORNER(0, 0x1C00, outside);
        GXEnd();
    }
    fn_7F2EA688(&self->mLists, before);
}

static void LetterBoxUpdate(LetterBox* self) {
    s32 state;

    if (LetterBoxMessages(self) != 0) {
        return;
    }
    state = self->mState & kBoxState;
    if (state == kBoxGone) {
        return;
    }
    if (state == kBoxThere) {
        return;
    }
    fn_7F2EA428(&self->mLists);
    if (self->mTime == -1) {
        self->mDraw->mFlags &= ~0x100;
        if (self->mFrames <= 0) {
            self->mFrames = self->mUsualFrames;
        }
        if ((self->mState & kBoxState) == kBoxGoes) {
            self->mSpeed = -self->mShown / self->mFrames;
        } else {
            self->mSpeed = (256.0f - self->mShown) / self->mFrames;
        }
        self->mTime++;
    }
    LetterBoxMake(self);
    if (self->mTime++ >= self->mFrames) {
        if ((self->mState & kBoxState) == kBoxComes) {
            self->mState = kBoxThere;
            fn_7F3AE554(&gChannels[0], 0, self->mTop - 2, 511, 450 - self->mBottom);
        } else if ((self->mState & kBoxState) == kBoxGoes) {
            self->mDraw->mFlags |= 0x100;
            self->mState &= ~kBoxState;
        }
    }
}

static void LetterBoxEnd(LetterBox* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    fn_7F2EA3DC(&self->mLists);
    ChannelSetScreen(&gChannels[0], gChannels[0].mX, gChannels[0].mY, gChannels[0].mWidth, gChannels[0].mHeight);
    gLetterBox = NULL;
}

static void LetterBoxReadOptions(LetterBox* self) {
    s32 option;

    while ((option = ScriptNextOption()) != 0) {
        switch (option) {
        case 't':
            self->mTop = ScriptNextNumber();
            self->mTop = self->mTop * 448 / 224;
            break;
        case 'b':
            self->mBottom = ScriptNextNumber();
            self->mBottom = self->mBottom * 448 / 224;
            break;
        case 'f':
            self->mUsualFrames = ScriptNextNumber();
            break;
        }
    }
}

static void LetterBoxDraw(void* data) {
    LetterBox* self = data;

    if (self != NULL) {
        fn_7F2EA6CC(&self->mLists);
    }
}

static s32 LetterBoxInit(LetterBox* self, s32 name, s32 script) {
    DrawCall* draw;

    self->mName = name;
    self->mScript = script;
    self->mState = 0;
    self->mTime = 0;
    self->mFrames = 0;
    self->mUsualFrames = 0;
    self->mTop = 0;
    self->mBottom = 0;
    self->mShown = 0.0f;
    LetterBoxReadOptions(self);
    draw = DrawCallNew(kDrawCallLast, 4, 128);
    self->mDraw = draw;
    if (draw == NULL) {
        return -1;
    }
    self->mDraw->mFlags |= 0x100;
    DrawCallShow(draw);
    DrawCallSet(draw, LetterBoxDraw, self);
    fn_7F2EA328(&self->mLists, 10);
    return 0;
}

void* fn_7F21A3B0(s32 name, s32 script) {
    LetterBox* self;

    if (gLetterBox != NULL) {
        return (void*)1;
    }
    self = ActorNew(8, 0x2000, sizeof(LetterBox), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LetterBoxUpdate, (ActorFunc)LetterBoxEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LetterBoxInit(self, name, script) < 0) {
            ActorEnd(self);
            return NULL;
        }
        gLetterBox = self;
    }
    return self;
}
