#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/gcn_dgd.h"
#include "Game/Control.h"
#include "Game/GameTask.h"
#include "Game/HudFlags.h"
#include "Game/PoisonGas.h"
#include "Game/QuickChange.h"
#include "Game/Snake.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeOrder.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Sdk/GXVert.h"
#include "Sdk/OS.h"
#include "Sound/Voice.h"

/* Poison gas in a room: it uses up Snake's air, then his life, colors the screen and makes the picture waver. The picture is copied and drawn
   again as a net whose points take their colors from places that wander about, as in Game/ScreenRipple.c. */

enum { kColumns = 12, kRows = 12, kPoints = kRows * kColumns, kStripPoints = 2 * kColumns, kStrips = kRows - 1, kWidth = 512, kHeight = 448 };

typedef struct GasPoint {
    f32 x, y;                       /* 0x00  on the screen, from its middle */
    s16 x8_, xa_;                   /* 0x08  -1 */
    s16 mPhaseX, mPhaseY;           /* 0x0C  -515 to 515 */
    f32 mStrength;                  /* 0x10  0 to 1 */
    f32 mScreenX, mScreenY;         /* 0x14  sixteenths of a pixel */
    f32 u, v;                       /* 0x1C  4096: the whole picture */
    s16 r, g, b, a;                 /* 0x24 */
} GasPoint;
CHECK_SIZEOF(GasPoint, 0x2C);

typedef struct ShortPair {
    s16 x, y;
} ShortPair;

enum { kRippleWaits = 0, kRippleGrows = 1, kRippleIsFull = 2, kRippleEnds = 3 };       /* PoisonGas.mRipple */
enum { kWasHidden = 1 };                                                    /* PoisonGas.mRippleFlags */

typedef struct PoisonGas {
    Actor mActor;                                   /* 0x0000 */
    s32 mScript;                                    /* 0x0030 */
    s32 mName;                                      /* 0x0034 */
    s32 mFadeFrames;                                /* 0x0038  300 */
    u8 x3c_[4];
    s32 mAirPart;                                   /* 0x0040  every mAirWait frames he loses one part in so many of his air */
    s32 mAirWait;                                   /* 0x0044 */
    s32 mLifeLoss;                                  /* 0x0048  and without air so much life every mLifeWait frames */
    s32 mLifeWait;                                  /* 0x004C */
    s32 mMaskHelps;                                 /* 0x0050  added to mAirPart when he wears the gas mask */
    u8 x54_[8];
    s32 mClearFrames;                               /* 0x005C  how long it goes on when it is turned off */
    s32 mClearFrame;                                /* 0x0060 */
    s32 mFrame;                                     /* 0x0064 */
    s32 mIsHeard;                                   /* 0x0068 */
    s32 mDeadFunction;                              /* 0x006C  the script's, when his life is gone; -1: none */
    GXColor mClear;                                 /* 0x0070 */
    GXColor mColor;                                 /* 0x0074  the screen's now */
    GXColor mFull;                                  /* 0x0078 */
    GXColor mFullToo;                               /* 0x007C  nothing reads it */
    DrawCall* mDraw;                                /* 0x0080 */
    s32 mVoice;                                     /* 0x0084  of the hissing, 0: none */
    SnakeEndAct mDies;                              /* 0x0088 */
    GasPoint mPoints[kPoints];                      /* 0x0094 */
    DrawCall* mRippleDraw;                          /* 0x1954 */
    s16 mRippleFlags;                               /* 0x1958 */
    s16 mRipple;                                    /* 0x195A */
    f32 mWayX, mWayY;                               /* 0x195C  up, on the screen: the wavering ends that way */
    f32 mFromX, mFromY;                             /* 0x1964  where that begins */
    f32 x196c_, x1970_, x1974_;                     /* 0x196C  nothing reads them */
    u8 x1978_[4];
    f32 mWidth;                                     /* 0x197C  the greater, the less it wavers */
    s32 mRippleFrame;                               /* 0x1980 */
    u8 mRippleIsOn;                                 /* 0x1984 */
    DisplayLists mLists;                            /* 0x1988 */
    ShortPair mPlaces[2][kStrips * kStripPoints];   /* 0x19A4  one side is drawn, the other one written (gDrawBuffer) */
    u32 mColors[2][kStrips * kStripPoints];         /* 0x21E4 */
    ShortPair mTexCoords[2][kStrips * kStripPoints];        /* 0x2A24 */
} PoisonGas;
CHECK_SIZEOF(PoisonGas, 0x3264);
CHECK_OFFSETOF(PoisonGas, mPoints, 0x94);
CHECK_OFFSETOF(PoisonGas, mWidth, 0x197C);
CHECK_OFFSETOF(PoisonGas, mTexCoords, 0x2A24);

enum {                              /* sGasFlags */
    kGasOn = 1,                     /* the script wants it, */
    kGasStop = 2,                   /* or wants it to go */
    kGasIsHere = 4,
    kGasClears = 8,
    kGasShows = 0x10,               /* it may begin (a guess) */
    kGasKills = 0x20,               /* 0: one unit of air is always left */
    kGasColorNow = 0x40             /* the screen has the full color at once */
};
static s32 sGasFlags;               /* 80585DB8  0: there is no gas, so it can be made */

static void RippleRun(PoisonGas* self);
static void RippleWait(PoisonGas* self);
static void RippleGrow(PoisonGas* self);

enum { kSoundGas = 0x6AF, kSoundDies = 0x867 };
enum { kGasMask = 11, kBox1 = 16, kBox2 = 22, kBox3 = 23, kBox4 = 26 };     /* of gItemNames */
enum { kNoClock = 0x8000000 };      /* gGameStatus: Snake loses nothing (a guess) */

#define kPi 3.1415937f


/* 1: there is gas because the stage's alarm lets it in (a guess) */
static s32 AlarmMakesGas(void) {
    s32 is = 0;

    if (gState->x13e_ == 1 || gState->x13e_ == 2) {
        is = 1;
    }
    return is;
}

void FadeByte(s32 frame, u8* at, const u8* goal, const u8* from, s32 frames) {
    if (*at != *goal) {
        s32 way = *goal - *from;

        if (way != 0) {
            s32 step = frames / way;

            if (frame % step == 0) {
                if (step > 0) {
                    (*at)++;
                } else {
                    (*at)--;
                }
            }
        }
    }
}

/* The net as strips, for the graphics chip. */
static void RippleCopyPoints(PoisonGas* self) {
    s32 k;
    GasPoint* point = self->mPoints;
    s32 i;
    ShortPair* place = self->mPlaces[gDrawBuffer];
    u32* color = self->mColors[gDrawBuffer];
    ShortPair* texCoord = self->mTexCoords[gDrawBuffer];

    for (i = kStrips; --i >= 0;) {
        for (k = kColumns; --k >= 0;) {
            place[0].x = point->mScreenX;
            place[0].y = point->mScreenY;
            color[0] = point->r << 24 | point->g << 16 | point->b << 8 | point->a;
            texCoord[0].x = point->u;
            texCoord[0].y = point->v;
            place[1].x = point[kColumns].mScreenX;
            place[1].y = point[kColumns].mScreenY;
            place += 2;
            color[1] = point[kColumns].r << 24 | point[kColumns].g << 16 | point[kColumns].b << 8 | point[kColumns].a;
            color += 2;
            texCoord[1].x = point[kColumns].u;
            texCoord[1].y = point[kColumns].v;
            texCoord += 2;
            point++;
        }
    }
}

#define FADE_COLOR(self, goal, from)                                                                        \
    FadeByte((self)->mFrame, &(self)->mColor.r, &(self)->goal.r, &(self)->from.r, (self)->mFadeFrames);     \
    FadeByte((self)->mFrame, &(self)->mColor.g, &(self)->goal.g, &(self)->from.g, (self)->mFadeFrames);     \
    FadeByte((self)->mFrame, &(self)->mColor.b, &(self)->goal.b, &(self)->from.b, (self)->mFadeFrames);     \
    FadeByte((self)->mFrame, &(self)->mColor.a, &(self)->goal.a, &(self)->from.a, (self)->mFadeFrames)

#define HISS(self)                                                                                          \
    if ((self)->mIsHeard && !fn_80051BB0((self)->mVoice, 0, 0) && gPlayStopWait == 0) {                     \
        (self)->mVoice = SoundStartWith(kSoundGas, 63, NULL, 16, 0);                                        \
    }

static void PoisonGasUpdate(PoisonGas* self) {
    self->mFrame++;
    if (sGasFlags & kGasIsHere) {
        if (gPause == 0 && !(gGameStatus & kNoClock) && gFrames % self->mAirWait == 0) {
            s32 air, part;

            part = self->mAirPart;
            air = gState->mAir;
            if (gState->mItem == kGasMask) {
                part += self->mMaskHelps;
            }
            if (part > 0) {
                air -= gState->mMaxAir / part;
            }
            gState->mAir = air;
        }
        if (!(sGasFlags & kGasKills)) {
            gState->mAir = gState->mAir > 1 ? gState->mAir : 1;
        }
        if (gPause == 0 && !(gGameStatus & kNoClock) && gState->mAir <= 0 && !SnakeSharedHas(0x8000) &&
            gFrames % self->mLifeWait == 0) {
            gState->mAir = 0;
            lbl_8058093C -= self->mLifeLoss;
            if (lbl_8058093C + gState->mLife <= 0 && self->mDeadFunction != -1) {
                ScriptCall(self->mDeadFunction, NULL);
            }
        }
        if (sGasFlags & kGasColorNow) {
            self->mColor = self->mFull;
            sGasFlags &= ~kGasColorNow;
        }
        FADE_COLOR(self, mFull, mClear);
    }
    if (sGasFlags & kGasClears) {
        if (fn_80051BB0(self->mVoice, 0, 0)) {
            fn_800516D4(kSoundGas, kSoundGas, 2, self->mFadeFrames, 0, 3);
            self->mVoice = 0;
        }
        FADE_COLOR(self, mClear, mFull);
    }
    if (sGasFlags & kGasIsHere || sGasFlags & kGasClears) {
        if ((!AlarmMakesGas() && !(sGasFlags & kGasOn)) || sGasFlags & kGasStop) {
            if (self->mClearFrames - self->mClearFrame < 0) {
                sGasFlags &= ~kGasIsHere;
                sGasFlags |= kGasClears;
                if (self->mClearFrames - self->mClearFrame <= -self->mFadeFrames) {
                    if (fn_80051BB0(self->mVoice, 0, 0)) {
                        fn_800516D4(kSoundGas, kSoundGas, 2, 3, 0, 3);
                        self->mVoice = 0;
                    }
                    sGasFlags &= ~(kGasIsHere | kGasClears);
                    gState->x15c4_ = 0;
                }
            }
            self->mClearFrame++;
        } else {
            sGasFlags &= ~kGasClears;
            sGasFlags |= kGasIsHere;
            self->mClearFrame = 1;
            HISS(self);
        }
    } else if ((AlarmMakesGas() || sGasFlags & kGasOn) && !(sGasFlags & kGasStop) && sGasFlags & kGasShows) {
        HISS(self);
        gState->x15c4_ = 1;
        sGasFlags &= ~kGasClears;
        sGasFlags |= kGasIsHere;
        self->mClearFrame = 1;
    }
    switch (self->mRipple) {
    case kRippleWaits:
        RippleWait(self);
        break;
    case kRippleGrows:
        RippleGrow(self);
        break;
    case kRippleIsFull:
        RippleRun(self);
        break;
    case kRippleEnds:
        self->mRipple = kRippleWaits;
        RippleWait(self);
        break;
    }
    RippleCopyPoints(self);
}

/* Where the points take their colors from now. */
#define PLACE_POINT(self, point)                                                                            \
    dx = (point)->mStrength * (__abs((point)->mPhaseX) - 128) / (self)->mWidth;                             \
    dy = (point)->mStrength * (__abs((point)->mPhaseY) - 128) / (self)->mWidth;                             \
    x = 256.0f + (point)->x + dx;                                                                           \
    y = 224.0f + (point)->y + dy;                                                                           \
    x = ClampBetween(x, 511.5f, 0.5f);                                                                      \
    y = ClampBetween(y, 447.5f, 0.5f);                                                                      \
    (point)->u = 4096.0f * x / 512.0f;                                                                      \
    (point)->v = 4096.0f * y / 448.0f;                                                                      \
    (point)->r = 255;                                                                                       \
    (point)->g = 255;                                                                                       \
    (point)->b = 255

#define TURN_PHASES(point, step)            \
    (point)->mPhaseX += step;               \
    (point)->mPhaseY += step;               \
    if ((point)->mPhaseX > 515) {           \
        (point)->mPhaseX -= 1030;           \
    }                                       \
    if ((point)->mPhaseY > 515) {           \
        (point)->mPhaseY -= 1030;           \
    }

static void RippleMove(PoisonGas* self) {
    GasPoint* point = self->mPoints;
    s32 i;

    for (i = 0; i < kPoints; i++) {
        f32 x, y, dx, dy;

        TURN_PHASES(point, 12);
        PLACE_POINT(self, point);
        point->a = (s8)(s32)(255.0f * point->mStrength);
        point++;
    }
}

/* The same while nothing moves. */
static void RippleStand(PoisonGas* self) {
    GasPoint* point = self->mPoints;
    s32 i;

    for (i = 0; i < kPoints; i++) {
        f32 x, y, dx, dy;

        PLACE_POINT(self, point);
        point++;
    }
}

/* Changes how much it wavers: 0: more, 1: to 1 (it is never less), 2: less, from one side to the other. 1: all points are there */
static s32 RippleChange(PoisonGas* self, s32 kind) {
    GasPoint* point = self->mPoints;
    s32 i;
    s32 done = 0;

    switch (kind) {
    case 0:
        for (i = 0; i < kPoints; i++) {
            point->mStrength += 0.075f + 0.05f * Random01();
            TURN_PHASES(point, 6);
            if (point->mStrength > 1.0f) {
                done++;
                point->mStrength = 1.0f;
            }
            point++;
        }
        break;
    case 1:
        for (i = 0; i < kPoints; i++) {
            point->mStrength -= 0.05f * Random01();
            if (point->mStrength < 1.0f) {
                point->mStrength = 1.0f;
                done++;
            }
            point++;
        }
        break;
    case 2: {
        f32 wayX = self->mWayX * (42.667f * self->mRippleFrame);
        f32 wayY = self->mWayY * (42.667f * self->mRippleFrame);
        f32 fromX = self->mFromX;
        f32 fromY = self->mFromY;

        self->mRippleFrame++;
        for (i = 0; i < kPoints; i++) {
            f32 x, y;

            if (wayX < 0.0001f && -0.0001f < wayX) {
                x = 0.0f;
            } else {
                x = (point->x - fromX) / wayX;
            }
            if (wayY < 0.0001f && -0.0001f < wayY) {
                y = 0.0f;
            } else {
                y = (point->y - fromY) / wayY;
            }
            if (x + y <= 1.0f) {
                point->mStrength -= 0.05f;
                if (point->mStrength < 0.0f) {
                    point->mStrength = 0.0f;
                    done++;
                }
            }
            point++;
        }
        break;
    }
    }
    return done == kPoints;
}

/* What the gas asks of the picture: 0: nothing, 1: it is here, 3: it goes or is gone. */
static s32 RippleAsk(PoisonGas* self) {
    s32 result = 0;

    if (sGasFlags & kGasIsHere) {
        result = 1;
    }
    if (sGasFlags & kGasClears || !(sGasFlags & kGasIsHere)) {
        TransformSet(&gChannels[kChannelMain].mView);
        TransformDirections(&gChannels[kChannelMain].mCamera.mRow[1], (Vec4*)&self->mWayX, 1);     /* mFromX and Y are written, too */
        self->mFromX = -256.0f * self->mWayX;
        self->mFromY = -256.0f * self->mWayY;
        result = 3;
    }
    return result;
}

#define RIPPLE_HIDE(self) ((self)->mRippleDraw->mFlags |= kDrawCallNotIn)
#define RIPPLE_SHOW(self) ((self)->mRippleDraw->mFlags &= ~kDrawCallNotIn)

static void RippleRun(PoisonGas* self) {
    if (GameStatus(0x4000) || HudFlagsGet(0x700)) {
        if (self->mRippleFlags & kWasHidden) {
            RIPPLE_HIDE(self);
        }
        self->mRippleFlags |= kWasHidden;
        RippleStand(self);
    } else if (gPause & 2) {
        RIPPLE_SHOW(self);
        RippleStand(self);
    } else {
        self->mRippleFlags &= ~kWasHidden;
        RIPPLE_SHOW(self);
        if (RippleAsk(self) == 3) {
            self->mRipple++;
            self->mRippleFrame = 0;
        }
        RippleMove(self);
    }
}

static void RippleWait(PoisonGas* self) {
    if (self->mRippleFrame++ == 0) {
        RIPPLE_HIDE(self);
    }
    if (RippleAsk(self) == 1) {
        RIPPLE_SHOW(self);
        self->mRipple++;
        self->mRippleFrame = 0;
    }
}

static void RippleGrow(PoisonGas* self) {
    if (GameStatus(0x4000) || HudFlagsGet(0x700)) {
        if (self->mRippleFlags & kWasHidden) {
            RIPPLE_HIDE(self);
        }
        self->mRippleFlags |= kWasHidden;
        RippleStand(self);
    } else if (gPause & 2) {
        RIPPLE_SHOW(self);
        RippleStand(self);
    } else {
        self->mRippleFlags &= ~kWasHidden;
        RIPPLE_SHOW(self);
        if (RippleAsk(self) == 3) {
            self->mRippleFrame = 0;
            self->mRipple = kRippleEnds;
        } else if (RippleChange(self, self->mRippleFrame)) {
            self->mRippleFrame++;
            self->mRippleFrame = 0;
            self->mRipple++;
        }
        RippleMove(self);
    }
}

static void PoisonGasEnd(PoisonGas* self) {
    sGasFlags = 0;
    gState->x15c4_ = 0;
    if (fn_80051BB0(self->mVoice, 0, 0)) {
        fn_800516D4(kSoundGas, kSoundGas, 2, 3, 0, 3);
        self->mVoice = 0;
    }
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    if (self->mRippleDraw != NULL) {
        DrawCallHide(self->mRippleDraw);
        DrawCallFree(self->mRippleDraw);
    }
    fn_7F2EA3DC(&self->mLists);
    fn_7F28EF58(&self->mDies);
}

/* Whether the gas has killed Snake. */
static s32 GasKilledSnake(SnakeActor* self) {
    if (gState->mAir <= 0 && lbl_8058093C + gState->mLife <= 0 && sGasFlags & kGasKills) {
        return 1;
    }
    return 0;
}

/* His act then: he falls. */
static void SnakeDiesOfGas(SnakeActor* self, s32 time) {
    s32 isLow = 0;
    s16 item = gState->mLastItem;

    if (item == kBox1 || item == kBox2 || item == kBox3 || item == kBox4 || self->xf40_ == 1 || self->xf40_ == 2) {
        isLow = 1;
    }
    if (time == 0) {
        self->xa80_ = 0;
        gWeaponChanged = 1;
        gState->mWeapon = 0;
        if (self->mWeapon != 0) {
            gState->mLastWeapon = self->mWeapon;
        }
        if (self->mWeaponActor != NULL) {
            ActorEndNowIfAlive(self->mWeaponActor);
            self->mWeaponActor = NULL;
        }
        SnakeSetMotionFile(self, 0xF7B1AF);
        SnakeEyesOff(self);
        SnakeSetUnhurt(self, 0);
        PlayOver(self);
        SnakeOwnSet(0x10000040000LL);
        SnakeSharedSet(0x8000);
        fn_7F290FF0(self);
        self->mDamage.mLife = 0;
        gPlayStopWait = 240;
        if (!(gSnakeStatus & 0x80)) {
            if (gSnakeStatus & 2) {
                SnakeSetMotion(self, 3, 0, 6);
                SoundPlayAt(kSoundDies, &self->mControl.mPosition, 1);
            } else if (isLow == 1) {
                SnakeSetMotion(self, 0, 0, 6);
            } else {
                SnakeSetMotion(self, 2, 0, 6);
            }
        } else {
            SoundPlayAt(kSoundDies, &self->mControl.mPosition, 1);
        }
    }
    SnakeSharedSet(0x8000);
    fn_7F290FF0(self);
    fn_7F2B3B08(self);
    if (!(gSnakeStatus & 0x80) && self->mBody.mMotion->mLayers->mFlags & 4) {
        SnakeSetMotionFile(self, 0xF7B1AF);
        if (isLow == 1) {
            SnakeSetMotion(self, 1, 0, -1);
        } else {
            SnakeSetMotion(self, 3, 0, -1);
        }
    }
}

s32 PoisonGasShowNow(char* at) {
    sGasFlags |= kGasColorNow;
    return 0;
}

s32 PoisonGasShow(char* at) {
    if (ScriptFind('o') != NULL) {
        at = ScriptMore();
        if (at != NULL) {
            sGasFlags = ScriptValue(at) ? sGasFlags | kGasShows : sGasFlags & ~kGasShows;
        }
    }
    return 0;
}

void PoisonGasKills(char* at) {
    if (ScriptFind('o') != NULL) {
        sGasFlags = ScriptNextNumber() ? sGasFlags | kGasKills : sGasFlags & ~kGasKills;
    }
}

s32 PoisonGasTurn(char* at) {
    if (ScriptFind('o') != NULL) {
        at = ScriptMore();
        if (at != NULL) {
            s32 value = ScriptValue(at);

            if (value == 1) {
                sGasFlags |= kGasOn;
                sGasFlags &= ~kGasStop;
            } else if (value == 0) {
                sGasFlags |= kGasStop | kGasClears;
                sGasFlags &= ~(kGasOn | kGasIsHere);
            } else if (value == 2) {
                sGasFlags &= ~kGasOn;
            }
        }
    }
    return 0;
}

static void PoisonGasDraw(void* data) {
    PoisonGas* self = data;

    if (self != NULL && self->mColor.a != 0) {
        GXSetZMode(1, 3, 0);
        fn_7F2EA944();
        fn_7F2EAEA0(0, 0, kWidth * 16, kHeight * 16, self->mColor);
    }
}

static void RippleDraw(void* data) {
    PoisonGas* self = data;
    void* picture;
    GXTexObj texture;

    if (self != NULL && self->mRippleIsOn) {
        DrawSetBlend(0x44);
        GXSetBlendMode(2, 1, 0, 3);
        GXSetTexCopySrc(0, 0, kWidth, kHeight);
        picture = fn_8004C3D0();
        if (picture != NULL) {
            fn_8004B588(4, 1);
            GXSetTexCopyDst(kWidth, kHeight, 6, 0);
            GXInitTexObj(&texture, picture, kWidth, kHeight, 6, 0, 0, 0);
        } else {
            picture = fn_8004C6F0();
            fn_8004B784(4, 0);
            GXSetTexCopyDst(kWidth, kHeight, 4, 0);
            GXInitTexObj(&texture, picture, kWidth, kHeight, 4, 0, 0, 0);
        }
        GXCopyTex(picture, 0);
        GXInitTexObjLOD(&texture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
        GXPixModeSync();
        GXLoadTexObj(&texture, 0);
        GXSetArray(9, self->mPlaces[gDrawBuffer], sizeof(ShortPair));
        GXSetArray(11, self->mColors[gDrawBuffer], sizeof(u32));
        GXSetArray(13, self->mTexCoords[gDrawBuffer], sizeof(ShortPair));
        DCStoreRangeNoSync(self->mPlaces[gDrawBuffer], sizeof(self->mPlaces[0]));
        DCStoreRangeNoSync(self->mColors[gDrawBuffer], sizeof(self->mColors[0]));
        DCStoreRangeNoSync(self->mTexCoords[gDrawBuffer], sizeof(self->mTexCoords[0]));
        PPCSync();
        fn_8004D870();
        fn_7F2EA6CC(&self->mLists);
        fn_8004D990();
    }
}

s32 SnakeHurtCommand(char* at) {
    if (ScriptFind('a') != NULL) {
        at = ScriptMore();
        if (at != NULL) {
            lbl_8058093C -= ScriptValue(at);
            if (gState->mLife < gState->mMaxLife / 3 && SnakeStatus(0x1000000, 0) == 0) {
                lbl_80580778 = 3;
            }
        }
    }
    return 0;
}

static void RippleMakeList(PoisonGas* self) {
    s32 k, i;
    s32 number = 0;
    DisplayLists* before = fn_7F2EA4A0(&self->mLists);

    GXClearVtxDesc();
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(11, 3);
    GXSetVtxDesc(13, 3);
    GXSetTevAlphaIn(0, 7, 7, 7, 5);
    GXSetTevColorIn(0, 15, 8, 10, 15);
    for (i = kStrips; --i >= 0;) {
        GXBegin(kGXTriangleStrip, 4, kStripPoints);
        for (k = kColumns; --k >= 0;) {
            GXPosition1x16(number);
            GXColor1x16(number);
            GXTexCoord1x16(number);
            GXPosition1x16(number + 1);
            GXColor1x16(number + 1);
            GXTexCoord1x16(number + 1);
            number += 2;
        }
        GXEnd();
    }
    fn_7F2EA688(&self->mLists, before);
}

static void RippleInitPoints(PoisonGas* self) {
    GasPoint* point = self->mPoints;
    s32 column, row;

    for (row = 0; row < kRows; row++) {
        for (column = 0; column < kColumns; column++) {
            s32 number;
            f32 a, b, c, d;

            point->x = -256.0f + 512.0f / 11.0f * column;
            point->y = -224.0f + 448.0f / 11.0f * row;
            if (column == kColumns - 1) {
                point->x = 256.0f;
            }
            if (row == kRows - 1) {
                point->y = 224.0f;
            }
            number = column + row * kColumns;
            point->mStrength = 0.0f;
            point->x8_ = -1;
            point->xa_ = -1;
            a = sinf(2.0f * kPi * number / 144.0f);
            b = sinf(3.5f * kPi * number / 144.0f);
            c = sinf(5.0f * kPi * number / 144.0f);
            d = sinf(6.6f * kPi * number / 144.0f);
            a *= a;
            c *= c;
            point->mPhaseX = 3.0f * (128.0f * a) + 128.0f * b;
            point->mPhaseY = 3.5f * (128.0f * c) + 0.5f * (128.0f * d);
            point->mScreenX = 16.0f * (256.0f + point->x);
            point->mScreenY = 16.0f * (224.0f + point->y);
            point->u = 4096.0f * (256.0f + point->x) / 512.0f;
            point->v = 4096.0f * (224.0f + point->y) / 448.0f;
            point->r = 255;
            point->g = 255;
            point->b = 255;
            point++;
        }
    }
}

static s32 RippleInit(PoisonGas* self, s32 r4, s32 r5) {
    DrawCall* call;

    self->mRippleFrame = 0;
    self->x196c_ = 128.0f;
    self->x1970_ = 128.0f;
    self->x1974_ = 160.0f;
    self->mWidth = 222.0f;
    self->mRippleIsOn = 1;
    self->mRippleDraw = call = DrawCallNew(0x31, 4, 143);
    if (call == NULL) {
        return -1;
    }
    DrawCallShow(call);
    if (sGasFlags & kGasIsHere) {
        self->mRipple = kRippleGrows;
        RIPPLE_SHOW(self);
    } else {
        self->mRipple = kRippleWaits;
        RIPPLE_HIDE(self);
    }
    DrawCallSet(call, RippleDraw, self);
    fn_7F2EA328(&self->mLists, 56);
    fn_7F2EA428(&self->mLists);
    RippleMakeList(self);
    RippleInitPoints(self);
    return 0;
}

/* An option's number: other when it has none. */
#define OPTION(letter, field, other)                        \
    if (ScriptFind(letter) != NULL) {                       \
        at = ScriptMore();                                  \
        field = at != NULL ? ScriptValue(at) : other;       \
    }

static s32 PoisonGasInit(PoisonGas* self, s32 name, s32 script) {
    char* at;

    self->mAirPart = 100;
    self->mAirWait = 1;
    self->mLifeLoss = 1;
    self->mLifeWait = 10;
    self->mMaskHelps = 1;
    self->mClearFrames = 0;
    self->mVoice = 0;
    self->mScript = script;
    self->mName = name;
    self->mFrame = 0;
    self->mClearFrame = 1;
    sGasFlags |= kGasShows | kGasKills;
    self->mClear.r = 0;
    self->mClear.g = 0;
    self->mClear.b = 0;
    self->mClear.a = 0;
    self->mColor.r = 0;
    self->mColor.g = 0;
    self->mColor.b = 0;
    self->mColor.a = 0;
    self->mFadeFrames = 300;
    OPTION('o', self->mAirPart, 100);
    OPTION('s', self->mAirWait, 1);
    OPTION('h', self->mLifeLoss, 1);
    OPTION('p', self->mLifeWait, 10);
    OPTION('m', self->mMaskHelps, 1);
    OPTION('t', self->mClearFrames, 0);
    OPTION('r', self->mFull.r, 0) else {
        self->mFull.r = 0;
    }
    OPTION('g', self->mFull.g, 255) else {
        self->mFull.g = 255;
    }
    OPTION('b', self->mFull.b, 0) else {
        self->mFull.b = 0;
    }
    OPTION('a', self->mFull.a, 0) else {
        self->mFull.a = 40;
    }
    self->mFullToo = self->mFull;
    if (ScriptFind('e') != NULL) {
        self->mDeadFunction = ScriptValue(ScriptMore());
    } else {
        self->mDeadFunction = -1;
    }
    if (ScriptFind('n') != NULL) {
        self->mIsHeard = 0;
    } else {
        self->mIsHeard = 1;
    }
    self->mDraw = DrawCallNew(0xE1, 4, 140);
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, PoisonGasDraw, self);
    fn_7F28EF3C(&self->mDies, SnakeDiesOfGas, GasKilledSnake);
    return 0;
}

void* NewPoisonGas(s32 name, s32 script) {
    PoisonGas* self = NULL;

    if (sGasFlags == 0) {
        self = ActorNew(10, 0x2000, sizeof(PoisonGas), 0);
        if (self != NULL) {
            ActorSetFuncs(self, (ActorFunc)PoisonGasUpdate, (ActorFunc)PoisonGasEnd);
            self->mActor.mFlags |= 0x80;
            self->mActor.mSibling = NULL;
            self->mActor.mOwner = NULL;
            self->mActor.mChild = NULL;
            self->mActor.mMessage = ActorDefaultMessage;
            if (PoisonGasInit(self, name, script) < 0) {
                ActorEnd(self);
                return NULL;
            }
            if (RippleInit(self, 0, 0) < 0) {
                ActorEnd(self);
                return NULL;
            }
        }
    }
    return self;
}
