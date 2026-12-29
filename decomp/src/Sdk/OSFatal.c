#include "Runtime/String.h"
#include "Sdk/AI.h"
#include "Sdk/EXI.h"
#include "Sdk/GX.h"
#include "Sdk/Hardware.h"
#include "Sdk/OSRegisters.h"
#include "Sdk/PPCArch.h"
#include "Sdk/VI.h"

/* The last thing a program shows: a text on a screen of one color. */

enum { kWidth = 640, kHeight = 480 };

/* What the screen needs, kept outside of the memory it overwrites. */
typedef struct FatalScreen {
    GXColor mText;
    GXColor mBackground;
    const char* mMessage;
    u32 x0c_;
    OSContext mContext;             /* 0x10 */
} FatalScreen;

static FatalScreen sFatal;

/* A television's brightness and its two color differences, in r, g and b. */
static inline GXColor ToYuv(GXColor color) {
    GXColor out;
    f32 y = 0.257f * color.r + 0.504f * color.g + 0.098f * color.b + 16.0f + 0.5f;
    f32 u = -0.148f * color.r - 0.291f * color.g + 0.439f * color.b + 128.0f + 0.5f;
    f32 v = 0.439f * color.r - 0.368f * color.g - 0.071f * color.b + 128.0f + 0.5f;
    out.r = y > 235.0f ? 235.0f : y < 16.0f ? 16.0f : y;
    out.g = u > 240.0f ? 240.0f : u < 16.0f ? 16.0f : u;
    out.b = v > 240.0f ? 240.0f : v < 16.0f ? 16.0f : v;
    out.a = 0;
    return out;
}

/* Two pixels share their color: brightness, u, brightness, v. */
static inline void Fill(u8* screen, GXColor yuv) {
    s32 row, column;
    u8* pixels = screen;
    for (row = 0; row < kHeight; row++) {
        for (column = 0; column < kWidth / 2; column++) {
            *pixels++ = yuv.r;
            *pixels++ = yuv.g;
            *pixels++ = yuv.r;
            *pixels++ = yuv.b;
        }
    }
}

static inline void WaitPictures(s32 count) {
    u32 start = VIGetRetraceCount();
    while ((s32)(VIGetRetraceCount() - start) < count) {}
}

/* A line that is too long goes on in the next one. */
static inline void ClearLetter(u32* letter) {
    u32 i, place;
    for (i = 0; i < 24; i++) {
        place = i % 8 + i / 8 * 24;
        letter[place] = 0;
        letter[place + 8] = 0;
        letter[place + 16] = 0;
    }
}

/* One dot of a letter: 0 to 15 */
static inline u32 Shade(const u32* letter, u32 row, u32 column) {
    return letter[row % 8 + row / 8 * 24 + column / 8 * 8] >> (7 - column % 8) * 4 & 15;
}

static void DrawText(u8* screen, u16 width, u16 height, GXColor yuv, s32 left, s32 y, s32 lineHeight, const char* text) {
    s32 letterWidth;
    u32 letter[72];
    s32 x;
    u8* pixels;
    u32 row, column, n, shade;

nextLine:
    if (height - 24 < y) return;
    pixels = screen + (y * width + left) * 2;
    x = left;
    while (*text != 0) {
        if (*text == '\n') {
            y += lineHeight;
            text++;
            goto nextLine;
        }
        if (width - 48 < x) {
            y += lineHeight;
            goto nextLine;
        }
        ClearLetter(letter);
        text = OSGetFontTexel(text, letter, 0, 6, &letterWidth);
        for (row = 0; row < 24; row++) {
            for (column = 0; column < 24; column++) {
                shade = Shade(letter, row, column);
                if (shade != 0) {
                    n = (row * width + column) * 2;
                    pixels[n] = (s32)(yuv.r * (shade * 239)) / 255 / 15 + 16;
                    if ((x + column) % 2) {
                        pixels[n - 1] = yuv.g;
                        pixels[n + 1] = yuv.b;
                    } else {
                        pixels[n - 1] = yuv.b;
                        pixels[n + 1] = yuv.g;
                    }
                }
            }
        }
        pixels += letterWidth * 2;
        x += letterWidth;
    }
}

static void SetUpPicture(u16 width, u16 height) {
    GXRenderModeObj mode;
    mode.mWidth = width;
    mode.mHeight = kHeight;
    mode.mCopiedHeight = height;
    mode.mLeft = 40;
    mode.mShownWidth = kWidth;
    mode.mShownHeight = height;
    switch (VIGetTvFormat()) {
    case kViNtsc:
    case kViMpal:
        if (gViRegs[54] & 1) {
            mode.mTvMode = kViNtsc << 2 | kViProgressive;
            mode.mTop = 0;
            mode.mFields = 0;
        } else {
            mode.mTvMode = kViNtsc << 2;
            mode.mTop = 0;
            mode.mFields = 1;
        }
        break;
    case kViEurgb60:
        mode.mTvMode = kViEurgb60 << 2;
        mode.mTop = 0;
        mode.mFields = 1;
        break;
    case kViPal:
        mode.mTvMode = kViPal << 2;
        mode.mTop = 47;
        mode.mFields = 1;
        break;
    }
    VIConfigure(&mode);
    VIConfigurePan(0, 0, kWidth, kHeight);
}

static void ShowFatal(void);

void OSFatal(GXColor letters, GXColor back, const char* text) {
    FatalScreen* fatal = &sFatal;
    OSBootInfo* boot = (OSBootInfo*)0x80000000;
    s64 start;

    OSDisableInterrupts();
    OSDisableScheduler();
    OSClearContext(&fatal->mContext);
    OSSetCurrentContext(&fatal->mContext);
    OSStopAudioSystem();
    AISetStreamVolLeft(0);
    AISetStreamVolRight(0);
    VIInit();
    VISetBlack(1);
    VIFlush();
    OSEnableInterrupts();
    WaitPictures(1);

    start = OSGetTime();
    do {
        if (CallResetFunctions(0)) break;
    } while (OSGetTime() - start < TICKS_OF_MS(1000));
    OSDisableInterrupts();
    CallResetFunctions(1);
    OSSetExceptionHandler(8, OSDefaultExceptionHandler);
    GXAbortFrame();

    OSSetArenaLo((void*)0x81200000);
    OSSetArenaHi(boot->mFileTable);
    fatal->mText = letters;
    fatal->mBackground = back;
    fatal->mMessage = text;
    OSCallOnStack(ShowFatal, OSGetArenaHi());
}

static void ShowFatal(void) {
    FatalScreen* fatal;
    OSFontHeader* font;
    u8* screen;
    u32 size;

    OSEnableInterrupts();
    fatal = &sFatal;
    size = strlen(fatal->mMessage) + 1;
    fatal->mMessage = memmove(OSAllocFromArenaLo(size, 32), fatal->mMessage, size);

    /* The font comes over the serial bus: takes it from whoever has it. */
    EXISetExiCallback(0, NULL);
    EXISetExiCallback(2, NULL);
    while (!EXILock(0, 1, NULL)) {
        while ((gExiRegs[3] & 1) == 1) {}
        EXIDeselect(0);
        EXIUnlock(0);
    }
    EXIUnlock(0);
    while ((gExiRegs[3] & 1) == 1) {}

    if (OSGetFontEncode() == 1) {
        font = OSAllocFromArenaLo(0x90EE4, 32);
    } else {
        font = OSAllocFromArenaLo(0x10120, 32);
    }
    OSLoadFont(font, OSGetArenaLo());

    screen = OSAllocFromArenaLo(kWidth * kHeight * 2, 32);
    Fill(screen, ToYuv(fatal->mBackground));
    VISetNextFrameBuffer(screen);
    SetUpPicture(kWidth, kHeight);
    VIFlush();
    WaitPictures(2);

    DrawText(screen, kWidth, kHeight, ToYuv(fatal->mText), 48, 100, font->mLineHeight, fatal->mMessage);
    DCFlushRange(screen, kWidth * kHeight * 2);
    VISetBlack(0);
    VIFlush();
    WaitPictures(1);
    OSDisableInterrupts();
    OSReport("%s\n", fatal->mMessage);
    PPCHalt();
}
