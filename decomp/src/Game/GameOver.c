#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/Math.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Pad.h"
#include "Engine/View.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"
#include "Game/GameOver.h"
#include "Game/GameTask.h"
#include "Game/Layout.h"
#include "Game/MantisBoss.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/StreamPlayer.h"
#include "Runtime/String.h"
#include "Sdk/GXVert.h"
#include "Sound/Voice.h"

/* The "game over" screen. The first of its two actors makes the picture dark while the voice of the radio calls; the second one asks
   whether to go on, in front of thousands of dots that fly along a waving line, like a heartbeat's, and fall off it. */

enum { kDots = 0x2000, kLinePoints = 50, kPrepared = 180 };

/* What the line and the dots are like at first and 192 frames later. */
#define kLineHeightFirst 320.0f
#define kLineHeightLast 80.0f
#define kPullFirst 0.18f
#define kPullLast 0.06f
#define kFallSpeedFirst 2.0f
#define kFallSpeedLast 0.3f
#define kCalmTime 192.0f

enum { kDotFlies = 0, kDotFalls = 1, kDotFades = 2 };       /* mDotStates */

typedef struct GameOver {
    Actor mActor;                   /* 0x00000 */
    s32 mWait;                      /* 0x00030  frames */
    s32 mChoice;                    /* 0x00034  0: go on, 1: end */
    f32 mBright;                    /* 0x00038  0 to 255: what covers the picture */
    DrawCall* mDraw;                /* 0x0003C */
    DrawCall* mDrawDark;            /* 0x00040 */
    s32 mIsChosen;                  /* 0x00044 */
    s32 mTime;                      /* 0x00048 */
    s32 mVoiceState;                /* 0x0004C  0: no voice, 1: it is made ready, 3: it speaks */
    Vec mDotSpeeds[kDots];          /* 0x00050 */
    Vec mDotPlaces[kDots];          /* 0x18050  pixels */
    u32 mDotColors[kDots];          /* 0x30050  alpha is the lowest byte */
    u8 mDotStates[kDots];           /* 0x38050 */
    Vec mLine[kLinePoints];         /* 0x3A050  sixteenths of a pixel */
    s32 mNextDot;                   /* 0x3A2A8  looked at first for a new one */
    s32 mFallMask;                  /* 0x3A2AC  the more bits, the fewer dots fall */
    f32 mLineTime;                  /* 0x3A2B0 */
    f32 mPaceTime;                  /* 0x3A2B4 */
    s32 mLayout;                    /* 0x3A2B8  the words (Game/Layout.h) */
    s32 mState;                     /* 0x3A2BC  0: they appear, 1: the question, 2: it gets dark */
    f32 mLineHeight;                /* 0x3A2C0 */
    f32 mPull;                      /* 0x3A2C4  how fast dots follow the line */
    f32 mFallSpeed;                 /* 0x3A2C8  a faster one may fall */
    DisplayLists mLists;            /* 0x3A2CC */
    DisplayLists mListsDark;        /* 0x3A2E8 */
} GameOver;
CHECK_SIZEOF(GameOver, 0x3A304);
CHECK_OFFSETOF(GameOver, mLineTime, 0x3A2B0);

s32 lbl_8057F918;
static u32 sVoice;                  /* 8057F91C */

/* The picture times the level, and a bit of gray. */
static void PictureDarken(GameOver* self, s32 level) {
    GXColor color;

    color.r = level;
    color.g = level;
    color.b = level;
    color.a = 255;
    fn_7F2EA8C0();
    fn_7F2EA944();
    GXSetBlendMode(1, 2, 1, 0);
    fn_7F2EAEA0(0, 0, 0x2000, 0x1C00, color);
    color.a = level;
    GXSetBlendMode(1, 4, 1, 0);
    fn_7F2EAEA0(0, 0, 0x2000, 0x1C00, color);
}

static void PictureCover(GameOver* self, s32 level) {
    GXColor color;

    color.r = level;
    color.g = level;
    color.b = level;
    color.a = 255;
    fn_7F2EA8C0();
    fn_7F2EA944();
    GXSetBlendMode(1, 4, 5, 0);
    fn_7F2EAEA0(0, 0, 0x2000, 0x1C00, color);
}

static void GameOverUpdate(GameOver* self) {
    DisplayLists* before;

    fn_7F2EA428(&self->mLists);
    if (self->mBright < 255.0f) {
        self->mBright += 8.0f;
        if (self->mBright >= 255.0f) {
            self->mBright = 255.0f;
            ActorsEnd(4);
            PauseClear(4);
        }
    }
    before = fn_7F2EA4A0(&self->mLists);
    PictureDarken(self, self->mBright);
    fn_7F2EA688(&self->mLists, before);
    if (self->mVoiceState == 1 && sVoice == 0) {
        sVoice = fn_800501FC(lbl_80556E1C & 0xFFFF, 100, NULL, 0, 0, 0, 0x16, 0, 1, 0);
    } else if (self->mTime > 16 && self->mVoiceState != 3 && lbl_80556E1C >= 0 && fn_80051AA0(sVoice)) {
        fn_80051A5C(sVoice);
        self->mVoiceState = 3;
    }
    self->mTime++;
}

/* A number from -1 to 1 that always belongs to the same n. */
static f32 Noise(s32 n) {
    n = n << 13 ^ n;
    return 1.0f - ((n * (n * n * 15731 + 789221) + 1376312589) & 0x7FFFFFFF) / 1073741824.0f;
}

static void LineMake(GameOver* self, f32 time) {
    s32 i;
    s32 n = 0;

    for (i = -kLinePoints; i < 0; i++, n++) {
        f32 wave;

        self->mLine[n].x = 18.0f * (512.0f * ((i + kLinePoints) / 50.0f));
        wave = 0.05f * sinf(0.5f * i);
        self->mLine[n].y = 16.0f * (self->mLineHeight * (0.2f * sinf(0.2f * i + 4.0f * time * Noise(0)) + wave) + 240.0f);
        self->mLine[n].z = 16.0f * (0.2f * sinf(0.1f * i + 3.0f * time * Noise(0)));
    }
}

static void DotsMove(GameOver* self) {
    Vec* places = self->mDotPlaces;
    Vec* speeds = self->mDotSpeeds;
    u8* states = self->mDotStates;
    u32* colors = self->mDotColors;
    Vec* line = self->mLine;
    s32 i;
    s32 first;
    s32 mask;
    s32 count;

    for (i = 0; i < kDots; i++) {
        s32 alpha;

        places[i].x += speeds[i].x;
        places[i].y += speeds[i].y;
        alpha = colors[i] & 0xFF;
        if (states[i] == kDotFalls) {
            alpha -= 6;
        } else if (states[i] == kDotFades) {
            alpha -= 4;
        }
        if (places[i].x <= 0.0f || alpha < 0) {
            states[i] = kDotFalls;
            alpha = 0;
        }
        colors[i] = 0x88888800 | alpha;
    }
    for (i = 0; i < kDots; i++) {
        f32 at = 1.0 + (46.875 - places[i].x / 11.52f);
        s32 n = at;
        s32 point;

        at -= n;
        point = n < 0 ? 0 : n > kLinePoints - 1 ? kLinePoints - 1 : n;
        if (places[i].x >= 0.0f) {
            if (states[i] == kDotFlies) {
                /* the last point's next one lies behind the array: the game's mistake */
                f32 to = self->mPull * (line[point].y / 16.0f - places[i].y);
                f32 toNext = self->mPull * (line[point + 1].y / 16.0f - places[i].y);

                speeds[i].y += at * (toNext - to) + to - speeds[i].y;
                mask = self->mFallMask;
                if (point > 25) {
                    mask >>= 1;
                }
                if (speeds[i].y < -self->mFallSpeed && !(mask & rand())) {
                    states[i] = kDotFalls;
                    colors[i] = 0x888888FF;
                }
                if (speeds[i].y > self->mFallSpeed && !(mask & rand())) {
                    states[i] = kDotFalls;
                    colors[i] = 0x888888FF;
                }
            } else if (states[i] == kDotFalls) {
                f32 step = 0.01f * (line[point].y / 16.0f - places[i].y);

                speeds[i].y += step;
                if ((colors[i] & 0xFF) < 0x60 && fn_7F030A40(speeds[i].x) < 1.5 && rand() % 15 == 0) {
                    states[i] = kDotFades;
                }
            }
        }
        if (places[i].x < 0.0f) {
            states[i] = kDotFalls;
        }
    }
    count = 0;
    first = self->mNextDot;
    do {
        if ((colors[self->mNextDot] & 0xFF) == 0 && states[self->mNextDot] != kDotFlies) {
            places[self->mNextDot].x = (8640.0f - line[0].x) / 16.0f;
            places[self->mNextDot].y = line[0].y / 16.0f;
            speeds[self->mNextDot].x = 0.005f * (-200 - rand() % 400);
            speeds[self->mNextDot].y = (2 - rand() % 4) / 2.0f;
            colors[self->mNextDot] = 0x888888FF;
            states[self->mNextDot] = kDotFlies;
            count++;
            if (count == 60) {
                break;
            }
        }
        self->mNextDot++;
        if (self->mNextDot > kDots) {       /* one too late: the game's mistake */
            self->mNextDot = 0;
        }
    } while (self->mNextDot != first);
}

static void QuestionUpdate(GameOver* self) {
    Pad* pad = &GvPads[0];
    DisplayLists* before;

    fn_7F2EA428(&self->mLists);
    switch (lbl_8057F918) {
    case 2:
        before = fn_7F2EA4A0(&self->mLists);
        PictureCover(self, self->mBright);
        fn_7F2EA688(&self->mLists, before);
        PlayStopForLoad();
        PlayRetry(1);
        ActorEnd(self);
        break;
    case 0:
    case 1:
        if (self->mBright > 0.0f) {
            before = fn_7F2EA4A0(&self->mLists);
            PictureDarken(self, self->mBright);
            self->mBright -= 1.33f;
            if (self->mBright < 0.0f) {
                self->mBright = 0.0f;
            }
            fn_7F2EA688(&self->mLists, before);
        }
        self->mLineHeight -= (kLineHeightFirst - kLineHeightLast) / kCalmTime;
        self->mPull -= (kPullFirst - kPullLast) / kCalmTime;
        self->mFallSpeed -= (kFallSpeedFirst - kFallSpeedLast) / kCalmTime;
        if (self->mLineHeight <= kLineHeightLast) {
            self->mLineHeight = kLineHeightLast;
        }
        if (self->mPull <= kPullLast) {
            self->mPull = kPullLast;
        }
        if (self->mFallSpeed <= kFallSpeedLast) {
            self->mFallSpeed = kFallSpeedLast;
        }
        switch (self->mState) {
        case 0:
            if (fn_7F2E50A0(self->mLayout) == 0) {
                fn_7F2E4C98(self->mLayout, 0x99917E);
                self->mState = 1;
            }
            break;
        case 1:
            if (fn_7F2E50A0(self->mLayout) == 0) {
                if (self->mIsChosen) {
                    if (self->mWait) {
                        self->mWait--;
                    } else if (fn_80051BB0(sVoice, 0, 0) == 0) {
                        PlayStopForLoad();
                        PlayRetry(self->mChoice);
                        ActorEnd(self);
                    }
                } else {
                    s32 pressed = pad->mPressed;
                    s32 buttons = lbl_8057F918 == 0 ? 0x100000 | kPadLeft | kPadRight | kPadSquare : 0x100000 | kPadSquare;

                    switch (pressed & buttons) {
                    case kPadLeft:
                        if (self->mChoice != 0) {
                            fn_7F2E4C98(self->mLayout, 0x4FEF63);
                            self->mChoice = 0;
                        }
                        SoundPlay(0x20, 0x3F, 0xF8);
                        break;
                    case kPadRight:
                        if (self->mChoice != 1) {
                            fn_7F2E4C98(self->mLayout, 0x5FEF4F);
                            self->mChoice = 1;
                        }
                        SoundPlay(0x20, 0x3F, 0xF8);
                        break;
                    case kPadSquare:
                    case 0x100000:
                        self->mWait = 255;
                        self->mIsChosen = 1;
                        if (self->mChoice != 0) {
                            PadsExchange(0);
                            SoundPlay(0x20, 0x3F, 0xFA);
                        } else {
                            SoundPlay(0x20, 0x3F, 0xFB);
                        }
                        self->mState = 2;
                        break;
                    }
                }
            }
            break;
        case 2: {
            GXColor color;

            fn_7F2EA428(&self->mListsDark);
            before = fn_7F2EA4A0(&self->mListsDark);
            color.r = 0;
            color.g = 0;
            color.b = 0;
            color.a = 255 - self->mWait;
            fn_7F2EA8C0();
            fn_7F2EA944();
            fn_7F2EAEA0(0, 0, 0x2000, 0x1C00, color);
            fn_7F2EA688(&self->mListsDark, before);
            if (self->mWait) {
                self->mWait--;
            } else if (fn_80051BB0(sVoice, 0, 0) == 0) {
                PlayStopForLoad();
                PlayRetry(self->mChoice);
                ActorEnd(self);
            }
            break;
        }
        }
        break;
    }
}

static void GameOverEnd(GameOver* self) {
    if (sVoice != 0 && self->mVoiceState != 3) {
        fn_80051A5C(sVoice);
    }
    fn_8004C788();
    FogSetColor(0, 0, 0);
    lbl_7F4934CC = 2;
    gPlayStopWait = 2;
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
        fn_7F2EA3DC(&self->mLists);
    }
}

static void QuestionEnd(GameOver* self) {
    fn_8004C788();
    FogSetColor(0, 0, 0);
    lbl_7F4934CC = 0x7FFF0000;
    gPlayStopWait = 2;
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
        fn_7F2EA3DC(&self->mLists);
    }
    if (self->mDrawDark != NULL) {
        DrawCallHide(self->mDrawDark);
        DrawCallFree(self->mDrawDark);
        fn_7F2EA3DC(&self->mListsDark);
    }
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
        self->mLayout = -1;
    }
}

static void DotsDraw(GameOver* self) {
    s32 i;

    GXBegin(kGXPoints, 5, kDots);
    for (i = 0; i < kDots; i++) {
        GXPosition3f32(16.0f * self->mDotPlaces[i].x, 16.0f * self->mDotPlaces[i].y, -1.0f);
        GXColor1u32(self->mDotColors[i]);
        GXPosition2s16(0, 0);
    }
    GXEnd();
}

static void DarkDraw(void* data) {
    GameOver* self = data;

    if (self != NULL) {
        fn_7F2EA6CC(&self->mListsDark);
    }
}

static void GameOverDraw(void* data) {
    GameOver* self = data;

    if (self != NULL) {
        fn_7F2EA6CC(&self->mLists);
    }
}

static void QuestionDraw(void* data) {
    GameOver* self = data;

    if (self != NULL) {
        f32 step;

        LineMake(self, self->mLineTime);
        DotsMove(self);
        step = 0.03f * (0.5f * sinf(3.0f * self->mPaceTime * Noise(0) + 0.1f) + 1.0f);
        self->mLineTime += step;
        self->mPaceTime += 0.05f;
        fn_7F2EA87C();
        fn_7F2EA990();
        GXSetTevSwapMode(0, 0, 3);
        GXSetTevSwapModeTable(3, 0, 1, 2, 1);
        GXSetPointSize(21, 5);
        DotsDraw(self);
        GXSetTevSwapMode(0, 0, 0);
        GXSetTevSwapModeTable(3, 2, 2, 2, 3);
        fn_7F2EA6CC(&self->mLists);
    }
}

static s32 GameOverInit(GameOver* self, s32 kind) {
    s32 i;

    fn_7F2EA328(&self->mLists, 10);
    switch (kind) {
    case 0:
        self->mDraw = DrawCallNew(kDrawCallLast, 1, 0xFE);
        DrawCallShow(self->mDraw);
        DrawCallSet(self->mDraw, GameOverDraw, self);
        if (self->mDraw == NULL) {
            return -1;
        }
        SoundCommandNow(0x1FFFF0C);
        StreamsStop();
        SoundCommandNow(0xFF0000FE);
        sVoice = 0;
        self->mTime = 0;
        if (lbl_80556E1C >= 0) {
            self->mVoiceState = 1;
        } else {
            self->mVoiceState = 0;
        }
        break;
    default:
        switch (lbl_8057F918) {
        case 2:
            self->mBright = 255.0f;
            self->mDraw = DrawCallNew(kDrawCallLast, 1, 0xFE);
            DrawCallShow(self->mDraw);
            DrawCallSet(self->mDraw, GameOverDraw, self);
            if (self->mDraw == NULL) {
                return -1;
            }
            break;
        case 0:
        case 1: {
            s32 name;

            fn_7F2EA328(&self->mListsDark, 6);
            memset(self->mDotColors, 0, sizeof(self->mDotColors));
            memset(self->mDotStates, kDotFalls, sizeof(self->mDotStates));
            self->mLineTime = 0.0f;
            self->mFallMask = 0xFFFFFF;
            self->mNextDot = 0;
            self->mWait = 60;
            self->mLineHeight = kLineHeightFirst;
            self->mPull = kPullFirst;
            self->mFallSpeed = kFallSpeedFirst;
            self->mDraw = DrawCallNew(kDrawCallWorld, 4, 0x91);
            if (self->mDraw == NULL) {
                return -1;
            }
            DrawCallShow(self->mDraw);
            DrawCallSet(self->mDraw, QuestionDraw, self);
            self->mDrawDark = DrawCallNew(kDrawCallLast, 1, 0xFE);
            if (self->mDrawDark == NULL) {
                return -1;
            }
            DrawCallShow(self->mDrawDark);
            DrawCallSet(self->mDrawDark, DarkDraw, self);
            if (lbl_8057F918 == 0) {
                name = 0xA96518;
            } else {
                self->mChoice = 1;
                name = 0xA3785;
            }
            self->mLayout = fn_7F2E4AE4(name, 0, 0, 0);
            self->mBright = 255.0f;
            fn_7F2E4C98(self->mLayout, 0xC4D9A3);
            fn_7F2E4FB0(self->mLayout, 0x2A4634)->mFlags &= ~0x8000;
            break;
        }
        }
        for (i = 0; i < kPrepared; i++) {
            if (i == 120) {
                self->mFallMask = 0x1F;
            }
            LineMake(self, self->mLineTime);
            DotsMove(self);
            self->mLineTime += 0.03f;
        }
        self->mFallMask = 0x1F;
        break;
    }
    return 0;
}

void* NewGameOver(s32 kind) {
    GameOver* self = ActorNew(10, 0x2000, sizeof(GameOver), 0xFE);

    if (self != NULL) {
        if (kind == 0) {
            ActorSetFuncs(self, (ActorFunc)GameOverUpdate, (ActorFunc)GameOverEnd);
        } else {
            ActorSetFuncs(self, (ActorFunc)QuestionUpdate, (ActorFunc)QuestionEnd);
        }
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GameOverInit(self, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
