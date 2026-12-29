#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/ViewClear.h"
#include "Game/CodecTools.h"
#include "Game/TextWindow.h"
#include "Sdk/OS.h"

/* A picture that texts are drawn into, shown on the screen in parts of any size. */

typedef u8* (*TextCommandFunc)(Text* text, u8* at, s32 number);

extern TextCommandFunc lbl_80574680;                        /* what "#C" does in the texts of all windows */

/* A guess: the codec's screen is there. */
s32 fn_7F19C688(void) {
    s32 is = 0;

    if (gState->x15b4_ == 2 || gState->x15b4_ == 3) {
        is = 1;
    }
    return is;
}

static void TextWindowAddDraw(TextWindow* self, s32 flags, s32 order, DrawCallFunc draw, void* data) {
    self->mDrawCall = DrawCallNew(flags, 4, order);
    DrawCallShow(self->mDrawCall);
    DrawCallSet(self->mDrawCall, draw, data);
}

static void TextWindowDraw(void* data) {
    TextWindow* self = data;

    if (self != NULL) {
        fn_7F2EA6CC(&self->mLists);
    }
}

void fn_7F19C738(void* window) {
    TextWindow* self = window;

    if (self != NULL) {
        fn_8004C788();
        MemClear(self->mPixels, self->mSize);
    }
}

static void TextSetCommand(Text* text, TextCommandFunc command) {
    text->mCommand = command;
}

/* How many lines it has. */
static s32 TextWindowWrite(TextWindow* self, s32 x, s32 y, s32 width, s32 height, s32 spaceX, s32 spaceY, const char* string) {
    Text text;

    fn_8004C788();
    if (x < 0) {
        x = 0;
    }
    if (y < 0) {
        y = 0;
    }
    self->mPicture.mSpaceX = spaceX;
    self->mPicture.mSpaceY = spaceY;
    TextInit(&text, &self->mPicture);
    text.mX = x;
    text.mY = y;
    TextSetCommand(&text, lbl_80574680);
    TextLayout(&text, (u8*)string);
    return text.mLines;
}

s32 fn_7F19C814(void* window, s32 x, s32 y, s32 width, s32 height, s32 spaceX, s32 spaceY, const char* text) {
    TextWindow* self = window;

    if (self != NULL) {
        TextWindowWrite(self, x, y, width, height, spaceX, spaceY, text);
        return self->mPicture.mUsedWidth;
    }
    return 0;
}

void fn_7F19C850(void* window, s32 left, s32 top, s32 right, s32 bottom, s32 x, s32 y, s32 x2, s32 y2, u32 color) {
    TextWindow* self = window;
    GXColor to;
    DisplayLists* before;
    f32 u1, v1, u2, v2;

    if (self != NULL) {
        to = fn_7F2EA28C(color);
        if (to.a != 0) {
            before = fn_7F2EA4A0(&self->mLists);
            DCFlushRange(self->mPixels, self->mSize);
            u1 = (f32)x / self->mPicture.mWidth;
            v1 = (f32)y / self->mPicture.mHeight;
            u2 = (f32)x2 / self->mPicture.mWidth;
            v2 = (f32)y2 / self->mPicture.mHeight;
            fn_7F2EAC20(&self->mPicture.mTexture, left, top, right, bottom, to, u1, v1, u2, v2);
            fn_7F2EA688(&self->mLists, before);
        }
    }
}

void fn_7F19C9BC(void* window, s32 left, s32 top, s32 right, s32 bottom, s32 x, s32 y, s32 x2, s32 y2, u32 color) {
    TextWindow* self = window;
    GXColor to;
    DisplayLists* before;
    f32 u1, v1, u2, v2;

    if (self != NULL) {
        to = fn_7F2EA28C(color);
        if (to.a != 0) {
            before = fn_7F2EA4A0(&self->mLists);
            DCFlushRange(self->mPixels, self->mSize);
            u1 = (f32)x / self->mPicture.mWidth;
            v1 = (f32)y / self->mPicture.mHeight;
            u2 = (f32)x2 / self->mPicture.mWidth;
            v2 = (f32)y2 / self->mPicture.mHeight;
            fn_7F2EAC20(&self->mPicture.mTexture, left << 4, top << 4, right << 4, bottom << 4, to, u1, v1, u2, v2);
            fn_7F2EA688(&self->mLists, before);
        }
    }
}

void fn_7F19CB2C(void* window, s32 left, s32 top, s32 right, s32 bottom, s32 x, s32 y, s32 x2, s32 y2, u32 color) {
    u32 edge = color & 0xFF000000;

    fn_7F19C9BC(window, left - 1, top, right - 1, bottom, x, y, x2, y2, edge);
    fn_7F19C9BC(window, left + 1, top, right + 1, bottom, x, y, x2, y2, edge);
    fn_7F19C9BC(window, left, top - 1, right, bottom - 1, x, y, x2, y2, edge);
    fn_7F19C9BC(window, left, top + 1, right, bottom + 1, x, y, x2, y2, edge);
    fn_7F19C9BC(window, left, top, right, bottom, x, y, x2, y2, color);
}

void fn_7F19CC40(TextWindow* window, s32 on) {
    window->mPicture.mIsNew = on;
}

static void TextWindowUpdate(TextWindow* self) {
    fn_7F2EA428(&self->mLists);
}

static void TextWindowEnd(TextWindow* self) {
    DrawCallHide(self->mDrawCall);
    DrawCallFree(self->mDrawCall);
    fn_7F2EA3DC(&self->mLists);
    MemoryFreeLater(self->mPixels);
}

static s32 TextWindowInit(TextWindow* self, s32 width, s32 height, s32 isAlways) {
    self->mWidth = width;
    self->mHeight = height;
    self->mIsAlways = isAlways;
    fn_7F2EA328(&self->mLists, 128);
    if (self->mIsAlways == 0) {
        TextWindowAddDraw(self, kDrawCallLast, 240, TextWindowDraw, self);
    } else {
        TextWindowAddDraw(self, kDrawCallLast | kDrawCallAlways, 240, TextWindowDraw, self);
    }
    self->mWidth += 7;
    self->mWidth &= ~7;
    self->mHeight += 7;
    self->mHeight &= ~7;
    self->mSize = self->mWidth * self->mHeight / 2;
    self->mPixels = GV_AllocMemory(self->mSize);
    if (self->mPixels == NULL) {
        return -1;
    }
    MemClear(self->mPixels, self->mSize);
    TextPictureInit(&self->mPicture, self->mPixels, self->mWidth, self->mHeight, 0, 12, 2);
    TextWindowUpdate(self);
    return 0;
}

void* fn_7F19CDDC(s32 width, s32 height, s32 r5, s32 xa8) {
    TextWindow* self = ActorNew(1, 0x2000, sizeof(TextWindow), 0xA0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TextWindowUpdate, (ActorFunc)TextWindowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->xa8_ = xa8;
        if (TextWindowInit(self, width, height, 0) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F19CE98(s32 width, s32 height, s32 order) {
    TextWindow* self = ActorNew(1, 0x2000, sizeof(TextWindow), order + 0xA0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TextWindowUpdate, (ActorFunc)TextWindowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TextWindowInit(self, width, height, 0) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F19CF4C(void) {
    return fn_7F19CE98(768, 768, 0);
}

void* fn_7F19CF78(s32 width, s32 height) {
    TextWindow* self = CodecAlloc(sizeof(TextWindow));

    if (self != NULL) {
        MemClear(self, sizeof(TextWindow));
        ActorSetFree(self, CodecFree);
        ActorSetFlags(self, 0x2000);
        ActorSetGroups(self, 7);
        ActorInsert(0, (Actor*)self, 0x1FF);
        ActorSetFuncs(self, (ActorFunc)TextWindowUpdate, (ActorFunc)TextWindowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TextWindowInit(self, width, height, 1) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F19D064(s32 width, s32 height, s32 order) {
    TextWindow* self = ActorNew(1, 0x4000, sizeof(TextWindow), order);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TextWindowUpdate, (ActorFunc)TextWindowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TextWindowInit(self, width, height, 1) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F19D118(void) {
    return fn_7F19D064(768, 512, 0xFF);
}
