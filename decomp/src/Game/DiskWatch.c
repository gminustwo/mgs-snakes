#define DVD_BOOL u8                 /* as the module's files have it */
#include "Engine/BootPad.h"
#include "Engine/Display.h"
#include "Game/Boot.h"
#include "Game/Font.h"
#include "Runtime/String.h"
#include "Sdk/DVD.h"
#include "Sdk/GX.h"
#include "Sdk/OS.h"
#include "Sdk/PAD.h"
#include "Sdk/VI.h"

/* A thread beside the game: it shows what is wrong with the disk while the game stands still, and starts the console anew when its button
   or three of a controller's are pressed. */

enum { kDriveNoDisk = 4, kDriveOpen = 5, kDriveWrongDisk = 6, kDriveRetry = 11 };           /* DVDGetDriveStatus */
enum { kResetButtons = 0x1600, kResetTime = 60 };                                           /* start, B, X; pictures */
enum { kPictureOpen = 0, kPictureRetry = 6, kPictureDisk1 = 12, kPictureDisk2 = 18, kPictureClear = 24 };   /* six languages each */

typedef struct Watch {
    u32 mExpected;                  /* 0x00  a bit for each of the drive's states that is no fault now */
    s32 mIsShown;                   /* 0x04  the game stands still */
    s32 mResets;                    /* 0x08 */
    void (*mBeforeDraw)(void);      /* 0x0C */
    void (*mOnStop)(s32 goesOn);    /* 0x10 */
    s32 mButtonDown;                /* 0x14  the console's button */
    s32 mPadResets;                 /* 0x18 */
    s32 mPadTime[4];                /* 0x1C */
    s32 mPadReady;                  /* 0x2C  the buttons were up once */
} Watch;
CHECK_SIZEOF(Watch, 0x30);

/* A picture of two bytes a pixel, written straight to the frame buffer. */
typedef struct WatchPicture {
    s16 mWidth, mHeight;            /* 0x0 */
    u32 mSize;                      /* 0x4  packed */
    void* mData;                    /* 0x8 */
} WatchPicture;
CHECK_SIZEOF(WatchPicture, 0xC);

static s32 sUnused = -1;            /* cleared in every round of the game, never read */
static WatchPicture sPictures[30] = {
    {224, 56, 702}, {232, 56, 797}, {192, 56, 594}, {216, 56, 680}, {344, 36, 617}, {432, 40, 965},
    {424, 32, 877}, {448, 40, 993}, {368, 56, 1103}, {448, 40, 935}, {440, 34, 950}, {368, 40, 922},
    {408, 16, 519}, {408, 16, 510}, {400, 16, 510}, {408, 16, 470}, {352, 16, 429}, {288, 32, 725},
    {408, 16, 519}, {408, 16, 519}, {400, 16, 513}, {408, 16, 477}, {352, 16, 439}, {288, 32, 748},
    {112, 16, 141}, {160, 16, 199}, {168, 16, 192}, {168, 16, 185}, {96, 16, 113}, {232, 16, 395},
};
static s32 sDisk;
static s32 sIsStarted;
static Watch sWatch;
static s32 sIsWriting;
static OSThread* sGameThread;
static u8 sStack[0x1000];
static OSThread sThread;

void fn_80006A08(s32 on) {
    sIsWriting = on;
}

void (*fn_80006A14(void (*function)(void)))(void) {
    void (*before)(void) = sWatch.mBeforeDraw;

    sWatch.mBeforeDraw = function;
    return before;
}

void (*fn_80006A2C(void (*function)(s32 goesOn)))(s32 goesOn) {
    void (*before)(s32) = sWatch.mOnStop;

    sWatch.mOnStop = function;
    return before;
}

static OSThreadQueue* AllThreads(void) {
    return (OSThreadQueue*)0x800000DC;
}

void fn_80006A50(s32 status) {
    sWatch.mExpected |= 1 << status;
}

void fn_80006A70(s32 status) {
    sWatch.mExpected &= ~(1 << status);
}

/* All threads but the most urgent ones, which are this one and the system's. */
static void StopThreads(s32 stop) {
    OSThreadQueue* all;
    OSThread* thread;
    s32 enabled;

    all = AllThreads();
    enabled = OSDisableInterrupts();
    thread = all->mHead;
    while (thread != NULL) {
        if (thread->mPriority != 0) {
            if (stop) {
                OSSuspendThread(thread);
            } else {
                OSResumeThread(thread);
            }
        }
        thread = thread->mInAll.mNext;
    }
    OSRestoreInterrupts(enabled);
}

void fn_80006B08(void) {
    sDisk = DVDGetCurrentDiskID()->mDisk;
}

static s32 PictureLanguage(void) {
    switch (GameLanguage) {
    default:
        return 0;
    case 2:
        return 2;
    case 3:
        return 1;
    case 4:
        return 3;
    case 5:
        return 4;
    case 7:
        return 5;
    }
}

static void StopMotors(void);

/* Darkens the picture in 50 steps, then starts the console anew. */
static void Restart(void) {
    s32 left = 50;
    u8 overHigh, underLow, readIdle, commandIdle, breakpoint;
    u8* pixels;
    s32 size, i, bright;

    StopThreads(1);
    fn_8004DBBC(1);
    if (sWatch.mIsShown || !DVDCheckDisk()) OSResetSystem(kResetHot, 0, 0);
    if (sWatch.mOnStop) sWatch.mOnStop(0);
    StopMotors();
    do {
        GXGetGPStatus(&overHigh, &underLow, &readIdle, &commandIdle, &breakpoint);
    } while (!readIdle && !breakpoint);
    do {
        pixels = fn_8004CA18();
        size = fn_8004D070();
        size = size * fn_8004D084() * 2;
        if (sWatch.mBeforeDraw) sWatch.mBeforeDraw();
        for (i = 0; i < size; i += 2) {
            bright = pixels[i] - 6;
            pixels[i] = bright < 0 ? 0 : bright;
            pixels[i + 1] = 0x80;
        }
        DCStoreRange(pixels, size);
        VIWaitForRetrace();
    } while (left--);
    VISetBlack(1);
    VIFlush();
    VIWaitForRetrace();
    OSResetSystem(kResetRestart, 0, 0);
}

/* 1: the console's button was pressed and let go */
static s32 ButtonResets(Watch* self) {
    u8 down = OSGetResetButtonState();

    if (down) self->mButtonDown = 1;
    return self->mButtonDown & (down == 0);
}

static s32 PadsReset(Watch* self) {
    PADStatus pads[4];
    s32 i;

    BootPadsRead(pads);
    for (i = 0; i < 4; i++) {
        if (pads[i].err == 0) {
            if ((pads[i].button & kResetButtons) == kResetButtons) {
                if (self->mPadReady) {
                    self->mPadTime[i]++;
                    if (self->mPadTime[i] >= kResetTime) self->mPadResets = 1;
                }
            } else {
                self->mPadReady = 1;
                self->mPadTime[i] = 0;
            }
        }
    }
    return self->mPadResets;
}

static s32 WantsReset(Watch* self) {
    s32 wants = 0;

    if (ButtonResets(self) || PadsReset(self)) wants = 1;
    return wants;
}

static void* WatchThread(void* data) {
    s32 status;
    s32 shows = 0;
    s32 draws = 0;
    void* last = NULL;
    s32 which;
    s32 fault;
    s32 i;
    WatchPicture* picture;
    u8* at;

    sWatch.mResets = 0;
    sWatch.mButtonDown = 0;
    sWatch.mPadResets = 0;
    sWatch.mPadReady = 0;
    memset(sWatch.mPadTime, 0, sizeof(sWatch.mPadTime));
    at = data;
    for (i = 0; i < 30; i++) {
        sPictures[i].mData = at;
        at += sPictures[i].mSize;
    }
    for (;;) {
        status = DVDGetDriveStatus();
        which = kPictureClear;
        fault = !(sWatch.mExpected & 1 << status);
        sWatch.mResets |= WantsReset(&sWatch);
        if (sWatch.mResets && !sIsWriting) Restart();
        if (fault) {
            switch (status) {
            case kDriveOpen:
                which = kPictureOpen;
                shows = 5;
                break;
            case kDriveNoDisk:
            case kDriveWrongDisk:
                which = sDisk == 0 ? kPictureDisk1 : kPictureDisk2;
                shows = 5;
                break;
            case kDriveRetry:
                which = kPictureRetry;
                shows = 5;
                break;
            default:
                if (shows > 0) shows--;
                break;
            }
        }
        if (shows) {
            which += PictureLanguage();
            if (!sWatch.mIsShown) {
                StopThreads(1);
                if (sWatch.mOnStop) sWatch.mOnStop(0);
                StopMotors();
                sWatch.mIsShown = 1;
            }
            if (sWatch.mBeforeDraw) sWatch.mBeforeDraw();
            picture = &sPictures[which];
            if (last != picture->mData) {
                draws = 4;
                last = picture->mData;
            }
            if (draws > 0) {
                draws--;
                fn_8004D6B4(picture->mData, picture->mWidth, picture->mHeight, picture->mSize);
            }
            VIFlush();
        } else if (sWatch.mIsShown) {
            if (DVDCheckDisk() == 1 || sWatch.mExpected) {
                which = PictureLanguage() + kPictureClear;
                StopThreads(0);
                if (sWatch.mOnStop) sWatch.mOnStop(1);
                sWatch.mIsShown = 0;
                picture = &sPictures[which];
                fn_8004D6B4(picture->mData, picture->mWidth, picture->mHeight, picture->mSize);
            }
            last = NULL;
        } else {
            last = NULL;
        }
        VIWaitForRetrace();
    }
}

void BootStartGame(void* pictures) {
    memset(&sWatch, 0, sizeof(sWatch));
    DVDSetAutoFatalMessaging(1);
    if (!sIsStarted) {
        OSCreateThread(&sThread, WatchThread, pictures, sStack + sizeof(sStack), sizeof(sStack), 0, 1);
        OSResumeThread(&sThread);
        sIsStarted = 1;
    }
}

void fn_80007180(void) {
    sUnused = 0;
}

void fn_80007190(void) {
    sGameThread = OSGetCurrentThread();
}

static void StopMotors(void) {
    PADControlMotor(0, 2);
    PADControlMotor(1, 2);
    PADControlMotor(2, 2);
    PADControlMotor(3, 2);
}
