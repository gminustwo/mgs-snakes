#include "Engine/Pad.h"

#include "Engine/BootPad.h"
#include "Engine/Vector.h"
#include "Runtime/String.h"
#include "Sdk/PAD.h"
#include "Sdk/SI.h"
#include "Sdk/VI.h"

#ifdef __MWERKS__
#define abs __abs                   /* the compiler's own */
#else
#define abs __builtin_abs
#endif

enum { kMainStickMost = 56, kTriggerMost = 150 };

/* The console's buttons as PadRaw has them: the library's, and what the sticks and triggers do */
enum {
    kRawLeft = 1, kRawRight = 2, kRawDown = 4, kRawUp = 8, kRawZ = 0x10, kRawR = 0x20, kRawL = 0x40,
    kRawA = 0x100, kRawB = 0x200, kRawX = 0x400, kRawY = 0x800, kRawStart = 0x1000,
    kRawStickLeft = 0x10000, kRawStickRight = 0x20000, kRawStickDown = 0x40000, kRawStickUp = 0x80000,
    kRawCLeft = 0x100000, kRawCRight = 0x200000, kRawCDown = 0x400000, kRawCUp = 0x800000,
    kRawTriggerL = 0x1000000, kRawTriggerR = 0x2000000, kRawTriggerLFull = 0x4000000, kRawTriggerRFull = 0x8000000,
    kRawCrossX = 0x10000000, kRawCrossY = 0x20000000
};

/* What the PlayStation 2's pad sends */
typedef struct DualShock {
    u32 mButtons;                   /* 0x00  0: pressed */
    u8 mOk;                         /* 0x04  0 */
    u8 mKind;                       /* 0x05  0x79 */
    u8 mRightStick[2];              /* 0x06 */
    u8 mLeftStick[2];               /* 0x08 */
    u8 mPressures[16];              /* 0x0A */
    u8 x1a_[2];
} DualShock;
CHECK_SIZEOF(DualShock, 0x1C);

typedef struct RawPad {
    u32 mButtons;                   /* 0x00 */
    u32 mPressed;                   /* 0x04 */
    u8 x8_[4];
    s16 mSticks[4];                 /* 0x0C  -255 to 255: x, y, the C stick's; y grows upward */
    s16 mTriggers[2];               /* 0x14 */
    u8 x18_[4];
    s16 mSticksBefore[4];           /* 0x1C */
    s32 mKind;                      /* 0x24  0: not there, 5: with pressures */
    DualShock mData;                /* 0x28 */
} RawPad;
CHECK_SIZEOF(RawPad, 0x44);

/* On the way from the data to a Pad */
typedef struct PadState {
    s32 mKind;
    u32 mButtons;
    s32 mDirection;
    s32 mSticks;                    /* the four bytes */
    s32 mPushed;                    /* Pad.mSticks */
    u8* mPressures;
} PadState;


Pad gPads[kPads] = { 0 };
Pad GvPads[kPads] = { 0 };

/* in the order of the pressures */
static s32 sButtons[16] = {
    kPadRight, kPadLeft, kPadUp, kPadDown, kPadTriangle, kPadCircle, kPadCross, kPadSquare,
    kPadL1, kPadR1, kPadL2, kPadR2, kPadL3, kPadR3, kPadStart, kPadSelect
};
static s8 sPlacesAtFirst[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
static s8 sPressureOfBit[16] = { 1, 3, 0, 2, -1, -1, -1, -1, 7, 6, 5, 4, 9, 8, 11, 10 };     /* from 0x8000 down */
static s32 sPadOfPort[kPads] = { 0, 1, 2, 3 };
static s16 sDirections[16] = { 0, 0x800, 0x400, 0x600, 0, 0, 0x200, 0, 0xC00, 0xA00, 0, 0, 0xE00, 0, 0, 0 };
static s32 sVibrationTimes[kPads] = { 0 };

static const u32 sVibrations[8] = {
    0, 0x12492492, 0x14A5294A, 0xAAAAAAAA, 0x2B5AD6B5, 0x2DB6DB6D, 0x37BDEF7B, 0xFFFFFFFF
};
static const s32 sVibrationLengths[8] = { 32, 30, 30, 32, 30, 30, 30, 32 };

static s32 sSquareFades;            /* 805AC910  the square's pressure while it is let go slowly */
static s32 sSquareOff;              /* 805AC914  only ever cleared, as sTriangleOff */
static s32 sCircleOff;              /* 805AC918  B was used with Start */
static s32 sTriangleOff;            /* 805AC91C */
s32 PadOrigin;
static s32 sExchange;               /* 805AC924 */
static s32 sActive;                 /* 805AC928 */
static s32 sFirstWasThere;          /* 805AC92C */
static s32 sWatchOther;             /* 805AC930 */
static u32 sMovedButtons;           /* 805AC934  any of them: the buttons are exchanged */
static DualShock sRecord[1];        /* 805AC938  nobody writes them */
static s32 sRecordKind[1];          /* 805AC954 */
static s8 sPlaces[16];              /* 805AC958 */
static u32 sPressed[kPads];         /* 805AC968  PadPress */
PadMasks gPadMasks[kPads];
static RawPad sPorts[kPads];        /* 805AC998 */
static RawPad sRawPads[kPads];      /* 805ACAA8  the same by the pads' numbers */
static PADStatus sStatus[kPads];    /* 805ACBB8 */

static void MapInit(void);
static void PadMap(PadState* state);
static void PadStateRead(PadState* state, Pad* pad, DualShock* data, s32 kind);
static void PadFill(Pad* pad, PadState* state);

void PadAssign(s32 pad, s32 port, s32 now) {
    if (now) {
        sPadOfPort[port] = pad;
    }
}

s32 PadOfPort(s32 port) {
    return sPadOfPort[port];
}

void PadsExchange(s32 on) {
    s32 i;

    if (sExchange != on) {
        sExchange = on;
        if (on == 0) {
            for (i = 0; i < kPads; i++) {
                PadAssign(i, i, 1);
            }
            sActive = 0;
        }
    }
}

s32 PadActive(void) {
    return sActive;
}

s32 PadOther(void) {
    if (sWatchOther) {
        if (sActive != 0) {
            if (sFirstWasThere == 0) {
                if (sPorts[0].mKind != 0) {
                    return 0;
                }
            } else if (sPorts[0].mKind == 0) {
                sFirstWasThere = 0;
            }
        }
        return sActive;
    }
    return 0;
}

void PadWatchOther(s32 on, s32 port) {
    sWatchOther = on;
    sActive = port;
}

s32 PadHasMotor(s32 port) {
    switch ((s32)SIProbe(port)) {
        case kSiStandard: return 1;
        default: return 0;
    }
}

/* Is anything pressed or pushed? */
static s32 PadStatusUse(s32 port) {
    s32 use = 0;
    PADStatus* status = &sStatus[port];

    if (status->err != -1) {
        use = status->button + abs(status->stickX) + abs(status->stickY) + abs(status->substickX) + abs(status->substickY)
            + status->triggerL + status->triggerR;
    }
    return use;
}

u32 PadRaw(u32 buttons, s32 held, s32 pad) {
    u32 raw;

    if (held == 0) {
        raw = buttons & sRawPads[pad].mPressed;
    } else {
        raw = buttons & sRawPads[pad].mButtons;
    }
    if (raw != 0) {
        raw |= buttons & 0xC0000000;
    }
    return raw;
}

static s32 PadsRead(void) {
    u32 masks[kPads] = { 0x80000000, 0x40000000, 0x20000000, 0x10000000 };
    s32 done = 0;
    s32 i;
    s32 pad;
    u32 bit;
    PADStatus* status;
    RawPad* port;
    s32 free;
    u32 buttons;

    BootPadsRead(sStatus);
    PADClampCircle(sStatus);
    for (i = kPads - 1; i >= 0; i--) {
        if (PadStatusUse(i) != 0) {
            if (i != sActive) {
                if (sExchange) {
                    PadAssign(sActive, sActive, 1);
                    PadAssign(0, i, 1);
                    PadAssign(i, 0, 1);
                }
                sActive = i;
            }
            if (sActive != 0) {
                if (sPorts[0].mKind != 0) {
                    sFirstWasThere = 1;
                } else {
                    sFirstWasThere = 0;
                }
            } else {
                sWatchOther = 0;
            }
            break;
        }
    }

    for (i = 0; i < kPads; i++) {
        status = &sStatus[i];
        port = &sPorts[i];
        port->mKind = 0;
        if (status->err != 0) {
            if (status->err == -1) {
                port->mKind = 0;
                BootPadsReset(masks[i]);
            }
            continue;
        }
        free = -1;
        pad = PadOfPort(i);
        port->mKind = 5;
        buttons = status->button;
        port->mSticksBefore[0] = port->mSticks[0];
        port->mSticksBefore[1] = port->mSticks[1];
        port->mSticksBefore[2] = port->mSticks[2];
        port->mSticksBefore[3] = port->mSticks[3];
        if (status->stickX > 0) {
            buttons |= kRawStickRight;
        } else if (status->stickX < 0) {
            buttons |= kRawStickLeft;
        }
        if (status->stickY > 0) {
            buttons |= kRawStickUp;
        } else if (status->stickY < 0) {
            buttons |= kRawStickDown;
        }
        if (status->substickX > 0) {
            buttons |= kRawCRight;
        } else if (status->substickX < 0) {
            buttons |= kRawCLeft;
        }
        if (status->substickY > 0) {
            buttons |= kRawCUp;
        } else if (status->substickY < 0) {
            buttons |= kRawCDown;
        }
        if (status->triggerL != 0) {
            buttons |= kRawTriggerL;
            if (status->triggerL == kTriggerMost) {
                buttons |= kRawTriggerLFull;
            }
        }
        if (status->triggerR != 0) {
            buttons |= kRawTriggerR;
            if (status->triggerR == kTriggerMost) {
                buttons |= kRawTriggerRFull;
            }
        }
        if (buttons & (kRawLeft | kRawRight)) {
            buttons |= kRawCrossX;
        }
        if (buttons & (kRawDown | kRawUp)) {
            buttons |= kRawCrossY;
        }
        port->mPressed = buttons & ~port->mButtons;
        port->mButtons = buttons;
        port->mSticks[0] = status->stickX * 255 / kMainStickMost;
        port->mSticks[1] = status->stickY * 255 / kMainStickMost;
        port->mSticks[2] = status->substickX * 255 / kMainStickMost;
        port->mSticks[3] = status->substickY * 255 / kMainStickMost;
        port->mTriggers[0] = status->triggerL * 255 / kTriggerMost;
        port->mTriggers[1] = status->triggerR * 255 / kTriggerMost;

        memset(port->mData.mPressures, 0, sizeof(port->mData.mPressures));
        port->mData.mOk = 0;
        port->mData.mKind = 0x79;
        if (port->mSticks[0] > 0) {
            port->mData.mPressures[0] = port->mSticks[0];
        } else if (port->mSticks[0] < 0) {
            port->mData.mPressures[1] = -port->mSticks[0];
        }
        if (port->mSticks[1] > 0) {
            port->mData.mPressures[2] = port->mSticks[1];
        } else if (port->mSticks[1] < 0) {
            port->mData.mPressures[3] = -port->mSticks[1];
        }
        if (port->mButtons & kRawRight) {
            port->mData.mPressures[0] = 255;
            free &= ~kPadRight;
        }
        if (port->mButtons & kRawLeft) {
            free &= ~kPadLeft;
            port->mData.mPressures[1] = 255;
        }
        if (port->mButtons & kRawUp) {
            free &= ~kPadUp;
            port->mData.mPressures[2] = 255;
        }
        if (port->mButtons & kRawDown) {
            free &= ~kPadDown;
            port->mData.mPressures[3] = 255;
        }
        if (port->mSticks[2] > 0) {
            port->mData.mPressures[12] = port->mSticks[2];
        } else if (port->mSticks[2] < 0) {
            port->mData.mPressures[13] = -port->mSticks[2];
        }
        if (port->mSticks[3] > 0) {
            port->mData.mPressures[14] = port->mSticks[3];
        } else if (port->mSticks[3] < 0) {
            port->mData.mPressures[15] = -port->mSticks[3];
        }

        if (pad == 0) {
            if (port->mButtons & kRawA) {
                if (sSquareOff == 0) {
                    /* Y while A is held: the weapon goes down without a shot */
                    if (sTriangleOff == 0 && port->mButtons & kRawY) {
                        sSquareFades = 20;
                        sSquareOff = 0;
                    }
                    if (!(port->mButtons & kRawStart)) {
                        free &= ~kPadSquare;
                        port->mData.mPressures[7] = 255;
                    }
                }
            } else {
                sSquareOff = 0;
            }
            if (sSquareFades != 0) {
                free &= ~kPadSquare;
                port->mData.mPressures[7] = sSquareFades;
                sSquareFades -= 10;
                if (sSquareFades < 0) {
                    sSquareFades = 0;
                }
            }
            if (port->mButtons & kRawB) {
                if (port->mButtons & kRawStart) {
                    sCircleOff = 1;
                }
                if (sCircleOff == 0) {
                    free &= ~kPadCircle;
                    port->mData.mPressures[5] = 255;
                }
            } else {
                sCircleOff = 0;
            }
        } else {
            if (port->mButtons & kRawA) {
                free &= ~kPadSquare;
                port->mData.mPressures[7] = 255;
            }
            if (port->mButtons & kRawB) {
                free &= ~kPadCircle;
                port->mData.mPressures[5] = 255;
            }
        }
        if (port->mButtons & kRawX) {
            free &= ~kPadCross;
            port->mData.mPressures[6] = 255;
        }
        if (port->mButtons & kRawY) {
            if (pad == 0) {
                if (!(port->mButtons & kRawA)) {
                    sTriangleOff = 0;
                }
                if (sTriangleOff == 0 || !(port->mButtons & kRawA)) {
                    free &= ~kPadTriangle;
                    port->mData.mPressures[4] = 255;
                }
            } else {
                free &= ~kPadTriangle;
                port->mData.mPressures[4] = 255;
            }
        } else if (pad == 0) {
            sTriangleOff = 0;
        }
        if (port->mButtons & kRawZ) {
            if (port->mButtons & kRawStart) {
                free &= ~kPadL1;
                port->mData.mPressures[8] = 255;
            } else {
                free &= ~kPadR1;
                port->mData.mPressures[9] = 255;
            }
        }
        if (port->mButtons & kRawStart) {
            if (pad != 0) {
                free &= ~kPadSelect;
            } else if (port->mButtons & kRawA) {
                free &= ~kPadSelect;
            } else if (port->mButtons & kRawB) {
                free &= ~kPadStart;
            }
            free &= ~0x100000;
        }
        if (port->mTriggers[0] != 0) {
            port->mData.mPressures[10] = port->mTriggers[0];
            free &= ~kPadL2;
        }
        if (port->mTriggers[1] != 0) {
            port->mData.mPressures[11] = port->mTriggers[1];
            free &= ~kPadR2;
        }
        if (port->mButtons & kRawL) {
            port->mData.mPressures[10] = 255;
            free &= ~(0x200000 | kPadL2);
        }
        if (port->mButtons & kRawR) {
            port->mData.mPressures[11] = 255;
            free &= ~(0x400000 | kPadR2);
        }
        port->mData.mButtons = free;
        port->mData.mRightStick[0] = port->mSticks[2] / 2 + 0x80;
        port->mData.mRightStick[1] = 0x80 - port->mSticks[3] / 2;
        port->mData.mLeftStick[0] = port->mSticks[0] / 2 + 0x80;
        port->mData.mLeftStick[1] = 0x80 - port->mSticks[1] / 2;
    }

    for (i = 0; i < kPads; i++) {
        pad = sPadOfPort[i];
        bit = 1 << pad;
        if (!(done & bit)) {
            if (i != pad) {
                done |= bit;
            }
            memcpy(&sRawPads[pad], &sPorts[i], sizeof(RawPad));
        }
    }
    return 1;
}

void PadsInit(void) {
    s32 i;

    PADInit();
    VIWaitForRetrace();
    PADRecalibrate(0x80000000);
    VIWaitForRetrace();
    memset(sRawPads, 0, sizeof(sRawPads));
    memset(sPorts, 0, sizeof(sPorts));
    memset(sStatus, 0, sizeof(sStatus));
    sExchange = 0;
    sActive = 0;
    for (i = 0; i < kPads; i++) {
        sPadOfPort[i] = i;
        sRawPads[i].mKind = 0;
        sPorts[i].mKind = 0;
        sRawPads[i].mData.mButtons = -1;
        sPorts[i].mData.mButtons = -1;
    }
    MapInit();
}

void PadsUpdate(void) {
    PadState state;
    u8 pressures[16];
    Pad* pad;
    s32 i;
    PadState* at = &state;
    DualShock* data;
    s32 kind;

    PadsRead();
    for (i = 0; i < kPads; i++) {
        data = &sRawPads[i].mData;
        kind = sRawPads[i].mKind;
        if (sRawPads[i].mKind == 0) {
            GvPads[i].mFlags |= kPadMissing;
            gPads[i].mFlags |= kPadMissing;
        } else {
            GvPads[i].mFlags &= ~kPadMissing;
            gPads[i].mFlags &= ~kPadMissing;
        }
        pad = &GvPads[i];
        PadStateRead(at, pad, data, kind);
        PadFill(pad, at);

        pad = &gPads[i];
        if (pad->mFlags & kPadReplaced) {
            PadStateRead(at, pad, &sRecord[0], sRecordKind[0]);
            pad->mFlags &= ~kPadReplaced;
            PadFill(pad, at);
        } else {
            memcpy(pressures, data->mPressures, sizeof(pressures));
            state.mPressures = pressures;
            PadMap(at);
            if (pad->mFlags & (kPadOff | kPadOffByScript | kPadOffInPause)) {
                state.mButtons = 0;
                if (pad->mFlags & kPadPress) {
                    state.mButtons = sPressed[i];
                } else {
                    state.mKind = 4;
                }
            } else {
                if (pad->mFlags & (kPadMasked | kPadMaskedByScript)) {
                    if (pad->mFlags & kPadMasked) {
                        state.mButtons &= gPadMasks[i].mGame;
                    }
                    if (pad->mFlags & kPadMaskedByScript) {
                        state.mButtons &= gPadMasks[i].mScript;
                    }
                }
                if (pad->mFlags & kPadPress) {
                    state.mButtons |= sPressed[i];
                }
            }
            PadFill(pad, at);
        }
        pad->mFlags &= ~kPadPress;
    }
}

void PadsClear(void) {
    Pad* pad = gPads;
    s32 i;

    for (i = 0; i < kPads; i++, pad++) {
        pad->mReleased = 0;
        pad->mPressed = 0;
        pad->mButtons = 0;
        pad->mDirection = -1;
        pad->mFlags = 0;
    }
}

static void MapInit(void) {
    sMovedButtons = 0;
    memcpy(sPlaces, sPlacesAtFirst, sizeof(sPlaces));
}

static void PadMap(PadState* state) {
    PadState before;
    s32 i;

    if (sMovedButtons & state->mButtons) {
        before = *state;
        state->mButtons = before.mButtons & kPadDirections;
        for (i = 0; i < 12; i++) {
            if (before.mButtons & sButtons[i]) {
                state->mButtons |= sButtons[sPlaces[i]];
                state->mPressures[sPlaces[i]] = before.mPressures[i];
            }
        }
    }
}

#define FIT_PRESSURE(BUTTON, PLACE) \
    held = pad->mButtons & (BUTTON); \
    if (held && pad->mPressures[PLACE] == 0) { \
        pad->mPressures[PLACE] = 255; \
    } else if (!held && pad->mPressures[PLACE] != 0) { \
        pad->mPressures[PLACE] = 0; \
    }

/* The buttons were changed: the pressures follow */
static void PadFitPressures(Pad* pad) {
    u32 held;

    FIT_PRESSURE(kPadCircle, 5)
    FIT_PRESSURE(kPadCross, 6)
    FIT_PRESSURE(kPadTriangle, 4)
    FIT_PRESSURE(kPadSquare, 7)
    FIT_PRESSURE(kPadUp, 2)
    FIT_PRESSURE(kPadDown, 3)
    FIT_PRESSURE(kPadLeft, 1)
    FIT_PRESSURE(kPadRight, 0)
    FIT_PRESSURE(kPadL1, 8)
    FIT_PRESSURE(kPadL2, 10)
    FIT_PRESSURE(kPadR1, 9)
    FIT_PRESSURE(kPadR2, 11)
}

/* A pad without pressures */
static void PressuresFromButtons(u8* pressures, u32 buttons) {
    s8* at = sPressureOfBit;
    s32 bit = 0x8000;
    s32 i;

    for (i = 0; i < 16; i++) {
        if (*at >= 0) {
            if (buttons & bit) {
                pressures[*at] = 255;
            } else {
                pressures[*at] = 0;
            }
        }
        bit >>= 1;
        at++;
    }
}

static void PadFill(Pad* pad, PadState* state) {
    u32 before = pad->mButtons;

    pad->mState = state->mKind - 2;
    pad->mButtons = state->mButtons;
    pad->mPressed = state->mButtons & ~before;
    pad->mReleased = before & ~state->mButtons;
    pad->mDirection = state->mDirection;
    pad->mSticks = state->mPushed;
    *(s32*)&pad->mRightX = state->mSticks;
    if (state->mKind >= 5) {
        memcpy(pad->mPressures, state->mPressures, sizeof(pad->mPressures));
    } else {
        PressuresFromButtons(pad->mPressures, state->mButtons);
    }
    if (pad->mFlags & (kPadOff | kPadOffByScript | kPadMasked | kPadMaskedByScript | kPadPress | kPadOffInPause)) {
        PadFitPressures(pad);
    }
}

static void PadStateSet(PadState* state, s32 kind, u32 buttons, s32 direction, s32 sticks, s32 pushed, u8* pressures) {
    state->mKind = kind;
    state->mButtons = buttons;
    state->mDirection = direction;
    state->mSticks = sticks;
    state->mPushed = pushed;
    state->mPressures = pressures;
}

static s32 ButtonsDirection(s32 buttons) {
    buttons &= kPadDirections;
    if (buttons == 0) {
        return -1;
    }
    return PadOrigin + sDirections[buttons >> 12] & 0xFFF;
}

static s32 StickDirection(u8* stick) {
    Vec4 v;

    v.x = stick[0] - 0x80;
    v.z = stick[1] - 0x80;
    if (v.x > -1.0f && v.x < 1.0f && v.z > -1.0f && v.z < 1.0f) {
        return -1;
    }
    return PadOrigin + VecYaw(&v) & 0xFFF;
}

static u32 LeftStickButtons(u8 x, u8 y, u32 buttons) {
    buttons &= ~kPadDirections;
    if (x < 0x7F) {
        buttons |= kPadLeft;
    } else if (x > 0x81) {
        buttons |= kPadRight;
    }
    if (y < 0x7F) {
        buttons |= kPadUp;
    } else if (y > 0x81) {
        buttons |= kPadDown;
    }
    return buttons;
}

static u32 RightStickButtons(u8 x, u8 y, u32 buttons) {
    buttons &= ~(kPadRightStickUp | kPadRightStickRight | kPadRightStickDown | kPadRightStickLeft);
    if (x < 0x7F) {
        buttons |= kPadRightStickLeft;
    } else if (x > 0x81) {
        buttons |= kPadRightStickRight;
    }
    if (y < 0x7F) {
        buttons |= kPadRightStickUp;
    } else if (y > 0x81) {
        buttons |= kPadRightStickDown;
    }
    return buttons;
}

static void PadStateRead(PadState* state, Pad* pad, DualShock* data, s32 kind) {
    s32 k = kind;
    DualShock* d = data;
    u32 buttons;
    s32 pushed;
    s32 sticks;
    s32 direction;

    if (k > 1) {
        buttons = d->mButtons ^ -1LL;        /* 64 bits; a guess: long was so on the PlayStation 2 */
    } else {
        buttons = 0;
    }
    pushed = 0;
    if (k >= 3) {
        sticks = *(s32*)d->mRightStick;
        buttons = RightStickButtons(d->mRightStick[0], d->mRightStick[1], buttons);
        if (buttons & (kPadRightStickUp | kPadRightStickRight | kPadRightStickDown | kPadRightStickLeft)) {
            pushed |= 2;
        }
    } else {
        sticks = 0x80808080;
    }
    if (!(buttons & kPadDirections) && k >= 3) {
        buttons = pad->mFlags & kPadStickApart ? buttons : LeftStickButtons(d->mLeftStick[0], d->mLeftStick[1], buttons);
        direction = StickDirection(d->mLeftStick);
        if (direction != -1) {
            pushed |= 4;
        } else {
            pushed &= ~4;
        }
    } else {
        pushed &= ~4;
        direction = ButtonsDirection(buttons);
    }
    PadStateSet(state, k, buttons, direction, sticks, pushed, d->mPressures);
}

void PadSetOrigin(s32 angle) {
    PadOrigin = angle;
}

s32 PadGetOrigin(void) {
    return PadOrigin;
}

void PadVibrate(s32 pad, s32 strength) {
    s32 port;
    s32 on;

    if (pad != 0 && pad != 1 && pad != 2 && pad != 3) {
        return;
    }
    if (strength < 0 || strength >= 8) {
        return;
    }
    if (strength != 0 && strength != 7) {
        sVibrationTimes[pad] = (sVibrationTimes[pad] + 1) % sVibrationLengths[strength];
    }
    on = 1 << sVibrationTimes[pad] & sVibrations[strength];
    for (port = kPads - 1; port >= 0; port--) {
        if (pad == sPadOfPort[port]) {
            break;
        }
    }
    if (port < kPads) {
        if (on > 0) {
            PADControlMotor(port, 1);
        } else {
            PADControlMotor(port, 0);
        }
    }
}

void PadsStopMotors(void) {
    s32 i;

    for (i = 0; i < kPads; i++) {
        PADControlMotor(i, 2);
    }
}

void PadSetFlags(s32 pad, s32 flags) {
    gPads[pad].mFlags |= flags;
}

void PadClearFlags(s32 pad, s32 flags) {
    gPads[pad].mFlags &= ~flags;
}

void PadOffInPause(s32 pad) {
    PadSetFlags(pad, kPadOffInPause);
}

void PadOnAfterPause(s32 pad) {
    PadClearFlags(pad, kPadOffInPause);
}

void PadOff(s32 pad) {
    PadSetFlags(pad, kPadOff);
}

void PadOn(s32 pad) {
    PadClearFlags(pad, kPadOff);
}

void PadOffByScript(s32 pad) {
    PadSetFlags(pad, kPadOffByScript);
}

void PadMaskOut(s32 pad, u32 buttons) {
    gPadMasks[pad].mGame = ~buttons;
    gPads[pad].mFlags |= kPadMasked;
}

void PadMaskOutByScript(s32 pad, u32 buttons) {
    gPadMasks[pad].mScript = ~buttons;
    gPads[pad].mFlags |= kPadMaskedByScript;
}

void PadPress(s32 pad, u32 buttons) {
    gPads[pad].mFlags |= kPadPress;
    sPressed[pad] = buttons;
}

void PadOnByScript(s32 pad, s32 what) {
    if (what == 0) {
        what = 3;
    }
    if (what & 1) {
        gPads[pad].mFlags &= ~kPadOffByScript;
    }
    if (what & 2) {
        gPads[pad].mFlags &= ~kPadMaskedByScript;
        gPadMasks[pad].mScript = -1;
    }
}

/* These two count the masks as if there was one for each pad */
void PadMaskOutMore(s32 pad, u32 buttons) {
    ((u32*)gPadMasks)[pad] &= ~buttons;
}

void PadMaskIn(s32 pad, u32 buttons) {
    ((u32*)gPadMasks)[pad] |= buttons;
}
