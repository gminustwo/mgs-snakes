#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Game/LiquidFight.h"
#include "Game/SnakeActor.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* What Liquid decides in the fist fight on Metal Gear Rex. The fight has three phases, by what is left of his life; each has a function for
 * every state (mState), and that has one for every step (mStep):
 *
 *   state 1: stands and watches Snake      3: walks somewhere, or waits there      5: attacks
 *         2: keeps away, or comes close    4: was hit                              6: is beaten
 *
 * A step sets mCommand and mWay for LiquidMoves.c, counts mStepTime, and names the next state and step when it is done. What single steps
 * mean is mostly a guess, so they keep their addresses. */

enum {                              /* Liquid.mPhase, in the order they come */
    kPhaseBegin = 0,
    kPhaseStrong = 3,
    kPhaseHurt = 2,                 /* below 180 of 255 */
    kPhaseWeak = 4                  /* below 64 */
};

enum {                              /* gSnakeStatus, guesses */
    kSnakeAims = 0x20,              /* these two: his stance */
    kSnakeStance = 0x30,
    kSnakeStrikes = 0x100,
    kSnakeFell = 0x600,
    kSnakeHangs = 0x1000            /* on the edge */
};

/* one more weapon that counts as a hit, next to kHitBlow and kHitKick */
#define kHitOther 0x8000

/* Two places to walk to one after the other, by the side of the place he is at: the one way round and the other. */
static Vec4 sPaths[4][2] = {
    {{2625.0f, 12000.0f, 2125.0f}, {-625.0f, 12000.0f, 1875.0f}},
    {{2625.0f, 12000.0f, 625.0f}, {-625.0f, 12000.0f, 875.0f}},
    {{1375.0f, 12000.0f, 2125.0f}, {4625.0f, 12000.0f, 1875.0f}},
    {{1375.0f, 12000.0f, 625.0f}, {4625.0f, 12000.0f, 875.0f}}
};
static Vec4 sPathsBack[4][2] = {
    {{4625.0f, 12000.0f, 1625.0f}, {2625.0f, 12000.0f, 575.0f}},
    {{4625.0f, 12000.0f, 1125.0f}, {2625.0f, 12000.0f, 2175.0f}},
    {{-625.0f, 12000.0f, 1625.0f}, {1375.0f, 12000.0f, 575.0f}},
    {{-625.0f, 12000.0f, 1125.0f}, {1375.0f, 12000.0f, 2175.0f}}
};
/* the corners: near the edge, and out on it */
static Vec4 sCorners[4][2] = {
    {{3250.0f, 12000.0f, 2500.0f}, {4750.0f, 12000.0f, 2250.0f}},
    {{3250.0f, 12000.0f, 750.0f}, {4750.0f, 12000.0f, 250.0f}},
    {{500.0f, 12000.0f, 2500.0f}, {-1000.0f, 12000.0f, 2250.0f}},
    {{500.0f, 12000.0f, 750.0f}, {-1000.0f, 12000.0f, -250.0f}}
};
/* what he says while he walks round Snake, and while he watches him */
static s32 sTauntLines[4] = {14, 15, 6, 5};
static s32 sWatchLines[2] = {6, 2};

static s32 sTaunt;                  /* 80561910  the next ones */
static s32 sWatch;                  /* 80561914 */
static s32 sTalkTime;               /* 80561918  frames of this phase */
static s32 sSaidFirst;              /* 8056191C */
static s32 sSaidHang;               /* 80561920  0: not yet, 1: is due, 2: until Snake is up again */
static s32 sSaidFell;               /* 80561924  the same */
static s32 sTalkHits;               /* 80561928  counts the times he was hit */
static s32 sSnakeStood;             /* 8056192C  one for each phase: Snake's stance when the attack began */
static s32 sSnakeStood2;            /* 80561930 */
static s32 sSnakeStood3;            /* 80561934 */

static void LiquidTakeGoal(Liquid* self) {
    self->mGoal.x = self->mPath[self->mPathAt].x;
    self->mGoal.y = self->mPath[self->mPathAt].y;
    self->mGoal.z = self->mPath[self->mPathAt].z;
}

static void LiquidTakeCorner(Liquid* self, s32 corner, s32 out) {
    self->mGoal = sCorners[corner][out];
}

/* 1: he is there. Otherwise he goes on. */
static s32 LiquidAtGoal(Liquid* self, s32 range) {
    Vec4 way;
    s32 x, z;

    way.x = self->mGoal.x - self->mControl.mPosition.x;
    way.z = self->mGoal.z - self->mControl.mPosition.z;
    x = way.x;
    z = way.z;
    if (x > -range && x < range && z > -range && z < range) {
        return 1;
    }
    self->mWay = VecYaw(&way);
    return 0;
}

/* Which quarter of the place that is; -1: the middle, but by a mistake in the numbers nothing is there. */
static s32 QuarterOf(Vec4* at) {
    if (at->x > -1125.0f && at->x < 4875.0f && at->z > 2675.0f && at->z < 75.0f) {
        return -1;
    }
    if (at->x > 1750.0f) {
        return at->z > 1250.0f ? 0 : 1;
    }
    return at->z > 1250.0f ? 2 : 3;
}

/* The same, 4: on the part behind. */
static s32 AreaOf(Vec4* at) {
    if (at->z > 3600.0f) {
        return 4;
    }
    if (at->x > 1750.0f) {
        return at->z > 1250.0f ? 0 : 1;
    }
    return at->z > 1250.0f ? 2 : 3;
}

/* From that corner, with Snake in that direction: 1: one way round, 0: the other. */
static s32 CornerSide(s32 corner, s32 yaw) {
    s32 side = 0;

    switch (corner) {
    case 0:
        if (yaw > 0x200 && yaw < 0xA00) {
            side = 1;
        } else {
            side = 0;
        }
        break;
    case 1:
        if (yaw > 0x600 && yaw < 0xE00) {
            side = 1;
        } else {
            side = 0;
        }
        break;
    case 2:
        if (yaw > 0x600 && yaw < 0xE00) {
            side = 0;
        } else {
            side = 1;
        }
        break;
    case 3:
        if (yaw > 0x200 && yaw < 0xA00) {
            side = 0;
        } else {
            side = 1;
        }
        break;
    case 4:
        if (yaw < 0x800) {
            side = 1;
        } else {
            side = 0;
        }
        break;
    }
    return side;
}

/* The corner to go to, for each one he may be at: by Snake's area and direction. */
static s32 CornerFrom0(s32 snake, s32 yaw) {
    s32 corner = 2;

    switch (snake) {
    case 0:
        if (yaw > 0x200 && yaw < 0xA00) {
            corner = 2;
        } else {
            corner = 1;
        }
        break;
    case 1:
        corner = 2;
        break;
    case 2:
        corner = 1;
        break;
    case 3:
        corner = 0;
        break;
    case 4:
        corner = 1;
        break;
    }
    return corner;
}

static s32 CornerFrom1(s32 snake, s32 yaw) {
    s32 corner = 3;

    switch (snake) {
    case 0:
        corner = 3;
        break;
    case 1:
        if (yaw > 0x600 && yaw < 0xE00) {
            corner = 0;
        } else {
            corner = 3;
        }
        break;
    case 2:
        corner = 1;
        break;
    case 3:
        corner = 0;
        break;
    case 4:
        corner = 1;
        break;
    }
    return corner;
}

static s32 CornerFrom2(s32 snake, s32 yaw) {
    s32 corner = 3;

    switch (snake) {
    case 0:
        corner = 3;
        break;
    case 1:
        corner = 2;
        break;
    case 2:
        if (yaw > 0x600 && yaw < 0xE00) {
            corner = 0;
        } else {
            corner = 3;
        }
        break;
    case 3:
        corner = 0;
        break;
    case 4:
        corner = 3;
        break;
    }
    return corner;
}

static s32 CornerFrom3(s32 snake, s32 yaw) {
    s32 corner = 3;

    switch (snake) {
    case 0:
        corner = 3;
        break;
    case 1:
        corner = 2;
        break;
    case 2:
        corner = 1;
        break;
    case 3:
        if (yaw > 0x200 && yaw < 0xA00) {
            corner = 2;
        } else {
            corner = 1;
        }
        break;
    case 4:
        corner = 3;
        break;
    }
    return corner;
}

static s32 CornerFrom4(s32 snake, s32 yaw) {
    if (gFrames % 2) {
        return 1;
    }
    return 3;
}

static s32 LiquidChooseCorner(Liquid* self) {
    s32 here = AreaOf(&self->mControl.mPosition);
    s32 corner = AreaOf(&gSnakePosition);

    switch (here) {
    case 0:
        corner = CornerFrom0(corner, self->mSnakeYaw);
        break;
    case 1:
        corner = CornerFrom1(corner, self->mSnakeYaw);
        break;
    case 2:
        corner = CornerFrom2(corner, self->mSnakeYaw);
        break;
    case 3:
        corner = CornerFrom3(corner, self->mSnakeYaw);
        break;
    case 4:
        corner = CornerFrom4(corner, self->mSnakeYaw);
        break;
    }
    return corner;
}

/* The path that begins closer to that place. */
static Vec4* PathNear(s32 quarter, Vec4* at) {
    s32 distance = PSVECDistance(sPaths[quarter], at);
    s32 back = PSVECDistance(sPathsBack[quarter], at);

    if (distance < back) {
        return sPaths[quarter];
    }
    return sPathsBack[quarter];
}

/* 1: he stands at the edge. */
static s32 IsAtEdge(Vec4* at) {
    if (at->x < -1375.0f) {
        return 1;
    }
    if (at->x > 5025.0f) {
        return 1;
    }
    if (at->z < 75.0f) {
        return 1;
    }
    return at->z > 2475.0f;
}

/* The next line of one of two lists. */
static void LiquidTaunt(Liquid* self, s32 list) {
    switch (list) {
    case 2:
        break;
    case 0:
        if (self->mOverTime == 0) {
            SpeechAddVoice(self->mVoices[sTauntLines[sTaunt]]);
            if (sTaunt == 1 || sTaunt == 2) {
                SpeechAddText(self->mTexts[sTauntLines[sTaunt]]);
            }
        }
        sTaunt++;
        if (sTaunt >= 4) {
            sTaunt = 0;
        }
        break;
    case 1:
        if (self->mOverTime == 0) {
            SpeechAddVoice(self->mVoices[sWatchLines[sWatch]]);
            SpeechAddText(self->mTexts[sWatchLines[sWatch]]);
        }
        sWatch++;
        if (sWatch >= 2) {
            sWatch = 0;
        }
        break;
    }
}

/* What he says in the second phase. */
static void LiquidTalkHurt(Liquid* self) {
    if (sTalkTime == 0) {
        sSaidFirst = 0;
        sSaidHang = 0;
        sSaidFell = 0;
        sTalkHits = 0;
    }
    if (sSaidFirst == 0 && sTalkTime > 60 && !SpeechPlays()) {
        if (self->mOverTime == 0) {
            SpeechAddVoice(self->mVoices[13]);
            SpeechAddText(self->mTexts[13]);
        }
        sSaidFirst++;
    }
    switch (sSaidHang) {
    case 0:
        if (gSnakeStatus & kSnakeHangs) {
            sSaidHang = 1;
        }
        break;
    case 1:
        if (!SpeechPlays()) {
            switch ((s32)self->mControl.mPosition.y % 2) {
            case 0:
                if (self->mOverTime == 0) {
                    SpeechAddVoice(self->mVoices[1]);
                    SpeechAddText(self->mTexts[1]);
                }
                break;
            case 1:
                break;
            }
            sSaidHang = 2;
        } else {
            sSaidHang = 2;
        }
        break;
    case 2:
        if (!(gSnakeStatus & kSnakeHangs)) {
            sSaidHang = 0;
        }
        break;
    }
    switch (sSaidFell) {
    case 0:
        if (SnakeStatus(kSnakeFell, 0)) {
            sSaidFell = 1;
        }
        break;
    case 1:
        if (!SpeechPlays()) {
            s32 which = (s32)self->mControl.mPosition.y % 4;

            if (self->mOverTime == 0) {
                switch (which) {
                case 0:
                    SpeechAddLater(self->mVoices[6], 45);
                    SpeechSetLaterText(self->mTexts[6]);
                    break;
                case 1:
                    SpeechAddLater(self->mVoices[2], 45);
                    SpeechSetLaterText(self->mTexts[2]);
                    break;
                }
            }
            sSaidFell = 2;
        } else {
            sSaidFell = 2;
        }
        break;
    case 2:
        if (!(gSnakeStatus & kSnakeFell)) {
            sSaidFell = 0;
        }
        break;
    }
    if (!SpeechPlays()) {
        s32 which = sTalkHits % 12;

        if (self->mOverTime == 0) {
            switch (which) {
            case 1:
                SpeechAddVoice(self->mVoices[5]);
                sTalkHits++;
                break;
            case 4:
                SpeechAddVoice(self->mVoices[15]);
                SpeechAddText(self->mTexts[15]);
                sTalkHits++;
                break;
            case 7:
                SpeechAddVoice(self->mVoices[14]);
                sTalkHits++;
                break;
            case 10:
                SpeechAddVoice(self->mVoices[2]);
                SpeechAddText(self->mTexts[2]);
                sTalkHits++;
                break;
            }
        }
    }
    sTalkTime++;
}

/* And in the last one. */
static void LiquidTalkWeak(Liquid* self) {
    if (sTalkTime == 0) {
        sSaidFirst = 0;
        sSaidHang = 0;
        sSaidFell = 0;
        sTalkHits = 0;
    }
    if (sSaidFirst == 0 && sTalkTime > 30 && !SpeechPlays()) {
        if (self->mOverTime == 0) {
            SpeechAddVoice(self->mVoices[13]);
            SpeechAddText(self->mTexts[13]);
        }
        sSaidFirst++;
    }
    switch (sSaidHang) {
    case 0:
        if (gSnakeStatus & (kSnakeHangs | 0x400)) {
            sSaidHang = 1;
        }
        break;
    case 1:
        if (!SpeechPlays()) {
            s32 which = (s32)self->mControl.mPosition.y % 2;

            if (self->mOverTime == 0) {
                switch (which) {
                case 0:
                    SpeechAddVoice(self->mVoices[4]);
                    SpeechAddText(self->mTexts[4]);
                    break;
                case 1:
                    SpeechAddVoice(self->mVoices[7]);
                    SpeechAddText(self->mTexts[7]);
                    break;
                }
            }
            sSaidHang = 2;
        } else {
            sSaidHang = 2;
        }
        break;
    case 2:
        if (!(gSnakeStatus & (kSnakeHangs | 0x400))) {
            sSaidHang = 0;
        }
        break;
    }
    sTalkTime++;
}

/* 1: he was hit and goes over to state 4. One for each phase; blows he takes make him strike back unless there were three in a row. */
static s32 LiquidHitHurt(Liquid* self) {
    if ((self->mHitKind & kHitBlow) || (self->mHitKind & kHitKick) || (self->mHitKind & kHitOther)) {
        if ((self->mHitKind & kHitKick) || self->mWasBeaten) {
            self->mStrikesBack = 0;
        } else {
            self->mStrikesBack = 1;
        }
        self->mState = 4;
        self->mStep = 29;
        self->mHitKind = 0;
        return 1;
    }
    return 0;
}

static s32 LiquidHitStrong(Liquid* self) {
    if ((self->mHitKind & kHitBlow) || (self->mHitKind & kHitKick) || (self->mHitKind & kHitOther)) {
        self->mState = 4;
        self->mStep = 29;
        self->mHitKind = 0;
        return 1;
    }
    return 0;
}

static s32 LiquidHitWeak(Liquid* self) {
    if ((self->mHitKind & kHitBlow) || (self->mHitKind & kHitKick) || (self->mHitKind & kHitOther)) {
        if ((self->mHitKind & kHitKick) || self->mWasBeaten) {
            self->mStrikesBack = 0;
        } else {
            self->mStrikesBack = 1;
        }
        self->mState = 4;
        self->mStep = 29;
        self->mHitKind = 0;
        return 1;
    }
    return 0;
}

/* The steps of state 1. */
static void fn_7F0D73D8(Liquid* self) {
    self->mCommand = 5;
    self->mWay = self->mSnakeYaw;
    if (self->mStepTime > 180) {
        self->mStep = 3;
        self->mTries = 0;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D741C(Liquid* self) {
    self->mCommand = 5;
    self->mWay = self->mSnakeYaw;
    if (gSnakeStatus & kSnakeHangs) {
        self->mStepTime = 0;
    }
    if ((gSnakeStatus & kSnakeHangs) && lbl_80580B64->mGrip < lbl_80580B64->mFullGrip / 2) {
        self->mState = 3;
        self->mStep = 17;
        self->mFrames = 0;
        self->mStepTime = 0;
        self->x858_ = 0;
        return;
    }
    if (self->mStepTime > 180 || self->mSnakeDistance < 3000) {
        self->mState = 2;
        self->mStep = 8;
        self->mTries = 0;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D751C(Liquid* self) {
    self->mCommand = 3;
    self->mWay = self->mSnakeYaw;
    if (self->mSnakeDistance < 2000) {
        if (self->mStrikesBack) {
            self->mStep = 7;
            self->mStepTime = 0;
            self->mNearTime = 0;
            self->mTries++;
            return;
        }
        self->mNearTime++;
    } else {
        self->mNearTime = 0;
    }
    if (self->mNearTime > 15 || self->mSnakeDistance < 500) {
        self->mState = 3;
        self->mStep = 14;
        self->mStepTime = 0;
        self->mNearTime = 0;
        self->mTries++;
        return;
    }
    if (self->mStepTime > 300) {
        self->mState = 2;
        self->mStep = 8;
        self->mStepTime = 0;
        self->mNearTime = 0;
        self->mTries++;
        return;
    }
    if (self->mStepTime > 150) {
        if (self->mStepTime == 160) {
            LiquidTaunt(self, 1);
        }
        self->mCommand = 4;
    }
    self->mStepTime++;
}

static void fn_7F0D7654(Liquid* self) {
    self->mCommand = 8;
    self->mWay = self->mSnakeYaw;
    if (self->mSnakeDistance < 1000) {
        self->mState = 2;
        if (CornerSide(self->mCorner, self->mSnakeYaw) == 0) {
            self->mStep = 10;
        } else {
            self->mStep = 11;
        }
        self->mStepTime = 0;
        return;
    }
    if (gSnakeStatus & kSnakeStrikes) {
        self->mState = 2;
        self->mStep = 33;
        self->mStepTime = 0;
        self->mFrames = 0;
        self->x858_ = 0;
        return;
    }
    if (self->mStepTime > 90) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D7754(Liquid* self) {
    if ((gSnakeStatus & kSnakeHangs) && gState->mLife > 40) {
        self->mState = 3;
        self->mStep = 17;
        self->mFrames = 0;
        self->mStepTime = 0;
        self->x858_ = 0;
        return;
    }
    self->mCommand = 5;
    if (self->mFrames > 15) {
        if (self->mTries % 4 == 0) {
            self->mState = 2;
            self->mStep = 8;
        } else {
            self->mState = 5;
            self->mStep = 20;
        }
        self->mTries++;
        self->mFrames = 0;
        self->mStepTime = 0;
        self->x858_ = 0;
        return;
    }
    if (self->mSnakeDistance < 500) {
        self->mTries++;
        self->mState = 5;
        self->mStep = 22;
        self->mFrames = 0;
        self->mStepTime = 0;
        self->x858_ = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D7874(Liquid* self) {
    self->mCommand = 3;
    self->mWay = self->mSnakeYaw;
    if (!(gSnakeStatus & kSnakeHangs)) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

/* The steps of state 5 that choose an attack, by the difficulty and by what Snake does. */
static void fn_7F0D78DC(Liquid* self) {
    s32 time;

    self->mCommand = 5;
    self->mWay = self->mSnakeYaw;
    switch (gState->mDifficulty) {
    case 30:
        time = 8;
        break;
    case 40:
    case 50:
        time = 2;
        break;
    default:
        time = 10;
        break;
    }
    if (self->mStepTime == time) {
        if (gSnakeStatus & kSnakeStance) {
            sSnakeStood = 1;
        } else {
            sSnakeStood = 0;
        }
    }
    switch (gState->mDifficulty) {
    case 30:
        time = 12;
        break;
    case 40:
    case 50:
        time = 5;
        break;
    default:
        time = 15;
        break;
    }
    if (self->mStepTime > time) {
        if (self->mSnakeDistance < 1000) {
            if (gSnakeStatus & kSnakeAims) {
                self->mStep = 27;
            } else if (sSnakeStood) {
                self->mStep = 26;
            } else if (self->mSnakeDistance > 1000) {
                self->mStep = 25;
            } else if ((s32)self->mControl.mPosition.y % 2) {
                self->mStep = 25;
            } else {
                self->mStep = 28;
            }
        } else if (!(gSnakeStatus & kSnakeStance)) {
            self->mStep = 20;
        } else {
            self->mState = 2;
            self->mStep = 8;
        }
        self->mFrames = 0;
        self->mStepTime = 0;
        self->mTries = 0;
    } else if (self->mTries > 1 && (gSnakeStatus & kSnakeStrikes)) {
        self->mStep = 16;
        self->mStepTime = 0;
        self->mFrames = 0;
        self->x858_ = 0;
    } else {
        self->mStepTime++;
    }
}

static void fn_7F0D7B4C(Liquid* self) {
    self->mCommand = 5;
    self->mWay = self->mSnakeYaw;
    if (self->mStepTime == 20) {
        if (gSnakeStatus & kSnakeStance) {
            sSnakeStood2 = 1;
        } else {
            sSnakeStood2 = 0;
        }
    }
    if (self->mStepTime > 40) {
        if (gSnakeStatus & kSnakeAims) {
            self->mStep = 27;
        } else if (sSnakeStood2) {
            self->mStep = 26;
        } else if (self->mSnakeDistance > 1000) {
            self->mStep = 25;
        } else {
            self->mStep = 28;
        }
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    if (gSnakeStatus & kSnakeStrikes) {
        self->mStep = 16;
        self->mStepTime = 0;
        self->mFrames = 0;
        self->x858_ = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D7C98(Liquid* self) {
    self->mCommand = 5;
    self->mWay = self->mSnakeYaw;
    if (self->mStepTime == 3) {
        if (gSnakeStatus & kSnakeStance) {
            sSnakeStood3 = 1;
        } else {
            sSnakeStood3 = 0;
        }
    }
    if (self->mStepTime > 8) {
        if (self->mSnakeDistance < 1000) {
            if (gSnakeStatus & kSnakeAims) {
                self->mStep = 27;
            } else if (sSnakeStood3) {
                self->mStep = 26;
            } else {
                self->mStep = 22;
            }
        } else if (!(gSnakeStatus & kSnakeStance)) {
            self->mStep = 20;
        }
        self->mFrames = 0;
        self->mStepTime = 0;
        self->mTries = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D7DD0(Liquid* self) {
    self->mCommand = 8;
    if (!(gSnakeStatus & kSnakeStrikes)) {
        self->mStepTime++;
    }
    if (self->mStepTime > 4) {
        if (self->mSnakeDistance > 1000) {
            self->mStep = 25;
        } else {
            self->mStep = 28;
        }
        self->mStepTime = 0;
    }
}

static void fn_7F0D7E4C(Liquid* self) {
    self->mCommand = 8;
    if (!(gSnakeStatus & kSnakeStrikes)) {
        self->mStepTime++;
    }
    if (self->mStepTime > 4) {
        self->mState = 5;
        self->mStep = 18;
        self->mStepTime = 0;
    }
}

static void fn_7F0D7EB8(Liquid* self) {
    if (self->mStepTime == 0) {
        self->mCommand = 25;
        self->mControl.mRotation.y = self->mSnakeYaw;
        self->mStepTime++;
        return;
    }
    if (self->mIsDone && self->mStepTime > 10) {
        if ((gSnakeStatus & kSnakeHangs) && gState->mLife > 40) {
            self->mState = 3;
            self->mStep = 17;
        } else {
            self->mState = 3;
            self->mStep = 14;
        }
        self->mFrames = 0;
        self->mStepTime = 0;
        self->x858_ = 0;
        return;
    }
    self->mCommand = 25;
    self->mStepTime++;
}

/* State 6: he goes down, and the script is told. */
static void fn_7F0D7F90(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 28;
        self->mStepTime++;
    }
}

static void fn_7F0D7FD4(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 1;
        self->mStep = 3;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 28;
        self->mStepTime++;
    }
}

static void fn_7F0D8018(Liquid* self) {
    if (self->mStepTime == 0 && self->x8f0_ != 0) {
        ScriptCall(self->x8f0_, NULL);
        self->x8f0_ = 0;
    }
    self->mCommand = 29;
    self->mStepTime++;
}

/* The steps of state 3: along a path to the other side, or to a corner. */
static void fn_7F0D807C(Liquid* self) {
    Vec4* at = &self->mControl.mPosition;
    s32 quarter;

    if (self->mStepTime == 0) {
        quarter = QuarterOf(at);
        if (quarter < 0) {
            self->mState = 1;
            self->mStep = 3;
            self->mFrames = 0;
            self->mStepTime = 0;
            return;
        }
        if ((s32)gSnakePosition.x % 2) {
            self->mPath = sPaths[quarter];
        } else {
            self->mPath = sPathsBack[quarter];
        }
        self->mPathAt = 0;
        LiquidTakeGoal(self);
    }
    if (LiquidAtGoal(self, 300)) {
        if (self->mPathAt == 0) {
            self->mPathAt++;
            LiquidTakeGoal(self);
        } else {
            self->mState = 1;
            self->mStep = 3;
            self->mFrames = 0;
            self->mStepTime = 0;
            return;
        }
    }
    self->mStepTime++;
}

static void fn_7F0D81A4(Liquid* self) {
    s32 corner;

    if (self->mStepTime == 0) {
        corner = LiquidChooseCorner(self);
        if (self->mTries % 3) {
            self->mStrikesBack = 0;
        } else {
            self->mStrikesBack = 1;
        }
        LiquidTakeCorner(self, corner, self->mStrikesBack);
        self->mCorner = corner;
    }
    if (self->mControl.mPosition.z > 3600.0f) {
        self->mWay = 0x800;
    } else if (LiquidAtGoal(self, 300)) {
        self->mState = 1;
        self->mStep = 3;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D827C(Liquid* self) {
    self->mWay = self->mSnakeYaw;
    if (self->mSnakeDistance < 1000) {
        self->mState = 5;
        self->mStep = 27;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D82BC(Liquid* self) {
    if (!(gSnakeStatus & kSnakeHangs)) {
        self->mState = 1;
        self->mStep = 3;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mWay = self->mSnakeYaw;
    if (self->mSnakeDistance < 1300) {
        self->mState = 5;
        self->mStep = 27;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D8344(Liquid* self) {
    Vec4* at = &self->mControl.mPosition;
    s32 quarter;

    if (self->mStepTime == 0) {
        quarter = QuarterOf(at);
        if (quarter < 0) {
            self->mState = 2;
            self->mStep = 9;
            self->mStepTime = 0;
            return;
        }
        self->mPath = PathNear(quarter, at);
        self->mPathAt = 0;
        LiquidTakeGoal(self);
    }
    if (LiquidAtGoal(self, 300)) {
        if (self->mPathAt == 0) {
            self->mPathAt++;
            LiquidTakeGoal(self);
        } else {
            self->mState = 2;
            self->mStep = 9;
            self->mStepTime = 0;
            return;
        }
    }
    self->mStepTime++;
}

/* The steps of state 2. */
static void fn_7F0D8420(Liquid* self) {
    if (self->mStepTime > 6 || !(gSnakeStatus & kSnakeStrikes)) {
        self->mState = 2;
        if (CornerSide(self->mCorner, self->mSnakeYaw) == 0) {
            self->mStep = 10;
        } else {
            self->mStep = 11;
        }
        self->mStepTime = 0;
        return;
    }
    self->mCommand = 9;
    self->mWay = self->mSnakeYaw;
    self->mStepTime++;
}

static void fn_7F0D84DC(Liquid* self) {
    s32 tries;
    s32 time;

    switch (gState->mDifficulty) {
    case 40:
    case 50:
        self->mCommand = 7;
        break;
    default:
        self->mCommand = 5;
        break;
    }
    self->mWay = self->mSnakeYaw;
    if (gSnakeStatus & kSnakeHangs) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime == 0) {
        switch (gState->mDifficulty) {
        case 30:
        case 40:
        case 50:
            tries = self->mTries + 2;
            break;
        default:
            tries = self->mTries + 1;
            break;
        }
        if ((s32)self->mControl.mPosition.y % tries > 0 || tries > 2) {
            self->mState = 5;
            self->mStep = 18;
            self->mFrames = 0;
            self->mStepTime = 0;
            return;
        }
    }
    switch (gState->mDifficulty) {
    case 30:
        time = 3;
        break;
    case 40:
    case 50:
        time = 1;
        break;
    default:
        time = 5;
        break;
    }
    if (self->mStepTime > time) {
        if ((s32)gSnakePosition.y % 2) {
            self->mStep = 10;
        } else {
            self->mStep = 11;
        }
        self->mTries++;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D86C8(Liquid* self) {
    if (self->mIsDone) {
        self->mStep = 12;
        self->mStepTime = 0;
    } else {
        self->mCommand = 14;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D8708(Liquid* self) {
    if (self->mStepTime > 10) {
        self->mState = 5;
        self->mStep = 25;
        self->mStepTime = 0;
    } else {
        self->mCommand = 10;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D8750(Liquid* self) {
    if (self->mIsDone) {
        self->mStep = 12;
        self->mStepTime = 0;
    } else {
        self->mCommand = 15;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D8790(Liquid* self) {
    if (self->mStepTime > 10) {
        self->mState = 5;
        self->mStep = 25;
        self->mStepTime = 0;
    } else {
        self->mCommand = 11;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D87D8(Liquid* self) {
    self->mCommand = 12;
    self->mWay = self->mSnakeYaw;
    if (self->mSnakeDistance < 2000) {
        self->mStep = 12;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D8818(Liquid* self) {
    self->mCommand = 12;
    self->mWay = self->mSnakeYaw;
    if (self->mSnakeDistance < 1500) {
        if (gFrames % 2) {
            self->mState = 3;
            self->mStep = 14;
        } else {
            self->mState = 5;
            self->mStep = 18;
        }
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D8894(Liquid* self) {
    self->mWay = self->mSnakeYaw;
    if (self->mSnakeDistance < 6000) {
        self->mCommand = 12;
    }
    if (gSnakeStatus & kSnakeStance) {
        if (self->mSnakeDistance < 1500) {
            self->mState = 5;
            self->mStep = 27;
            self->mFrames = 0;
            self->mStepTime = 0;
            return;
        }
    } else {
        if (self->mSnakeDistance < 1500) {
            self->mState = 5;
            self->mStep = 21;
            self->mFrames = 0;
            self->mStepTime = 0;
            return;
        }
    }
    if (self->mStepTime > 600) {
        self->mState = 1;
        self->mStep = 3;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D8968(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 1;
        self->mStep = 3;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 13;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D89B4(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 1;
        self->mStep = 3;
        self->mStepTime = 0;
    } else {
        self->mCommand = 13;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D89FC(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 1;
        self->mStep = 3;
        self->mStepTime = 0;
    } else {
        self->mCommand = 13;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

/* State 4: when he is up again, the phase may change. */
static void fn_7F0D8A44(Liquid* self) {
    s32 isHard;

    if (self->mIsDone || self->mStepTime > 60) {
        if (self->mLife < 64) {
            self->mPhase = kPhaseWeak;
            self->mState = 1;
            self->mStep = 3;
        } else {
            switch (gState->mDifficulty) {
            case 40:
            case 50:
                isHard = 1;
                break;
            default:
                isHard = 0;
                break;
            }
            if (self->mStrikesBack == 1 || isHard) {
                self->mState = 5;
                self->mStep = 28;
            } else if (IsAtEdge(&self->mControl.mPosition)) {
                self->mState = 3;
                self->mStep = 14;
            } else {
                self->mState = 2;
                self->mStep = 9;
            }
        }
        self->mStrikesBack = 0;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    if (self->mHitKind & kHitKick) {
        self->mStrikesBack = 0;
    }
    self->mStepTime++;
}

static void fn_7F0D8B88(Liquid* self) {
    if (self->mIsDone || self->mStepTime > 60) {
        sTalkHits++;
        if (self->mLife < 180) {
            sTalkTime = 0;
            self->mPhase = kPhaseHurt;
        }
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D8C00(Liquid* self) {
    if (self->mIsDone || self->mStepTime > 60) {
        if (self->mStrikesBack == 1) {
            self->mState = 5;
            self->mStep = 22;
        } else if (IsAtEdge(&self->mControl.mPosition)) {
            self->mState = 3;
            self->mStep = 14;
        } else {
            self->mState = 2;
            self->mStep = 9;
        }
        self->mStrikesBack = 0;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    if (self->mHitKind & kHitKick) {
        self->mStrikesBack = 0;
    }
    self->mStepTime++;
}

/* The attacks themselves: each until its motion has ended. */
static void fn_7F0D8CE0(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 23;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D8D2C(Liquid* self) {
    if (self->mIsDone) {
        if ((gSnakeStatus & kSnakeHangs) && gState->mLife > 40) {
            self->mState = 3;
            self->mStep = 17;
        } else {
            self->mState = 3;
            self->mStep = 14;
        }
        self->mFrames = 0;
        self->mStepTime = 0;
        self->x858_ = 0;
        return;
    }
    self->mCommand = 23;
    self->mWay = self->mSnakeYaw;
    self->mStepTime++;
}

static void fn_7F0D8DD8(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 23;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D8E24(Liquid* self) {
    if (self->mStepTime > 0 && self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 26;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D8E7C(Liquid* self) {
    if (self->mStepTime > 0 && self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 26;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D8ED4(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 26;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D8F20(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 3;
        self->mStep = 15;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 24;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D8F6C(Liquid* self) {
    if (self->mIsDone) {
        if (self->mSnakeDistance < 1000) {
            self->mState = 2;
            self->mStep = 9;
        } else {
            self->mState = 3;
            self->mStep = 15;
        }
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 20;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D8FD8(Liquid* self) {
    if (self->mStepTime > 0 && self->mIsDone) {
        self->mStep = 29;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 20;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D9028(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 1;
        self->mStep = 3;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 20;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D9074(Liquid* self) {
    if (self->mIsDone) {
        if (self->mSnakeDistance < 1000) {
            self->mState = 2;
            self->mStep = 9;
        } else {
            self->mState = 3;
            self->mStep = 15;
        }
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 19;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D90E0(Liquid* self) {
    if (self->mStepTime > 0 && self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 19;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D9138(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 1;
        self->mStep = 3;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 19;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D9184(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 18;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D91D0(Liquid* self) {
    if (self->mIsDone) {
        if (self->mSnakeDistance < 1000) {
            self->mState = 2;
            self->mStep = 9;
        } else {
            self->mState = 3;
            self->mStep = 15;
        }
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 18;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D923C(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 20;
        self->mStepTime++;
    }
}

static void fn_7F0D9280(Liquid* self) {
    if (self->mStepTime > 0 && self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 27;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D92D8(Liquid* self) {
    if (self->mStepTime > 0 && self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 27;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D9330(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 27;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D937C(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    if (SnakeActorPtr->mMotion->mLayers->mNumber == 19) {
        self->mState = 2;
        self->mStep = 9;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mCommand = 21;
    self->mWay = self->mSnakeYaw;
    self->mStepTime++;
}

static void fn_7F0D9408(Liquid* self) {
    if (self->mIsDone) {
        self->mStep = 29;
        self->mFrames = 0;
        self->mStepTime = 0;
    } else {
        self->mCommand = 21;
        self->mWay = self->mSnakeYaw;
        self->mStepTime++;
    }
}

static void fn_7F0D944C(Liquid* self) {
    if (self->mIsDone) {
        self->mState = 1;
        self->mStep = 3;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    if (SnakeActorPtr->mMotion->mLayers->mNumber == 19) {
        self->mState = 2;
        self->mStep = 9;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mCommand = 21;
    self->mWay = self->mSnakeYaw;
    self->mStepTime++;
}

static void fn_7F0D94D8(Liquid* self) {
    if (self->mIsDone) {
        self->mPhase = kPhaseStrong;
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mCommand = 30;
    self->mStepTime++;
}

static void fn_7F0D9520(Liquid* self) {
    s32 time;

    self->mCommand = 5;
    self->mWay = self->mSnakeYaw;
    switch (gState->mDifficulty) {
    case 30:
        time = 10;
        break;
    case 40:
        time = 5;
        break;
    case 50:
        time = 2;
        self->mCommand = 7;
        break;
    default:
        time = 15;
        break;
    }
    if (self->mStepTime > time) {
        self->mState = 2;
        self->mStep = 8;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void fn_7F0D95C0(Liquid* self) {
    if (self->mStepTime > 3) {
        if (gSnakeStatus & (kSnakeHangs | 0x200)) {
            LiquidTaunt(self, 0);
        }
        self->mState = 3;
        self->mStep = 14;
        self->mFrames = 0;
        self->mStepTime = 0;
        return;
    }
    self->mCommand = 3;
    self->mWay = self->mSnakeYaw;
    self->mStepTime++;
}

/* The states of the three phases: Hurt is the second one, Strong the first, Weak the last. */
static void LiquidWatchHurt(Liquid* self) {
    switch (self->mStep) {
    case 2:
        fn_7F0D73D8(self);
        break;
    case 3:
        fn_7F0D741C(self);
        break;
    }
    if (LiquidHitHurt(self)) {
        self->mFrames = 0;
        self->mStepTime = 0;
    }
}

static void LiquidWatchStrong(Liquid* self) {
    switch (self->mStep) {
    case 3:
        fn_7F0D751C(self);
        break;
    case 7:
        fn_7F0D7654(self);
        break;
    }
    if (LiquidHitStrong(self)) {
        self->mFrames = 0;
        self->mStepTime = 0;
    }
}

static void LiquidWatchWeak(Liquid* self) {
    switch (self->mStep) {
    case 3:
        fn_7F0D7754(self);
        break;
    case 2:
        fn_7F0D7874(self);
        break;
    case 16:
        fn_7F0D7E4C(self);
        break;
    }
    if (LiquidHitWeak(self)) {
        self->mFrames = 0;
        self->mStepTime = 0;
    }
}

static void LiquidEndHurt(Liquid* self) {
    switch (self->mStep) {
    case 30:
        fn_7F0D7F90(self);
        break;
    case 31:
        fn_7F0D8018(self);
        break;
    }
}

static void LiquidEndStrong(Liquid* self) {
    switch (self->mStep) {
    case 30:
        fn_7F0D7FD4(self);
        break;
    case 31:
        fn_7F0D8018(self);
        break;
    }
}

static void LiquidEndWeak(Liquid* self) {
    switch (self->mStep) {
    case 30:
        fn_7F0D7FD4(self);
        break;
    case 31:
        fn_7F0D8018(self);
        break;
    }
}

static void LiquidWalkHurt(Liquid* self) {
    switch (self->mStep) {
    case 14:
        fn_7F0D807C(self);
        break;
    case 15:
        fn_7F0D9520(self);
        break;
    case 17:
        fn_7F0D82BC(self);
        break;
    case 16:
        break;
    }
    if (LiquidHitHurt(self)) {
        self->mFrames = 0;
        self->mStepTime = 0;
    }
}

static void LiquidWalkStrong(Liquid* self) {
    switch (self->mStep) {
    case 14:
        fn_7F0D81A4(self);
        break;
    case 17:
        fn_7F0D827C(self);
        break;
    }
}

static void LiquidWalkWeak(Liquid* self) {
    switch (self->mStep) {
    case 14:
        fn_7F0D8344(self);
        break;
    case 17:
        fn_7F0D82BC(self);
        break;
    }
    if (LiquidHitWeak(self)) {
        self->mFrames = 0;
        self->mStepTime = 0;
    }
}

static void LiquidNearHurt(Liquid* self) {
    switch (self->mStep) {
    case 12:
        fn_7F0D84DC(self);
        break;
    case 10:
        fn_7F0D86C8(self);
        break;
    case 11:
        fn_7F0D8750(self);
        break;
    case 8:
        fn_7F0D87D8(self);
        break;
    case 9:
        fn_7F0D8968(self);
        break;
    }
    if (LiquidHitHurt(self)) {
        self->mFrames = 0;
        self->mStepTime = 0;
    }
}

static void LiquidNearStrong(Liquid* self) {
    switch (self->mStep) {
    case 33:
        fn_7F0D8420(self);
        break;
    case 9:
        fn_7F0D89B4(self);
        break;
    case 8:
        fn_7F0D8818(self);
        break;
    case 10:
        fn_7F0D8708(self);
        break;
    case 11:
        fn_7F0D8790(self);
        break;
    }
    if (LiquidHitStrong(self)) {
        self->mFrames = 0;
        self->mStepTime = 0;
    }
}

static void LiquidNearWeak(Liquid* self) {
    switch (self->mStep) {
    case 8:
        fn_7F0D8894(self);
        break;
    case 9:
        fn_7F0D89FC(self);
        break;
    }
    if (LiquidHitWeak(self)) {
        self->mFrames = 0;
        self->mStepTime = 0;
    }
}

static void LiquidDownHurt(Liquid* self) {
    switch (self->mStep) {
    case 29:
        fn_7F0D8A44(self);
        break;
    }
}

static void LiquidDownStrong(Liquid* self) {
    switch (self->mStep) {
    case 29:
        fn_7F0D8B88(self);
        break;
    }
}

static void LiquidDownWeak(Liquid* self) {
    switch (self->mStep) {
    case 29:
        fn_7F0D8C00(self);
        break;
    }
}

static void LiquidAttackHurt(Liquid* self) {
    switch (self->mStep) {
    case 18:
        fn_7F0D78DC(self);
        break;
    case 16:
        fn_7F0D7DD0(self);
        break;
    case 21:
        fn_7F0D8F20(self);
        break;
    case 23:
        fn_7F0D8E24(self);
        break;
    case 24:
        fn_7F0D9280(self);
        break;
    case 25:
        fn_7F0D8F6C(self);
        break;
    case 26:
        fn_7F0D9074(self);
        break;
    case 28:
        fn_7F0D91D0(self);
        break;
    case 27:
        fn_7F0D937C(self);
        break;
    case 20:
        fn_7F0D8DD8(self);
        break;
    }
    if (LiquidHitHurt(self)) {
        self->mFrames = 0;
        self->mStepTime = 0;
    }
}

static void LiquidAttackStrong(Liquid* self) {
    switch (self->mStep) {
    case 18:
        fn_7F0D7B4C(self);
        break;
    case 16:
        fn_7F0D7DD0(self);
        break;
    case 25:
        fn_7F0D8FD8(self);
        break;
    case 26:
        fn_7F0D90E0(self);
        break;
    case 23:
        fn_7F0D8E7C(self);
        break;
    case 24:
        fn_7F0D92D8(self);
        break;
    case 28:
        fn_7F0D9184(self);
        break;
    case 27:
        fn_7F0D9408(self);
        break;
    case 20:
        fn_7F0D8CE0(self);
        break;
    case 29:
        fn_7F0D95C0(self);
        break;
    }
    if (LiquidHitStrong(self)) {
        self->mFrames = 0;
        self->mStepTime = 0;
    }
}

static void LiquidAttackWeak(Liquid* self) {
    switch (self->mStep) {
    case 18:
        fn_7F0D7C98(self);
        break;
    case 21:
        fn_7F0D923C(self);
        break;
    case 22:
        fn_7F0D7EB8(self);
        break;
    case 25:
        fn_7F0D9028(self);
        break;
    case 26:
        fn_7F0D9138(self);
        break;
    case 23:
        fn_7F0D8ED4(self);
        break;
    case 24:
        fn_7F0D9330(self);
        break;
    case 27:
        fn_7F0D944C(self);
        break;
    case 32:
        fn_7F0D94D8(self);
        break;
    case 20:
        fn_7F0D8D2C(self);
        break;
    }
    if (LiquidHitWeak(self)) {
        self->mFrames = 0;
        self->mStepTime = 0;
    }
}

static void LiquidPhaseHurt(Liquid* self) {
    switch (self->mState) {
    case 1:
        LiquidWatchHurt(self);
        break;
    case 3:
        LiquidWalkHurt(self);
        break;
    case 2:
        LiquidNearHurt(self);
        break;
    case 5:
        self->mSafeTime = 0;
        LiquidAttackHurt(self);
        break;
    case 4:
        LiquidDownHurt(self);
        break;
    case 6:
        LiquidEndHurt(self);
        break;
    }
    LiquidTalkHurt(self);
}

static void LiquidPhaseStrong(Liquid* self) {
    switch (self->mState) {
    case 1:
        LiquidWatchStrong(self);
        break;
    case 2:
        LiquidNearStrong(self);
        break;
    case 3:
        LiquidWalkStrong(self);
        break;
    case 5:
        self->mSafeTime = 0;
        LiquidAttackStrong(self);
        break;
    case 4:
        LiquidDownStrong(self);
        break;
    case 6:
        LiquidEndStrong(self);
        break;
    }
}

static void LiquidPhaseWeak(Liquid* self) {
    switch (self->mState) {
    case 1:
        LiquidWatchWeak(self);
        break;
    case 2:
        LiquidNearWeak(self);
        break;
    case 3:
        LiquidWalkWeak(self);
        break;
    case 5:
        self->mSafeTime = 0;
        LiquidAttackWeak(self);
        break;
    case 4:
        LiquidDownWeak(self);
        break;
    case 6:
        LiquidEndWeak(self);
        break;
    }
    LiquidTalkWeak(self);
}

void LiquidThink(Liquid* self) {
    self->mWay = -1;
    self->mCommand = -1;
    if (self->mLife <= 0) {
        self->mStepTime = 0;
        self->mState = 6;
        self->mStep = 31;
    }
    if (!(gGameStatus & 0x20)) {
        switch (self->mPhase) {
        case kPhaseBegin:
            gPads[0].mFlags &= ~(kPadOff | kPadOffByScript | kPadOffInPause);
            LiquidCameraSet(kLiquidCamFollows);
            self->mPhase = kPhaseStrong;
            self->mState = 1;
            self->mStep = 3;
            self->mFrames = 0;
            self->mStepTime = 0;
            self->x880_ = 3 * 3600;
            break;
        case kPhaseHurt:
            LiquidPhaseHurt(self);
            break;
        case kPhaseStrong:
            LiquidPhaseStrong(self);
            break;
        case kPhaseWeak:
            LiquidPhaseWeak(self);
            break;
        }
    }
    self->mFrames++;
}
