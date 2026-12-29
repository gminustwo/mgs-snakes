#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/Memory.h"
#include "Engine/ViewClear.h"
#include "Runtime/String.h"
#include "Sdk/GX.h"
#include "Game/Caption.h"
#include "Game/Font.h"

/* The line of text at the bottom of the screen: subtitles. The text is drawn into a picture once, then a display list shows that five times:
 * dark to all four sides, and light on top. */

typedef struct Caption {
    ActorListEnd mActor;            /* 0x00  an actor without children: its own fields begin where theirs would be */
    u8 x20_[4];
    s32 mY;                         /* 0x24 */
    s32 mScale;                     /* 0x28  256: as it is */
    s32 mTextWidth;                 /* 0x2C */
    s32 mIsOff;                     /* 0x30 */
    TextPicture mPicture;           /* 0x34 */
    DrawCall mDraw;                 /* 0x78 */
    DisplayLists mLists;            /* 0x88 */
    u8 xa4_[0x1C];
    u8 mPixels[1];                  /* 0xC0  at a multiple of 32 */
} Caption;
CHECK_OFFSETOF(Caption, mPixels, 0xC0);

enum { kWidth = 504, kHeightMore = 73, kHidden = 0x100 };

extern Caption* gCaption;           /* 80556C50 */

static s8 sShifts[5][2] = {{-1, 0}, {0, -1}, {1, 0}, {0, 1}, {0, 0}};
static s32 sShownName = -1;

/* bytes: four bits for each pixel, in tiles of 8 x 8 */
static s32 CaptionSize(s32 width, s32 height) {
    return ((width + 7) & ~7) * ((height + 7) & ~7) * 4 / 8;
}

static void CaptionUpdate(Caption* self) {
    ActorAddFlags(self, 0x80000);
}

static void CaptionEnd(Caption* self) {
    DrawCallHide(&self->mDraw);
    self->mActor.mFree = MemoryFreeLater;
    fn_7F2EA3DC(&self->mLists);
    gCaption = NULL;
}

static void CaptionMakeLists(Caption* self) {
    s32 i, left, top;
    s32 scale = self->mScale;
    s32 width = scale * 403 / 256;
    s32 height = (gFontMargin + kHeightMore) * scale / 256;
    DisplayLists* before = fn_7F2EA4A0(&self->mLists);
    GXColor color = {0x10, 0x10, 0x10, 0xFF};

    GXSetBlendMode(1, 4, 5, 0);
    left = 256 - self->mScale * (self->mTextWidth / 2 * 512 / 640) / 256;
    top = self->mY + 12 - self->mScale * 24 / 256 / 2;
    for (i = 0; i < 5; i++) {
        s32 x = left + sShifts[i][0];
        s32 y = top + sShifts[i][1];

        if (i == 4) {
            color.r = 200;
            color.g = 200;
            color.b = 200;
        }
        fn_7F2EAB18(&self->mPicture.mTexture, x * 16, y * 16, (x + width) * 16, (y + height) * 16, color);
    }
    fn_7F2EA688(&self->mLists, before);
}

static void CaptionDraw(void* data) {
    if (gCaption != NULL) {
        fn_7F2EA6CC(&gCaption->mLists);
    }
}

static s32 CaptionInit(Caption* self) {
    DrawCall* draw = &self->mDraw;
    s32 size;

    draw->mFlags = 0x1C2;
    draw->mStages = 4;
    draw->mOrder = 250;
    DrawCallShow(draw);
    DrawCallSet(draw, CaptionDraw, NULL);
    TextPictureInit(&self->mPicture, self->mPixels, kWidth, (gFontMargin + 80) & ~7, 0, 12, 2);
    size = CaptionSize(kWidth, gFontMargin + kHeightMore);
    memset(self->mPixels, 0, size);
    self->mY = 358;
    self->mScale = 256;
    self->mTextWidth = 0;
    return 0;
}

void* NewCaption(void) {
    Caption* self = ActorNew(10, 0x8000, CaptionSize(kWidth, gFontMargin + kHeightMore) + 0xC0, 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CaptionUpdate, (ActorFunc)CaptionEnd);
        if (CaptionInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        fn_7F2EA328(&self->mLists, 200);
    }
    gCaption = self;
    return self;
}

void CaptionShow(s32 name, const char* text) {
    Text work;
    Caption* self = gCaption;
    s32 size = CaptionSize(kWidth, gFontMargin + kHeightMore);

    if (!self->mIsOff) {
        fn_7F2EA428(&self->mLists);
        memset(self->mPixels, 0, size);
        TextInit(&work, &self->mPicture);
        TextLayout(&work, (u8*)text);
        self->mTextWidth = TextLayoutWidth(&work);
        CaptionMakeLists(self);
        sShownName = name;
        self->mDraw.mFlags &= ~kHidden;
    }
}

void CaptionHide(void) {
    sShownName = -1;
    gCaption->mDraw.mFlags |= kHidden;
}

void CaptionSetY(s32 y) {
    gCaption->mY = y;
}

void CaptionOff(void) {
    gCaption->mIsOff = 1;
    CaptionHide();
}

s32 TextLayoutWidth(void* work) {
    return ((Text*)work)->mPicture->mUsedWidth;
}
