#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"
#include "Game/Control.h"
#include "Game/HudFlags.h"
#include "Game/LifeBar.h"
#include "Game/MenuFont.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"

/* The life bars at the top of the screen, one below the other: Snake's, and those of his opponents. While something else needs the
   place they slide out. In the second view Snake's bar has a copy at another place. */

enum { kSlideFrames = 20 };

/* lbl_805803E0 */
enum { kBarsThere = 0, kBarsGone = 1, kBarsCome = 2, kBarsGo = 3 };

/* LifeBar.mFlags */
enum { kBarHidden = 1, kBarBlinks = 0x10, kBarHasStamina = 0x20 };

s32 lbl_805803E0;
s32 lbl_805803E4;                   /* how many bars are drawn in this frame */
static s32 sBarCount;
static s32 sSlide;                  /* 0 to kSlideFrames: how far they are out */
static DisplayLists sBarLists;
static s32 sStateBefore;
static s32 sBarY;                   /* where the next one goes */
static LifeBar sSecondBar;          /* Snake's in the second view */
static LifeBar* sBars;

static s32 sScale = 1;              /* pixels for one of the original's (a guess) */


/* The vertices are in sixteenths of a pixel; the texture isn't used. */
#define FINE(pixels) ((pixels) << 4)
#define BAR_POINT(x, y)                             \
    GXPosition2s16(x, y);                           \
    GXTexCoord2s16(0, 0)
#define BAR_POINT_COLOR(x, y, r, g, b, a)           \
    GXPosition2s16(x, y);                           \
    GXColor4u8(r, g, b, a);                         \
    GXTexCoord2s16(0, 0)

static void BarDrawFunc(void* data) {
    LifeBar* bar = data;

    if (sBarLists.mSides[0] != NULL) {
        fn_7F2EA6F0(&sBarLists, (s32)bar);
    }
}

static void BarNewDraw(LifeBar* bar) {
    DrawCall* draw = GV_AllocMemory(sizeof(DrawCall));

    if (draw != NULL) {
        MemClear(draw, sizeof(DrawCall));
        draw->mFlags = kDrawCallLast;
        draw->mStages = 4;
        draw->mOrder = 0xF0;
        DrawCallShow(draw);
        bar->mDraw = draw;
        DrawCallSet(draw, BarDrawFunc, bar);
    }
}

/* The frame, the dark ground, what was just lost, the life, and a shadow for the name; below it the same for the stamina. */
static void BarDraw(LifeBar* bar) {
    s32 shown;
    s32 hasStamina = (bar->mFlags & kBarHasStamina) != 0;
    s32 range, width, life, before, lifeWidth;
    s32 y = sBarY;
    s16 top1, top;
    GXColor colors[4];
    s32 extra;
    DisplayLists* lists;

    if (bar->mDraw == NULL) {
        BarNewDraw(bar);
    }
    if (bar->mDraw == NULL) {
        return;
    }
    fn_7F0B9990(1, bar->mX + 2, y + bar->mHeight / 2 - sScale * 11 / 2 + 9 + (hasStamina ? 7 : 0), 0);
    MenuTextColorCommon(1, 196, 196, 196, 128);
    MenuTextPrintSmall("%s\n", bar->mName);

    width = bar->mWidth - 6;
    range = bar->mFullLife - bar->mLeastLife;
    life = bar->mLife;
    before = bar->mBefore;
    if (life > bar->mFullLife) {
        life = bar->mFullLife;
    } else if (life < bar->mLeastLife) {
        life = bar->mLeastLife;
    }
    if (before > life) {
        bar->mLeft = bar->mWait;
        bar->mShown = before;
    }
    if (bar->mShown < life) {
        bar->mLeft = 0;
        bar->mShown = life;
    }
    shown = bar->mShown;
    bar->mBefore = life;
    lifeWidth = life * width / range;

    lists = fn_7F2EA4A0(&sBarLists);
    fn_7F2EA58C(&sBarLists, (s32)bar);
    extra = hasStamina ? 4 : 0;
    fn_7F2EA8C0();
    fn_7F2EA944();
    GXSetTevColor(1, (GXColor){0, 0, 0, 255});
    {
        s32 x, height;
        s16 x0, y0, x1, y1;

        x = bar->mX;
        height = bar->mHeight;
        x0 = FINE(x);
        y0 = FINE(y);
        y1 = FINE(y + height + extra);
        GXBegin(kGXQuads, 4, 4);
        BAR_POINT(x0, y0);
        x1 = FINE(x + 4);
        BAR_POINT(x1, y0);
        BAR_POINT(x1, y1);
        BAR_POINT(x0, y1);
        GXEnd();
    }

    {
        s32 x, right;
        s16 outer, x0, y1, left;
        s32 bottom;
        s16 x2;

        x = bar->mX;
        right = x + bar->mWidth;
        bottom = y + bar->mHeight;
        left = FINE(x);
        top1 = FINE(y + 1);
        x0 = FINE(right);
        outer = FINE(right + 1);
        y1 = FINE(bottom + extra);
        GXBegin(kGXQuads, 4, 12);
        top = FINE(y);
        BAR_POINT(x0, top);
        BAR_POINT(outer, top);
        BAR_POINT(outer, y1);
        BAR_POINT(x0, y1);
        BAR_POINT(left, top);
        x2 = FINE(right + 1);
        BAR_POINT(x2, top);
        BAR_POINT(x2, top1);
        BAR_POINT(left, top1);
        y1 = FINE(bottom - 1);
        x0 = FINE(x);
        BAR_POINT(x0, y1);
        BAR_POINT(x2, y1);
        y1 = FINE(bottom);
        BAR_POINT(x2, y1);
        BAR_POINT(x0, y1);
        GXEnd();
    }

    {
        s16 x1, x0, y1;

        x0 = FINE(bar->mX);
        y1 = FINE(y + bar->mHeight - 1 + (hasStamina ? 6 : 0));
        x1 = FINE(bar->mX + bar->mWidth + 1);
        GXSetTevColor(1, (GXColor){0, 0, 0, 128});
        GXBegin(kGXQuads, 4, 4);
        BAR_POINT(x0, top);
        BAR_POINT(x1, top);
        BAR_POINT(x1, y1);
        BAR_POINT(x0, y1);
        GXEnd();
    }

    {
        s16 x1, x0, y0;
        s32 x;
        s16 y1;

        x = bar->mX + 4;
        x0 = FINE(lifeWidth + x);
        y1 = FINE(y - 1 + bar->mHeight);
        GXSetTevColor(1, (GXColor){bar->mRed[3], bar->mGreen[3], bar->mBlue[3], 255});
        GXBegin(kGXQuads, 4, 4);
        y0 = FINE(y + 1);
        BAR_POINT(x0, y0);
        x1 = FINE(shown * width / range + x);
        BAR_POINT(x1, y0);
        BAR_POINT(x1, y1);
        BAR_POINT(x0, y1);
        GXEnd();
    }

    fn_7F2EA87C();
    fn_7F2EA990();
    {
        s16 y0, x0, x1, y1;

        x0 = FINE(bar->mX + 4);
        y0 = FINE(y + 1);
        x1 = FINE(lifeWidth + (bar->mX + 4));
        y1 = FINE(y - 1 + bar->mHeight);
        if (bar->mFlags & kBarBlinks) {
            colors[0] = (GXColor){232, 132, 32, 192};
            colors[1] = (GXColor){232, 132, 32, 192};
            colors[2] = (GXColor){232, 132, 32, 192};
            colors[3] = (GXColor){232, 132, 32, 192};
        } else {
            s32 r = bar->mRed[1] + life * (bar->mRed[2] - bar->mRed[1]) / range;
            s32 g = bar->mGreen[1] + life * (bar->mGreen[2] - bar->mGreen[1]) / range;
            s32 b = bar->mBlue[1] + life * (bar->mBlue[2] - bar->mBlue[1]) / range;

            colors[0] = (GXColor){bar->mRed[1], bar->mGreen[1], bar->mBlue[1], 255};
            colors[1] = (GXColor){r, g, b, 192};
            colors[2] = (GXColor){r, g, b, 192};
            colors[3] = (GXColor){bar->mRed[1], bar->mGreen[1], bar->mBlue[1], 255};
        }
        GXBegin(kGXQuads, 4, 4);
        BAR_POINT_COLOR(x0, y0, colors[0].r, colors[0].g, colors[0].b, colors[0].a);
        BAR_POINT_COLOR(x1, y0, colors[1].r, colors[1].g, colors[1].b, colors[1].a);
        BAR_POINT_COLOR(x1, y1, colors[2].r, colors[2].g, colors[2].b, colors[2].a);
        BAR_POINT_COLOR(x0, y1, colors[3].r, colors[3].g, colors[3].b, colors[3].a);
        GXEnd();
    }

    extra = hasStamina ? 7 : 0;
    {
        s16 y0, x1, y1, x0;

        x0 = FINE(bar->mX);
        x1 = FINE(bar->mX + bar->mNameWidth);
        GXBegin(kGXQuads, 4, 4);
        y0 = FINE(y + (extra + 4));
        BAR_POINT_COLOR(x0, y0, 0, 0, 0, 192);
        BAR_POINT_COLOR(x1, y0, 0, 0, 0, 192);
        y1 = FINE(y + (extra + 15));
        BAR_POINT_COLOR(x1, y1, 0, 0, 0, 192);
        BAR_POINT_COLOR(x0, y1, 0, 0, 0, 192);
        GXEnd();
    }
    before = bar->mLeft;
    if (bar->mLeft != 0) {
        bar->mLeft--;
    }
    if (before == 0) {
        bar->mShown = life;
    } else {
        bar->mShown -= (shown - life) / before;
    }
    if (!hasStamina) {
        fn_7F2EA688(&sBarLists, lists);
    } else {
        s32 staminaShown, g, staminaRange, stamina, staminaWidth, b, r;

        {
            s16 x0, y0, x1;

            x0 = FINE(bar->mX);
            y0 = FINE(y + bar->mHeight + 4);
            x1 = FINE(bar->mX + bar->mWidth + 1);
            GXBegin(kGXLines, 4, 2);
            BAR_POINT_COLOR(x0, y0, 0, 0, 0, 255);
            BAR_POINT_COLOR(x1, y0, 0, 0, 0, 255);
            GXEnd();
        }

        staminaRange = bar->mFullStamina - bar->mLeastStamina;
        stamina = bar->mStamina;
        before = bar->mStaminaBefore;
        if (stamina > bar->mFullStamina) {
            stamina = bar->mFullStamina;
        } else if (stamina < bar->mLeastStamina) {
            stamina = bar->mLeastStamina;
        }
        if (before > stamina) {
            bar->mStaminaLeft = bar->mStaminaWait;
            bar->mStaminaShown = before;
        }
        if (bar->mStaminaShown < stamina) {
            bar->mStaminaLeft = 0;
            bar->mStaminaShown = stamina;
        }
        staminaShown = bar->mStaminaShown;
        bar->mStaminaBefore = stamina;
        staminaWidth = stamina * width / staminaRange;
        {
            s32 x, bottom;
            s16 x0, y0, x1, y1;

            x = bar->mX + 4;
            bottom = y + bar->mHeight;
            x0 = FINE(x);
            y0 = FINE(bottom + 1);
            r = bar->mStaminaColors[0][0] + stamina * (bar->mStaminaColors[1][0] - bar->mStaminaColors[0][0]) / staminaRange;
            g = bar->mStaminaColors[0][1] + stamina * (bar->mStaminaColors[1][1] - bar->mStaminaColors[0][1]) / staminaRange;
            b = bar->mStaminaColors[0][2] + stamina * (bar->mStaminaColors[1][2] - bar->mStaminaColors[0][2]) / staminaRange;
            GXBegin(kGXQuads, 4, 4);
            BAR_POINT_COLOR(x0, y0, bar->mStaminaColors[0][0], bar->mStaminaColors[0][1], bar->mStaminaColors[0][2], 255);
            x1 = FINE(staminaWidth + x);
            BAR_POINT_COLOR(x1, y0, r, g, b, 255);
            y1 = FINE(bottom + 4);
            BAR_POINT_COLOR(x1, y1, r, g, b, 255);
            BAR_POINT_COLOR(x0, y1, bar->mStaminaColors[0][0], bar->mStaminaColors[0][1], bar->mStaminaColors[0][2], 255);
            GXEnd();
        }
        {
            s32 x, bottom;
            s16 x0, y0, x1, y1;

            x = bar->mX + 4;
            bottom = y + bar->mHeight;
            x0 = FINE(staminaWidth + x);
            y0 = FINE(bottom);
            GXBegin(kGXQuads, 4, 4);
            BAR_POINT_COLOR(x0, y0, bar->mStaminaColors[2][0], bar->mStaminaColors[2][1], bar->mStaminaColors[2][2], 255);
            x1 = FINE(staminaShown * width / staminaRange + x);
            BAR_POINT_COLOR(x1, y0, bar->mStaminaColors[3][0], bar->mStaminaColors[3][1], bar->mStaminaColors[3][2], 255);
            y1 = FINE(bottom + 4);
            BAR_POINT_COLOR(x1, y1, bar->mStaminaColors[3][0], bar->mStaminaColors[3][1], bar->mStaminaColors[3][2], 255);
            BAR_POINT_COLOR(x0, y1, bar->mStaminaColors[2][0], bar->mStaminaColors[2][1], bar->mStaminaColors[2][2], 255);
            GXEnd();
        }
        before = bar->mStaminaLeft;
        if (bar->mStaminaLeft != 0) {
            bar->mStaminaLeft--;
        }
        if (before == 0) {
            bar->mStaminaShown = stamina;
        } else {
            bar->mStaminaShown -= (staminaShown - stamina) / before;
        }
        fn_7F2EA688(&sBarLists, lists);
    }
}

/* The second view's bar shows what Snake's does. */
static void BarDrawSecond(LifeBar* bar, LifeBar* second) {
    second->mWidth = bar->mWidth;
    second->mHeight = bar->mHeight;
    second->mLife = bar->mLife;
    if (gPause != 0) {
        second->mLife += lbl_8058093C;
    }
    second->mBefore = bar->mBefore;
    second->mShown = bar->mShown;
    second->mFullLife = bar->mFullLife;
    second->mLeastLife = bar->mLeastLife;
    second->mWait = bar->mWait;
    if (SnakeStatus(0x1000000, 0) != 0) {
        second->mFlags |= kBarBlinks;
    } else {
        second->mFlags &= ~kBarBlinks;
    }
    if ((second->mFlags & kBarHidden) || HudFlagsGet(8) != 0) {
        if (second->mDraw != NULL) {
            second->mDraw->mFlags |= 0x100;
        }
    } else {
        s32 y = sBarY;

        if (gState->mFlags & 0x80) {
            if (HudFlagsGet(0x200) != 0) {
                second->mX = 0x80;
            } else {
                second->mX = 0x40;
            }
            sBarY = sScale * 40;
        } else {
            if (HudFlagsGet(0x200) != 0) {
                second->mX = 0x8C;
            } else {
                second->mX = 0x34;
            }
            sBarY = sScale * 12;
        }
        if (second->mDraw != NULL) {
            second->mDraw->mFlags &= ~0x100;
        }
        BarDraw(second);
        sBarY = y;
    }
}

static void LifeBarsUpdate(void* self) {
    LifeBar* bar = sBars;

    if (sBarLists.mSides[0] == NULL) {
        return;
    }
    fn_7F2EA428(&sBarLists);
    HudFlagsClear(0x1000);
    sBarY = sScale * 16;
    if (lbl_805803E0 == kBarsCome) {
        if (sStateBefore == kBarsGone) {
            sSlide = kSlideFrames;
        }
        if (sSlide > 0) {
            sSlide--;
        } else {
            lbl_805803E0 = kBarsThere;
        }
        sBarY -= sScale * (sSlide * 4);
    } else if (lbl_805803E0 == kBarsGo) {
        s32 goesOn;

        if (sStateBefore == kBarsThere) {
            sSlide = 0;
        }
        goesOn = sSlide < kSlideFrames;
        if (goesOn) {
            sSlide++;
        }
        if (!goesOn) {
            lbl_805803E0 = kBarsGone;
        }
        sBarY -= sScale * (sSlide * 4);
    }
    sStateBefore = lbl_805803E0;
    lbl_805803E4 = 0;
    while (1) {
        s32 flags;
        s32 isHidden;

        if (bar == NULL) {
            break;
        }
        flags = bar->mFlags;
        if (bar->mOrder == 0) {
            BarDrawSecond(bar, &sSecondBar);
        }
        isHidden = flags & kBarHidden;
        if (isHidden == 0) {
            lbl_805803E4++;
        }
        if (isHidden != 0 || lbl_805803E0 == kBarsGone || HudFlagsGet(8) != 0 || (gPause & 2)) {
            if (bar->mDraw != NULL) {
                bar->mDraw->mFlags |= 0x100;
            }
            bar->mBefore = bar->mShown = bar->mLife;
            bar->mStaminaBefore = bar->mStaminaShown = bar->mStamina;
            bar->mLeft = 0;
            bar->mStaminaLeft = 0;
        } else {
            HudFlagsSet(0x1000);
            if (bar->mDraw != NULL) {
                bar->mDraw->mFlags &= ~0x100;
            }
            BarDraw(bar);
            sBarY += bar->mHeight + sScale * 4;
            if (bar->mFlags & kBarHasStamina) {
                sBarY += 8;
            }
        }
        bar = bar->mNext;
    }
}

static void LifeBarsEnd(void* self) {
    fn_7F2EA3DC(&sBarLists);
    if (sSecondBar.mDraw != NULL) {
        DrawCallHide(sSecondBar.mDraw);
        DrawCallFree(sSecondBar.mDraw);
        sSecondBar.mDraw = NULL;
    }
}

static s32 LifeBarsInit(void* self) {
    fn_7F2EA328(&sBarLists, 128);
    sStateBefore = kBarsThere;
    lbl_805803E0 = kBarsThere;
    sBarCount = 0;
    lbl_805803E4 = 0;
    sBars = NULL;
    return 0;
}

void* fn_7F27E020(void) {
    Actor* self = ActorNew(10, 0x2000, sizeof(ActorListEnd), 0xF8);

    ActorSetGroups(self, 7);
    if (self != NULL) {
        ActorSetFuncs(self, LifeBarsUpdate, LifeBarsEnd);
        if (LifeBarsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    sScale = 2;
    sSecondBar.mDraw = NULL;
    return self;
}

void fn_7F27E0C8(LifeBar* bar) {
    LifeBar* at;
    LifeBar* before;
    s32 i;

    if (sBarCount == 0) {
        sBars = bar;
        bar->mNext = NULL;
    } else {
        at = sBars;
        before = NULL;
        for (i = 0; i < sBarCount; i++) {
            if (at->mOrder > bar->mOrder) {
                if (before == NULL) {
                    sBars = bar;
                    bar->mNext = at;
                } else {
                    before->mNext = bar;
                    bar->mNext = at;
                }
                break;
            }
            if (at->mNext == NULL) {
                at->mNext = bar;
                bar->mNext = NULL;
                break;
            }
            before = at;
            at = at->mNext;
        }
    }
    bar->mDraw = NULL;
    BarNewDraw(bar);
    if (bar->mOrder == 0) {
        BarNewDraw(&sSecondBar);
    }
    sBarCount++;
}

void fn_7F27E1C0(LifeBar* bar) {
    LifeBar* at;
    s32 isFound = 0;
    s32 i;

    at = sBars;
    if (at == bar) {
        sBars = at->mNext;
        isFound = 1;
    } else {
        for (i = 0; i < sBarCount; i++) {
            if (at->mNext == bar) {
                at->mNext = bar->mNext;
                isFound = 1;
                break;
            }
            at = at->mNext;
        }
    }
    if (isFound) {
        if (bar->mDraw != NULL) {
            DrawCallHide(bar->mDraw);
            DrawCallFree(bar->mDraw);
            bar->mDraw = NULL;
        }
        sBarCount--;
    }
}

/* How wide a line is in the small letters, and a bit more. */
static s32 TextWidth(const char* text) {
    s32 width = 0;
    s32 count = strlen(text);
    s32 i;

    for (i = 0; i < count; i++) {
        u8 letter = text[i];

        if (letter == 0 || letter == '\n') {
            break;
        }
        if (letter >= ' ' && letter < 0x80) {
            letter -= ' ';
            width += gMenuWidths1[letter];
        }
    }
    return width + 4;
}

void fn_7F27E314(LifeBar* bar, const char* name, s32 x, s32 width, s32 r7, s32 life, s32 fullLife, s32 leastLife, s32 wait, s32 order) {
    strcpy(bar->mName, name);
    bar->mX = x;
    bar->mWidth = width;
    bar->mHeight = sScale * 4;
    bar->mLife = life;
    bar->mBefore = life;
    bar->mShown = life;
    bar->mFullLife = fullLife;
    bar->mLeastLife = leastLife;
    bar->mWait = wait;
    bar->mOrder = order;
    bar->mDraw = NULL;
    bar->mNext = NULL;
    bar->mFlags = kBarHidden;
    bar->mNameWidth = TextWidth(name);
    if (order == 0) {
        sSecondBar = *bar;
        sSecondBar.mOrder = -1;
        sSecondBar.mFlags = kBarHidden;
    }
}

void fn_7F27E404(LifeBar* bar, u8 r0, u8 g0, u8 b0, u8 r1, u8 g1, u8 b1, u8 r2, u8 g2, u8 b2, u8 r3, u8 g3, u8 b3) {
    bar->mRed[0] = r0;
    bar->mGreen[0] = g0;
    bar->mBlue[0] = b0;
    bar->mRed[1] = r1;
    bar->mGreen[1] = g1;
    bar->mBlue[1] = b1;
    bar->mRed[2] = r2;
    bar->mGreen[2] = g2;
    bar->mBlue[2] = b2;
    bar->mRed[3] = r3;
    bar->mGreen[3] = g3;
    bar->mBlue[3] = b3;
    if (bar->mOrder == 0) {
        memcpy(sSecondBar.mRed, bar->mRed, 4);
        memcpy(sSecondBar.mGreen, bar->mGreen, 4);
        memcpy(sSecondBar.mBlue, bar->mBlue, 4);
    }
}

void fn_7F27E4C4(LifeBar* bar, s32 color) {
    u8 r1, g1, b1, r2, g2, b2;

    switch (color) {
    case 0:
        r1 = 0;
        g1 = 120;
        b1 = 150;
        r2 = 128;
        g2 = 200;
        b2 = 130;
        break;
    case 1:
        r1 = 70;
        g1 = 164;
        b1 = 140;
        r2 = 70;
        g2 = 164;
        b2 = 140;
        break;
    case 2:
        r1 = 128;
        g1 = 200;
        b1 = 130;
        r2 = 0;
        g2 = 120;
        b2 = 150;
        break;
    case 3:
    default:
        r1 = 31;
        g1 = 63;
        b1 = 192;
        r2 = 31;
        g2 = 127;
        b2 = 255;
        break;
    }
    fn_7F27E404(bar, 0, 0, 0, r1, g1, b1, r2, g2, b2, 255, 0, 0);
}

static void BarSetStaminaColors(LifeBar* bar, u8 r0, u8 g0, u8 b0, u8 r1, u8 g1, u8 b1, u8 r2, u8 g2, u8 b2) {
    bar->mStaminaColors[0][0] = r0;
    bar->mStaminaColors[0][1] = g0;
    bar->mStaminaColors[0][2] = b0;
    bar->mStaminaColors[1][0] = r1;
    bar->mStaminaColors[1][1] = g1;
    bar->mStaminaColors[1][2] = b1;
    bar->mStaminaColors[2][0] = r2;
    bar->mStaminaColors[2][1] = g2;
    bar->mStaminaColors[2][2] = b2;
    bar->mStaminaColors[3][0] = r2;
    bar->mStaminaColors[3][1] = g2;
    bar->mStaminaColors[3][2] = b2;
}

void fn_7F27E598(LifeBar* bar, s32 stamina, s32 fullStamina, s32 leastStamina, s32 wait) {
    bar->mFlags |= kBarHasStamina;
    bar->mStamina = stamina;
    bar->mFullStamina = fullStamina;
    bar->mLeastStamina = leastStamina;
    bar->mStaminaWait = wait;
    BarSetStaminaColors(bar, 72, 68, 138, 178, 165, 166, 255, 0, 0);
}

void fn_7F27E638(LifeBar* bar) {
    bar->mFlags &= ~kBarHidden;
}

void fn_7F27E648(LifeBar* bar) {
    bar->mFlags |= kBarHidden;
}

void fn_7F27E658(void) {
    sSecondBar.mFlags &= ~kBarHidden;
}

void fn_7F27E670(void) {
    sSecondBar.mFlags |= kBarHidden;
}
