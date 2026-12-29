#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/Light.h"
#include "Engine/Message.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Shadow.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/View.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Layout.h"
#include "Game/Picture.h"
#include "Game/RisingBubbles.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/StatusSet.h"
#include "Game/TitleScreen.h"
#include "Runtime/Math.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sound/Voice.h"

/* The title screen: something large stands under water, lit by a lamp, bubbles rise. First the surface goes up over the screen, then the
   title's letters come; Start opens the menu. The picture trembles in waves now and then. It is an actor of the menu's stage. (What the
   states are for is mostly a guess.) */

enum { kRows = 50, kBubbles = 4, kBones = 21 };

enum {                              /* TitleScreen.mState */
    kStateSurface = 0,              /* the water's surface goes up */
    kStateFadeIn = 1,
    kStateFogClears = 2,
    kStateWaits = 3,                /* for Start */
    kStateStarted = 4,
    kStateMenu = 5,                 /* behind the menus */
    kStateFadesOut = 6,
    kStateHidden = 7,
    kStateFadesIn = 8,
    kStateDive = 9                  /* into the light, and the game begins */
};

typedef struct TitleScreen {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 mIsRunning;                 /* 0x034 */
    Lighting mLighting;             /* 0x038 */
    Body mBody;                     /* 0x0B8 */
    Vec4 mTurns[kBones];            /* 0x0E4 */
    Vec4 mPlace;                    /* 0x234 */
    Angles mAngles;                 /* 0x244 */
    u8 x24c_[0x28];
    s32 mLayout;                    /* 0x274  the letters */
    s32 mMove;                      /* 0x278  the movement they make next, 0: none */
    s32 mMoves;                     /* 0x27C  one runs */
    s32 mState;                     /* 0x280 */
    s32 mCommand;                   /* 0x284  kTitle... */
    s32 mOnStart;                   /* 0x288  functions of the script */
    s32 mOnGame;                    /* 0x28C */
    s32 mOnGameOther;               /* 0x290 */
    s32 mOnWait;                    /* 0x294  after a minute without Start, 0: none */
    DrawCall* mCall;                /* 0x298 */
    DisplayLists mLists;            /* 0x29C */
    Camera* mCamera;                /* 0x2B8 */
    WaterLine mLine;                /* 0x2BC */
    f32 mPart;                      /* 0x2FC  how far it is faded in */
    Vec4 mLampPlace;                /* 0x300 */
    f32 mLampReach;                 /* 0x310 */
    f32 mLampRadius;                /* 0x314 */
    s32 mLampPower;                 /* 0x318 */
    f32 mZoom;                      /* 0x31C */
    s32 mWaveWait;                  /* 0x320 */
    s32 mWaveLeft;                  /* 0x324 */
    s32 mWaveFrames;                /* 0x328  a fourth of it */
    s32 mWaveStart;                 /* 0x32C */
    s32 mWaveLength;                /* 0x330 */
    s32 mWaveSwings;                /* 0x334 */
    f32 mWaveSize;                  /* 0x338 */
    s32 mShifts[kRows];             /* 0x33C  of each row, in sixteenths of a pixel */
    s32 mBubbleWaits[kBubbles];     /* 0x404 */
    void* mBubbles[kBubbles];       /* 0x414 */
    Vec4 mBubbleRange;              /* 0x424 */
    TextureImage mPicture;          /* 0x434 */
    s16 mDepth;                     /* 0x468 */
    GXColor mShade;                 /* 0x46A */
    GXColor mGlow;                  /* 0x46E */
    s32 mFlicker;                   /* 0x474 */
    f32 mGlowGoal;                  /* 0x478 */
    f32 mGlowNow;                   /* 0x47C */
    f32 mFogStart, mFogEnd;         /* 0x480 */
    u8 mFogRed, mFogGreen, mFogBlue;    /* 0x488 */
    s32 mFrame;                     /* 0x48C */
    s32 mWaited;                    /* 0x490 */
    s32 mStartWait;                 /* 0x494  Start doesn't count yet */
    s32 mMusic;                     /* 0x498 */
    u8 mIsOther;                    /* 0x49C  mOnGame is called, not mOnGameOther */
} TitleScreen;
CHECK_SIZEOF(TitleScreen, 0x4A0);

enum { kMoveIn = 0x30E97, kMoveStart = 0x1EFCD, kMovePressed = 0xB014C6 };

#define PI 3.1415927f
#define FOG_START 500.0f
#define FOG_END 8000.0f

static f32 Acceleration(f32 from, f32 to, f32 distance) {
    return (to * to - from * from) / (2.0f * distance);
}

static void TitleMusic(TitleScreen* self) {
    if (fn_80051BB0(0, 0, 0x15) != 0) {
        return;
    }
    if (fn_80051BB0(0, 0, 0x3A) != 0) {
        return;
    }
    fn_800501FC(self->mMusic & 0xFFFF, 100, NULL, 0, 0, 0, 0x15, 0, 0, 0);
}

static void TitleMusicFade(s32 frames) {
    u8 channel = 0x15;

    fn_80051548(&channel, 1, 0, 0, 2, frames, 0, 7);
}

static void TitleCameraUnder(TitleScreen* self) {
    self->mCamera->mEye = lbl_7F493220;
    self->mCamera->mEye.z = 1330.0f;
    self->mCamera->mEye.y = -2000.0f;
    self->mCamera->mTarget = self->mCamera->mEye;
    self->mCamera->mTarget.z -= 254.0f;
    ViewChange(self->mCamera->mView);
    fn_7F026B44(self->mCamera->mView);
}

static void TitleCameraAway(TitleScreen* self) {
    FogSetColor(0, 0, 0);
    FogSetRange(5750.0f, 22000.0f);
    self->mCamera->mEye.x = 3265.0f;
    self->mCamera->mEye.y = 2545.0f;
    self->mCamera->mEye.z = 3994.0f;
    self->mCamera->mTarget.x = 123.0f;
    self->mCamera->mTarget.y = 447.0f;
    self->mCamera->mTarget.z = -149.0f;
    ViewChange(self->mCamera->mView);
    fn_7F026B44(self->mCamera->mView);
}

void WaterLineInit(WaterLine* line, const WaterLineStep* steps, s32 count, DisplayLists* lists) {
    line->mSteps = steps;
    line->mStepCount = count;
    line->mLists = lists;
    line->mLineColor = 0xFFFFFFFF;
    line->mBelowColor = 0xFFFFFF32;
    line->mAboveColor = 0x06777DC8;
    line->mDeepColor = 0x03233000;
    line->x30_ = 0x06777D5A;
    line->mMiddleColor = 0xFF;
    line->mTopColor = 0xFFFFFFFF;
}

#define CORNER(x, y, color)      \
    GXPosition2s16(x, y);        \
    GXColor1u32(color);          \
    GXTexCoord2s16(0, 0)

/* Two corners at a height, from the left or from the right. */
#define EDGE(y, color)           \
    CORNER(0, y, color);         \
    CORNER(0x2000, y, color)

#define EDGE_BACK(y, color)      \
    CORNER(0x2000, y, color);    \
    CORNER(0, y, color)

s32 WaterLineUpdate(WaterLine* line) {
    s32 middle = line->mMiddle;
    s32 deep = line->mDeep;
    s32 y = line->mY;
    s32 step = line->mStep;
    s32 lineColor = line->mLineColor;
    s32 belowColor = line->mBelowColor;
    s32 aboveColor = line->mAboveColor;
    s32 deepColor = line->mDeepColor;
    s32 middleColor = line->mMiddleColor;
    s32 topColor = line->mTopColor;
    DisplayLists* before = fn_7F2EA4A0(line->mLists);

    if (step < line->mStepCount - 2 && y < line->mSteps[step + 1].mY) {
        line->mGain = Acceleration(line->mSpeed, line->mSteps[step + 2].mSpeed, y - line->mSteps[step + 2].mY);
        line->mStep++;
    }
    fn_7F2EA87C();
    fn_7F2EA990();
    GXSetBlendMode(1, 2, 1, 0);
    GXBegin(kGXQuads, 4, 4);
    EDGE(y, topColor);
    EDGE_BACK(deep, deepColor);
    GXEnd();
    GXSetBlendMode(1, 4, 1, 0);
    GXBegin(kGXQuads, 4, 12);
    EDGE(y - 0x640, deepColor);
    EDGE_BACK(y, aboveColor);
    EDGE(y, aboveColor);
    EDGE_BACK(middle, middleColor);
    EDGE(y, lineColor);
    EDGE_BACK(y + 0x50, belowColor);
    GXEnd();
    GXSetBlendMode(1, 4, 5, 0);
    GXBegin(kGXQuads, 4, 12);
    EDGE(0, 0xC8);
    EDGE_BACK(y, 0xC8);
    EDGE(middle, 0);
    EDGE_BACK(deep, 0xFF);
    EDGE(deep, 0xFF);
    EDGE_BACK(0x1C00, 0xFF);
    GXEnd();
    fn_7F2EA688(line->mLists, before);
    line->mSpeed += line->mGain;
    line->mY = line->mY - line->mSpeed;
    line->mMiddle -= 0x2A;
    if (line->mMiddle < line->mY + 0x50) {
        line->mMiddle = line->mY + 0x50;
    }
    line->mDeep -= 0x2A;
    if (line->mDeep < line->mMiddle + 0x50) {
        line->mDeep = line->mMiddle + 0x50;
    }
    if (deep <= 0) {
        return 1;
    }
    return 0;
}

void WaterLineStart(WaterLine* line) {
    f32 distance = line->mSteps[0].mY - line->mSteps[1].mY;

    line->mY = 0x1C00;
    line->mStep = 0;
    line->mMiddle = line->mSteps[0].mY + 0x500;
    line->mDeep = line->mSteps[0].mY + 0xA00;
    line->mGain = Acceleration(line->mSteps[0].mSpeed, line->mSteps[1].mSpeed, distance);
    line->mSpeed = line->mSteps[0].mSpeed;
}

static void TitleBegin(TitleScreen* self) {
    WaterLineStart(&self->mLine);
    self->mLampPlace.y = 200.0f;
    self->mPart = 1.0f;
    fn_7F2E4C28(self->mLayout);
    fn_7F2E57A0(self->mLayout, 0);
}

static void TitleUnder(TitleScreen* self) {
    FogSetColor(0, 7, 7);
    FogSetRange(FOG_START, FOG_END);
    self->mState = kStateFadeIn;
    self->mLampPlace.y = 500.0f;
    self->mMove = kMoveIn;
    fn_7F2E57A0(self->mLayout, 1);
}

#define CLAMP_BYTE(x)            \
    if (x > 255) {               \
        x = 255;                 \
    } else if (x < 0) {          \
        x = 0;                   \
    }

static s32 ColorMix(u32 from, u32 to, f32 part) {
    s32 r = from >> 24;
    s32 g = from >> 16 & 0xFF;
    s32 b = from >> 8 & 0xFF;
    s32 a = from & 0xFF;
    s32 dr = (to >> 24) - r;
    s32 dg = (to >> 16 & 0xFF) - g;
    s32 db = (to >> 8 & 0xFF) - b;
    s32 da = (to & 0xFF) - a;

    if (part > 1.0f) {
        part = 1.0f;
    } else if (part < -1.0f) {
        part = -1.0f;
    }
    dr *= part;
    dg *= part;
    db *= part;
    da *= part;
    r += dr;
    g += dg;
    b += db;
    a += da;
    CLAMP_BYTE(r);
    CLAMP_BYTE(g);
    CLAMP_BYTE(b);
    CLAMP_BYTE(a);
    return r << 24 | g << 16 | b << 8 | a;
}

/* Light above and below the middle, dark towards the upper and lower edge. */
static void TitleDrawShade(TitleScreen* self) {
    s32 shade = *(s32*)&self->mShade;
    DisplayLists* before = fn_7F2EA4A0(&self->mLists);
    u32 clear, middle, edge;

    if (self->mState == kStateDive) {
        clear = shade & ~0xFF;
        shade = ColorMix(shade & ~0xFF, shade, self->mPart);
        ColorMix(0xFFFFFF00, 0xFFFFFFFF, self->mPart);
        middle = ColorMix(0x06777D00, 0x06777D5A, self->mPart);
        edge = ColorMix(0x03233000, 0x03233000, self->mPart);
    } else {
        clear = ColorMix(0xFF, shade & ~0xFF, self->mPart);
        shade = ColorMix(0xFF, shade, self->mPart);
        ColorMix(0xFF, 0xFFFFFFFF, self->mPart);
        middle = ColorMix(0, 0x06777D5A, self->mPart);
        edge = ColorMix(0, 0x03233000, self->mPart);
    }
    fn_7F2EA87C();
    fn_7F2EA990();
    GXSetBlendMode(1, 4, 1, 0);
    GXBegin(kGXQuads, 4, 8);
    EDGE(0, edge);
    EDGE_BACK(0x890, middle);
    EDGE(0x890, middle);
    EDGE_BACK(0x1130, edge);
    GXEnd();
    GXSetBlendMode(1, 4, 5, 0);
    GXBegin(kGXQuads, 4, 12);
    EDGE(0, shade);
    EDGE_BACK(0x410, clear);
    EDGE(0x410, clear);
    EDGE_BACK(0xD20, clear);
    EDGE(0xD20, clear);
    EDGE_BACK(0x1C00, shade);
    GXEnd();
    fn_7F2EA688(&self->mLists, before);
}

/* The divisions are the game's: with a stick that isn't pushed the length is no number, which becomes the lowest there is, and the picture
   stays still. */
#define WAVE_STRETCH(more, less) \
    self->mWaveLength = self->mWaveLength * (1.0f + 255.0f / GvPads[0].mPressures[more] - 128.0f / GvPads[0].mPressures[less])

static void TitleRipple(TitleScreen* self) {
    f32 time, size;
    s32 i;

    if (GvPads[0].mButtons & kPadR1) {
        self->mWaveWait = 0;
    }
    if (self->mWaveLeft == 0) {
        if (self->mState != kStateSurface && self->mWaveWait == 0) {
            self->mWaveFrames = 15.0f * Random01() + 15.0f;
            self->mWaveLeft = self->mWaveFrames * 4;
            self->mWaveStart = 0x640;
            self->mWaveLength = 0x800;
            self->mWaveSize = 48.0f * Random01() + 48.0f;
            self->mWaveWait = 16.0f * Random01() + 8.0f;
            self->mWaveSwings = 1;
        } else {
            self->mWaveWait--;
            self->mWaveFrames = 30.0f * Random01() + 60.0f;
            self->mWaveLeft = self->mWaveFrames * 4;
            self->mWaveStart = 0x640;
            self->mWaveLength = 0x800;
            self->mWaveSize = 80.0f;
            self->mWaveSwings = 0;
            WAVE_STRETCH(14, 15);
        }
        WAVE_STRETCH(12, 13);
    }
    time = PI / 2.0f * (self->mWaveFrames * 4 - self->mWaveLeft) / self->mWaveFrames;
    if (self->mWaveSwings) {
        size = sin(4.0f * time);
        if (time > 1.0f) {
            size *= 1.0f / time;
        }
    } else {
        size = sin(time);
    }
    for (i = 0; i < kRows; i++) {
        u32 y = i * 0x1C00U / kRows;
        f32 angle = (s32)(y - self->mWaveStart);

        angle /= self->mWaveLength;
        angle *= 2.0f * PI;
        self->mShifts[i] = size * (self->mWaveSize * sinf(angle));
    }
    if (self->mWaveLeft > 0) {
        self->mWaveLeft--;
    }
}

static void TitleFlicker(TitleScreen* self) {
    s32 change;

    if (self->mGlowNow != self->mGlowGoal) {
        if (self->mGlowNow > self->mGlowGoal) {
            self->mGlowNow -= 0.1f;
            if (self->mGlowNow < self->mGlowGoal) {
                self->mGlowNow = self->mGlowGoal;
            }
        } else {
            self->mGlowNow += 0.1f;
            if (self->mGlowNow > self->mGlowGoal) {
                self->mGlowNow = self->mGlowGoal;
            }
        }
    } else {
        change = 16.0f * Random01();
        if (self->mFlicker >= 0) {
            self->mFlicker = -change;
        } else {
            self->mFlicker = change;
        }
        self->mGlowGoal = self->mFlicker + 32;
    }
    self->mGlow.a = self->mGlowNow;
}

static void TitleBubbles(TitleScreen* self) {
    Vec4 at;
    f32 side;
    s32 i, wait, kind;

    for (i = 0; i < kBubbles; i++) {
        if (self->mBubbles[i] == NULL) {
            self->mBubbleWaits[i]--;
            if (self->mBubbleWaits[i] > 0) {
                continue;
            }
            at = self->mBubbleRange;
            wait = 120.0f * Random01() + 30.0f;
            at.x *= RandomBothWays();
            at.z *= RandomBothWays();
            side = 200.0f * (1.0f - at.y / self->mBubbleRange.y);
            if (at.x >= 0.0f) {
                at.x += side;
            } else {
                at.x -= side;
            }
            at.y -= side;
            at.z += 100.0f;
            kind = 1.0f + -0.8f * at.y / (2450.0f / 3600.0f);
            self->mBubbleWaits[i] = wait;
            NewRisingBubbles(&at, &lbl_7F493220, kind, 1, &self->mBubbles[i]);
        }
    }
}

/* The screen is copied and drawn again in rows, each a little to the side. */
static void TitleDrawRipple(TitleScreen* self) {
    GXTexObj texture;
    void* pixels = fn_8004C3D0();
    s32 i;

    fn_8004B588(4, 1);
    fn_8004D870();
    GXSetTexCopySrc(0, 0, 512, 448);
    GXSetTexCopyDst(512, 448, kGXRgba8, 0);
    GXCopyTex(pixels, 0);
    GXInitTexObj(&texture, pixels, 512, 448, kGXRgba8, 0, 0, 0);
    GXInitTexObjLOD(&texture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    GXPixModeSync();
    fn_7F2EA8C0();
    GXSetBlendMode(2, 0, 0, 3);
    GXSetTevAlphaIn(0, 7, 7, 7, 1);
    GXSetTevColorIn(0, 15, 8, 2, 15);
    GXLoadTexObj(&texture, 0);
    GXSetTevColor(1, (GXColor){0xFF, 0xFF, 0xFF, 0xFF});
    GXBegin(kGXQuads, 4, (kRows - 1) * 4);
    for (i = 0; i < kRows - 1; i++) {
        s32 y1 = i * 0x1C00 / kRows;
        s32 y2 = (i + 1) * 0x1C00 / kRows;
        s32 v1 = i * 0x1000 / kRows;
        s32 v2 = (i + 1) * 0x1000 / kRows;

        GXPosition2s16(self->mShifts[i] - 0x60, y1);
        GXTexCoord2s16(0, v1);
        GXPosition2s16(self->mShifts[i] + 0x2060, y1);
        GXTexCoord2s16(0x1000, v1);
        GXPosition2s16(self->mShifts[i + 1] + 0x2060, y2);
        GXTexCoord2s16(0x1000, v2);
        GXPosition2s16(self->mShifts[i + 1] - 0x60, y2);
        GXTexCoord2s16(0, v2);
    }
    GXEnd();
    fn_8004D990();
}

static void TitleFade(TitleScreen* self, s32 frames) {
    s32 i;

    self->mPart += 1.0f / frames;
    if (frames >= 0) {
        if (self->mPart > 1.0f) {
            self->mPart = 1.0f;
        }
        self->mBody.mObject->mFlags &= ~0x3000;
    } else if (self->mPart <= 0.0f) {
        self->mPart = 0.0f;
        self->mBody.mObject->mFlags |= 0x3000;
        for (i = 0; i < kBubbles; i++) {
            if (self->mBubbles[i] != NULL) {
                ActorEndIfAlive(self->mBubbles[i]);
                self->mBubbles[i] = NULL;
            }
        }
    }
}

void TitleSend(s32 command) {
    Message message;
    s32 words[2];

    words[0] = command;
    message.mTo = 0xFD95C1;
    message.mWordCount = 2;
    message.mWords = words;
    words[1] = -1;
    MessageSend(&message);
}

static void TitleReadMessages(TitleScreen* self) {
    Message* message;
    s32 i;

    for (i = MessagesFor(self->mName, &message); i > 0; i--) {
        self->mCommand = message->mWords[0];
        message++;
    }
}

static void TitleObey(TitleScreen* self) {
    switch (self->mCommand) {
    case kTitleNothing:
        break;
    case kTitleHide:
        TitleCameraAway(self);
        self->mState = kStateHidden;
        self->mCommand = kTitleNothing;
        break;
    case kTitleShow:
        TitleCameraUnder(self);
        self->mBody.mObject->mFlags &= ~0x3000;
        FogSetColor(0, 7, 7);
        FogSetRange(FOG_START, FOG_END);
        self->mState = kStateMenu;
        self->mCommand = kTitleNothing;
        break;
    case kTitleAgain:
        self->mBody.mObject->mFlags &= ~0x3000;
        FogSetColor(0, 7, 7);
        FogSetRange(FOG_START, FOG_END);
        self->mState = kStateMenu;
        self->mMove = kMoveIn;
        fn_7F2E57A0(self->mLayout, 1);
        self->mState = kStateFogClears;
        self->mCommand = kTitleNothing;
        break;
    case kTitleFadeOut:
        self->mState = kStateFadesOut;
        self->mCommand = kTitleNothing;
        break;
    case kTitleFadeIn:
        TitleCameraUnder(self);
        FogSetColor(0, 7, 7);
        FogSetRange(FOG_START, FOG_END);
        self->mState = kStateFadesIn;
        self->mCommand = kTitleNothing;
        break;
    case kTitleEnd:
        ActorEnd(self);
        FogSetColor(0, 0, 0);
        FogSetRange(FOG_START, FOG_END);
        break;
    case kTitleGame:
        TitleMusicFade(120);
        self->mFrame = 0;
        self->mIsOther = 1;
        self->mState = kStateDive;
        self->mCommand = kTitleNothing;
        break;
    case kTitleGameOther:
        TitleMusicFade(120);
        self->mFrame = 0;
        self->mIsOther = 0;
        self->mState = kStateDive;
        self->mCommand = kTitleNothing;
        break;
    }
}

static void TitleMove(TitleScreen* self) {
    f32 speed = 1.0f + -0.5f / 255.0f * GvPads[0].mPressures[10] + 0.5f / 255.0f * GvPads[0].mPressures[11];
    f32 step;
    s32 i;

    TransformMake(&self->mPlace, &self->mAngles);
    fn_7F0429C4(&self->mBody);
    LightAddPoint(&self->mLampPlace, self->mLampRadius, self->mLampReach, self->mLampPower | 0x5A645000, 0x100);
    LightsAt(&self->mPlace, &self->mLighting, &self->mBody.mObject->mLights);
    fn_7F2EA428(&self->mLists);
    step = PI / 1200.0f * speed;
    for (i = 0; i < 10; i++) {
        s32 bone = i + 1;

        if (bone >= 0) {
            self->mTurns[bone].y += step;
            while (self->mTurns[bone].y > 2.0f * PI) {
                self->mTurns[bone].y -= 2.0f * PI;
            }
            while (self->mTurns[bone].y < 2.0f * PI) {      /* the game's: they stay at one full turn or more */
                self->mTurns[bone].y += 2.0f * PI;
            }
        }
    }
}

#define WAIT_FOR_START()         \
    self->mWaited = 0;           \
    self->mState = kStateWaits;  \
    self->mMove = kMoveStart

#define MIX(from, to) ((from) + ((to) - (from)) * part)

static void TitleUpdate(TitleScreen* self) {
    if (fn_7F2E50A0(self->mLayout) == 0) {
        self->mMoves = 0;
        if (self->mMove != 0) {
            fn_7F2E4C98(self->mLayout, self->mMove);
            self->mMove = 0;
            self->mMoves = 1;
        }
    } else {
        self->mMoves = 1;
    }
    TitleReadMessages(self);
    TitleFlicker(self);
    if (!self->mIsRunning) {
        self->mIsRunning = 1;
        if (self->mState != kStateHidden) {
            self->mBody.mObject->mFlags &= ~0x3000;
            FogSetColor(0, 7, 7);
            FogSetRange(FOG_START, FOG_END);
            TitleMusic(self);
            fn_80051784(0xE9, 2, 120, 0, 3);
        }
    }
    if (self->mState != kStateHidden) {
        TitleMove(self);
        TitleBubbles(self);
        TitleRipple(self);
    }
    switch (self->mState) {
    case kStateSurface:
        if (WaterLineUpdate(&self->mLine)) {
            TitleUnder(self);
        } else if (GvPads[0].mPressed & 0x100000) {
            TitleUnder(self);
            self->mPart = 1.0f;
            WAIT_FOR_START();
        }
        break;
    case kStateFadeIn:
        TitleDrawShade(self);
        TitleFade(self, 60);
        if (GvPads[0].mPressed & 0x100000) {
            fn_7F2E4C28(self->mLayout);
            TitleUnder(self);
            self->mPart = 1.0f;
            WAIT_FOR_START();
        } else if (!self->mMoves) {
            fn_7F2E4C28(self->mLayout);
            self->mPart = 1.0f;
            WAIT_FOR_START();
        }
        break;
    case kStateFogClears:
        TitleDrawShade(self);
        if (self->mFogStart < FOG_START) {
            self->mFogStart += (FOG_START - 10.0f) / 90.0f;
            self->mFogStart = self->mFogStart < FOG_START ? self->mFogStart : FOG_START;
        }
        if (self->mFogEnd < FOG_END) {
            self->mFogEnd += (FOG_END - 10.0f) / 90.0f;
            self->mFogEnd = self->mFogEnd < FOG_END ? self->mFogEnd : FOG_END;
        }
        if (self->mFogEnd <= self->mFogStart) {
            self->mBody.mObject->mFlags |= 0x3000;
        } else {
            self->mBody.mObject->mFlags &= ~0x3000;
            FogSetRange(self->mFogStart, self->mFogEnd);
        }
        if (self->mFogStart == FOG_START && self->mFogEnd == FOG_END && !self->mMoves) {
            WAIT_FOR_START();
        }
        break;
    case kStateWaits:
        TitleDrawShade(self);
        TitleFade(self, 60);
        self->mMove = kMoveStart;
        if (self->mStartWait != 0) {
            self->mStartWait--;
        }
        if (self->mStartWait == 0 && GvPads[0].mPressed & 0x100000) {
            u8 channel = 0x33;

            fn_80051548(&channel, 1, 0, 0, 2, 60, 0, 7);
            SoundPlay(0, 63, 0x8A5);
            self->mFrame = 0;
            self->mMove = kMovePressed;
            self->mState = kStateStarted;
            fn_7F2E4C28(self->mLayout);
        } else {
            if (self->mOnWait != 0) {
                if (self->mWaited >= 3600) {
                    TitleMusicFade(180);
                    ScriptCall(self->mOnWait, NULL);
                }
                self->mWaited++;
            }
            TitleObey(self);
        }
        break;
    case kStateStarted:
        TitleDrawShade(self);
        if (!self->mMoves) {
            if (self->mFrame >= 60) {
                s32 values[1] = {0};
                ScriptArgs args;

                args.mCount = 1;
                args.mValues = values;
                ScriptCall(self->mOnStart, &args);
                self->mFrame = 0;
                self->mState = kStateMenu;
            } else {
                self->mFrame++;
            }
        }
        break;
    case kStateMenu:
        TitleDrawShade(self);
        TitleObey(self);
        break;
    case kStateFadesOut:
        TitleDrawShade(self);
        TitleFade(self, -20);
        if (self->mPart == 0.0f) {
            self->mState = kStateHidden;
        }
        break;
    case kStateHidden:
        TitleObey(self);
        break;
    case kStateFadesIn:
        TitleDrawShade(self);
        TitleFade(self, 20);
        if (self->mPart == 1.0f) {
            self->mState = kStateMenu;
        }
        break;
    case kStateDive:
        TitleDrawShade(self);
        self->mFrame++;
        if (self->mFrame <= 91) {
            f32 part = self->mFrame / 90.0f < 1.0f ? self->mFrame / 90.0f : 1.0f;

            self->mFogStart = MIX(500.0f, 5.0f);
            self->mFogEnd = MIX(8000.0f, 88.0f);
            self->mFogRed = (s32)part;
            self->mFogGreen = (s32)(23.0f * part) + 7;
            self->mFogBlue = (s32)(32.0f * part) + 7;
            self->mPart = 1.0f - part;
            self->mGlowNow = self->mGlowGoal * part;
            FogSetColor(self->mFogRed, self->mFogGreen, self->mFogBlue);
            FogSetRange(self->mFogStart, self->mFogEnd);
        } else if (self->mIsOther) {
            ScriptCall(self->mOnGame, NULL);
        } else {
            ScriptCall(self->mOnGameOther, NULL);
        }
        break;
    }
}

static void TitleEnd(TitleScreen* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
        self->mLayout = -1;
    }
    fn_7F042AAC(&self->mBody);
    if (self->mCall != NULL) {
        DrawCallHide(self->mCall);
        DrawCallFree(self->mCall);
        fn_7F2EA3DC(&self->mLists);
    }
    PictureScreenPlain(0);
    gShadowKind = 1;
}

static void TitleDraw(TitleScreen* self) {
    if (self->mIsRunning && self->mState != kStateHidden) {
        if (self->mPart > 0.0f || self->mState == kStateDive) {
            GXColor color = self->mGlow;

            GXSetDither(1);
            fn_7F2EAA74(&self->mPicture.mTexture);
            GXLoadTexObj(&self->mPicture.mTexture, 0);
            GXSetBlendMode(1, 4, 1, 0);
            color.a = color.a * self->mPart;
            GXSetTevColor(1, color);
            GXBegin(kGXQuads, 3, 4);
            GXPosition3s16(-0x60, 0, self->mDepth);
            GXTexCoord2s16(0, 0);
            GXPosition3s16(0x2060, 0, self->mDepth);
            GXTexCoord2s16(0x1000, 0);
            GXPosition3s16(0x2060, 0x1C00, self->mDepth);
            GXTexCoord2s16(0x1000, 0x1000);
            GXPosition3s16(-0x60, 0x1C00, self->mDepth);
            GXTexCoord2s16(0, 0x1000);
            GXEnd();
            TitleDrawRipple(self);
            fn_7F2EA6CC(&self->mLists);
        } else {
            fn_7F2EA944();
            fn_7F2EAEA0(0, 0, 0x2000, 0x1C00, (GXColor){0, 0, 0, 0xFF});
        }
    }
}

static const WaterLineStep kWaterLineSteps[] = {{0x1C00, 0x42}, {0x1400, 0x1E}, {0x640, 0x42}, {0, 0x42}};

static s32 TitleInit(TitleScreen* self, s32 map) {
    s32 mode = 0;
    u32 i;

    GameStatusSet(0x200);
    if (ScriptFind('p') != NULL) {
        self->mOnStart = ScriptNextNumber();
    }
    if (ScriptFind('s') != NULL) {
        self->mOnGame = ScriptNextNumber();
    }
    if (ScriptFind('n') != NULL) {
        self->mOnGameOther = ScriptNextNumber();
    }
    if (ScriptFind('m') != NULL) {
        mode = ScriptNextNumber();
    }
    if (ScriptFind('r') != NULL) {
        self->mOnWait = ScriptNextNumber();
    }
    gShadowKind = 0;
    lbl_80556DEC = 1000.0f;
    fn_7F04272C(&self->mBody, 0xF882E4, 2);
    fn_7F042C1C(&self->mBody, self->mTurns);
    fn_7F042B20(&self->mBody, &self->mLighting);
    ObjectUseTextures(self->mBody.mObject, map);
    self->mBody.mObject->mFlags |= 0x3000;
    PictureScreenPlain(1);
    self->mLayout = fn_7F2E4AE4(0x7AC238, 0, 0, 0);
    fn_7F2E57F8(self->mLayout);
    self->mCall = DrawCallNew(0xE1, 4, 140);
    TextureFindImageIn(0x767A2A, 0xEB9ABF, &self->mPicture);
    DrawCallShow(self->mCall);
    DrawCallSet(self->mCall, (DrawCallFunc)TitleDraw, self);
    fn_7F2EA328(&self->mLists, 0x100);
    self->mCamera = CameraNew(0x7E58C2, 0, 1, 0x81);
    self->mZoom = 2.43f;
    CameraSetKind(self->mCamera, 1, 0x402);
    CameraSetZoom(self->mCamera, self->mZoom);
    CameraSetBlend(self->mCamera, 0, 0, 0, 0);
    self->mCamera->mIsOn = 1;
    TitleCameraUnder(self);
    self->mPlace = lbl_7F493220;
    self->mPlace.y = -2000.0f;
    self->mLampPlace = (Vec4){0.0f, 200.0f, 500.0f, 1.0f};
    self->mLampRadius = 1024.0f;
    self->mLampReach = 800.0f;
    self->mLampPower = 0x80;
    self->mBubbleRange = (Vec4){400.0f, -2400.0f, 400.0f, 1.0f};
    for (i = 0; i < kBubbles; i++) {
        self->mBubbleWaits[i] = 180.0f * Random01() + 120.0f;
    }
    self->mWaveWait = 10.0f * Random01() + 20.0f;
    self->mShade.r = 2;
    self->mShade.g = 6;
    self->mShade.b = 10;
    self->mShade.a = 230;
    self->mGlow.r = 230;
    self->mGlow.g = 200;
    self->mGlow.b = 255;
    self->mGlow.a = 32;
    self->mGlowGoal = self->mGlow.a;
    self->mGlowNow = self->mGlowGoal;
    self->mDepth = -15000;
    self->mFogStart = FOG_START;
    self->mFogEnd = FOG_END;
    self->mCommand = kTitleNothing;
    self->mMusic = 0x15;
    WaterLineInit(&self->mLine, kWaterLineSteps, 4, &self->mLists);
    switch (mode) {
    case 0:
        self->mMusic = 0x3A;
        TitleBegin(self);
        self->mState = kStateSurface;
        self->mStartWait = 60;
        break;
    case 1:
        self->mPart = 1.0f;
        TitleCameraUnder(self);
        self->mState = kStateMenu;
        break;
    case 2:
        self->mPart = 0.0f;
        TitleCameraAway(self);
        self->mState = kStateHidden;
        break;
    case 3:
        TitleUnder(self);
        self->mPart = 1.0f;
        WAIT_FOR_START();
        self->mStartWait = 60;
        break;
    case 4:
        self->mPart = 0.0f;
        TitleCameraUnder(self);
        FogSetColor(0, 7, 7);
        FogSetRange(FOG_START, FOG_END);
        self->mState = kStateHidden;
        TitleSend(kTitleFadeIn);
        TitleMusic(self);
        break;
    }
    return 1;
}

/* Made by the scripts: 0x67F639 in the table of the stages' actors. */
void* NewTitleScreen(s32 name, s32 map) {
    TitleScreen* self;

    lbl_80581388 = 1;
    self = ActorNew(4, 0x2000, sizeof(TitleScreen), 0);
    if (self != NULL) {
        self->mName = name;
        ActorSetFuncs(self, (ActorFunc)TitleUpdate, (ActorFunc)TitleEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TitleInit(self, map) == 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
