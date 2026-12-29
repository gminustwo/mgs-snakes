#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/JailFight.h"
#include "Game/JailGuard.h"
#include "Game/Map.h"
#include "Game/PadVibration.h"
#include "Game/SnakeActor.h"
#include "Game/SoundPlace.h"
#include "Game/StatusSet.h"
#include "Game/StreamPlayer.h"
#include "Sound/Voice.h"

/* The scene around the guard of Game/JailGuard.h: the voices, the script's functions and lbl_805594C0, its state. The soldiers that come
 * one after the other and their alarm are a copy of Game/Squad.h's; nobody puts soldiers in here any more (a guess). */

enum { kFightSlots = 8 };

enum {                              /* FightSlot.mState */
    kSlotEmpty = 0,
    kSlotOut = 1,                   /* he is dead; another one may come */
    kSlotLives = 2
};

/* What the scene knows of a soldier. */
typedef struct FightSoldier {
    u8 x0000_[0x149A];
    s16 mWord;                      /* 0x149A  what he wants to say */
    u8 x149c_[0x48];
    s32 mAlarm;                     /* 0x14E4 */
    u8 x14e8_[0x48];
    s32 mRange;                     /* 0x1530  one of sRanges, by his slot */
    u8 x1534_[0x40];
    s32 mSnakeDistance;             /* 0x1574 */
} FightSoldier;
CHECK_OFFSETOF(FightSoldier, mSnakeDistance, 0x1574);

typedef struct FightSlot {
    s32 mTime;                      /* 0x0  until the next one comes */
    s32 mState;                     /* 0x4 */
    s32 mStep;                      /* 0x8 */
    FightSoldier* mSoldier;         /* 0xC */
} FightSlot;

typedef struct JailFight {
    s32 x00_;
    s32 x04_;
    s32 mCount;                     /* 0x008  of soldiers */
    s32 mFrames;                    /* 0x00C */
    s32 mStateTime;                 /* 0x010  frames of lbl_805594C0 */
    s32 mCalmTime;                  /* 0x014  counts down when the alarm is over */
    s32 mAlarm;                     /* 0x018  goes down by 4 a frame to the highest one of the soldiers */
    s32 mAlarmStep;                 /* 0x01C  0: calm, 1: alarm, 2: over */
    s32 x20_;
    u8 x24_[0x10];
    s16 mZoneCount;                 /* 0x034  where new soldiers come from: */
    s16 mZone;                      /* 0x036  the number of the one to use now, */
    s16 mZones[4];                  /* 0x038  and the map's zones; option 'v' */
    s32 mOrder[kFightSlots];        /* 0x040  the slots, the nearest to Snake first */
    s32 mMissing;                   /* 0x060  soldiers that died */
    Map* mMap;                      /* 0x064 */
    s16 mMapBits;                   /* 0x068 */
    s16 x6a_;
    s16 x6c_;
    s16 x6e_;
    u8 x70_[0x1C];
    FightSlot mSlots[kFightSlots];  /* 0x08C */
    s32 mFlags;                     /* 0x10C  for a frame; 1: a new soldier may come */
    s32 x110_;
    s32 mTexts[3];                  /* 0x114  what is said, option 'i' */
    s32 mSounds[3];                 /* 0x120  option 's' */
    s32 mVoices[2];                 /* 0x12C  the first two of them; the second waits for its start */
    s32 mSpeech;                    /* 0x134  the stream of mTexts */
    s32 mEndScript;                 /* 0x138  option 'e', -1: none */
    s32 mScripts[kFightSlots];      /* 0x13C  option 'a', called on the way; -1: none */
    s32 x15c_;
} JailFight;
CHECK_SIZEOF(JailFight, 0x160);
CHECK_OFFSETOF(JailFight, mSlots, 0x8C);
CHECK_OFFSETOF(JailFight, mTexts, 0x114);

typedef struct FightAlarm {
    s32 mStep;                      /* 0x0  mAlarmStep */
    s32 mLeast;                     /* 0x4  JailFight.mAlarm is that high at least */
    s32 x8_;
} FightAlarm;

typedef void (*SnakeAct)(SnakeActor* snake, s32 time);

extern SnakeAct lbl_7F485D9C[];     /* the first: he stands (a guess) */

u64 SnakeSharedHas(u64 bits);          /* Snake's flags: those of bits that are set, */
void SnakeSharedSet(u64 bits);         /* sets, */
void SnakeSharedClear(u64 bits);         /* clears; a guess which is which */
void SnakeOwnSet(u64 bits);
void SnakeBeginAct(SnakeActor* snake, SnakeAct act);
void SnakeEyesOff(SnakeActor* snake);
void SnakeForcedEyesOff(SnakeActor* snake);
void SnakeLeanReset(SnakeActor* snake);
void SnakeEndUnhurt(SnakeActor* snake);
void SnakeFindGround(SnakeActor* snake);
void SnakeSetPose(SnakeActor* snake, s32 r4);
void fn_7F297054(SnakeActor* snake, Control* control, Vec4* to);

static s32 sWork;                   /* 805594D0 */
static s32 sWordWait;               /* 805594D4  frames until a soldier may talk again */
static s32 sSnakeMap;               /* 805594D8  where Snake was last: the map, */
static s16 sSnakeAt[4];             /* 805594DC  the point */
static s32 sSnakePlace;             /* 805594E4  and the place */
static JailFight sFight;            /* 805594E8 */
static FightAlarm sAlarm;           /* 80559648 */
static s32 sWork2;                  /* 80559654 */
static s32 sShakes;                 /* 80559658  frames the pad still shakes */

static Vec4 sGuardAt = {9500.0f, 1000.0f, -1000.0f, 0.0f};
static u8 sShake[] = {1, 1, 0, 0};
static u8 sShake2[] = {0xFF, 1, 0, 0};
static s32 sRanges[] = {3000, 4000, 7000, 8000, 8000, 8000, 8000, 8000};

static void FightPlaceGuard(void) {
    Control* control = fn_7F0A8C1C();

    if (control != NULL) {
        fn_7F024198(control, &sGuardAt, 0);
    }
}

/* The script's command 0xD4717C: the scene goes on. */
void FightNextState(void) {
    if (gPlayStopWait == 0 && gState->mLife > 0) {
        lbl_805594C0++;
        sFight.mStateTime = 0;
    }
}

static void FightSetLeast(s32 alarm) {
    sAlarm.mLeast = alarm;
}

/* Snake stops whatever he does and stands where the scene wants him. */
static void FightPlaceSnake(void) {
    Vec4 at;
    s32 isMoved;

    switch (SnakeZone()) {
        case 0x74:
            at.x = 10400.0f;
            at.z = -5487.0f;
            isMoved = 1;
            break;
        case 0x75:
            at.x = 6887.0f;
            at.z = -5200.0f;
            isMoved = 1;
            break;
        case 0x56:
        case 0x57:
            at.x = 8675.0f;
            at.z = 6250.0f;
            isMoved = 1;
            break;
        default:
            isMoved = 0;
            break;
    }
    if (SnakeSharedHas(0x80) != 0) {
        SnakeSharedSet(0x2000);
        lbl_80580B64->xf40_ = 0;
        at.x = 8675.0f;
        at.y = 1000.0f;
        at.z = 6250.0f;
        fn_7F297054(lbl_80580B64, &lbl_80580B64->mControl, &at);
        fn_7F024198(&lbl_80580B64->mControl, &at, 0);
        SnakeEyesOff(lbl_80580B64);
        SnakeFindGround(lbl_80580B64);
        SnakeOwnSet(0x80);
        lbl_805808D8->mYaw = -1;
        lbl_805808D8->x14_ = 0;
        SnakeSharedClear(0x2080);
        lbl_80580B64->mControl.mFlags &= ~0x103;
        SnakeEndUnhurt(lbl_80580B64);
        lbl_80580B64->xf40_ = 0;
        SnakeBeginAct(lbl_80580B64, lbl_7F485D9C[0]);
    }
    if (lbl_80580B64->mBody.mObject->mFlags & 0x3000) {
        lbl_80580B64->mBody.mObject->mFlags &= ~0x3000;
    }
    if (isMoved) {
        at.y = 0.0f;
        fn_7F297054(lbl_80580B64, &lbl_80580B64->mControl, &at);
        fn_7F024198(&lbl_80580B64->mControl, &at, 0);
        SnakeSharedSet(0x2000);
        SnakeLeanReset(lbl_80580B64);
        SnakeForcedEyesOff(lbl_80580B64);
        SnakeEyesOff(lbl_80580B64);
        SnakeSetPose(lbl_80580B64, 0);
        SnakeOwnSet(0x2000000000LL);
    }
}

static void FightTell(s32 word) {
    Message message;
    s32 words[2];

    message.mTo = 0xC8A28D;
    message.mWordCount = 2;
    message.mWords = words;
    words[0] = word;
    words[1] = -1;
    MessageSend(&message);
}

static void FightShake(void) {
    if (sShakes > 0) {
        NewPadVibration(sShake, 1);
        NewPadVibration(sShake2, 2);
        sShakes--;
    } else {
        sShakes = 0;
    }
}

/* The next soldier comes from the zone that is farthest from Snake. */
static void FightFindZone(void) {
    s32 number;
    s32 farthest = 0;
    s32 i;

    number = 0;
    for (i = 0; i < sFight.mZoneCount; i++) {
        MapZone* zone = fn_7F033764(sFight.mMap->mGround, sFight.mZones[i]);
        s16 at[4];
        s16 snake[4];
        s32 distance;

        at[0] = zone->x;
        at[1] = gSnakePosition.y;
        at[2] = zone->z;
        FloatsToShorts((f32*)&gSnakePosition, snake);
        distance = fn_7F0A94E8(at, snake);
        if (distance > farthest) {
            farthest = distance;
            number = i;
        }
    }
    sFight.mZone = number;
}

/* Sorts mOrder by the way to Snake. An empty slot's distance isn't set: whatever is on the stack counts. The ranges go by the slot's
 * number, not by its place in the order. */
static void FightSort(JailFight* self) {
    s32 distances[kFightSlots];
    s32 i;
    s32 last;

    for (i = 0; i < self->mCount; i++) {
        FightSoldier* soldier = self->mSlots[sFight.mOrder[i]].mSoldier;

        if (soldier != NULL) {
            distances[i] = soldier->mSnakeDistance;
        }
    }
    last = self->mCount - 1;
    while (last >= 0) {
        s32 swapped = -1;

        for (i = 1; i <= last; i++) {
            if (distances[i - 1] > distances[i]) {
                s32 distance = distances[i - 1];
                s32 number;

                distances[i - 1] = distances[i];
                distances[i] = distance;
                number = sFight.mOrder[i - 1];
                sFight.mOrder[i - 1] = sFight.mOrder[i];
                sFight.mOrder[i] = number;
                swapped = i - 1;
            }
        }
        last = swapped;
    }
    for (i = 0; i < self->mCount; i++) {
        FightSoldier* soldier = self->mSlots[sFight.mOrder[i]].mSoldier;

        if (soldier != NULL) {
            soldier->mRange = sRanges[sFight.mOrder[i]];
        }
    }
}

static void FightRefill(FightSlot* slot, s32 number) {
    switch (slot->mStep) {
        case 0:
            if (slot->mState == kSlotOut) {
                slot->mStep = 1;
                slot->mTime = 1;
                sFight.mMissing++;
            }
            break;
        case 1:
            slot->mTime--;
            if (slot->mTime <= 0) {
                slot->mStep = 2;
                slot->mTime = 0;
            }
            break;
        case 2:
            switch (sFight.mAlarmStep) {
                case 0:
                    if (sFight.mFlags & 1) {
                        FightFindZone();
                        slot->mState = kSlotLives;
                        slot->mStep = 0;
                    }
                    break;
                case 1:
                    if (sFight.mMissing < 16) {
                        FightFindZone();
                        slot->mState = kSlotLives;
                        slot->mStep = 0;
                    }
                    break;
            }
            break;
    }
}

static void FightLowerAlarm(s32 alarm, JailFight* self) {
    if (self->mAlarm - alarm > 4) {
        self->mAlarm -= 4;
    } else {
        self->mAlarm = alarm;
    }
    if (self->mAlarm < sAlarm.mLeast) {
        self->mAlarm = sAlarm.mLeast;
    }
    FightSetLeast(0);
}

static void FightSetAlert(s32 alert);

static void FightAlarmStep(JailFight* self) {
    switch (self->mAlarmStep) {
        case 0:
            if (self->mAlarm >= 4) {
                self->mAlarm = 4;
                FightSetAlert(3);
                self->mAlarmStep = 1;
                SoundPlay(0, 63, 0x4B5);
                sFight.mMissing = 0;
            }
            break;
        case 1:
            if (self->mAlarm <= 0) {
                FightSetAlert(2);
                self->mAlarmStep = 2;
                self->mCalmTime = 0;
            }
            FightSetAlert(1);
            break;
        case 2:
            self->mCalmTime--;
            if (self->mCalmTime <= 0) {
                FightSetAlert(0);
                self->mAlarmStep = 0;
                self->mCalmTime = 0;
            }
            if (self->mAlarm >= 4) {
                self->mAlarm = 4;
                FightSetAlert(1);
                self->mAlarmStep = 1;
                SoundPlay(0, 63, 0x4B5);
                sFight.mMissing = 0;
            }
            FightSetAlert(1);
            break;
    }
    sAlarm.mStep = self->mAlarmStep;
}

static void FightSpeak(JailFight* self);

static void FightSoldiers(void* self) {
    s32 i;
    s32 alarm = 0;

    for (i = 0; i < sFight.mCount; i++) {
        if (sFight.mSlots[i].mState == kSlotLives) {
            alarm = Max(alarm, sFight.mSlots[i].mSoldier->mAlarm);
        } else if (sFight.mSlots[i].mState == kSlotOut) {
            FightRefill(&sFight.mSlots[i], i);
        }
    }
    FightSpeak(&sFight);
    FightLowerAlarm(alarm, &sFight);
    FightAlarmStep(&sFight);
    FightSort(&sFight);
    sFight.mFlags = 0;
}

/* Keeps where Snake is, unless he is between two zones. */
static void FightWatchSnake(void) {
    s32 place = lbl_80580B20;
    s32 zone = place & 0xFF;

    if (zone == ((place >> 8) & 0xFF) && zone != 0xFF) {
        sSnakePlace = place;
        FloatsToShorts((f32*)&gSnakePosition, sSnakeAt);
        sSnakeMap = lbl_80580AA8;
    }
}

static void FightSetAlert(s32 alert) {
    gState->x13e_ = alert;
}

static void FightRunState(void) {
    s32 part = fn_7F16F8E0(0, 0);

    if (gPlayStopWait != 0 || gState->mLife <= 0) {
        return;
    }
    switch (lbl_805594C0) {
        case 0:
            if (sFight.mStateTime == 0 && StreamState(0) != 1) {
                SoundPlay(0, 63, 0x4B5);
            }
            if (part != 0) {
                lbl_805594C0 = 1;
                sFight.mStateTime = 0;
            }
            sFight.mStateTime++;
            break;
        case 1:
            if (part >= 3 && fn_7F0A8C6C() && SnakeSharedHas(0x2000) == 0) {
                FightPlaceGuard();
                FightTell(0);
                HudFlags2Set(0xF);
                PadOff(0);
                lbl_805594C0 = 2;
                sFight.mStateTime = 0;
                FightPlaceSnake();
                if (sFight.mScripts[5] >= 0) {
                    ScriptCall(sFight.mScripts[5], NULL);
                }
            }
            break;
        case 2:
            if (sFight.mStateTime == 0) {
                if (!fn_80051BB0(sFight.mVoices[0], 0, 0)) {
                    sFight.mVoices[0] = fn_800501FC((u16)sFight.mSounds[0], 100, NULL, 0, 0, 0, 30, 0, 0, 0);
                    sFight.mVoices[1] = fn_800501FC((u16)sFight.mSounds[1], 100, NULL, 0, 0, 0, 30, 0, 1, 0);
                    sFight.mSpeech = StreamPlayVoice(sFight.mTexts[0], 0, 0x10);
                } else {
                    sFight.mStateTime--;
                }
            }
            if (sFight.mStateTime > 300) {
                lbl_805594C0 = 3;
                sFight.mStateTime = 0;
            }
            sFight.mStateTime++;
            break;
        case 3:
            if (sFight.mStateTime > 120 && gState->x1b62_ == 1) {
                if (sFight.mScripts[0] >= 0) {
                    ScriptCall(sFight.mScripts[0], NULL);
                }
                lbl_805594C0 = 4;
                sFight.mStateTime = 0;
            }
            sFight.mStateTime++;
            break;
        case 4:
            if (sFight.mStateTime > 2) {
                if (!fn_80051BB0(sFight.mVoices[0], 0, 0) && StreamState(sFight.mSpeech) == 3) {
                    fn_80051A5C(sFight.mVoices[1]);
                    sFight.mSpeech = StreamPlayVoice(sFight.mTexts[1], 0, 0x10);
                    if (sFight.mScripts[1] >= 0) {
                        FightPlaceGuard();
                        ScriptCall(sFight.mScripts[1], NULL);
                    }
                    lbl_805594C0 = 5;
                    sFight.mStateTime = 0;
                } else {
                    sFight.mStateTime--;
                }
            }
            sFight.mStateTime++;
            break;
        case 5:
            if (sFight.mStateTime == 90) {
                if (sFight.mScripts[2] >= 0) {
                    FightPlaceGuard();
                    ScriptCall(sFight.mScripts[2], NULL);
                }
                lbl_805594C0 = 6;
                sFight.mStateTime = 0;
            }
            sFight.mStateTime++;
            break;
        case 6:
            if (sFight.mStateTime == 60) {
                if (sFight.mScripts[3] >= 0) {
                    ScriptCall(sFight.mScripts[3], NULL);
                }
            }
            if ((fn_7F16F8E0(0, 0) > 5 || sFight.mStateTime > 600) && sFight.mStateTime >= 360) {
                if (sFight.mScripts[4] >= 0) {
                    ScriptCall(sFight.mScripts[4], NULL);
                }
                FightTell(1);
                HudFlags2Clear(0xF);
                lbl_805594C0 = 8;
                sFight.mStateTime = 0;
            }
            sFight.mStateTime++;
            break;
        case 8:
            if (sFight.mStateTime == 80) {
                PadOn(0);
            }
            if (part >= 13) {
                lbl_805594C0 = 9;
                sFight.mStateTime = 0;
            }
            sFight.mStateTime++;
            break;
        case 9:
            if (part >= 15) {
                lbl_805594C0 = 10;
                sFight.mStateTime = 0;
            }
            break;
        case 10:
            if (sFight.mStateTime++ > 30) {
                lbl_805594C0 = 11;
                sFight.mStateTime = 0;
            }
            break;
        case 11:
            if (sFight.mStateTime++ > 220) {
                lbl_805594C0 = 12;
            }
            break;
        case 12:
            if (part > 16) {
                lbl_805594C0 = 13;
                sFight.mStateTime = 0;
            }
            break;
        case 13:
            if (sAlarm.mStep == 0 && part >= 18) {
                lbl_805594C0 = 14;
                sFight.mStateTime = 0;
            }
            break;
        case 14:
            if (sFight.mStateTime > 60) {
                lbl_805594C0 = 15;
                gState->x16a_++;
            }
            sFight.mStateTime++;
            break;
        case 15:
            break;
    }
}

static void JailFightUpdate(void* self) {
    FightRunState();
    FightWatchSnake();
    FightSoldiers(self);
    sFight.mFrames++;
    FightShake();
    if (lbl_805594C0 == 15) {
        ActorEnd(self);
    }
}

static void JailFightEnd(void* self) {
    sFight.mSpeech = -1;
    if (sFight.mEndScript >= 0 && lbl_805594C0 == 15) {
        ScriptCall(sFight.mEndScript, NULL);
    }
}

static s32 FightReadVoices(void);
static s32 FightReadScripts(void);
static s32 FightMakeSoldiers(char* at);

static void JailFightInit(void* self, s32 name, s32 maps) {
    s32 i;
    char* at;

    sWork2 = 0;
    lbl_805594C0 = 0;
    sFight.x20_ = 0;
    sFight.mAlarm = 0;
    sShakes = 0;
    sFight.mStateTime = 0;
    sFight.mMissing = 0;
    sWork = 0;
    sFight.mVoices[0] = 0;
    sFight.mVoices[1] = 0;
    sFight.mSpeech = -1;
    FightReadVoices();
    for (i = 0; i < kFightSlots; i++) {
        sFight.mSlots[i].mTime = 0;
        sFight.mSlots[i].mState = kSlotEmpty;
        sFight.mSlots[i].mStep = 0;
        sFight.mSlots[i].mSoldier = NULL;
    }
    for (i = 0; i < kFightSlots; i++) {
        sFight.mOrder[i] = i;
    }
    sFight.mFrames = 0;
    sFight.mAlarmStep = 0;
    sAlarm.mStep = 0;
    sAlarm.mLeast = 0;
    sFight.mMap = MapOfBits(maps);
    if (ScriptFind('e') != NULL) {
        sFight.mEndScript = ScriptValue(ScriptMore());
    } else {
        sFight.mEndScript = -1;
    }
    FightReadScripts();
    sFight.x15c_ = -1;
    at = ScriptFind('v');
    if (at != NULL) {
        sFight.mZoneCount = ScriptReadShortList(at, sFight.mZones);
    } else {
        sFight.mZoneCount = 1;
        sFight.mZones[0] = 0;
    }
    sFight.mZone = 0;
    sAlarm.x8_ = 0;
    sFight.x6a_ = 1;
    sFight.x6c_ = 0;
    sFight.x6e_ = 0;
    sFight.mMapBits = maps;
    sFight.mCount = 0;
    at = ScriptFind('n');
    if (at != NULL) {
        sFight.mCount = FightMakeSoldiers(at);
    }
    sFight.x00_ = 0;
    sFight.x04_ = 0;
    sFight.x110_ = 0;
}

/* Calls the script's functions that make them; returns how many. */
static s32 FightMakeSoldiers(char* at) {
    s32 count = 0;

    while (at != NULL) {
        s32 name = ScriptValue(at);

        at = ScriptMore();
        ScriptCall(name, NULL);
        count++;
    }
    return count;
}

/* The script's actor 0x38E51B. */
void* NewJailFight(s32 name, s32 maps) {
    Actor* self = ActorNew(4, 0x2000, 0x24, 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)JailFightUpdate, (ActorFunc)JailFightEnd);
        JailFightInit(self, name, maps);
    }
    return self;
}

static s32 FightReadVoices(void) {
    char* at = ScriptFind('s');

    if (at != NULL && ScriptReadVoices(at, sFight.mSounds) > 3) {
        return -1;
    }
    at = ScriptFind('i');
    if (at != NULL && ScriptReadTexts(at, sFight.mTexts) > 3) {
        return -1;
    }
    return 0;
}

/* Of those who want to say something the nearest one may; nobody hears it. */
static void FightSpeak(JailFight* self) {
    s32 i;
    s32 word;
    s32 nearest;

    if (--sWordWait < 0) {
        sWordWait = 0;
    }
    if (sWordWait > 0) {
        return;
    }
    word = 0;
    nearest = 100000;
    for (i = 0; i < self->mCount; i++) {
        if (self->mSlots[i].mState == kSlotLives) {
            FightSoldier* soldier = self->mSlots[i].mSoldier;

            if (soldier->mWord != 0 && soldier->mSnakeDistance < nearest) {
                word = soldier->mWord;
                nearest = soldier->mSnakeDistance;
            }
            soldier->mWord = 0;
        }
    }
    if (word != 0) {
        sWordWait = 60;
    }
}

s32 ScriptReadTexts(char* at, s32* to) {
    s32 count = 0;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        *to = ScriptValue(at);
        to++;
        count++;
    }
    return count;
}

s32 ScriptReadVoices(char* at, s32* to) {
    s32 count = 0;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        *to = ScriptValue(at);
        to++;
        count++;
    }
    return count;
}

static s32 FightReadScripts(void) {
    s32 i;
    char* at;

    for (i = 0; i < kFightSlots; i++) {
        sFight.mScripts[i] = -1;
    }
    i = 0;
    at = ScriptFind('a');
    if (at != NULL) {
        while (at != NULL) {
            if (i >= kFightSlots) {
                return -1;
            }
            sFight.mScripts[i] = ScriptValue(at);
            at = ScriptMore();
            i++;
        }
    }
    return i;
}
