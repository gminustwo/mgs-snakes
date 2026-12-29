#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/Texture.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"
#include "Game/Font.h"
#include "Game/ItemPanels.h"
#include "Game/ItemWindow.h"
#include "Game/Items.h"
#include "Game/MenuFont.h"
#include "Game/Status.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"

/* The panels that show a weapon or an item. */

typedef struct ItemPanels {
    ActorListEnd mActor;            /* 0x00  without an actor's children */
    DisplayLists mPanels;           /* 0x20 */
    DisplayLists mNarrow;           /* 0x3C */
    DisplayLists mDescription;      /* 0x58 */
    DrawCall* mPanelsCall;          /* 0x74 */
    DrawCall* mNarrowCall;          /* 0x78 */
    DrawCall* mDescriptionCall;     /* 0x7C */
    TextPicture mPicture;           /* 0x80  the description's text */
    u8* mPixels;                    /* 0xC4 */
    s32 mSize;                      /* 0xC8  of mPixels */
    u8* mText;                      /* 0xCC  what is drawn there */
    s32 mIsUsual;                   /* 0xD0  1: the two were made for a game without kStateOther */
    void* mWeaponWindow;            /* 0xD4  these two: a guess */
    void* mItemWindow;              /* 0xD8 */
} ItemPanels;
CHECK_SIZEOF(ItemPanels, 0xDC);

enum { kStateOther = 0x80 };        /* gState->mFlags */
enum { kArchive = 0x899C71 };       /* the textures' */
enum { kPictures = 0x180, kPictureHeight = 0xC0 };      /* the description's size */

enum { kImageFrame, kImageBar, kImageRound, kImageFrozen, kImageEmpty, kFrameImages };
enum { kWeaponImages = 27, kItemImages = 46 };
enum { kItemRation = 1, kItemCard = 0x12, kItemTimeBomb = 0x1B, kItemDogTags = 0x21, kItemChanging = 0x2A };

/* The screen has 512 x 448 pixels, the drawing functions take sixteenths of them. Here 512 x 384 is counted. */
#define SCREEN_X(x) ((x) * (16 * 512) / 512)
#define SCREEN_Y(y) ((y) * (16 * 448) / 384)
#define TEXT_Y(y) ((y) * 448 / 384)

#define COLOR(alpha, color) ((alpha) << 24 | (color))

void fn_7F27E658(void);
void fn_7F27E670(void);
extern s32 lbl_80574708;
extern s32 lbl_80580938;            /* rounds in the weapon that Snake holds (a guess) */

static s32 sItemPictures[kItemImages] = {                                                                   /* 7F47D1A8 */
    0, 0x6CA7FE, 0xA0BF95, 0x1D946C, 0xC497AA, 0x1D946C, 0, 0xC15DDF, 0xC15E23, 0x585E0D, 0, 0xA4016B, 0x805E10, 0x805E28, 0xA0BF95,
    0xA1A46E, 0x7BBF37, 0xC495, 0xF85DDB, 0, 0x999715, 0xA1A46E, 0x7CBF37, 0x7DBF37, 0xA49364, 0xA75DDD, 0, 0x9A2E12, 0, 0xF35DC2, 0,
    0xA1A46E, 0x585DE1, 0x7B5DE9, 0x785E0D, 0, 0, 0, 0, 0, 0, 0xF6E9A3, 0x43F6F3, 0x33F6F3, 0x23F6F3, 0
};
static s32 sWeaponPictures[kWeaponImages] = {                                                               /* 7F47D260 */
    0, 0xD5C59, 0, 0x15E24, 0xFB5E19, 0, 0xFD94FC, 0xC297A8, 0xCD8F9F, 0x665DE4, 0x60C1DC, 0x4297AA, 0, 0, 0, 0, 0xBB5E0B, 0xD95DF5,
    0x475DF1, 0x469624, 0, 0x965E35, 0x69765, 0, 0, 0, 0
};
static s32 sFramePictures[kFrameImages] = {0xC25E34, 0xDC7DAE, 0x285DE1, 0x55912D, 0x33E49A};               /* 7F47D2CC */
static const char* sTitles[2] = {"EQUIP", "WEAPON"};                                                        /* 7F47D314 */

static ItemPanels* sPanels;
static s32 sShakeX;                 /* what is added to a crossed picture's place; nobody here sets it */
static s32 sShakeY;
static s32 sPanelFlags;
static s32 sRationAlpha;            /* where the ration was drawn in this frame; nobody here reads it */
static s32 sRationY;
static s32 sRationX;
static s32 sRationIsShown;
static TextureImage sFrameImages[kFrameImages];
static TextureImage sWeaponImages[kWeaponImages];
static TextureImage sItemImages[kItemImages];
static Texture* sFrameTextures[kFrameImages];
static Texture* sWeaponTextures[kWeaponImages];
static Texture* sItemTextures[kItemImages];

s32 fn_7F19A93C(void) {
    return sPanelFlags;
}

void fn_7F19A94C(s32 flags) {
    sPanelFlags |= flags;
}

void fn_7F19A960(s32 flags) {
    sPanelFlags &= ~flags;
}

static void PanelsDraw(void* lists) {
    fn_7F2EA6CC(lists);
}

/* The frame, the picture in its middle, and perhaps a sign (cross) over it. */
static void PanelDrawPicture(s32 x, s32 y, u32 frameColor, u32 color, GXTexObj* picture, GXTexObj* cross, s32 flags) {
    GXColor frame = fn_7F2EA28C(frameColor);
    GXColor plain = fn_7F2EA28C(color);

    fn_7F2EA8F8();
    fn_7F2EAAB4(&sFrameImages[kImageFrame].mTexture, SCREEN_X(x), SCREEN_Y(y), SCREEN_X(x + 94), SCREEN_Y(y + 59), frame);
    if (picture != NULL && (cross != &sFrameImages[kImageFrozen].mTexture || ItemCount(kItemRation) != 0)) {
        s32 width = GXGetTexObjWidth(picture) / 2;
        s32 height;

        height = GXGetTexObjHeight(picture);
        height >>= 1;
        x += 55;
        y += 24;
        fn_7F2EAAB4(picture, SCREEN_X(x - width), SCREEN_Y(y - height), SCREEN_X(x + width), SCREEN_Y(y + height), plain);
    }
    if (flags & kPanelCrossed) {
        GXTexObj* sign = cross != NULL ? cross : picture;

        if (picture != NULL) {
            s32 width, height;

            if (cross == &sFrameImages[kImageFrozen].mTexture) {
                x += sShakeX;
                y += sShakeY;
            }
            width = GXGetTexObjWidth(sign) / 2;
            height = GXGetTexObjHeight(sign);
            height >>= 1;
            fn_7F2EAAB4(sign, SCREEN_X(x - width), SCREEN_Y(y - height), SCREEN_X(x + width), SCREEN_Y(y + height),
                        (GXColor){0xE8, 0x24, 0x2E, plain.a});
        }
    }
}

/* The rounds that are in the weapon, from the right; the last ones in another color. */
static void PanelDrawRounds(s32 x, s32 y, s32 count, s32 most, s32 few) {
    GXColor fewColor = fn_7F2EA28C(0x80121DED);
    GXColor color = fn_7F2EA28C(0x808C946F);
    GXColor usedColor = fn_7F2EA28C(0x803E380C);
    GXTexObj* texture;
    s32 width, height;
    s32 i;

    if (most > 30) {
        most = 30;
    }
    if (count > 30) {
        count = 30;
    }
    texture = &sFrameImages[kImageRound].mTexture;
    width = GXGetTexObjWidth(texture);
    height = GXGetTexObjHeight(texture);
    x += 94 - width;
    y += (14 - height) / 2 + 45;
    for (i = 0; i < 30; i++) {
        if (i < most || i < count) {
            GXColor* at;

            if (i >= count) {
                at = &usedColor;
            } else if (i < few) {
                at = &fewColor;
            } else {
                at = &color;
            }
            fn_7F2EAAB4(texture, SCREEN_X(x), SCREEN_Y(y), SCREEN_X(x + width), SCREEN_Y(y + height), *at);
        }
        x -= width;
    }
}

static void PanelDrawNarrow(s32 x, s32 y, u32 frameColor) {
    GXColor color = fn_7F2EA28C(frameColor);
    DisplayLists* before;

    if (sPanels != NULL) {
        before = fn_7F2EA4A0(&sPanels->mNarrow);
        fn_7F2EA944();
        fn_7F2EAEA0(SCREEN_X(x), SCREEN_Y(y), SCREEN_X(x + 24), SCREEN_Y(y + 59), (GXColor){0, 0, 0, color.a});
        fn_7F2EAEA0(SCREEN_X(x + 4), SCREEN_Y(y + 48), SCREEN_X(x + 20), SCREEN_Y(y + 56), color);
        fn_7F2EA688(&sPanels->mNarrow, before);
    }
}

static void PanelDrawBack(s32 x, s32 y, s32 color) {
    GXColor back;

    color = (color & 0xFFFFFF) | (color >> 24) * 109 / 128 << 24;
    back = fn_7F2EA28C(color);
    fn_7F2EAEA0(SCREEN_X(x), SCREEN_Y(y), SCREEN_X(x + 94), SCREEN_Y(y + 59), back);
}

#define SET_COLORS(frame, tint, how, alpha, textAlpha, chosen)      \
    switch (how) {                                                  \
    case kPanelPlain:                                               \
    default:                                                        \
        frame = COLOR(alpha, 0x201810);                             \
        tint = COLOR(textAlpha, 0x808080);                          \
        break;                                                      \
    case kPanelChosen:                                              \
        frame = COLOR(alpha, chosen);                               \
        tint = COLOR(textAlpha, 0x808080);                          \
        break;                                                      \
    case kPanelDark:                                                \
        frame = COLOR(alpha, 0x201810);                             \
        tint = COLOR(textAlpha, 0x404040);                          \
        break;                                                      \
    }

/* What Snake holds, and what the quick change takes up. -1: neither */
#define FIND_COLOR(back, which, held, last, alpha)                  \
    back = which == gState->held ? COLOR(alpha, 0x636220) : -1;     \
    if (!(gState->mFlags & 0x200)) {                                \
        if (gState->held == 0) {                                    \
            if (which == gState->last) {                            \
                back = COLOR(alpha, 0x3A3E02);                      \
            }                                                       \
        } else if (which == 0) {                                    \
            back = COLOR(alpha, 0x3A3E02);                          \
        }                                                           \
    } else if (which == gState->last) {                             \
        back = COLOR(alpha, 0x3A3E02);                              \
    }

void fn_7F19AEA8(s32 x, s32 y, s32 item, s32 alpha, s32 textAlpha, s32 flags) {
    GXTexObj* picture;
    GXTexObj* cross;
    s32 frame, tint;
    DisplayLists* before;
    s32 back;

    if (sPanels == NULL) {
        return;
    }
    before = fn_7F2EA4A0(&sPanels->mPanels);
    fn_7F2EA8F8();
    if (sItemPictures[item] != 0) {
        if (item == kItemChanging) {
            if (ItemCount(kItemChanging) == 1) {
                picture = &sItemImages[kItemChanging].mTexture;
            } else if (ItemCount(kItemChanging) == 2) {
                picture = &sItemImages[kItemChanging + 1].mTexture;
            } else {
                picture = &sItemImages[kItemChanging + 2].mTexture;
            }
        } else {
            picture = &sItemImages[item].mTexture;
        }
    } else {
        picture = NULL;
    }
    cross = &sFrameImages[kImageBar].mTexture;
    if (item == kItemRation && sPanelFlags & kPanelRationFrozen) {
        flags |= kPanelCrossed;
        cross = &sFrameImages[kImageFrozen].mTexture;
    }
    if (alpha < 1) {
        alpha = 1;
    }
    if (alpha > 0x80) {
        alpha = 0x80;
    }
    if (textAlpha < 1) {
        textAlpha = 1;
    }
    if (textAlpha > 0x80) {
        textAlpha = 0x80;
    }
    SET_COLORS(frame, tint, flags & 3, alpha, textAlpha, 0x5A4F3F)
    fn_7F2EA944();
    if ((flags & 3) != kPanelPlain) {
        FIND_COLOR(back, item, mItem, mLastItem, alpha)
        if (back != -1) {
            PanelDrawBack(x, y, COLOR(alpha, back));
            frame = back;
        }
    }
    if ((flags & 3) == kPanelChosen) {
        PanelDrawBack(x, y, COLOR(alpha, 0x8D0020));
    }
    PanelDrawPicture(x, y, frame, tint, picture, cross, flags);
    fn_7F2EA688(&sPanels->mPanels, before);
    MenuTextBlendCommon(0x44);
    if (textAlpha != 0) {
        fn_7F0B9990(1, x + 92, TEXT_Y(y + 47), 1);
        MenuTextColorCommon(1, 200, 200, 200, textAlpha);
        MenuTextPrintSmall("%s\n", gItemNames[item]);
    }
    if (alpha != 0) {
        s32 line = TEXT_Y(y + 33);

        fn_7F0B9990(1, x + 92, line, 1);
        MenuTextColorCommon(1, 200, 200, 200, alpha);
        if (item == kItemCard) {
            MenuTextPrintSmall("Lv.%d\n", ItemCount(item));
        } else if (item == kItemDogTags) {
            MenuTextPrintSmall("%d\n", ItemCount(item));
        } else if (item == kItemTimeBomb) {
            s16 seconds = ItemCount(item);

            if (seconds != 0) {
                fn_7F0B9990(1, x + 73, line - 20, 1);
                MenuTextPrintSmall("%2d:%02d\n", seconds / 60, seconds % 60);
            }
        } else if (ItemMost(item) != 1 && !(gItemFlags[item] & 8)) {
            MenuTextPrintSmall("%d/%d\n", ItemCount(item), ItemMost(item));
        }
    }
    if (item == kItemRation) {
        sRationX = x + 55;
        sRationY = y + 24;
        sRationAlpha = alpha;
        sRationIsShown = 1;
    }
}

void fn_7F19B33C(s32 x, s32 y, s32 weapon, s32 alpha, s32 textAlpha, s32 flags) {
    GXTexObj* picture;
    GXTexObj* cross;
    s32 frame, tint;
    DisplayLists* before;
    s32 showsName = 0;
    s32 back;

    if (sPanels == NULL) {
        return;
    }
    before = fn_7F2EA4A0(&sPanels->mPanels);
    fn_7F2EA8F8();
    if (sWeaponPictures[weapon] != 0) {
        picture = &sWeaponImages[weapon].mTexture;
    } else {
        picture = NULL;
    }
    cross = &sFrameImages[kImageBar].mTexture;
    if (AmmoCount(weapon) == 0) {
        flags |= kPanelCrossed;
        cross = &sFrameImages[kImageEmpty].mTexture;
    }
    if (alpha < 0) {
        alpha = 0;
    }
    if (alpha > 0x80) {
        alpha = 0x80;
    }
    if (textAlpha < 0) {
        textAlpha = 0;
    }
    if (textAlpha > 0x80) {
        textAlpha = 0x80;
    }
    SET_COLORS(frame, tint, flags & 3, alpha, textAlpha, 0x3C352A)
    fn_7F2EA944();
    if ((flags & 3) != kPanelPlain) {
        FIND_COLOR(back, weapon, mWeapon, mLastWeapon, alpha)
        if (back != -1) {
            PanelDrawBack(x, y, COLOR(alpha, back));
            frame = back;
        }
    }
    if ((flags & 3) == kPanelChosen) {
        PanelDrawBack(x, y, COLOR(alpha, 0x8D0020));
    }
    PanelDrawPicture(x, y, frame, tint, picture, cross, flags);
    if (textAlpha != 0) {
        if (gWeaponFlags[weapon] & 8 && SnakeStatus(0x8000000, 0) == 0) {
            s32 most;
            s32 few = 0;

            switch (weapon) {
            default:
                most = 15;
                break;
            case 3:
                most = 12;
                break;
            case 4:
                most = 20;
                break;
            case 0x13:
                most = 5;
                break;
            case 0xF:
            case 0x12:
            case 0x3F:
                most = 25;
                few = 3;
                break;
            case 5:
                most = 6;
                break;
            }
            PanelDrawRounds(x, y, lbl_80580938, most, few);
        } else {
            showsName = 1;
        }
    }
    fn_7F2EA688(&sPanels->mPanels, before);
    if (showsName) {
        fn_7F0B9990(1, x + 92, (s32)(448.0f / 384.0f * (y + 47)), 1);
        MenuTextColorCommon(1, 200, 200, 200, textAlpha);
        MenuTextPrintSmall("%s\n", gWeaponNames[weapon]);
    }
    if (alpha != 0 && !(gWeaponFlags[weapon] & kOnlyOne)) {
        fn_7F0B9990(1, x + 92, (s32)(448.0f / 384.0f * (y + 33)), 1);
        MenuTextColorCommon(1, 200, 200, 200, alpha);
        MenuTextPrintSmall("%d/%d\n", AmmoCount(weapon), AmmoMost(weapon));
    }
}

void fn_7F19B7D0(s32 x, s32 y, s32 group, s32 alpha, u32 color) {
    if (alpha < 0) {
        alpha = 0;
    } else if (alpha > 0x80) {
        alpha = 0x80;
    }
    PanelDrawNarrow(x, y, color | alpha << 24);
}

void fn_7F19B814(u8* string) {
    Text text;

    if (sPanels != NULL && sPanels->mText != string) {
        sPanels->mText = string;
        MemClear(sPanels->mPixels, sPanels->mSize);
        TextInit(&text, &sPanels->mPicture);
        text.mX = 0;
        text.mY = 0;
        TextSetNumber(ItemCount(kItemCard));
        TextLayout(&text, string);
    }
}

void fn_7F19B8AC(s32 x, s32 y, s32 isWeapon) {
    static const GXColor kDark = {8, 8, 16, 0x80};
    DisplayLists* before;

    if (sPanels == NULL) {
        return;
    }
    before = fn_7F2EA4A0(&sPanels->mDescription);
    {
        GXColor black = {0, 0, 0, 0xFF};
        GXColor white = {0xFF, 0xFF, 0xFF, 0xFF};

        fn_7F2EA944();
        fn_7F2EAEA0((x + 3) * 16, SCREEN_Y(y + 2), (x + 317) * 16, SCREEN_Y(y + 158), kDark);
        fn_7F2EAEA0(x * 16, SCREEN_Y(y), (x + 320) * 16, SCREEN_Y(y + 2), black);
        fn_7F2EAEA0(x * 16, SCREEN_Y(y + 158), (x + 320) * 16, SCREEN_Y(y + 160), black);
        fn_7F2EAEA0(x * 16, SCREEN_Y(y), (x + 3) * 16, SCREEN_Y(y + 160), black);
        fn_7F2EAEA0((x + 317) * 16, SCREEN_Y(y), (x + 320) * 16, SCREEN_Y(y + 160), black);
        fn_7F2EA8F8();
        fn_7F2EAB18(&sPanels->mPicture.mTexture, (x + 12) * 16, SCREEN_Y(y - 2), (x + 296) * 16, SCREEN_Y(y + 158), white);
        fn_7F2EA688(&sPanels->mDescription, before);
        MenuFontBegin();
        fn_7F2EA944();
        GXSetTevColor(1, black);
        GXBegin(kGXTriangleStrip, 4, 4);
        GXPosition2s16(x * 16, SCREEN_Y(y + 160));
        GXTexCoord2s16(0, 0);
        GXPosition2s16(x * 16, SCREEN_Y(y + 174));
        GXTexCoord2s16(0, 0);
        GXPosition2s16((x + 90) * 16, SCREEN_Y(y + 160));
        GXTexCoord2s16(0, 0);
        GXPosition2s16((x + 80) * 16, SCREEN_Y(y + 174));
        GXTexCoord2s16(0, 0);
        GXEnd();
        fn_7F2EA8F8();
        MenuFontEnd();
        MenuTextBlendCommon(0x44);
        fn_7F0B9990(0, x + 3, TEXT_Y(y + 160), 0);
        MenuTextColorCommon(0, 200, 200, 200, 0x80);
        MenuTextPrint("%s\n", sTitles[isWeapon]);
        fn_7F27E658();
    }
}

static void ItemPanelsUpdate(ItemPanels* self) {
    if (self->mIsUsual == 0) {
        if (!(gState->mFlags & kStateOther)) {
            if (self->mWeaponWindow != NULL) {
                ActorEnd(self->mWeaponWindow);
                self->mWeaponWindow = NULL;
            }
            if (self->mItemWindow != NULL) {
                ActorEnd(self->mItemWindow);
                self->mItemWindow = NULL;
            }
            self->mWeaponWindow = NewItemWindow(0, 1);
            self->mItemWindow = NewWeaponWindow(0, 1);
            self->mIsUsual = 1;
        }
    } else if (gState->mFlags & kStateOther) {
        if (self->mWeaponWindow != NULL) {
            ActorEnd(self->mWeaponWindow);
            self->mWeaponWindow = NULL;
        }
        if (self->mItemWindow != NULL) {
            ActorEnd(self->mItemWindow);
            self->mItemWindow = NULL;
        }
        self->mWeaponWindow = NewItemWindow(0, 0);
        self->mItemWindow = NewWeaponWindow(0, 0);
        self->mIsUsual = 0;
    }
    fn_7F27E670();
    fn_7F2EA428(&self->mDescription);
    fn_7F2EA428(&self->mNarrow);
    fn_7F2EA428(&self->mPanels);
    sRationIsShown = 0;
    if (gState->x138_ & 0x10) {
        sWeaponTextures[3] = sWeaponTextures[22];
        sWeaponImages[3] = sWeaponImages[22];
    }
}

static void ItemPanelsEnd(ItemPanels* self) {
    DrawCallHide(self->mDescriptionCall);
    DrawCallHide(self->mNarrowCall);
    DrawCallHide(self->mPanelsCall);
    DrawCallFree(self->mDescriptionCall);
    DrawCallFree(self->mNarrowCall);
    DrawCallFree(self->mPanelsCall);
    fn_7F2EA3DC(&self->mPanels);
    fn_7F2EA3DC(&self->mNarrow);
    fn_7F2EA3DC(&self->mDescription);
    MemoryFreeLater(self->mPixels);
    sPanels = NULL;
    lbl_80574708 = 0;
}

static s32 ItemPanelsInit(ItemPanels* self) {
    u32 i;

    fn_7F2EA328(&self->mPanels, 240);
    fn_7F2EA328(&self->mNarrow, 64);
    fn_7F2EA328(&self->mDescription, 18);
    self->mPanelsCall = DrawCallNew(2, 4, 0xEF);
    self->mNarrowCall = DrawCallNew(2, 4, 0xFB);
    self->mDescriptionCall = DrawCallNew(2, 4, 0xFB);
    DrawCallShow(self->mPanelsCall);
    DrawCallShow(self->mNarrowCall);
    DrawCallShow(self->mDescriptionCall);
    DrawCallSet(self->mPanelsCall, PanelsDraw, &self->mPanels);
    DrawCallSet(self->mNarrowCall, PanelsDraw, &self->mNarrow);
    DrawCallSet(self->mDescriptionCall, PanelsDraw, &self->mDescription);
    for (i = 0; i < kItemImages; i++) {
        if (sItemPictures[i] != 0) {
            sItemTextures[i] = TextureFindImageIn(kArchive, sItemPictures[i], &sItemImages[i]);
        }
    }
    for (i = 0; i < kWeaponImages; i++) {
        if (sWeaponPictures[i] != 0) {
            sWeaponTextures[i] = TextureFindImageIn(kArchive, sWeaponPictures[i], &sWeaponImages[i]);
        }
    }
    for (i = 0; i < kFrameImages; i++) {
        if (sFramePictures[i] != 0) {
            sFrameTextures[i] = TextureFindImageIn(kArchive, sFramePictures[i], &sFrameImages[i]);
        }
    }
    self->mSize = kPictures * kPictureHeight / 2;
    self->mPixels = GV_AllocMemory(self->mSize);
    MemClear(self->mPixels, self->mSize);
    TextPictureInit(&self->mPicture, self->mPixels, kPictures, kPictureHeight, 0, 12, 2);
    if (gState->mFlags & kStateOther) {
        self->mWeaponWindow = NewItemWindow(0, 0);
        self->mItemWindow = NewWeaponWindow(0, 0);
        self->mIsUsual = 0;
    } else {
        self->mWeaponWindow = NewItemWindow(0, 1);
        self->mItemWindow = NewWeaponWindow(0, 1);
        self->mIsUsual = 1;
    }
    return 0;
}

void* NewItemPanels(void) {
    ItemPanels* self;

    if (sPanels != NULL) {
        return NULL;
    }
    self = ActorNew(1, 0x2000, sizeof(ItemPanels), 0xA0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ItemPanelsUpdate, (ActorFunc)ItemPanelsEnd);
        if (ItemPanelsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    sPanels = self;
    return self;
}
