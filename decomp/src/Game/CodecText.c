#include "Engine/ViewClear.h"
#include "Game/Caption.h"
#include "Game/CodecText.h"
#include "Game/CodecTools.h"
#include "Runtime/String.h"

/* The text of the codec's screen: what is said, and the answers to choose from. */

static s32 CodecTextMakeDraw(CodecText* self, s32 x, s32 y) {
    DrawCall* draw = DrawCallNewMiddle(kDrawCallAlways | kDrawCallLast, 8);

    if (draw == NULL) {
        return -1;
    }
    self->mDraw = draw;
    DrawCallShow(draw);
    DrawCallSet(draw, CodecDraw, NULL);
    self->mX = x;
    self->mY = y;
    self->mShownWidth = self->mWidth;
    self->mShownHeight = self->mHeight;
    return 0;
}

/* The game counts 640 pixels in a line, the picture is drawn to 512. */
static void CodecTextDraw(CodecText* self, s32 width) {
    DisplayLists* before = fn_7F2EA4A0(&self->mLists);
    s32 left, top, right, bottom;
    GXColor color = {255, 255, 255, 255};

    width = width * 512 / 640;
    left = (512 - width) / 2 * 16;
    top = self->mY * 16;
    right = self->mShownWidth * 512 / 640 * 16;
    bottom = self->mShownHeight * 16;
    GXSetBlendMode(1, 4, 5, 0);
    fn_7F2EAB18(&self->mPicture.mTexture, left, top, left + right, top + bottom, color);
    fn_7F2EA688(&self->mLists, before);
}

void CodecTextStart(CodecText* self, s32 x, s32 y) {
    CodecTextMakeDraw(self, x, y);
}

void CodecTextShow(CodecText* self, char* string) {
    Text text;

    memset(self->mPixels, 0, self->mSize);
    if (string != NULL) {
        s32 width;

        TextInit(&text, &self->mPicture);
        TextSetPlace(&text, 0, 0);
        TextSetColor(&text, 0);
        TextLayout(&text, (u8*)string);
        width = TextLayoutWidth(&text);
        CodecTextDraw(self, width);
    }
    if (string == NULL) {
        fn_7F2EA428(&self->mLists);
    }
}

static void CodecTextDrawColored(CodecText* self, s32 width, s32 y, s32 height, GXColor color, f32 u1, f32 v1, f32 u2, f32 v2) {
    DisplayLists* before = fn_7F2EA4A0(&self->mLists);
    s32 left, top, right;

    width = width * 512 / 640;
    left = (512 - width) / 2 * 16;
    top = (self->mY + y) * 16;
    right = self->mShownWidth * 512 / 640 * 16;
    GXSetBlendMode(1, 4, 5, 0);
    fn_7F2EAC20(&self->mPicture.mTexture, left, top, left + right, top + height * 16, color, u1, v1, u2, v2);
    fn_7F2EA688(&self->mLists, before);
}

void CodecTextDrawPart(CodecText* self, s32 width, s32 top, s32 height, s32 isBright, f32 left, f32 upper, f32 right, f32 lower) {
    GXColor color;

    if (isBright) {
        color = (GXColor){255, 255, 255, 255};
    } else {
        color = (GXColor){128, 128, 128, 255};
    }
    CodecTextDrawColored(self, width, top, height, color, left, upper, right, lower);
}

s32 CodecTextLine(CodecText* self, s32 isChosen, s32 count, s32 line, char* string, s32 isNew) {
    Text text;
    s32 width;                      /* the game doesn't set it when there is no text */

    if (string != NULL) {
        s32 y = (self->mHeight - 36) * line / count;

        TextInit(&text, &self->mPicture);
        TextSetPlace(&text, 0, y);
        TextSetColor(&text, 1 - isChosen);
        text.mPicture->mIsNew = isNew;
        TextLayout(&text, (u8*)string);
        width = TextLayoutWidth(&text);
    }
    return width;
}

void CodecTextInit(CodecText* self, s32 width, s32 height) {
    s32 size;

    width += 48;
    if (width > 512) {
        width = 512;
    }
    size = width * height * 4 / 8;
    self->mSize = size;
    self->mWidth = width;
    self->mHeight = height;
    self->mPixels = CodecAlloc(size);
    TextPictureInit(&self->mPicture, self->mPixels, width, height, 0, GameLanguage == 7 ? 12 : 4, 2);
}

void CodecTextHide(CodecText* self) {
    self->mDraw->mFlags |= 0x100;
}

void CodecTextUnhide(CodecText* self) {
    self->mDraw->mFlags &= ~0x100;
}

void CodecTextFree(CodecText* self) {
    DrawCallHide(self->mDraw);
    DrawCallFree(self->mDraw);
    self->mDraw = NULL;
    CodecFreeLater(self->mPixels);
}
