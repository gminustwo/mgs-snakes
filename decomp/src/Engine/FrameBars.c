#include "Engine/FrameBars.h"
#include "Engine/CRSystem.h"
#include "Runtime/String.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/Hardware.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

/* The picture is 512 x 448. The bars' whole length stands for four of the television's pictures. */
enum { kLeft = 10, kRight = 502, kTop = 407, kBottom = 438, kLength = kRight - kLeft, kBarHeight = 4 };
enum { kRow1 = 410, kRow2 = 417, kRow3 = 424, kRow4 = 431 };
enum { kPictures = 4 };

enum { kChipWaits, kDraw, kReadyWaits, kFrame, kPlaceWaits, kRetraceWaits, kSorted, kTimes };

typedef struct FrameBars {
    f32 mProjection[4][4];          /* 0x000 */
    Mtx mView;                      /* 0x040 */
    s32 mShown;                     /* 0x070  1: they are drawn. Nothing sets it */
    u8 x74_[4];
    OSStopwatch mWatches[kTimes];   /* 0x078 */
    f32 mTimes[kTimes];             /* 0x1C8  milliseconds */
    s32 mWait;                      /* 0x1E4 */
    u32 mDrawColor;                 /* 0x1E8 */
    u32 mFrameColor;                /* 0x1EC */
} FrameBars;
CHECK_SIZEOF(FrameBars, 0x1F0);

static FrameBars sBars;


void FrameBarsInit(void) {
    memset(&sBars, 0, sizeof(sBars));
    C_MTXOrtho(sBars.mProjection, 0.0f, 448.0f, 0.0f, 512.0f, 0.0f, -1.0f);
    PSMTXIdentity(sBars.mView);
    sBars.mWait = 1;
    sBars.mDrawColor = 0x00327DFF;
    sBars.mFrameColor = 0x4B1900FF;
    OSInitStopwatch(&sBars.mWatches[kChipWaits], "");
    OSInitStopwatch(&sBars.mWatches[kDraw], "");
    OSInitStopwatch(&sBars.mWatches[kReadyWaits], "");
    OSInitStopwatch(&sBars.mWatches[kFrame], "");
    OSInitStopwatch(&sBars.mWatches[kPlaceWaits], "");
    OSInitStopwatch(&sBars.mWatches[kRetraceWaits], "");
    OSInitStopwatch(&sBars.mWatches[kSorted], "");
    OSResetStopwatch(&sBars.mWatches[kChipWaits]);
    OSResetStopwatch(&sBars.mWatches[kDraw]);
    OSResetStopwatch(&sBars.mWatches[kReadyWaits]);
    OSResetStopwatch(&sBars.mWatches[kFrame]);
    OSResetStopwatch(&sBars.mWatches[kPlaceWaits]);
    OSResetStopwatch(&sBars.mWatches[kRetraceWaits]);
    OSResetStopwatch(&sBars.mWatches[kSorted]);
}

void FrameBarsSetWait(s32 pictures) {
    sBars.mWait = pictures;
    if (sBars.mWait < 1) {
        sBars.mWait = 1;
    }
}

static void BarDraw(s32 top, u32 color, f32 part) {
    s16 y;
    s16 bottom = (s16)(top + kBarHeight);
    s32 x;

    if (part > 1.0f) {
        part = 1.0f;
    }
    y = (s16)top;
    GXPosition2s16(kLeft, y);
    GXColor1u32(color);
    GXTexCoord2s16(0, 0);
    x = (s16)(492.0f * part + 10.0f);
    GXPosition2s16(x, y);
    GXColor1u32(color);
    GXTexCoord2s16(0, 0);
    GXPosition2s16(x, bottom);
    GXColor1u32(color);
    GXTexCoord2s16(0, 0);
    GXPosition2s16(kLeft, bottom);
    GXColor1u32(color);
    GXTexCoord2s16(0, 0);
}

#define CORNER(x, y, color)             \
    GXPosition2s16(x, y);               \
    GXColor1u32(color);                 \
    GXTexCoord2s16(0, 0)

#define MAX(a, b) ((a) > (b) ? (a) : (b))

static void BarsDraw(f32 chipWaits, f32 draw, f32 readyWaits, f32 frame, f32 placeWaits, f32 retraceWaits, f32 sorted) {
    f32 length;
    f32 rate;
    s32 i;
    s32 pictures;
    f32 longest = MAX(MAX(draw, frame), chipWaits);

    rate = fn_8004DB9C();
    pictures = (s32)((rate * longest - 1.0f) / 1000.0f) + 1;
    length = kPictures * 1000 / fn_8004DB9C();
    chipWaits /= length;
    draw /= length;
    readyWaits /= length;
    frame /= length;
    placeWaits /= length;
    retraceWaits /= length;
    sorted /= length;

    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetNumChans(1);
    GXSetNumIndStages(0);
    GXSetTevDirect(0);
    GXSetTevOrder(0, 0, 0, 4);
    GXSetTexCoordGen(0, 1, 4, kGXIdentity);
    GXSetProjection(sBars.mProjection, 1);
    GXLoadPosMtxImm(sBars.mView, 0);
    GXSetCurrentMtx(0);
    GXSetChanCtrl(4, 0, 1, 1, 0, 0, 2);
    GXSetColorUpdate(1);
    GXSetBlendMode(1, 4, 5, 0);
    GXSetTevAlphaIn(0, 7, 7, 7, 5);
    GXSetTevColorIn(0, 15, 15, 15, 10);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    GXSetTevColorOp(0, 0, 0, 0, 1, 0);
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(11, 1);
    GXSetVtxDesc(13, 1);
    GXSetCullMode(2);
    GXSetZMode(0, 7, 0);

    GXBegin(kGXQuads, 4, 4);
    CORNER(kLeft, kTop, 0x404040FF);
    CORNER(kRight, kTop, 0x404040FF);
    CORNER(kRight, kBottom, 0x404040FF);
    CORNER(kLeft, kBottom, 0x404040FF);
    GXEnd();

    GXBegin(kGXQuads, 4, 28);
    BarDraw(kRow1, 0x004B14FF, readyWaits);
    BarDraw(kRow1, 0x00193CFF, chipWaits);
    BarDraw(kRow1, sBars.mDrawColor, draw);
    BarDraw(kRow2, 0x004B14FF, placeWaits);
    BarDraw(kRow2, sBars.mFrameColor, frame);
    BarDraw(kRow3, 0x00C8C8FF, retraceWaits);
    BarDraw(kRow4, 0xC8C8C8FF, sorted);
    GXEnd();

    GXSetLineWidth(6, 0);
    GXBegin(kGXLineStrip, 4, 5);
    CORNER(kLeft, kTop, 0x000000FF);
    CORNER(kRight, kTop, 0x000000FF);
    CORNER(kRight, kBottom, 0x000000FF);
    CORNER(kLeft, kBottom, 0x000000FF);
    CORNER(kLeft, kTop, 0x000000FF);
    GXEnd();

    /* where a picture ends */
    GXBegin(kGXLines, 4, 6);
    for (i = 1; i < kPictures; i++) {
        s16 x;
        u32 mark;

        x = kLeft + i * kLength / kPictures;
        mark = i == sBars.mWait ? 0xF07000FF : 0x000000FF;
        CORNER(x, kTop, mark);
        CORNER(x, kBottom, mark);
    }
    GXEnd();

    /* an arrow to the one that this frame would reach */
    GXBegin(kGXTriangles, 4, 3);
    {
        s16 x;
        u32 color;

        if (pictures <= kPictures) {
            x = kLeft + pictures * kLength / kPictures;
            color = 0x008000FF;
        } else {
            x = kRight;
            color = 0x800000FF;
        }
        CORNER((s16)x, kTop, color);
        CORNER(x - 5, kTop - 10, color);
        CORNER(x + 5, kTop - 10, color);
    }
    GXEnd();
}

void FrameBarsDraw(void) {
    if (sBars.mShown == 1) {
        BarsDraw(sBars.mTimes[kChipWaits], sBars.mTimes[kDraw], sBars.mTimes[kReadyWaits], sBars.mTimes[kFrame], sBars.mTimes[kPlaceWaits],
                 sBars.mTimes[kRetraceWaits], sBars.mTimes[kSorted]);
    }
}

#define TICKS_PER_MILLISECOND (TICKS_PER_SECOND / 1000)
#define TIME(watch) ((f32)OSCheckStopwatch(&sBars.mWatches[watch]) / TICKS_PER_MILLISECOND)
#define RESTART(watch)                              \
    OSResetStopwatch(&sBars.mWatches[watch]);       \
    OSStartStopwatch(&sBars.mWatches[watch])

void FrameBarsFrameBegin(void) {
    RESTART(kFrame);
}

void FrameBarsFrameEnd(void) {
    sBars.mTimes[kFrame] = TIME(kFrame);
    RESTART(kFrame);
}

void FrameBarsPlaceBegin(void) {
    RESTART(kPlaceWaits);
}

void FrameBarsPlaceEnd(void) {
    sBars.mTimes[kPlaceWaits] = TIME(kPlaceWaits);
}

void FrameBarsChipStarts(void) {
    sBars.mTimes[kChipWaits] = TIME(kChipWaits);
}

void FrameBarsDrawBegin(void) {
    OSStartStopwatch(&sBars.mWatches[kDraw]);
}

void FrameBarsDrawEnd(void) {
    s64 time;

    OSStopStopwatch(&sBars.mWatches[kDraw]);
    time = OSCheckStopwatch(&sBars.mWatches[kDraw]);
    OSResetStopwatch(&sBars.mWatches[kDraw]);
    sBars.mTimes[kDraw] = (f32)time / TICKS_PER_MILLISECOND;
}

void FrameBarsReady(void) {
    RESTART(kReadyWaits);
}

void FrameBarsShown(void) {
    sBars.mTimes[kReadyWaits] = TIME(kReadyWaits);
    RESTART(kChipWaits);
}

void FrameBarsRetraceBegin(void) {
    RESTART(kRetraceWaits);
}

void FrameBarsRetraceEnd(void) {
    sBars.mTimes[kRetraceWaits] = TIME(kRetraceWaits);
}

void FrameBarsSetDrawColor(u32 color) {
    sBars.mDrawColor = color;
}

void FrameBarsSetFrameColor(u32 color) {
    sBars.mFrameColor = color;
}

void FrameBarsSortedBegin(void) {
    RESTART(kSorted);
}

void FrameBarsSortedEnd(void) {
    sBars.mTimes[kSorted] = TIME(kSorted);
}
