#include "Engine/Memory.h"
#include "Engine/CRSystem.h"
#include "Engine/Texture.h"
#include "Engine/gcn_dgd.h"
#include "Game/MenuFont.h"
#include "Runtime/Stdio.h"
#include "Sdk/GXVert.h"

/* Texts of single bytes for the menus and the displays, in three fonts whose letters are pictures of different widths. */

enum { kFontArchive = 0x382235, kLetters = 0x60, kGlyphs = 128, kListBlocks = 0x200 };

/* A letter to be drawn: two corners */
typedef struct Glyph {
    u16 u0, v0;                     /* 0x0  pixels */
    s16 x0, y0;                     /* 0x4 */
    u16 u1, v1;                     /* 0x8 */
    s16 x1, y1;                     /* 0xC */
} Glyph;
CHECK_SIZEOF(Glyph, 0x10);

typedef struct FontImage {
    s32 mName;                      /* 0x00 */
    TextureImage mImage;            /* 0x04 */
} FontImage;
CHECK_SIZEOF(FontImage, 0x38);

extern s32 lbl_80556CD4;

static s32 sUnused;
static s32 sAtOnce;                 /* 0: into the display lists. Nobody here sets it */
static FontImage sImages[kMenuFonts];
static u8 sListMemory[kListBlocks * 64] __attribute__((aligned(32)));
static DrawCall sDraw;
static MenuFont sCommon;

static const s8 sWidths0[kLetters] = {
    6, 7, 9, 11, 11, 12, 12, 6, 9, 9, 11, 12, 7, 12, 7, 11,
    11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 7, 7, 10, 12, 10, 12,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 6, 12, 12, 12, 12, 12, 12,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 9, 10, 9, 9, 12,
    11, 11, 11, 11, 11, 11, 11, 11, 11, 6, 10, 11, 6, 12, 11, 11,
    11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 9, 8, 9, 12, 8,
};
static const s8 sWidths2[kLetters] = {
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
};
static Texture sTextures[kMenuFonts] = {0};
s8 gMenuWidths1[kLetters] = {
    9, 6, 9, 10, 10, 10, 10, 6, 9, 9, 9, 10, 5, 10, 5, 8,
    9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 5, 5, 10, 10, 10, 10,
    10, 10, 10, 10, 10, 10, 10, 10, 10, 5, 9, 9, 10, 10, 10, 10,
    10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 9, 10, 9, 9, 10,
    10, 10, 10, 10, 10, 10, 10, 10, 10, 5, 7, 9, 5, 10, 10, 10,
    10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 9, 8, 9, 10, 6,
};

static void MenuFontFindImages(void);
static FontImage* MenuFontImage(s32 name);
static void MenuFontDraw(void* data);

void MenuFontBegin(void) {
    sCommon.mBefore = fn_7F2EA4A0(&sCommon.mLists);
}

void MenuFontEnd(void) {
    fn_7F2EA688(&sCommon.mLists, sCommon.mBefore);
    sCommon.mBefore = NULL;
}

static void MenuFontUpdate(MenuFont* self) {
    if (self->mLists.mSides[0] != NULL) {
        fn_7F2EA428(&self->mLists);
        self->mBlend = 0x88;
        sUnused = 0;
    }
}

static s32 MenuFontInit(MenuFont* self, s32 flags, s32 stages, s32 order) {
    DrawCall* draw;
    s32 i;

    if (self->mLists.mSides[0] == NULL) {
        fn_7F2EA328(&self->mLists, 0x400);
    }
    draw = self->mDraw;
    if (draw == NULL) {
        draw = self->mDraw = DrawCallNew(flags, stages, order);
        if (draw == NULL) {
            return -1;
        }
    }
    DrawCallShow(draw);
    DrawCallSet(draw, MenuFontDraw, self);
    for (i = 0; i < kMenuFonts; i++) {
        self->mTexts[i].r = 200;
        self->mTexts[i].g = 200;
        self->mTexts[i].b = 200;
        self->mTexts[i].a = 255;
    }
    TextureSize(&self->mLetters[0].mWidth, &self->mLetters[0].mHeight, &self->mLetters[0].mX, &self->mLetters[0].mY, &sTextures[0]);
    self->mLetters[0].mTexture = 0x689115;
    self->mLetters[0].mSpaceX = 0;
    self->mLetters[0].mSpaceY = 1;
    self->mLetters[0].mCellWidth = 12;
    self->mLetters[0].mCellHeight = 16;
    self->mLetters[0].mWidths = sWidths0;
    TextureSize(&self->mLetters[1].mWidth, &self->mLetters[1].mHeight, &self->mLetters[1].mX, &self->mLetters[1].mY, &sTextures[1]);
    self->mLetters[1].mTexture = 0xCBEE11;
    self->mLetters[1].mSpaceX = 1;
    self->mLetters[1].mSpaceY = 1;
    self->mLetters[1].mCellWidth = 10;
    self->mLetters[1].mCellHeight = 14;
    self->mLetters[1].mWidths = gMenuWidths1;
    TextureSize(&self->mLetters[2].mWidth, &self->mLetters[2].mHeight, &self->mLetters[2].mX, &self->mLetters[2].mY, &sTextures[2]);
    self->mLetters[2].mTexture = 0x896943;
    self->mLetters[2].mSpaceX = 1;
    self->mLetters[2].mSpaceY = 1;
    self->mLetters[2].mCellWidth = 8;
    self->mLetters[2].mCellHeight = 16;
    self->mLetters[2].mWidths = sWidths2;
    MenuFontUpdate(self);
    return 0;
}

void* MenuFontStart(void) {
    MenuFont* self = &sCommon;

    MemClear(self, sizeof(MenuFont));
    sCommon.mDraw = &sDraw;
    fn_7F2EA378(&sCommon.mLists, kListBlocks, sListMemory);
    sCommon.mDraw->mFlags = kDrawCallAlways | kDrawCallLast;
    sCommon.mDraw->mStages = 4;
    sCommon.mDraw->mOrder = 250;
    if (sCommon.mActor.mPrev != NULL) {
        return NULL;
    }
    sTextures[0] = *TextureFindIn(kFontArchive, 0x689115);
    sTextures[1] = *TextureFindIn(kFontArchive, 0xCBEE11);
    sTextures[2] = *TextureFindIn(kFontArchive, 0x896943);
    ActorInsert(0, &self->mActor, 0xE0);
    ActorSetFree(self, NULL);
    ActorSetFuncs(self, (ActorFunc)MenuFontUpdate, NULL);
    if (MenuFontInit(self, self->mDraw->mFlags, self->mDraw->mStages, self->mDraw->mOrder) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}

void MenuTextColor(MenuFont* self, s32 font, s32 r, s32 g, s32 b, s32 a) {
    MenuText* text;

    if (self == NULL) {
        return;
    }
    text = &self->mTexts[font];
    text->r = r;
    text->g = g;
    text->b = b;
    if (a != 0 && a < 0x80) {
        text->a = a * 2;
    } else {
        text->a = 255;
    }
}

void MenuTextColorCommon(s32 font, s32 r, s32 g, s32 b, s32 a) {
    MenuTextColor(&sCommon, font, r, g, b, a);
}

void MenuTextGray(MenuFont* self, s32 font) {
    MenuTextColor(self, font, 0xC0, 0xC0, 0xC0, 0);
}

void MenuTextGrayCommon(s32 font) {
    MenuTextGray(&sCommon, font);
}

void MenuTextPlace(MenuFont* self, s32 font, s32 x, s32 y, s32 align) {
    MenuText* text;

    if (self == NULL) {
        return;
    }
    text = &self->mTexts[font];
    text->mLeft = text->mX = x * 16;
    text->mY = y * 16;
    text->mAlign = align;
}

void fn_7F0B9990(s32 font, s32 x, s32 y, s32 align) {
    MenuTextPlace(&sCommon, font, x, y, align);
}

void MenuTextBlend(MenuFont* self, u8 value) {
    u32 blend;

    if (self != NULL && self->mBlend != (blend = value) && fn_7F2EA4F8(&self->mLists) > 0x80) {
        DisplayLists* before = fn_7F2EA4A0(&self->mLists);

        DrawSetBlend(blend);
        fn_7F2EA688(&self->mLists, before);
        self->mBlend = blend;
    }
}

void MenuTextBlendCommon(u8 blend) {
    MenuTextBlend(&sCommon, blend);
}

/* Moves a line that is that wide to the left. */
static void GlyphsAlign(Glyph* glyph, Glyph* last, s32 width, s32 align) {
    if (glyph == NULL) {
        return;
    }
    if (glyph > last) {
        return;
    }
    if (width <= 0) {
        return;
    }
    switch (align & 3) {
    case 0:
    default:
        return;
    case 2:
        width = -(width >> 1);
        break;
    case 1:
        width = -width;
        break;
    }
    for (; glyph <= last; glyph++) {
        glyph->x0 += width;
        glyph->x1 += width;
    }
}

static void GlyphVertices(s16 x0, s16 y0, s16 x1, s16 y1, s16 u0, s16 v0, s16 u1, s16 v1) {
    GXPosition2s16((s16)x0, (s16)y0);
    GXTexCoord2s16((s16)u0, (s16)v0);
    GXPosition2s16((s16)x1, (s16)y0);
    GXTexCoord2s16((s16)u1, (s16)v0);
    GXPosition2s16((s16)x1, (s16)y1);
    GXTexCoord2s16((s16)u1, (s16)v1);
    GXPosition2s16((s16)x0, (s16)y1);
    GXTexCoord2s16((s16)u0, (s16)v1);
}

/* width, height: the picture's */
static void GlyphsDraw(Glyph* first, Glyph* last, s32 width, s32 height) {
    Glyph* glyph;
    s32 count = last - first + 1;

    if (count > 0) {
        GXBegin(0x80, 4, count * 4);
        glyph = first;
        while (glyph <= last) {
            GlyphVertices(glyph->x0, glyph->y0 + 8, glyph->x1 - 16, glyph->y1 - 8, (glyph->u0 * 4096 + 1) / width,
                          (glyph->v0 * 4096 + 1) / height, (glyph->u1 * 4096 - 1) / width, (glyph->v1 * 4096 - 1) / height);
            glyph++;
        }
        GXEnd();
    }
}

/* step: how far it is from letter to letter, 0: the letter's own width. height, gap: sixteenths, 0: the usual ones. rows: how much of the
   picture's cell, 0: as high as the letter. Bytes from 0x80 on are spaces that wide. */
static void MenuTextDrawWith(MenuFont* self, s32 font, const u8* string, s32 step, s32 height, s32 rows, s32 gap, s32 isHalf) {
    s32 half, halfRows;
    s32* move;
    s32 x, y, high;
    FontImage* image;
    const u8* at;
    s32 line;
    MenuText* text;
    MenuLetters* letters;
    Glyph* glyph;
    s32 room, pictureWidth, pictureHeight, count;
    DisplayLists* before;
    Glyph glyphs[kGlyphs];
    s32 letterWidth;

    line = 0;
    room = 0;
    if (self == NULL) {
        return;
    }
    MenuFontFindImages();
    letters = &self->mLetters[font];
    image = MenuFontImage(letters->mTexture);
    text = &self->mTexts[font];
    move = &letterWidth;
    x = text->mX;
    y = text->mY;
    letterWidth = 0;
    if (step > 0) {
        move = &step;
    }
    if (height > 0) {
        high = height;
    } else {
        high = letters->mCellHeight * 16;
    }
    if (rows == 0) {
        rows = high / 16;
    }
    if (gap == 0) {
        gap = 16;
    }
    pictureWidth = GXGetTexObjWidth(&image->mImage.mTexture);
    pictureHeight = GXGetTexObjHeight(&image->mImage.mTexture);
    if (!sAtOnce) {
        room = fn_7F2EA4F8(&self->mLists);
        before = fn_7F2EA4A0(&self->mLists);
        fn_7F2EA5CC(&self->mLists, text->mColor);
        fn_7F2EA598(&self->mLists, &image->mImage.mTexture);
    } else {
        fn_7F2EAA74(&image->mImage.mTexture);
        GXLoadTexObj(&image->mImage.mTexture, 0);
    }
    half = high / 2;
    at = string;
    glyph = glyphs;
    halfRows = high >> 4;
    count = 0;
    for (; *at != 0; at++) {
        s32 c = *at;

        if (c == '\n') {
            if (isHalf) {
                text->mY = y + half + 16;
            } else {
                text->mY = y + high + 16;
            }
            if (text->mAlign > 0 && line > 0) {
                GlyphsAlign(glyphs, glyph, line, text->mAlign);
            }
            if (count != 0) {
                room -= count * 33;
                if (sAtOnce || room > 0) {
                    GlyphsDraw(glyphs, glyph, pictureWidth, pictureHeight);
                }
            }
            x = text->mLeft;
            count = 0;
            y = text->mY;
            line = 0;
        } else if (c >= 0x80) {
            letterWidth = (c - 0x80) * 16;
            x += letterWidth;
            line += letterWidth;
        } else {
            s32 u, v;

            glyph = &glyphs[count];
            if (c >= 0x20 && c < 0x80) {
                c -= 0x20;
                letterWidth = letters->mWidths[c] * 16;
                u = letters->mX + (c & 0x1F) * letters->mCellWidth;
                v = letters->mY + c / 32 * letters->mCellHeight;
            } else {
                letterWidth = letters->mWidths[0] * 16;
                u = letters->mX;
                v = letters->mY;
            }
            glyph->x0 = x;
            glyph->y0 = y;
            if (isHalf) {
                glyph->x1 = x + letterWidth;
                glyph->y1 = y + half;
            } else {
                glyph->x1 = x + *move;
                glyph->y1 = y + high;
            }
            glyph->u0 = u;
            glyph->v0 = v;
            if (isHalf) {
                glyph->u1 = u + (letterWidth >> 4);
                glyph->v1 = v + halfRows;
            } else {
                glyph->u1 = u + letterWidth / 16;
                glyph->v1 = v + rows;
            }
            if (isHalf) {
                x += letterWidth;
                line += letterWidth;
            } else {
                x += *move;
                line += *move;
            }
            count++;
        }
    }
    if (text->mAlign > 0 && line > 0) {
        if (isHalf) {
            text->mY = y + high + 16;
        } else {
            text->mY = y + high + gap;
        }
    } else {
        text->mX = x;
    }
    if (text->mAlign > 0 && line > 0) {
        GlyphsAlign(glyphs, glyph, line, text->mAlign);
    }
    if (count != 0) {
        room -= count * 33;
        if (sAtOnce || room > 0) {
            GlyphsDraw(glyphs, glyph, pictureWidth, pictureHeight);
        }
    }
    if (!sAtOnce) {
        fn_7F2EA688(&self->mLists, before);
    }
}

void MenuTextDraw(MenuFont* self, s32 font, const u8* text) {
    MenuTextDrawWith(self, font, text, 0, 0, 0, 0, 0);
}

void MenuTextDrawCommon(s32 font, const u8* text) {
    MenuTextDraw(&sCommon, font, text);
}

void MenuTextPrint(const char* format, ...) {
    char text[512];
    va_list list;

    va_start(list, format);
    vsprintf(text, format, list);
    va_end(list);
    MenuTextDrawCommon(0, (u8*)text);
}

void MenuTextPrintSmall(const char* format, ...) {
    char text[512];
    va_list list;

    if (format != NULL) {
        va_start(list, format);
        vsprintf(text, format, list);
        va_end(list);
        MenuTextDrawCommon(1, (u8*)text);
    }
}

static void MenuTextsEnd(MenuFont* self) {
    fn_7F2EA3DC(&self->mLists);
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
}

void* NewMenuTexts(s32 name, s32 flags, s32 stages, s32 order) {
    MenuFont* self = ActorNew(1, 0x2000, sizeof(MenuFont), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MenuFontUpdate, (ActorFunc)MenuTextsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (MenuFontInit(self, flags, stages, order) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void MenuTextDrawSized(MenuFont* self, s32 font, const u8* text, s32 height) {
    MenuTextDrawWith(self, font, text, 0, height, 16, 16, 0);
}

void MenuTextDrawStep(MenuFont* self, s32 font, const u8* text, s32 height, s32 step) {
    MenuTextDrawWith(self, font, text, step, height, 15, 15, 0);
}

void MenuTextDrawHalf(MenuFont* self, s32 font, const u8* text) {
    MenuTextDrawWith(self, font, text, 0, 0, 0, 0, 1);
}

static void MenuFontFindImages(void) {
    u32 i;

    for (i = 0; i < kMenuFonts; i++) {
        sImages[i].mName = sTextures[i].mName;
        TextureFindImageIn(kFontArchive, sImages[i].mName, &sImages[i].mImage);
    }
}

static FontImage* MenuFontImage(s32 name) {
    s32 i;
    FontImage* image = NULL;

    for (i = 0; i < kMenuFonts; i++) {
        if (name == sImages[i].mName) {
            image = &sImages[i];
            break;
        }
    }
    return image;
}

static void MenuFontDraw(void* data) {
    MenuFont* self = data;

    if (self == NULL) {
        return;
    }
    if (lbl_80556CD4 && fn_8004DCDC()) {
        return;
    }
    fn_7F2EA6CC(&self->mLists);
}
