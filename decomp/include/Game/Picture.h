#ifndef GAME_PICTURE_H
#define GAME_PICTURE_H

#include "Engine/Texture.h"

/* What lies flat on the screen: lines, boxes, textures. Each has a kind that decides what its size is and which of the functions work
 * on it (the others return -1 and do nothing); one may hang on another one, and then its place counts from there. (Game/Picture.c and
 * Game/PictureScreen.c. MantisPicture was the first name; the names are guesses.) */

enum {                              /* mFlags */
    kPictureUnseen = 0x8000,        /* neither it nor what hangs on it */
    kPictureNoTexture = 0x4000,     /* a texture's: white, as long as it has none */
    kPictureAlways = 0x2000,        /* drawn also while lbl_8058A898 is set */
    kPictureMirrorV = 0x80,         /* upside down */
    kPictureMirrorU = 0x40,
    kPictureBright = 4,             /* twice as bright */
    kPictureBlends = 1              /* with mAlpha */
};

enum {
    kPicturePlace = 0,              /* nothing of its own, only a place for others */
    kPicturePoint = 1,              /* isn't drawn */
    kPictureLine = 2,
    kPictureLines = 3,              /* from point to point */
    kPictureBox = 4,
    kPictureTexture = 5,
    kPictureKind6 = 6,              /* isn't drawn */
    kPictureTurned = 7,             /* a texture turned about a point */
    kPictureCorners = 8,            /* a texture between any four corners */
    kPictureTriangle = 9
};

typedef struct Pair {
    f32 x, y;
} Pair;

typedef struct PairBox {
    Pair mFrom, mTo;
} PairBox;

typedef struct PicturePoint {
    f32 x, y;                       /* 0x0 */
    GXColor mColor;                 /* 0x8 */
} PicturePoint;
CHECK_SIZEOF(PicturePoint, 0xC);

/* A part of a texture, in 1/16 texels. */
typedef struct TexturePart {
    s32 mLeft, mTop, mWidth, mHeight;
} TexturePart;

/* What the bigger kinds have from 0x84 on. */
typedef struct PictureTurned {
    Pair mAt;                       /* 0x84  the point it turns about, */
    Pair mMiddle;                   /* 0x8C  and where that is in the picture */
    GXColor mColor;                 /* 0x94 */
    f32 mWidth, mHeight;            /* 0x98 */
    f32 mAngle;                     /* 0xA0 */
} PictureTurned;

typedef struct PictureCorners {
    Pair mAt[4];                    /* 0x84 */
    GXColor mColors[4];             /* 0xA4 */
} PictureCorners;

typedef struct PictureTriangle {
    Pair mAt[3];                    /* 0x84 */
    GXColor mColors[3];             /* 0x9C */
} PictureTriangle;

typedef struct PictureSix {
    PairBox mBox;                   /* 0x84 */
    GXColor mColor;                 /* 0x94 */
} PictureSix;

/* Each kind has only the memory it needs (Game/Picture.c). */
typedef struct MantisPicture {
    struct MantisPicture* mParent;  /* 0x00  what it hangs on, NULL: the screen */
    struct MantisPicture* mChild;   /* 0x04  the first one that hangs on it */
    struct MantisPicture* mNext;    /* 0x08  the next one that hangs on the same */
    struct MantisPicture* mBefore;  /* 0x0C  the one that has it as mNext */
    void (*mFree)(void* memory);    /* 0x10  frees its memory */
    u8 mKind;                       /* 0x14 */
    u8 x15_;                        /* 0x15  0 to 7: when it is drawn among those of the same order */
    u8 mOrder;                      /* 0x16  0 to 5 */
    u8 x17_;                        /* 0x17  0xFF */
    s32 mFlags;                     /* 0x18 */
    s32 mAlpha;                     /* 0x1C  how it blends, 0x44, 0x48, 0x88: as on the PlayStation 2 (a guess) */
    f32 x20_;                       /* 0x20  what the places and sizes of those that hang on it are multiplied by */
    union {
        TextureImage mImage;        /* 0x24 */
        GXTexObj mTexture;          /* 0x24 */
        Pair mPlace;                /* 0x24  of the kinds 0 to 4 */
        PairBox mBox;               /* 0x24  of a box */
        struct {
            Pair mFrom, mTo;        /* 0x24  a line, */
            GXColor mColors[2];     /* 0x34  and the colors of its ends; a box has one */
        } mLine;
        PicturePoint mPoint;        /* 0x24 */
        struct {
            s32 mCount;             /* 0x24 */
            void* (*mAlloc)(s32 size);      /* 0x28 */
            PicturePoint* mPoints;  /* 0x2C  or NULL */
        } mLines;
    };
    TexturePart mPart;              /* 0x58  what is seen of the texture */
    TexturePart mWhole;             /* 0x68 */
    s32 x78_;
    s32 mSet;                       /* 0x7C  the set the texture is from */
    struct Texture* mFound;         /* 0x80 */
    union {
        struct {
            Pair mAt;               /* 0x84  where a texture is */
            u8 r, g, b, a;          /* 0x8C */
            f32 mWidth, mHeight;    /* 0x90 */
        };
        PictureSix mSix;            /* 0x84 */
        PictureTurned mTurned;      /* 0x84 */
        PictureCorners mCorners;    /* 0x84 */
        PictureTriangle mTriangle;  /* 0x84 */
    };
} MantisPicture, Picture;
CHECK_SIZEOF(MantisPicture, 0xB4);

MantisPicture* fn_7F2E17D4(s32 kind, s32 order, MantisPicture* parent);     /* a new one */
s32 fn_7F2E18D4(MantisPicture* picture);                                    /* frees it and those that hang on it; -1: there is none */
s32 fn_7F2E1578(MantisPicture* picture, u8 x15);                            /* sets the byte at 0x15 */
s32 fn_7F2E19C4(MantisPicture* picture, const Pair* place);                 /* where one of the kind 0 is */
/* a point */
s32 PicturePointPlace(MantisPicture* picture, const Pair* place);
s32 PicturePointColor(MantisPicture* picture, u8 r, u8 g, u8 b, u8 a);
/* a line */
s32 fn_7F2E1B1C(MantisPicture* picture, const Pair* from, const Pair* to);
s32 fn_7F2E1B58(MantisPicture* picture, s32 end, s32 r, s32 g, s32 b, s32 a);
/* lines from point to point */
s32 PictureLinesCount(MantisPicture* picture, s32 count);                   /* as many points, those there are stay */
s32 PictureLinesPlace(MantisPicture* picture, s32 first, s32 count, const Pair* places);
s32 PictureLinesColor(MantisPicture* picture, s32 point, u8 r, u8 g, u8 b, u8 a);
/* a box */
s32 fn_7F2E1C6C(MantisPicture* picture, const PairBox* box);
s32 fn_7F2E1CA8(MantisPicture* picture, u8 r, u8 g, u8 b, u8 a);
/* a texture */
s32 fn_7F2E1CD4(MantisPicture* picture, const Pair* place);
s32 fn_7F2E1D00(MantisPicture* picture, f32 width, f32 height);
s32 fn_7F2E1D24(MantisPicture* picture, u8 r, u8 g, u8 b, u8 a);
/* a turned one */
s32 PictureTurnedSize(MantisPicture* picture, f32 width, f32 height);
s32 PictureTurnedMiddle(MantisPicture* picture, const Pair* middle);
s32 PictureTurnedPlace(MantisPicture* picture, const Pair* place);
/* the kind 6 */
s32 PictureSixPlace(MantisPicture* picture, const PairBox* box);
/* four corners */
s32 fn_7F2E1E08(MantisPicture* picture, const Pair* corners);
s32 fn_7F2E1E54(MantisPicture* picture, s32 corner, u8 r, u8 g, u8 b, u8 a);
/* a triangle */
s32 PictureTrianglePlace(MantisPicture* picture, const Pair* corners);
s32 PictureTriangleColor(MantisPicture* picture, s32 corner, u8 r, u8 g, u8 b, u8 a);
/* any with a texture */
s32 fn_7F2E20CC(MantisPicture* picture, f32 left, f32 top, f32 width, f32 height);     /* the part of the texture, in texels */
s32 fn_7F2E3F94(MantisPicture* picture, s32 texture, s32 set);
void fn_7F1A03F4(MantisPicture* picture, u32 texture, s32 set);              /* the same for a face; one texture stands for another */
s32 fn_7F2E4010(MantisPicture* picture, GXTexObj* texture);

s32 fn_7F2E425C(u32 name);                                                  /* the number of a set of textures */


MantisPicture* PictureCopy(MantisPicture* picture, MantisPicture* parent);  /* 7F2E1F08  with those that hang on it */

/* Numbers and words of textures: a chain of them, each hanging on the one before it, shows a letter each. */
typedef struct LetterSizes {
    s32 mWidth, mHeight;            /* 0x00  of a letter's place in the texture */
    s32 mSigns[26];                 /* 0x08  how far the next one is, from ' ' on; the digits begin at the 16th */
    s32 mCapitals[26];              /* 0x70 */
    s32 mSmall[26];                 /* 0xD8 */
} LetterSizes;
CHECK_SIZEOF(LetterSizes, 0x140);

extern const LetterSizes lbl_7F468460;     /* the results' name */
extern const LetterSizes lbl_7F4685A0;     /* the results' numbers, the photos' menu */

void PictureSetText(MantisPicture* picture, const char* text, const LetterSizes* sizes, s32 keepsPlaces);     /* 7F2E2758 */
void PictureSetNumber(MantisPicture* picture, s32 number, const LetterSizes* sizes, s32 keepsPlaces);   /* 7F2E28A0 */
void PictureSpreadAlpha(MantisPicture* picture);                            /* 7F2E2A04  what hangs on it gets its alpha, */
void PictureSpreadColor(MantisPicture* picture);                            /* 7F2E2AF0  its color, */
void PictureShowChildren(MantisPicture* picture, s32 isShown);              /* 7F2E2B54  and is shown or not */
/* 7F2E2134: multiplies the colors of it, of those after it and of all that hang on them */
void PictureFade(MantisPicture* picture, f32 r, f32 g, f32 b, f32 a);

/* Game/PictureScreen.c: the actor that has them all and draws them */
s32 PictureScreenIsMissing(void);                                           /* 7F2E2C5C  0, or -1: there is none */
s32 PictureScreenAdd(MantisPicture* picture);                               /* 7F2E2C70  -1: it hangs on another one */
s32 PictureScreenRemove(MantisPicture* picture);                            /* 7F2E2CD0 */
void* PictureAlloc(s32 size);                                               /* 7F2E415C */
void PictureFree(void* memory);                                             /* 7F2E41A0 */
void* (*PictureAllocFunc(void))(s32 size);                                  /* 7F2E41D4 */
void (*PictureFreeFunc(void))(void* memory);                                /* 7F2E41F8 */
void PictureScreenPlain(s32 isPlain);                                       /* 7F2E2C40  1: OverlayDraw leaves its settings alone */
void OverlayDraw(void* order);                                              /* 7F2E43A4  shows those of one order (a DrawCallFunc) */
void fn_7F2E44B0(void* data);                                               /* shows those of the order 5 (a DrawCallFunc) */
void* NewPictureScreen(void);                                               /* 7F2E4858 */

#endif
