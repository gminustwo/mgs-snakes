#ifndef GAME_TITLESCREEN_H
#define GAME_TITLESCREEN_H

#include "Engine/DisplayLists.h"

/* The title screen (Game/TitleScreen.c): Metal Gear under water, behind the menus. Menus tell it what to do with TitleSend. */

/* The water's surface going up over the screen: a bright line with a glow around it, and two darker ones that follow. Places are in
   sixteenths of a pixel from the top, colors 0xRRGGBBAA. */
typedef struct WaterLineStep {
    s32 mY;                         /* 0x0 */
    s32 mSpeed;                     /* 0x4  when it is there, in sixteenths a frame */
} WaterLineStep;

typedef struct WaterLine {
    s32 mY;                         /* 0x00 */
    s32 mStep;                      /* 0x04  the one it comes from */
    s32 mMiddle;                    /* 0x08  below the line */
    s32 mDeep;                      /* 0x0C  below that */
    f32 mSpeed;                     /* 0x10 */
    f32 mGain;                      /* 0x14  what the speed grows by */
    const WaterLineStep* mSteps;    /* 0x18 */
    s32 mStepCount;                 /* 0x1C */
    s32 mLineColor;                 /* 0x20 */
    s32 mBelowColor;                /* 0x24 */
    s32 mAboveColor;                /* 0x28 */
    s32 mDeepColor;                 /* 0x2C */
    s32 x30_;                       /* 0x30 */
    s32 mMiddleColor;               /* 0x34 */
    s32 mTopColor;                  /* 0x38 */
    DisplayLists* mLists;           /* 0x3C  what it is drawn into */
} WaterLine;
CHECK_SIZEOF(WaterLine, 0x40);

void WaterLineInit(WaterLine* line, const WaterLineStep* steps, s32 count, DisplayLists* lists);    /* 7F31DFD8 */
void WaterLineStart(WaterLine* line);                       /* 7F31E5F4  at the first step */
s32 WaterLineUpdate(WaterLine* line);                       /* 7F31E024  draws it and moves it; 1: all of it is over the top */

/* What a menu wants, kTitle...: a message that the title screen reads in the next frame. */
void TitleSend(s32 command);                                /* 7F31F7DC */
enum {
    kTitleNothing = -1,
    kTitleHide = 0,                 /* at once, with the camera somewhere else */
    kTitleShow = 1,                 /* at once */
    kTitleAgain = 2,                /* as it comes in the first time */
    kTitleFadeOut = 3,
    kTitleFadeIn = 4,
    kTitleGame = 5,                 /* these two dive into the light and call the script's function -s */
    kTitleGameOther = 6,            /* or -n */
    kTitleEnd = 7
};

extern s32 lbl_80581388;            /* 1: the title screen was there; FadedPicture may be cut short then */

#endif
