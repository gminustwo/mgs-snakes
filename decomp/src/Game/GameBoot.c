#include "Engine/BootPad.h"
#include "Engine/Display.h"
#include "Engine/Math.h"
#include "Engine/Thread.h"
#include "Game/Boot.h"
#include "Game/Font.h"
#include "Runtime/DoubleBits.h"
#include "Runtime/String.h"
#include "Sdk/DVD.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"
#include "Sdk/PAD.h"
#include "Sdk/VI.h"

/* The console's side of the start: the display, the language, the question about progressive pictures, and a picture that fades in. */

enum { kFirstMemory = 0x178000, kPictures = 0x84000, kPictureCount = 11 };
enum { kPadLeft = 1, kPadRight = 2, kPadDown = 4, kPadUp = 8, kPadA = 0x100, kPadB = 0x200 };

extern u8 lbl_80066660[];           /* what the console's side begins with: a table for the module, pictures; later the display's memory */

u8 GameLanguage;
static s32 sIsColdStart;

static void SetVertexFormats(void) {
    GXSetVtxAttrFmt(1, 9, 1, 3, 0);
    GXSetVtxAttrFmt(1, 10, 0, 1, 6);
    GXSetVtxAttrFmt(1, 11, 1, 5, 0);
    GXSetVtxAttrFmt(1, 13, 1, 3, 12);
    GXSetVtxAttrFmt(1, 14, 1, 3, 12);
    GXSetVtxAttrFmt(2, 9, 1, 4, 0);
    GXSetVtxAttrFmt(2, 10, 0, 4, 0);
    GXSetVtxAttrFmt(2, 11, 1, 5, 0);
    GXSetVtxAttrFmt(2, 13, 1, 4, 0);
    GXSetVtxAttrFmt(2, 14, 1, 4, 0);
    GXSetVtxAttrFmt(3, 9, 1, 3, 0);
    GXSetVtxAttrFmt(3, 25, 2, 1, 6);
    GXSetVtxAttrFmt(3, 11, 1, 5, 0);
    GXSetVtxAttrFmt(3, 13, 1, 3, 12);
    GXSetVtxAttrFmt(3, 14, 1, 3, 12);
    GXSetVtxAttrFmt(4, 9, 0, 3, 0);
    GXSetVtxAttrFmt(4, 11, 1, 5, 0);
    GXSetVtxAttrFmt(4, 13, 1, 3, 12);
    GXSetVtxAttrFmt(5, 9, 1, 4, 0);
    GXSetVtxAttrFmt(5, 11, 1, 5, 0);
    GXSetVtxAttrFmt(5, 13, 1, 3, 12);
    GXSetVtxAttrFmt(6, 9, 1, 4, 0);
    GXSetVtxAttrFmt(6, 11, 1, 5, 0);
    GXSetVtxAttrFmt(6, 13, 1, 2, 12);
    GXSetVtxAttrFmt(7, 9, 1, 3, 0);
    GXSetVtxAttrFmt(7, 13, 1, 4, 0);
}

/* The first controller's buttons that were pressed since the last call; its stick counts as the cross. */
static u16 ReadButtons(u16* last) {
    PADStatus pads[4];
    u16 pressed;
    u16 buttons = 0;

    BootPadsRead(pads);
    PADClampCircle(pads);
    if (pads[0].err != 0) {
        if (pads[0].err == -1) BootPadsReset(0x80000000);
    } else {
        buttons = pads[0].button;
        if (pads[0].stickX > 0) {
            buttons |= kPadRight;
        } else if (pads[0].stickX < 0) {
            buttons |= kPadLeft;
        }
        if (pads[0].stickY > 0) {
            buttons |= kPadUp;
        } else if (pads[0].stickY < 0) {
            buttons |= kPadDown;
        }
    }
    pressed = buttons & ~*last;
    *last = buttons;
    return pressed;
}

static void BeginPicture(void) {
    f32 projection[4][4];
    Mtx view;

    C_MTXOrtho(projection, 0.0f, 448.0f, 0.0f, 512.0f, 0.0f, 1.0f);
    PSMTXIdentity(view);
    fn_8004BACC();
    fn_8004C820();
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetNumChans(1);
    GXSetNumIndStages(0);
    GXSetTevDirect(0);
    GXSetTevOrder(0, 0, 0, 4);
    GXSetTexCoordGen(0, 1, 4, kGXIdentity);
    GXSetChanCtrl(4, 0, 1, 1, 0, 0, 2);
    GXSetBlendMode(1, 4, 0, 0);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    GXSetTevColorOp(0, 0, 0, 0, 1, 0);
    GXSetTevAlphaIn(0, 7, 7, 7, 1);
    GXSetTevColorIn(0, 15, 2, 8, 15);
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(13, 1);
    GXSetDither(1);
    GXSetProjection(projection, 1);
    GXLoadPosMtxImm(view, 0);
    GXSetCurrentMtx(0);
}

static void EndPicture(void) {
    fn_8004C830(1, 1);
    fn_8004B8A8(1);
    fn_8004C2F0(1);
    fn_8004C388();
}

/* The texture that is loaded, whole. */
static void DrawTexture(const s16 left, const s16 top, const s16 right, const s16 bottom) {
    GXBegin(kGXQuads, 4, 4);
    GXPosition2s16(left, top);
    GXTexCoord2u16(0, 0x1000);
    GXPosition2s16(right, top);
    GXTexCoord2u16(0x1000, 0x1000);
    GXPosition2s16(right, bottom);
    GXTexCoord2u16(0x1000, 0);
    GXPosition2s16(left, bottom);
    GXTexCoord2u16(0, 0);
    GXEnd();
}

static void AskAndFadeIn(void) {
    GXTexObj pictures[kPictureCount];       /* 0: the last; from 1 and from 6: a question, two answers to it and what follows, twice */
    GXColor white = {0xFF, 0xFF, 0xFF, 0};
    s32 left;
    s32 i;
    GXTexObj* answer;
    s32 restarted;
    s32 first;
    char region;
    TPLFile* file = (TPLFile*)(lbl_80066660 + kPictures);
    s32 isNo;
    s32 asks;
    s32 step;
    s32 wait;
    u16 buttons = 0;

    TPLBind(file);
    for (i = 0; i < kPictureCount; i++) {
        TPLGetGXTexObjFromPalette(file, &pictures[i], i);
    }
    restarted = OSGetResetCode() == 0x80000000;
    if (!restarted) {
        region = fn_8004DB8C()->mGame[3];
        sIsColdStart = 1;
        if (region != 'P' && VIGetDTVStatus()) {
            asks = 0;
            left = 600;
            if (OSGetProgressiveMode() == 1) {
                asks = 1;
            } else {
                wait = 60;
                do {
                    if (ReadButtons(&buttons) & kPadB) {
                        asks = 1;
                        break;
                    }
                    VIWaitForRetrace();
                } while (--wait);
            }
            VIWaitForRetrace();
            if (asks) {
                GXColor bright = {200, 200, 200, 255};
                GXColor dark = {100, 100, 100, 255};

                if (region == 'J') {
                    first = 5;
                } else {
                    first = 0;
                }
                isNo = 0;
                do {
                    switch (ReadButtons(&buttons)) {
                    case kPadA:
                        left = 0;
                        break;
                    case kPadLeft:
                        isNo = 0;
                        left = -1;
                        break;
                    case kPadRight:
                        isNo = 1;
                        left = -1;
                        break;
                    }
                    if (left > 0) left--;
                    BeginPicture();
                    GXSetTevColor(1, bright);
                    GXLoadTexObj(&pictures[first + 1], 0);
                    DrawTexture(((512 - GXGetTexObjWidth(&pictures[first + 1])) >> 1), (380 - GXGetTexObjHeight(&pictures[first + 1])),
                                ((GXGetTexObjWidth(&pictures[first + 1]) + 512) >> 1), 380);
                    if (isNo == 0) {
                        GXSetTevColor(1, bright);
                    } else {
                        GXSetTevColor(1, dark);
                    }
                    GXLoadTexObj(&pictures[first + 4], 0);
                    DrawTexture((236 - GXGetTexObjWidth(&pictures[first + 4])), 400, 236, (GXGetTexObjHeight(&pictures[first + 4]) + 400));
                    if (isNo == 1) {
                        GXSetTevColor(1, bright);
                    } else {
                        GXSetTevColor(1, dark);
                    }
                    GXLoadTexObj(&pictures[first + 5], 0);
                    DrawTexture(276, 400, (GXGetTexObjWidth(&pictures[first + 5]) + 276), (GXGetTexObjHeight(&pictures[first + 5]) + 400));
                    EndPicture();
                } while (left != 0);
                switch (isNo) {
                case 0:
                    OSSetProgressiveMode(1);
                    answer = &pictures[first + 2];
                    fn_8004BB44();
                    break;
                default:
                    OSSetProgressiveMode(0);
                    answer = &pictures[first + 3];
                    break;
                }
                wait = 300;
                do {
                    BeginPicture();
                    GXSetTevColor(1, bright);
                    GXLoadTexObj(answer, 0);
                    DrawTexture(((512 - GXGetTexObjWidth(answer)) >> 1), (380 - GXGetTexObjHeight(answer)),
                                ((GXGetTexObjWidth(answer) + 512) >> 1), 380);
                    EndPicture();
                } while (--wait);
            }
        }
    } else {
        sIsColdStart = 0;
    }
    for (step = 0; step <= 64; step++) {
        white.a = step * 255 / 64;
        BeginPicture();
        GXLoadTexObj(&pictures[0], 0);
        GXSetTevColor(1, white);
        DrawTexture(0, 0, 512, 448);
        EndPicture();
    }
}

void GameBoot(void) {
    fn_800069AC();
    fn_800066EC();
    memcpy((void*)0x7F000000, lbl_80066660, 0x454A);
    fn_8004AC68(lbl_80066660, kFirstMemory);
    switch (fn_8004DB8C()->mGame[3]) {
    default:
        GameLanguage = 1;
        break;
    case 'P':
        switch (OSGetLanguage()) {
        default:
            GameLanguage = 1;
            break;
        case 1:
            GameLanguage = 3;
            break;
        case 2:
            GameLanguage = 2;
            break;
        case 3:
            GameLanguage = 5;
            break;
        case 4:
            GameLanguage = 4;
            break;
        }
        break;
    case 'J':
        GameLanguage = 7;
        break;
    }
    BootStartGame((void*)0x7F000000);
    fn_80006B08();
    SetVertexFormats();
    AskAndFadeIn();
}

void fn_800065BC(const char* format, ...) {
}

static void ForgetRange(u32 from, u32 to) {
    if (from >= 0x80000000 && to >= 0x80000000) DCInvalidateRange((void*)from, to - from);
}

s32 fn_80006644(void* from, void* to) {
    ForgetRange((u32)from, (u32)to);
    return 0;
}

/* Three steps of Newton's from the processor's estimate of 1 / root. */
f32 SqrtAbs(f32 x) {
    u32 bits = *(u32*)&x & 0x7FFFFFFF;
    volatile f32 root;
    f32 value = *(f32*)&bits;

    if (value > 0.0f) {
        f64 guess = __frsqrte((f64)value);

        guess = 0.5 * guess * (3.0 - guess * guess * value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        root = (f32)(value * guess);
        return root;
    }
    return value;
}
