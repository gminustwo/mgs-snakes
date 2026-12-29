#include "Engine/DisplayLists.h"
#include "Engine/Memory.h"
#include "Engine/Texture.h"
#include "Engine/gcn_dgd.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

/* Display lists that are made in one frame and drawn in the next, and the settings and rectangles for drawing flat on the screen. */

enum {                              /* DisplayLists.mFlags */
    kListsOpen = 1,                 /* a list is being written */
    kListsNew0 = 2,                 /* the side 0 was begun and hasn't been drawn, */
    kListsNew1 = 4                  /* the same for the side 1 */
};

enum { kScreenWidth = 512, kScreenHeight = 448, kFine = 16 };       /* what is flat is placed in sixteenths of a pixel */

/* A corner as the rectangles below write it. */
#define SHORT(x) ((s32)(s16)(x))

static DisplayLists* sOpen;         /* where what is drawn goes to now, NULL: straight to the screen */
Mtx gIdentityMatrix;
static f32 sProjection[4][4];

static void DisplayListsOpenRecord(DisplayLists* lists);
static void DisplayListsCloseRecord(DisplayLists* lists);

static void DrawSetScale(u32 scale) {
    switch (scale & 3) {
    case 1:
        GXSetTevColorOp(0, 0, 0, 0, 1, 0);
        break;
    case 2:
        GXSetTevColorOp(0, 0, 0, 1, 1, 0);
        break;
    }
}

GXColor fn_7F2EA28C(u32 color) {
    GXColor to;

    to.a = color >> 24;
    to.b = color >> 16;
    to.g = color >> 8;
    to.r = color;
    if (to.a != 0) {
        if (to.a >= 0x80) {
            to.a = 0xFF;
        } else {
            to.a = to.a * 2 - 1;
        }
    }
    return to;
}

static void DisplayListsClearRecord(DisplayLists* lists) {
    lists->mRecord->mList = NULL;
    lists->mRecord->mSize = 0;
    lists->mRecord->mKind = 0;
    lists->mRecord->mScale = 0;
    lists->mRecord->mTexture = NULL;
    lists->mRecord->mMatrix = -1;
    lists->mRecord->mBlend = 0;
    lists->mRecord->mColor = 0;
}

void fn_7F2EA328(DisplayLists* lists, s32 blocks) {
    void* memory = GV_AllocMemory(blocks * 64);

    fn_7F2EA378(lists, blocks, memory);
    DisplayListsClearRecord(lists);
}

void fn_7F2EA378(DisplayLists* lists, s32 blocks, void* memory) {
    lists->mSides[0] = memory;
    lists->mSides[1] = (u8*)memory + blocks * 32;
    lists->mUsed = 0;
    lists->mLast = blocks - 1;
    lists->mSide = 0;
    lists->mRecord = (DisplayListRecord*)lists->mSides[lists->mSide] + lists->mLast;
    lists->mFlags = 0;
    DisplayListsClearRecord(lists);
}

void fn_7F2EA3DC(DisplayLists* lists) {
    MemoryFreeLater(lists->mSides[0]);
    lists->mSides[0] = NULL;
    lists->mSides[1] = NULL;
    lists->mUsed = 0;
    lists->mLast = 0;
    lists->mRecord = NULL;
    lists->mFlags = 0;
}

void fn_7F2EA428(DisplayLists* lists) {
    lists->mSide ^= 1;
    if (lists->mSide != 0) {
        lists->mFlags |= kListsNew1;
    } else {
        lists->mFlags |= kListsNew0;
    }
    lists->mRecord = (DisplayListRecord*)lists->mSides[lists->mSide] + lists->mLast;
    lists->mUsed = 0;
    DisplayListsClearRecord(lists);
}

DisplayLists* fn_7F2EA4A0(DisplayLists* lists) {
    DisplayLists* before = sOpen;

    if (before != NULL) {
        DisplayListsCloseRecord(before);
    }
    sOpen = lists;
    DisplayListsOpenRecord(lists);
    return before;
}

s32 fn_7F2EA4F8(DisplayLists* lists) {
    lists->mRecord->mList = (u8*)lists->mSides[lists->mSide] + lists->mUsed * 32;
    return (u8*)(lists->mRecord - 1) - (u8*)lists->mRecord->mList;
}

static void DisplayListsOpenRecord(DisplayLists* lists) {
    s32 size;

    lists->mFlags |= kListsOpen;
    size = fn_7F2EA4F8(lists);
    DCInvalidateRange(lists->mRecord->mList, size);
    GXBeginDisplayList(lists->mRecord->mList, size);
    GXResetWriteGatherPipe();
}

void fn_7F2EA58C(DisplayLists* lists, s32 kind) {
    lists->mRecord->mKind = kind;
}

void fn_7F2EA598(DisplayLists* lists, GXTexObj* texture) {
    lists->mRecord->mTexture = texture;
}

void fn_7F2EA5A4(DisplayLists* lists, s32 matrix) {
    lists->mRecord->mMatrix = matrix;
}

void fn_7F2EA5B0(DisplayLists* lists, u32 scale) {
    lists->mRecord->mScale = scale;
}

void fn_7F2EA5BC(DisplayLists* lists, s32 blend) {
    lists->mRecord->mBlend = (u8)blend;
}

void fn_7F2EA5CC(DisplayLists* lists, u32 color) {
    lists->mRecord->mColor = color;
}

static void DisplayListsNextRecord(DisplayLists* lists, void* list, s32 size) {
    lists->mRecord->mList = list;
    lists->mRecord->mSize = size;
    lists->mRecord--;
    DisplayListsClearRecord(lists);
}

static void DisplayListsCloseRecord(DisplayLists* lists) {
    s32 size = GXEndDisplayList();

    if (size > 0) {
        DisplayListsNextRecord(lists, lists->mRecord->mList, size);
        DCInvalidateRange(lists->mRecord->mList, size);
        lists->mUsed += (u32)size / 32;
    }
    lists->mFlags &= ~kListsOpen;
}

void fn_7F2EA688(DisplayLists* lists, DisplayLists* before) {
    DisplayListsCloseRecord(lists);
    sOpen = before;
    if (before != NULL) {
        DisplayListsOpenRecord(before);
    }
}

void fn_7F2EA6CC(DisplayLists* lists) {
    fn_7F2EA6F0(lists, 0);
}

/* A display list called without the library's checks. */
INLINE void GXFastCallDisplayList(void* list, u32 size) {
    gxPipe.u8 = 0x40;
    gxPipe.u32 = (u32)list;
    gxPipe.u32 = size;
}

void fn_7F2EA6F0(DisplayLists* lists, s32 kind) {
    u32 lastColor = 0;
    s32 isChanged = 1;
    s32 lastMatrix;
    u32 lastBlend;
    DisplayListRecord* record;
    u32 blend, color;

    if (lists->mSides[0] != NULL) {
        lastMatrix = -1;
        lastBlend = -1;
        if (lists->mSide != 0) {
            lists->mFlags &= ~kListsNew0;
        } else {
            lists->mFlags &= ~kListsNew1;
        }
        record = (DisplayListRecord*)lists->mSides[lists->mSide] + lists->mLast;
        while (record > lists->mRecord) {
            if (kind == record->mKind) {
                blend = record->mBlend;
                color = record->mColor;
                if (record->mScale != 0) {
                    DrawSetScale(record->mScale);
                    isChanged = 1;
                }
                if (record->mTexture != NULL) {
                    fn_7F2EAA74(record->mTexture);
                    GXLoadTexObj(record->mTexture, 0);
                    isChanged = 1;
                }
                if (lastMatrix != record->mMatrix) {
                    lastMatrix = record->mMatrix;
                    GXSetCurrentMtx(record->mMatrix);
                    isChanged = 1;
                }
                if (blend != 0 && blend != lastBlend) {
                    lastBlend = blend;
                    DrawSetBlend(blend);
                    isChanged = 1;
                }
                if (color != 0 && color != lastColor) {
                    lastColor = color;
                    GXSetTevColor(1, *(GXColor*)&lastColor);
                    isChanged = 1;
                }
                DCInvalidateRange(record->mList, record->mSize);
                if (isChanged) {
                    GXFlush();
                    isChanged = 0;
                }
                GXFastCallDisplayList(record->mList, record->mSize);
            }
            record--;
        }
    }
}

void fn_7F2EA87C(void) {
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(11, 1);
    GXSetVtxDesc(13, 1);
}

void fn_7F2EA8C0(void) {
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(13, 1);
}

void fn_7F2EA8F8(void) {
    GXSetTevAlphaIn(0, 7, 4, 1, 7);
    GXSetTevColorIn(0, 15, 8, 2, 15);
}

void fn_7F2EA944(void) {
    GXSetTevAlphaIn(0, 7, 7, 7, 1);
    GXSetTevColorIn(0, 15, 15, 15, 2);
}

void fn_7F2EA990(void) {
    GXSetTevAlphaIn(0, 7, 7, 7, 5);
    GXSetTevColorIn(0, 15, 15, 15, 10);
}

void fn_7F2EA9DC(void) {
    GXSetTevAlphaIn(0, 7, 4, 5, 7);
    GXSetTevColorIn(0, 15, 8, 10, 15);
}

void fn_7F2EAA28(void) {
    GXSetTevAlphaIn(0, 7, 7, 7, 1);
    GXSetTevColorIn(0, 15, 15, 15, 8);
}

void fn_7F2EAA74(GXTexObj* texture) {
    if (TextureHasPalette(texture)) {
        GXLoadTlut(&((TextureImage*)texture)->mPalette, 0);
    }
}

void fn_7F2EAAB4(GXTexObj* texture, s32 left, s32 top, s32 right, s32 bottom, GXColor color) {
    fn_7F2EAA74(texture);
    fn_7F2EAB18(texture, left, top, right, bottom, color);
}

void fn_7F2EAB18(GXTexObj* texture, s32 left, s32 top, s32 right, s32 bottom, GXColor color) {
    if (color.a != 0) {
        GXLoadTexObj(texture, 0);
        GXSetTevColor(1, color);
        GXBegin(kGXQuads, 4, 4);
        GXPosition2s16(SHORT(left), SHORT(top));
        GXTexCoord2s16(0, 0);
        GXPosition2s16(SHORT(right), SHORT(top));
        GXTexCoord2s16(0x1000, 0);
        GXPosition2s16(SHORT(right), SHORT(bottom));
        GXTexCoord2s16(0x1000, 0x1000);
        GXPosition2s16(SHORT(left), SHORT(bottom));
        GXTexCoord2s16(0, 0x1000);
        GXEnd();
    }
}

void fn_7F2EAC20(GXTexObj* texture, s32 left, s32 top, s32 right, s32 bottom, GXColor color, f32 u1, f32 v1, f32 u2, f32 v2) {
    if (color.a != 0) {
        GXLoadTexObj(texture, 0);
        GXSetTevColor(1, color);
        GXBegin(kGXQuads, 4, 4);
        GXPosition2s16(SHORT(left), SHORT(top));
        GXTexCoord2s16(SHORT(4096.0f * u1), SHORT(4096.0f * v1));
        GXPosition2s16(SHORT(right), SHORT(top));
        GXTexCoord2s16(SHORT(4096.0f * u2), SHORT(4096.0f * v1));
        GXPosition2s16(SHORT(right), SHORT(bottom));
        GXTexCoord2s16(SHORT(4096.0f * u2), SHORT(4096.0f * v2));
        GXPosition2s16(SHORT(left), SHORT(bottom));
        GXTexCoord2s16(SHORT(4096.0f * u1), SHORT(4096.0f * v2));
        GXEnd();
    }
}

/* As fn_7F2EAB18 (a guess: they differed on the PlayStation 2). */
void fn_7F2EADBC(GXTexObj* texture, s32 left, s32 top, s32 right, s32 bottom, GXColor color) {
    if (color.a != 0) {
        GXLoadTexObj(texture, 0);
        GXSetTevColor(1, color);
        GXBegin(kGXQuads, 4, 4);
        GXPosition2s16(SHORT(left), SHORT(top));
        GXTexCoord2s16(0, 0);
        GXPosition2s16(SHORT(right), SHORT(top));
        GXTexCoord2s16(0x1000, 0);
        GXPosition2s16(SHORT(right), SHORT(bottom));
        GXTexCoord2s16(0x1000, 0x1000);
        GXPosition2s16(SHORT(left), SHORT(bottom));
        GXTexCoord2s16(0, 0x1000);
        GXEnd();
    }
}

void fn_7F2EAEA0(s32 left, s32 top, s32 right, s32 bottom, GXColor color) {
    if (color.a != 0) {
        GXSetTevColor(1, color);
        GXBegin(kGXQuads, 4, 4);
        GXPosition2s16(SHORT(left), SHORT(top));
        GXTexCoord2s16(0, 0);
        GXPosition2s16(SHORT(right), SHORT(top));
        GXTexCoord2s16(0, 0);
        GXPosition2s16(SHORT(right), SHORT(bottom));
        GXTexCoord2s16(0, 0);
        GXPosition2s16(SHORT(left), SHORT(bottom));
        GXTexCoord2s16(0, 0);
        GXEnd();
    }
}

void fn_7F2EAF78(void) {
    C_MTXOrtho(sProjection, 0.0f, kScreenHeight * kFine, 0.0f, kScreenWidth * kFine, 0.0f, 32767.0f);
    PSMTXIdentity(gIdentityMatrix);
}

void fn_7F2EAFE0(void) {
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetNumChans(1);
    GXSetNumIndStages(0);
    GXSetTevDirect(0);
    GXSetTevOrder(0, 0, 0, 4);
    GXSetTexCoordGen(0, 1, 4, kGXIdentity);
    GXSetProjection(sProjection, 1);
    GXLoadPosMtxImm(gIdentityMatrix, 0);
    GXSetCurrentMtx(0);
    GXSetChanCtrl(4, 0, 1, 1, 0, 0, 2);
    GXSetColorUpdate(1);
    GXSetBlendMode(1, 4, 5, 0);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    GXSetTevColorOp(0, 0, 0, 0, 1, 0);
    fn_7F2EA8C0();
    fn_7F2EA8F8();
    GXSetLineWidth(6, 0);
    GXSetDither(1);
    DrawSetCull(0, 0);
}
