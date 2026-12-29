#ifndef ENGINE_DISPLAYLISTS_H
#define ENGINE_DISPLAYLISTS_H

#include "Sdk/GX.h"

/* Memory for what is drawn in a frame, twice: one side is written while the other one is drawn. The display lists grow from its start,
   a record for each of them from its end. (The names are guesses.) */

typedef struct DisplayListRecord {
    void* mList;                    /* 0x00 */
    s32 mSize;                      /* 0x04 */
    s32 mKind;                      /* 0x08  only those of one kind are drawn at once (a guess) */
    u32 mScale;                     /* 0x0C  the color, 1: as it is, 2: twice as bright, 0: as the one before */
    GXTexObj* mTexture;             /* 0x10  NULL: the one before */
    s32 mMatrix;                    /* 0x14  for GXSetCurrentMtx, -1: none was set */
    u32 mBlend;                     /* 0x18  for DrawSetBlend, 0: as it is */
    u32 mColor;                     /* 0x1C  0: as it is */
} DisplayListRecord;
CHECK_SIZEOF(DisplayListRecord, 0x20);

typedef struct DisplayLists {
    void* mSides[2];                /* 0x00 */
    DisplayListRecord* mRecord;     /* 0x08  the one being made */
    s32 mUsed;                      /* 0x0C  blocks of 32 bytes */
    s32 mLast;                      /* 0x10  the number of the first record */
    s32 mSide;                      /* 0x14 */
    s32 mFlags;                     /* 0x18 */
} DisplayLists;
CHECK_SIZEOF(DisplayLists, 0x1C);

void fn_7F2EA328(DisplayLists* lists, s32 blocks);                  /* allocates it: 64 bytes for each */
void fn_7F2EA378(DisplayLists* lists, s32 blocks, void* memory);    /* the same with the caller's memory */
void fn_7F2EA3DC(DisplayLists* lists);                              /* frees it */
void fn_7F2EA428(DisplayLists* lists);                              /* the other side's turn */
DisplayLists* fn_7F2EA4A0(DisplayLists* lists);                     /* what is drawn from now on goes there; returns where it went before */
s32 fn_7F2EA4F8(DisplayLists* lists);                               /* how many bytes are left */
void fn_7F2EA58C(DisplayLists* lists, s32 kind);                    /* mKind of what comes now */
void fn_7F2EA598(DisplayLists* lists, GXTexObj* texture);
void fn_7F2EA5A4(DisplayLists* lists, s32 matrix);
void fn_7F2EA5B0(DisplayLists* lists, u32 scale);
void fn_7F2EA5BC(DisplayLists* lists, s32 blend);
void fn_7F2EA5CC(DisplayLists* lists, u32 color);
void fn_7F2EA688(DisplayLists* lists, DisplayLists* before);        /* the end; back to the one before */
void fn_7F2EA6CC(DisplayLists* lists);                              /* draws them */
void fn_7F2EA6F0(DisplayLists* lists, s32 kind);                    /* draws those of one kind */


/* Drawing flat on the screen, in sixteenths of a pixel (512 x 448). */
void fn_7F2EAF78(void);             /* once at the start: makes the matrices */
void fn_7F2EAFE0(void);             /* the settings for all of it */
void fn_7F2EA8C0(void);             /* vertices have a place and a place in the texture, */
void fn_7F2EA87C(void);             /* and with this one a color between them */
/* Where the color comes from; the plain color is the one of GXSetTevColor(1, ...): */
void fn_7F2EA8F8(void);             /* the texture times the plain color */
void fn_7F2EA944(void);             /* the plain color alone */
void fn_7F2EA990(void);             /* the vertices' color alone */
void fn_7F2EA9DC(void);             /* the texture's color and alpha times the vertices' */
void fn_7F2EAA28(void);             /* the texture's color with the plain alpha */
void fn_7F2EAA74(GXTexObj* texture);                                /* loads its palette, if it has one */
GXColor fn_7F2EA28C(u32 color);     /* from 0xAABBGGRR, alpha up to 0x80 (as on the PlayStation 2) */
/* Rectangles of one color; nothing when its alpha is 0. */
void fn_7F2EAEA0(s32 left, s32 top, s32 right, s32 bottom, GXColor color);
void fn_7F2EAB18(GXTexObj* texture, s32 left, s32 top, s32 right, s32 bottom, GXColor color);
void fn_7F2EADBC(GXTexObj* texture, s32 left, s32 top, s32 right, s32 bottom, GXColor color);   /* the same code */
void fn_7F2EAAB4(GXTexObj* texture, s32 left, s32 top, s32 right, s32 bottom, GXColor color);   /* and loads the palette */
/* the same with a part of the texture, whose size is 1 x 1: its left, top, right and bottom edge */
void fn_7F2EAC20(GXTexObj* texture, s32 left, s32 top, s32 right, s32 bottom, GXColor color, f32 u1, f32 v1, f32 u2, f32 v2);

extern Mtx gIdentityMatrix;          /* 805812B4  for all that have none of their own */

#endif
