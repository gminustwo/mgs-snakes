#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/GameState.h"
#include "Engine/ObjectDraw.h"
#include "Engine/System.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"
#include "Game/Picture.h"
#include "Game/ScreenTones.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/OS.h"

/* The picture is copied from the screen with one byte a pixel, its brightness, and drawn over itself in the colors of a palette. */

enum { kWidth = 512, kHeight = 448, kColors = 256 };

enum {
    kTonesHeat = 0,
    kTonesNight = 1,
    kTonesGray = 2,                 /* no palette */
    kTonesBrown = 3,
    kTonesViolet = 4,
    kTonesGray2 = 5
};

typedef struct ScreenTones {
    Actor mActor;                   /* 0x000 */
    u8 x30_[4];
    DrawCall* mDraw;                /* 0x034 */
    s32 mKind;                      /* 0x038 */
    u8 x3c_[4];
    s32 mHasLines;                  /* 0x040  every fourth one is drawn over */
    GXColor mColor;                 /* 0x044  all is multiplied by it */
    s32 mLineAlpha;                 /* 0x048 */
    GXTexObj mTexture;              /* 0x04C */
    GXTlutObj mPalette;             /* 0x06C */
    u8 x78_[0x28];
    u16 mColors[kColors];           /* 0x0A0  5, 6 and 5 bits; it has to begin at a multiple of 32 */
    Picture* mLine;                 /* 0x2A0  one that runs down, or NULL */
    u8 x2a4_[0x1C];
} ScreenTones;
CHECK_SIZEOF(ScreenTones, 0x2C0);

static ScreenTones* sTones;         /* 80580E68  nobody reads it */
static f32 sLineY = 32.0f;          /* 7F486258 */

/* cold to warm; red is the lowest byte */
static u32 sHeatColors[8] = {
    0x80FF8000, 0x80FFFF00, 0x8080FF00, 0x8000FF00, 0x8000FF80, 0x8000FFFF, 0x800080FF, 0x800000FF
};

static void ScreenTonesUpdate(ScreenTones* self) {
}

static void ScreenTonesEnd(ScreenTones* self) {
    sTones = NULL;
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    if (self->mKind == kTonesHeat) {
        lbl_8059F24C &= ~1;
    } else if (self->mKind == kTonesNight) {
        lbl_8059F24C &= ~2;
    }
}

static void ScreenTonesLineUpdate(ScreenTones* self) {
    Pair from, to;
    s32 gray;

    if (gPause == 0) {
        if (sLineY >= 0.0f && sLineY < 360.0f) {
            gray = 0xC0;
            if (gFrames & 1) {
                gray = 0x88;
            }
            fn_7F2E1B58(self->mLine, 0, gray, gray, gray, 0x20);
            fn_7F2E1B58(self->mLine, 1, gray, gray, gray, 0x20);
            from.x = 0.0f;
            from.y = sLineY;
            to.x = 512.0f;
            to.y = sLineY;
            fn_7F2E1B1C(self->mLine, &from, &to);
            sLineY += 1.5;
        } else {
            sLineY = 32.0f;
        }
    }
}

static void ScreenTonesLineEnd(ScreenTones* self) {
    sTones = NULL;
    fn_7F2E18D4(self->mLine);
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    if (self->mKind == kTonesHeat) {
        lbl_8059F24C &= ~1;
    } else if (self->mKind == kTonesNight) {
        lbl_8059F24C &= ~2;
    }
}

/* pixels to sixteenths of them */
#define SCREEN_Y(y) ((y) * (kHeight * 16) / kHeight)

static void ScreenTonesDraw(void* data) {
    ScreenTones* self = data;
    void* image;
    s32 i, y;

    image = fn_8004C6F0();
    fn_8004B784(0, 4);
    fn_8004B784(1, 4);
    GXSetTexCopySrc(0, 0, kWidth, kHeight);
    GXSetTexCopyDst(kWidth, kHeight, 1, 0);
    GXCopyTex(image, 0);
    switch (self->mKind) {
    case kTonesHeat:
    case kTonesNight:
    case kTonesBrown:
    case kTonesViolet:
        GXInitTexObjCI(&self->mTexture, image, kWidth, kHeight, 9, 0, 0, 0, 0);
        GXLoadTlut(&self->mPalette, 0);
        break;
    case kTonesGray:
    case kTonesGray2:
        GXInitTexObj(&self->mTexture, image, kWidth, kHeight, 1, 0, 0, 0);
        break;
    }
    GXInitTexObjLOD(&self->mTexture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    GXPixModeSync();
    GXSetZMode(1, 7, 0);
    GXSetTevAlphaIn(0, 7, 7, 7, 6);
    GXSetTevColorIn(0, 15, 8, 2, 15);
    fn_8004D870();
    fn_7F2EAB18(&self->mTexture, 0, 0, kWidth * 16, kHeight * 16, self->mColor);
    fn_8004D990();
    if (self->mHasLines != 0) {
        fn_7F2EA944();
        GXSetLineWidth(6, 0);
        GXSetTevColor(1, (GXColor){0, 0, 0, self->mLineAlpha});
        y = 0;
        GXBegin(kGXLines, 4, 224);
        for (i = 0; i < 112; i++, y += 4) {
            GXPosition2s16(0, SCREEN_Y((s16)y));
            GXTexCoord2u16(0, 0);
            GXPosition2s16(kWidth * 16, SCREEN_Y((s16)y));
            GXTexCoord2u16(0, 0);
        }
        GXEnd();
    }
    GXSetZMode(1, 3, 1);
}

#define COLOR565(r, g, b) ((r) << 11 | (g) << 5 | (b))

static u16 ColorTo565(u32 number) {
    GXColor color = fn_7F2EA28C(number);
    u16 all;

    color.r >>= 3;
    color.g >>= 2;
    color.b >>= 3;
    all = color.r;
    all <<= 5;
    all |= color.g;
    all <<= 6;
    all |= color.b;
    return all;
}

static s32 ScreenTonesInit(ScreenTones* self, s32 kind) {
    DrawCall* draw;
    s32 i, at;

    self->mKind = kind;
    self->mDraw = draw = DrawCallNew(kDrawCallWorld | 0xE0, 4, 140);
    if (draw == NULL) {
        return -1;
    }
    DrawCallShow(draw);
    DrawCallSet(draw, ScreenTonesDraw, self);
    switch (kind) {
    case kTonesHeat:
        lbl_8059F24C |= 1;
        for (i = 0; i < kColors; i++) {
            self->mColors[i] = ColorTo565(sHeatColors[i / 32]);
        }
        GXInitTlutObj(&self->mPalette, self->mColors, 1, kColors);
        DCFlushRange(self->mColors, sizeof(self->mColors));
        break;
    case kTonesNight:
        lbl_8059F24C |= 2;
        for (i = 0; i < 128; i++) {
            self->mColors[i] = COLOR565(0, i * 63 / 127, 0);
        }
        for (i = 0; i < 128; i++) {
            s32 other = i * 31 / 127;

            at = i + 128;
            self->mColors[at] = self->mColors[127] | other << 11 | other;
        }
        GXInitTlutObj(&self->mPalette, self->mColors, 1, kColors);
        DCFlushRange(self->mColors, sizeof(self->mColors));
        break;
    case kTonesGray:
        break;
    case kTonesBrown:
        for (i = 0; i < 100; i++) {
            self->mColors[i] = COLOR565(i * 15 / 99, i * 22 / 99, i * 12 / 99);
        }
        for (i = 0; i < 156; i++) {
            at = i + 100;
            self->mColors[at] = COLOR565(i * 15 / 155 + 15, i * 22 / 155 + 22, i * 12 / 155 + 12);
        }
        GXInitTlutObj(&self->mPalette, self->mColors, 1, kColors);
        DCFlushRange(self->mColors, sizeof(self->mColors));
        break;
    case kTonesViolet:
        for (i = 0; i < 128; i++) {
            self->mColors[i] = COLOR565(i * 31 / 127, 0, 0);
        }
        for (i = 0; i < 128; i++) {
            s32 green = i * 63 / 127;
            s32 blue = i * 31 / 127;

            at = i + 128;
            self->mColors[at] = self->mColors[127] | green << 5 | blue;
        }
        GXInitTlutObj(&self->mPalette, self->mColors, 1, kColors);
        DCFlushRange(self->mColors, sizeof(self->mColors));
        break;
    case kTonesGray2:
        break;
    }
    return 0;
}

/* while a cutscene runs */
static s32 ScreenTonesSceneMessage(void* actor, s32 message, s32 value) {
    ScreenTones* self = actor;

    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        if (self->mLine != NULL) {
            self->mLine->mFlags &= ~kPictureUnseen;
        }
        break;
    case 1:
        self->mDraw->mFlags |= kDrawCallNotIn;
        if (self->mLine != NULL) {
            self->mLine->mFlags |= kPictureUnseen;
        }
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

#define TONES_NEW(self, update, end)                                \
    ActorSetFuncs(self, (ActorFunc)update, (ActorFunc)end);         \
    self->mActor.mFlags |= 0x80;                                    \
    self->mActor.mSibling = NULL;                                   \
    self->mActor.mOwner = NULL;                                     \
    self->mActor.mChild = NULL;                                     \
    self->mActor.mMessage = ActorDefaultMessage

void* fn_7F2CF3B4(void) {
    ScreenTones* self = ActorNew(10, 0x2000, sizeof(ScreenTones), 0);

    if (self != NULL) {
        TONES_NEW(self, ScreenTonesUpdate, ScreenTonesEnd);
        self->mColor = (GXColor){255, 255, 255, 255};
        self->mLineAlpha = 164;
        if (ScreenTonesInit(self, kTonesGray) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sTones = self;
        self->mHasLines = 1;
        if (lbl_805732DC) {
            ActorSetMessage(self, ScreenTonesSceneMessage);
        }
    }
    return self;
}

void* fn_7F2CF4A0(void) {
    ScreenTones* self = ActorNew(10, 0x2000, sizeof(ScreenTones), 0);

    if (self != NULL) {
        TONES_NEW(self, ScreenTonesUpdate, ScreenTonesEnd);
        self->mColor = (GXColor){255, 255, 255, 255};
        self->mLineAlpha = 164;
        if (ScreenTonesInit(self, kTonesHeat) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sTones = self;
        self->mHasLines = 1;
        if (lbl_805732DC) {
            ActorSetMessage(self, ScreenTonesSceneMessage);
        }
    }
    return self;
}

void* fn_7F2CF58C(void) {
    ScreenTones* self = ActorNew(10, 0x2000, sizeof(ScreenTones), 0);

    if (self != NULL) {
        TONES_NEW(self, ScreenTonesUpdate, ScreenTonesEnd);
        self->mColor = (GXColor){255, 255, 255, 255};
        self->mLineAlpha = 164;
        if (ScreenTonesInit(self, kTonesNight) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sTones = self;
        self->mHasLines = 1;
        if (lbl_805732DC) {
            ActorSetMessage(self, ScreenTonesSceneMessage);
        }
    }
    return self;
}

void* fn_7F2CF678(s32 hasLines, const s32* rgb) {
    ScreenTones* self = ActorNew(10, 0x2000, sizeof(ScreenTones), 0);

    if (self != NULL) {
        TONES_NEW(self, ScreenTonesUpdate, ScreenTonesEnd);
        self->mColor = (GXColor){rgb[0], rgb[1], rgb[2], 255};
        self->mLineAlpha = 164;
        if (ScreenTonesInit(self, kTonesGray) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sTones = self;
        self->mHasLines = hasLines;
        if (lbl_805732DC) {
            ActorSetMessage(self, ScreenTonesSceneMessage);
        }
    }
    return self;
}

/* The game doesn't use its parameter: there are never lines. */
void* fn_7F2CF788(s32 hasLines) {
    ScreenTones* self = ActorNew(10, 0x2000, sizeof(ScreenTones), 0);

    if (self != NULL) {
        TONES_NEW(self, ScreenTonesUpdate, ScreenTonesEnd);
        self->mColor = (GXColor){192, 192, 192, 255};
        self->mLineAlpha = 164;
        if (ScreenTonesInit(self, kTonesBrown) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sTones = self;
        self->mHasLines = 0;
        if (lbl_805732DC) {
            ActorSetMessage(self, ScreenTonesSceneMessage);
        }
    }
    return self;
}

void* fn_7F2CF874(void) {
    ScreenTones* self = ActorNew(10, 0x2000, sizeof(ScreenTones), 0);

    if (self != NULL) {
        TONES_NEW(self, ScreenTonesUpdate, ScreenTonesEnd);
        self->mColor = (GXColor){127, 47, 0, 255};
        self->mLineAlpha = 164;
        if (ScreenTonesInit(self, kTonesGray2) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sTones = self;
        self->mHasLines = 1;
        if (lbl_805732DC) {
            ActorSetMessage(self, ScreenTonesSceneMessage);
        }
    }
    return self;
}

void* fn_7F2CF960(s32 hasLines, u32 color) {
    ScreenTones* self = ActorNew(10, 0x2000, sizeof(ScreenTones), 0);

    if (self != NULL) {
        TONES_NEW(self, ScreenTonesLineUpdate, ScreenTonesLineEnd);
        self->mColor.r = color;
        self->mColor.g = color >> 8;
        self->mColor.b = color >> 16;
        self->mColor.a = 255;
        if (ScreenTonesInit(self, kTonesViolet) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sTones = self;
        self->mHasLines = hasLines;
        self->mLineAlpha = 255;
        self->mLine = fn_7F2E17D4(kPictureLine, 0, NULL);
        if (self->mLine != NULL) {
            fn_7F2E1B1C(self->mLine, (Pair*)&lbl_7F493220, (Pair*)&lbl_7F493220);
            self->mLine->mAlpha = 0x44;
            self->mLine->mFlags |= 0x2001;
            fn_7F2E1578(self->mLine, 7);
            fn_7F2E1B58(self->mLine, 0, 0, 0, 0, 128);
            fn_7F2E1B58(self->mLine, 1, 0, 0, 0, 128);
            self->mLine->mFlags &= ~kPictureUnseen;
        }
        if (lbl_805732DC) {
            ActorSetMessage(self, ScreenTonesSceneMessage);
        }
    }
    return self;
}
