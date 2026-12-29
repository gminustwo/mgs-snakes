#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/HudFlags.h"
#include "Game/Items.h"
#include "Game/MantisCardRead.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"

/* Psycho Mantis reads the player's mind: he stands there and talks, first about how Snake has played, then about the memory card's
 * saves of other games. What he says is numbered; each number has a voice, a subtitle, a list of motions and a script. */

enum { kLines = 40, kLineVoices = 39, kLineScripts = 7 };

typedef struct LineMotion {
    s32 mTime;                      /* 0x0  frames after the line's start; 0 also begins the next line's list */
    s32 mMotion;                    /* 0x4 */
} LineMotion;

enum {                              /* MantisCard.mFlags */
    kLineRuns = 1,
    kMotionRuns = 2,                /* no more motions of the line before this one has ended */
    kCardDone = 4
};

struct MantisCard;
typedef void (*MantisCardFunc)(struct MantisCard* self, s32 time);

typedef struct MantisCard {
    ActorListEnd mActor;            /* 0x000  an actor's first fields */
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    Angles mTurns[84];              /* 0x1DC  of his bones; how many is a guess */
    Lighting mLighting;             /* 0x47C */
    void* x4fc_;                    /* 0x4FC  an actor that ends with him; never set here */
    u8 x500_[4];
    s16 x504_, x506_;
    s32 x508_, x50c_;
    s32 mFlags;                     /* 0x510 */
    MantisCardFunc mFunc;           /* 0x514  what he does now */
    s32 mTime;                      /* 0x518  frames since it began */
    LineMotion* mMotion;            /* 0x51C  the line's next one */
    s32 mLineTime;                  /* 0x520 */
    s16 mBits;                      /* 0x524  what he has seen: of the play, then the games on the card */
    s32 mStep;                      /* 0x528 */
    s32 mWaits;                     /* 0x52C  1: for the end of a line */
    s32 mIsRead;                    /* 0x530  the line before the results is over */
    Vec4 x534_;
    s32 mVoice;                     /* 0x544  the line's */
    s32 mText;                      /* 0x548 */
    s32 mVoices[kLines];            /* 0x54C */
    s32 mTexts[kLines];             /* 0x5EC  from the script's "t" */
    s32 mScripts[kLineScripts];     /* 0x68C  "f"; the first one runs when it is over */
    s16 mWasSaid[kLines];           /* 0x6A8 */
    CardResult mCard;               /* 0x6F8 */
    void* mReader;                  /* 0x700  the actor that reads the card, NULL: it is done */
    s32 mWasSkipped;                /* 0x704 */
    u8 x708_[8];
} MantisCard;
CHECK_OFFSETOF(MantisCard, mLighting, 0x47C);
CHECK_OFFSETOF(MantisCard, mFlags, 0x510);
CHECK_OFFSETOF(MantisCard, mCard, 0x6F8);
CHECK_SIZEOF(MantisCard, 0x710);


static void MantisSetFunc(MantisCard* self, MantisCardFunc fn);
static void MantisSetFlags(MantisCard* self, s32 flags);
static void MantisClearFlags(MantisCard* self, s32 flags);
static s32 MantisHasFlags(MantisCard* self, s32 flags);
static s32 MantisMotionEnded(MantisCard* self);
static void MantisPlay(MantisCard* self, s32 motion, s32 r5);
static void MantisNothing(MantisCard* self);
static void MantisTalk(MantisCard* self);
static void MantisReadPlay(MantisCard* self, s32 time);
static void MantisReadCard(MantisCard* self, s32 time);
static void MantisCardEnds(MantisCard* self, s32 time);
static void MantisCardOver(MantisCard* self, s32 time);

static void MantisCardUpdate(MantisCard* self) {
    s32 time, step;

    fn_7F04291C(&self->mBody);
    fn_7F023170(&self->mControl);
    fn_7F0429C4(&self->mBody);
    LightsAt(&self->mControl.mPosition, &self->mLighting, NULL);
    /* he floats up and down */
    time = gFrames % 128;
    step = AngleSin(time * 32) - AngleSin((time - 1) * 32);
    self->mControl.mPosition.y += step * 80 / 4096;
    if (self->mReader != NULL) {
        if (CardReaderIsBusy(self->mReader) == 0) {
            if (self->mReader != NULL) {
                CardReaderEnd(self->mReader);
                self->mReader = NULL;
            }
        } else {
            return;
        }
    }
    MantisTalk(self);
}

static void MantisCardEnd(MantisCard* self) {
    HudFlagsClear(0xF);
    if (self->x4fc_ != NULL) {
        ActorEnd(self->x4fc_);
    }
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    gSnakeStatus &= ~0x0000020000000000ULL;
    PadClearFlags(0, kPadMasked | kPadMaskedByScript);
}

static void MantisTalkInit(MantisCard* self) {
    self->x50c_ = 0;
    self->mFlags = 0;
    self->mStep = 0;
    self->mBits = 0;
    self->mIsRead = 0;
    self->mWaits = 0;
    self->x534_ = lbl_7F493220;
    self->x504_ = 0;
    self->x508_ = 0;
    self->x506_ = -1;
    MantisSetFunc(self, MantisReadPlay);
}

static const s16 sVoices[kLineVoices] = {
    0x1510, 0x1511, 0x1512, 0x1513, 0x1514, 0x1515, 0x1516, 0x1517, 0x1518, 0x1519, 0x151A, 0x151B, 0x151C,
    0x151D, 0x151E, 0x151F, 0x1520, 0x1521, 0x1522, 0x1523, 0x1524, 0x1525, 0x1526, 0x1527, 0x1528, 0x1529,
    0x152A, 0x152B, 0x152C, 0x152D, 0x152E, 0x152F, 0x1530, 0x1531, 0x1532, 0x1533, 0x1538, 0x1539, 0x153A,
};

static void MantisReadTexts(MantisCard* self) {
    s32 i, j;
    s32* to;
    char* at;

    for (i = 0; i < kLineVoices; i++) {
        self->mVoices[i] = sVoices[i];
    }
    for (j = 0; j < kLines; j++) {
        self->mWasSaid[j] = 0;
    }
    if (ScriptFind('t') != NULL) {
        i = 0;
        to = self->mTexts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            if (i == kLines) {
                break;
            }
            *to = ScriptValue(at);
            to++;
            i++;
        }
    }
}

static void MantisReadScripts(MantisCard* self) {
    s32 i;
    s32* to;
    char* at;

    if (ScriptFind('f') != NULL) {
        i = 0;
        to = self->mScripts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            if (i == kLineScripts) {
                break;
            }
            *to = ScriptValue(at);
            to++;
            i++;
        }
    }
}

static void MantisMakeBody(Body* body, s32 name, Control* control, Lighting* light) {
    fn_7F04272C(body, name, 0x122);
    fn_7F042B20(body, light);
    fn_7F042C2C(body, 3, 0x87CFB9, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F023E5C(control, body);
}

static s32 MantisCardInit(MantisCard* self, s32 name, s32 map) {
    Body* body;
    Control* control = &self->mControl;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    fn_7F023F7C(control, 750, -2, -2);
    control->x9c_ |= 0x20;
    fn_7F023FEC(control);
    fn_7F023EA8(control);
    body = &self->mBody;
    MantisMakeBody(body, 0xC139F3, control, &self->mLighting);
    fn_7F042C1C(body, self->mTurns);
    if (ScriptFind('o') != NULL) {
        ScriptValue(ScriptMore());
    }
    MantisNothing(self);
    self->mBody.mObject->mLight->mPower[0] = 0.0f;
    self->mBody.mObject->mLight->mPower[1] = 0.0f;
    self->mBody.mObject->mLight->mPower[2] = 0.0f;
    MantisTalkInit(self);
    fn_7F042C94(&self->mBody, 0, 4, 0, 0xFFFFFF, 0);
    MantisReadScripts(self);
    MantisReadTexts(self);
    GameStatusSet(0x20000000);
    gPads[0].mFlags &= ~(kPadOffInPause | kPadOffByScript | kPadOff);
    gSnakeStatus |= 0x0000020000000000ULL;
    PadSetFlags(0, kPadMasked | kPadMaskedByScript);
    PadMaskOutMore(0, kPadStart);
    PadMaskIn(0, kPadCircle);
    PadMaskIn(0, 0x100000);
    if (gItemFlags[gState->mItem] & 0x8024) {
        gState->mItem = 0;
    }
    if (gWeaponFlags[gState->mWeapon] & 0x40) {
        gState->mWeapon = 1;
    }
    if (gState->mItem == 13 || gState->mItem == 12) {
        gState->mItem = 0;
    }
    self->mReader = NewCardReader(&self->mCard);
    HudFlagsSet(0xF);
    self->mWasSkipped = 0;
    return 0;
}

void* NewMantisCard(s32 name, s32 map) {
    MantisCard* self = ActorNew(8, 0x2000, sizeof(MantisCard), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)MantisCardUpdate, (ActorFunc)MantisCardEnd);
    if (MantisCardInit(self, name, map) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}

/* A button of the player ends the talk. */
static s32 MantisSkip(MantisCard* self) {
    if ((gPads[0].mPressed & kPadCircle) || (gPads[0].mPressed & 0x100000)) {
        SpeechStop(70);
        ScriptCall(self->mScripts[0], NULL);
        self->mWasSkipped = 1;
        return 1;
    }
    return 0;
}

static LineMotion sMotions[61] = {
    {0, 6}, {16, 5}, {100, 3},
    {0, 4},
    {0, 5},
    {0, 6},
    {0, 7},
    {0, 4}, {110, 5},
    {0, 6},
    {0, 7},
    {0, 4}, {115, 5},
    {0, 6},
    {0, 7},
    {0, 4},
    {0, 5}, {110, 6},
    {0, 7},
    {0, 4}, {190, 1},
    {0, 1}, {142, 2},
    {0, 8}, {51, 9},
    {0, 2},
    {0, 1},
    {0, 4},
    {0, 1},
    {0, 5},
    {0, 6},
    {0, 7},
    {0, 4},
    {0, 5},
    {0, 2},
    {0, 2},
    {0, 9}, {65, 4}, {120, 5},
    {0, 9}, {60, 6}, {130, 7},
    {0, 9}, {61, 4}, {119, 5},
    {0, 1}, {121, 2},
    {0, 10}, {84, 2}, {194, 3}, {340, 13},
    {0, 4}, {74, 5},
    {0, 7}, {71, 2},
    {0, 7}, {64, 12},
    {0, 11},
    {0, 11},
    {0, 11},
    {0, 2},
};
/* which of mScripts runs with a line */
static s32 sLineScripts[26] = {1, 5, 4, 3, 3, 4, 3, 3, 5, 4, 3, 3, 4, 5, 5, 1, 1, 2, 2, 1, 2, 1, 3, 3, 4, 2};

static void MantisSay(MantisCard* self, s32 line) {
    s32 i;
    LineMotion* motion;

    MantisSetFlags(self, kLineRuns);
    self->mLineTime = 0;
    i = 0;
    motion = sMotions;
    for (;;) {
        if (motion->mTime == 0) {
            if (i == line) {
                break;
            }
            i++;
        }
        motion++;
    }
    self->mMotion = motion;
    self->mVoice = self->mVoices[line];
    self->mText = self->mTexts[line];
    ScriptCall(self->mScripts[sLineScripts[line]], NULL);
}

/* the line's motions */
static void MantisMove(MantisCard* self) {
    LineMotion* motion;
    s32 time;

    if (MantisHasFlags(self, kCardDone)) {
        return;
    }
    if (MantisHasFlags(self, kMotionRuns)) {
        MantisClearFlags(self, kLineRuns);
        if (MantisMotionEnded(self)) {
            MantisSetFlags(self, kLineRuns);
            MantisClearFlags(self, kMotionRuns);
        }
    }
    if (MantisHasFlags(self, kLineRuns)) {
        time = self->mLineTime++;
        motion = self->mMotion;
        if (time == 0) {
            if (self->mVoice >= 0) {
                SpeechAddVoice(self->mVoice);
                SpeechAddText(self->mText);
            }
        }
        if (time == motion->mTime) {
            MantisPlay(self, motion->mMotion, 4);
            self->mMotion++;
        }
        if (MantisMotionEnded(self)) {
            if (motion->mTime == 0) {
                MantisClearFlags(self, kLineRuns);
            }
            if (self->mBody.mMotion->mLayers->mNumber != 0 && self->mBody.mMotion->mLayers->mNumber != 9) {
                MantisPlay(self, 0, 4);
            }
        }
    }
}

/* three lines about how Snake has played, each in a good and a bad version that depend on those before */
static void MantisReadPlay(MantisCard* self, s32 time) {
    s32 bits = self->mBits;
    s32 line;

    switch (self->mStep) {
    case 0:
        if (!SpeechPlays()) {
            if (gState->x16a_ > 8) {
                line = 1;
                bits = 1;
            } else {
                line = 8;
            }
            MantisSay(self, line);
            self->mStep++;
            self->mBits = bits;
        }
        break;
    case 1:
        if (!SpeechPlays()) {
            if (gState->x158_ > 8) {
                line = bits == 1 ? 2 : 9;
                bits |= 2;
            } else {
                if (bits == 1) {
                    line = 5;
                } else {
                    line = 12;
                }
            }
            MantisSay(self, line);
            self->mStep++;
            self->mBits = bits;
        }
        break;
    case 2:
        if (!SpeechPlays()) {
            if (gState->x1b60_ > 8) {
                switch (bits) {
                case 0:
                    line = 13;
                    break;
                case 1:
                    line = 6;
                    break;
                case 2:
                    line = 10;
                    break;
                case 3:
                default:
                    line = 3;
                    break;
                }
            } else {
                switch (bits) {
                case 0:
                    line = 14;
                    break;
                case 1:
                    line = 7;
                    break;
                case 2:
                    line = 11;
                    break;
                case 3:
                default:
                    line = 4;
                    break;
                }
            }
            MantisSay(self, line);
            self->mStep++;
        }
        break;
    case 3:
        if (!SpeechPlays()) {
            MantisSetFunc(self, MantisReadCard);
        }
        break;
    }
}

/* one bit for each game found */
static s16 CardGames(CardResult* card) {
    s16 games = 0;
    s32 i;

    for (i = 0; i < 4; i++) {
        if (card->mHasSave[i]) {
            games |= 1 << i;
        }
    }
    return games;
}

/* A line without motions and script of its own. */
#define SPEAK(line)                    \
    SpeechAddVoice(self->mVoices[line]);  \
    SpeechAddText(self->mTexts[line])
#define SPEAK_ONCE(line)               \
    SPEAK(line);                       \
    self->mWasSaid[line] = 1
#define GESTURE()                      \
    MantisPlay(self, 8, 4);            \
    MantisSetFlags(self, kMotionRuns)

static void MantisReadCard(MantisCard* self, s32 time) {
    s32 i;

    if (time == 0) {
        if (!self->mCard.mHasCard) {
            MantisSetFunc(self, MantisCardEnds);
            return;
        }
        self->mWaits = 1;
        MantisSay(self, 15);
        self->mBits = CardGames(&self->mCard);
    }
    if (!self->mIsRead) {
        if (SpeechWasSaid(self->mVoices[15])) {
            self->mWaits = 0;
            if (self->mBits != 0) {
                self->mWaits = 1;
                MantisSay(self, 25);
            }
            self->mIsRead = 1;
        }
        return;
    }
    if (self->mBits == 0) {
        if (self->mWaits == 0) {
            SPEAK(30);
            GESTURE();
            self->mStep = 4;
            self->mWaits = 1;
        } else if (!SpeechPlays()) {
            self->mWaits--;
            self->mBits = 1;
        }
    } else if (self->mWaits == 0) {
        for (i = self->mStep; i < 4; i++) {
            if (self->mBits & (1 << (3 - i))) {
                break;
            }
        }
        if (i == 4) {
            self->mStep = 5;
            if (gState->mSaves > 8) {
                if (self->mBits != 0) {
                    SPEAK(28);
                    GESTURE();
                    self->mWaits = 1;
                }
            } else {
                if (self->mBits != 0) {
                    SPEAK(29);
                    GESTURE();
                } else {
                    SPEAK(31);
                }
                self->mWaits = 1;
            }
        } else {
            if ((self->mBits & 8) && !self->mWasSaid[20]) {
                GESTURE();
                if (!self->mWasSaid[26]) {
                    SPEAK_ONCE(26);
                } else if (!self->mWasSaid[24]) {
                    SPEAK_ONCE(24);
                } else {
                    SPEAK_ONCE(20);
                }
                self->mWaits = 1;
                return;
            }
            if (self->mStep == 0) {
                self->mStep++;
            }
            if ((self->mBits & 4) && !self->mWasSaid[19]) {
                GESTURE();
                if (!self->mWasSaid[24]) {
                    SPEAK_ONCE(24);
                } else if (!self->mWasSaid[19]) {
                    SPEAK_ONCE(19);
                }
                self->mWaits = 1;
                return;
            }
            if (self->mStep == 1) {
                self->mStep++;
            }
            if ((self->mBits & 2) && !self->mWasSaid[18]) {
                GESTURE();
                if (!self->mWasSaid[22]) {
                    SPEAK_ONCE(22);
                } else if (!self->mWasSaid[18]) {
                    SPEAK_ONCE(18);
                }
                self->mWaits = 1;
                return;
            }
            if (self->mStep == 2) {
                self->mStep++;
            }
            if ((self->mBits & 1) && !self->mWasSaid[17]) {
                GESTURE();
                if (!self->mWasSaid[22]) {
                    SPEAK_ONCE(22);
                } else if (!self->mWasSaid[17]) {
                    SPEAK_ONCE(17);
                }
                self->mWaits = 1;
                return;
            }
            if (self->mStep == 3) {
                self->mStep++;
            }
        }
    } else if (!SpeechPlays()) {
        self->mWaits--;
    }
    if (self->mStep == 5 && self->mWaits == 0) {
        self->mStep = 6;
        SPEAK(27);
        self->mWaits = 1;
    } else if (self->mStep == 6) {
        if (self->mWaits != 0) {
            if (!SpeechPlays()) {
                MantisSetFunc(self, MantisCardEnds);
            }
        } else {
            MantisSetFunc(self, MantisCardEnds);
        }
    }
}

static void MantisCardEnds(MantisCard* self, s32 time) {
    if (time == 0) {
        MantisSetFunc(self, MantisCardOver);
    }
}

static void MantisCardOver(MantisCard* self, s32 time) {
    if (time == 0) {
        MantisSetFlags(self, kCardDone);
        ScriptCall(self->mScripts[0], NULL);
    }
}

static void MantisTalk(MantisCard* self) {
    MantisCardFunc fn;
    s32 time;

    SpeechUpdate();
    time = self->mTime;
    fn = self->mFunc;
    if (time < 16000) {
        self->mTime = time + 1;
    }
    if (!MantisSkip(self) && !self->mWasSkipped) {
        fn(self, time);
        MantisMove(self);
    }
}

static void MantisSetFlags(MantisCard* self, s32 flags) {
    self->mFlags |= flags;
}

static void MantisPlay(MantisCard* self, s32 motion, s32 r5) {
    if (self->mBody.mMotion->mLayers->mNumber != motion) {
        fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFFF, 40);
    }
}

static s32 MantisMotionEnded(MantisCard* self) {
    return (self->mBody.mMotion->mLayers->mFlags & 4) != 0;
}

static void MantisClearFlags(MantisCard* self, s32 flags) {
    self->mFlags &= ~flags;
}

static s32 MantisHasFlags(MantisCard* self, s32 flags) {
    return (self->mFlags & flags) != 0;
}

static void MantisSetFunc(MantisCard* self, MantisCardFunc fn) {
    self->mFunc = fn;
    self->mTime = 0;
    self->mStep = 0;
    self->mBits = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

static void MantisNothing(MantisCard* self) {
}
