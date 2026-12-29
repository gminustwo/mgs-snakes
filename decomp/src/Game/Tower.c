#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Script.h"
#include "Game/Control.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/PadVibration.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/Tower.h"

/* The squad's actor, see Game/Ambush.c: here the state goes by the zone Snake is in, and the end is that he is at the top. */

enum { kLoudNoise = 11 };           /* gNoiseStrength */

s32 lbl_80561AD0;
s32 gTowerCall;
s32 gTowerSeenMap;
Vec4 gTowerSeenAt;
s32 gTowerSeenPlace;
Tower gTower;
SquadAlarm gTowerAlarm;
s32 gTowerState;

static u8 sShake1[] = {1, 10, 0, 0};
static u8 sShake2[] = {7, 10, 0, 0};

static void TowerSetShown(s32 on) {
    GameStatus2Clear(0x80);
    gState->x13e_ = on;
}

s32 TowerAdd(TowerGuard* guard) {
    s32 i;

    for (i = 0; i < kSquadSlots; i++) {
        if (gTower.mSlots[i].mGuard == NULL) {
            gTower.mSlots[i].mGuard = guard;
            gTower.mSlots[i].mState = kSlotLives;
            return i;
        }
    }
    return -1;
}

void TowerRemove(s32 number) {
    gTower.mSlots[number].mGuard = NULL;
    gTower.mSlots[number].mState = kSlotOut;
}

void TowerSetLeast(s32 alarm) {
    gTowerAlarm.mLeast = alarm;
}

void TowerTellPlace(void) {
    gTower.mSnakePlace = gTowerSeenPlace;
    gTower.mSnakeAt = gTowerSeenAt;
    gTower.mSnakeMap = gTowerSeenMap;
}

/* The next guard comes where Snake is. */
static void TowerChooseZone(void) {
    gTower.mZone = 0;
    gTower.mZones[0] = lbl_80580B20 & 0xFF;
}

/* One of those who want to say something may, the nearest one. Here nothing comes of it. */
static void TowerTalk(Tower* self) {
    s32 i;
    s32 what;
    s32 nearest;

    if (--gTowerCall < 0) {
        gTowerCall = 0;
    }
    if (gTowerCall > 0) {
        return;
    }
    what = 0;
    nearest = 100000;
    for (i = 0; i < self->mCount; i++) {
        if (self->mSlots[i].mState == kSlotLives) {
            TowerGuard* guard = self->mSlots[i].mGuard;

            if (guard->x1c44_ != 0 && guard->mSnakeDistance < nearest) {
                what = guard->x1c44_;
                nearest = guard->mSnakeDistance;
            }
            guard->x1c44_ = 0;
        }
    }
    if (what != 0) {
        gTowerCall = 30;
    }
}

/* Somebody new comes for one who died. */
static void TowerSlotUpdate(TowerSlot* slot, s32 number) {
    switch (slot->mStep) {
    case 0:
        if (slot->mState == kSlotOut) {
            slot->mStep = 1;
            slot->mTime = 1;
            gTower.mMissing++;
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
        switch (gTower.mReturn) {
        case 0:
            if (gTower.mFlags & 1) {
                TowerChooseZone();
                slot->mState = kSlotLives;
                slot->mStep = 0;
            }
            break;
        case 1:
            if (gTower.mMissing < 256) {
                TowerChooseZone();
                slot->mState = kSlotLives;
                slot->mStep = 0;
            }
            break;
        }
        break;
    }
}

static void TowerLowerAlarm(s32 alarm, Tower* self) {
    if (self->mAlarm - alarm > 4) {
        self->mAlarm -= 4;
    } else {
        self->mAlarm = alarm;
    }
    if (self->mAlarm < gTowerAlarm.mLeast) {
        self->mAlarm = gTowerAlarm.mLeast;
    }
    TowerSetLeast(0);
}

static void TowerAlarmUpdate(Tower* self) {
    switch (self->mReturn) {
    case 0:
        if (self->mAlarm >= 4) {
            self->mAlarm = 4;
            TowerSetShown(1);
            self->mReturn = 1;
            gTower.mMissing = 0;
        }
        break;
    case 1:
        if (self->mAlarm <= 0) {
            TowerSetShown(2);
            self->mReturn = 2;
            self->mCalmTime = 0;
        }
        TowerSetShown(1);
        break;
    case 2:
        self->mCalmTime--;
        if (self->mCalmTime <= 0) {
            TowerSetShown(0);
            self->mReturn = 0;
            self->mCalmTime = 0;
        }
        if (self->mAlarm >= 4) {
            self->mAlarm = 4;
            TowerSetShown(1);
            self->mReturn = 1;
            gTower.mMissing = 0;
        }
        TowerSetShown(1);
        break;
    }
    gTowerAlarm.mStep = self->mReturn;
}

static void TowerRunGuards(Actor* self) {
    s32 i;
    s32 alarm = 0;

    for (i = 0; i < gTower.mCount; i++) {
        if (gTower.mSlots[i].mState == kSlotLives) {
            alarm = Max(alarm, gTower.mSlots[i].mGuard->mAlarm);
        } else if (gTower.mSlots[i].mState == kSlotOut) {
            TowerSlotUpdate(&gTower.mSlots[i], i);
        }
    }
    TowerTalk(&gTower);
    TowerLowerAlarm(alarm, &gTower);
    TowerAlarmUpdate(&gTower);
    gTower.mFlags = 0;
}

/* Remembers where Snake is. */
static void TowerSeeSnake(void) {
    gTowerSeenPlace = lbl_80580B20;
    gTowerSeenAt = gSnakePosition;
    gTowerSeenMap = lbl_80580AA8;
}

/* 1: the noise was near the stairs' foot (a guess). The game reads halves of floats: at is a Vec4 now, not the shorts it was once. */
static s32 TowerNoiseIsBelow(s16* at) {
    if (at[0] < -8000 || at[0] > -3000 || at[2] < -12500 || at[2] > -6000) {
        return 0;
    }
    return 1;
}

/* Snake has begun: the pad shakes, and the script's function is called once. */
#define BEGIN(script)                       \
    gTowerState = 1;                        \
    NewPadVibration(sShake1, 1);            \
    NewPadVibration(sShake2, 2);            \
    if (gTower.script >= 0) {               \
        ScriptCall(gTower.script, NULL);    \
        gTower.script = -1;                 \
    }

static void TowerStateUpdate(void) {
    s32 map = PlaceMap(lbl_80580B20);
    s32 zone = PlaceZone(lbl_80580B20);
    s32 zone2 = fn_7F0F7714(lbl_80580B20);
    s32 i;

    if (gPlayStopWait != 0 || gState->mLife <= 0) {
        return;
    }
    switch (gTowerState) {
    case 0:
        if (map == 0 && zone == zone2 && (zone == 36 || zone == 35)) {
            BEGIN(mStartScript)
        }
        if ((zone >= 2 && zone <= 19 || zone == 35) && lbl_80556E14 == kLoudNoise && TowerNoiseIsBelow((s16*)&gNoisePlace)) {
            BEGIN(mNoiseScript)
        }
        break;
    case 1:
        if (map == 3 && zone == 10) {
            gTowerState = 2;
        }
        break;
    case 2:
        if (map == 7 && zone >= 3 && zone <= 7) {
            gTowerState = 3;
        }
        break;
    case 3:
        if (zone == zone2 && map == 1 && zone == 18) {
            gTowerState = 4;
        }
        break;
    case 4:
        if (zone != zone2) {
            break;
        }
        if (map == 1 && zone == 24) {
            gTowerState = 5;
        } else if (map == 1 && zone >= 19 && zone <= 22) {
            gTowerState = 3;
        }
        break;
    case 5:
        if (zone != zone2) {
            break;
        }
        if (map == 9 && zone == 1) {
            gTowerState = 6;
        } else if (map == 1 && zone >= 19 && zone <= 22) {
            gTowerState = 3;
        }
        break;
    case 6:
        if (zone != zone2) {
            break;
        }
        if (map == 11 && zone == 1) {
            gTowerState = 7;
        } else if (map == 1 && zone >= 19 && zone <= 22) {
            gTowerState = 3;
        }
        break;
    case 7:
        if (zone != zone2) {
            break;
        }
        if (map == 13 && zone == 1) {
            gTowerState = 8;
        } else if (map == 1 && zone >= 19 && zone <= 22) {
            gTowerState = 3;
        }
        break;
    case 8:
        if (zone == zone2 && map == 14 && zone >= 4 && zone <= 7) {
            gTowerState = 9;
        }
        break;
    case 9:
        if (zone == zone2 && map == 15 && zone == 15) {
            gTowerState = kTowerTop;
        }
        break;
    case kTowerTop:
        if (gTowerAlarm.mStep == 0) {
            gTowerState = kTowerEnds;
            gTower.mStateTime = 0;
        }
        if (gTower.mAlarm < 240 && gTower.mCalmScript >= 0) {
            ScriptCall(gTower.mCalmScript, NULL);
            gTower.mCalmScript = -1;
        }
        break;
    case kTowerEnds:
        gTowerState = kTowerOver;
        for (i = 0; i < kSquadSlots; i++) {
            if (gTower.mSlots[i].mGuard != NULL) {
                gTowerState = kTowerEnds;
            }
        }
        break;
    case kTowerOver:
        break;
    }
    gTower.mStateTime++;
}

static void TowerUpdate(Actor* self) {
    TowerStateUpdate();
    TowerSeeSnake();
    TowerRunGuards(self);
    gTower.mFrames++;
    if (gTowerState == kTowerOver) {
        ActorEnd(self);
    }
}

static void TowerEnd(Actor* self) {
    if (gTower.mStatusBefore) {
        GameStatus2Set(0x80);
    }
    lbl_80561AD0 = 0;
}

static void TowerInit(Actor* self, s32 name, s32 maps) {
    s32 i;
    char* at;

    gTowerState = 0;
    gTower.x20_ = 0;
    gTower.mAlarm = 0;
    gTower.mStateTime = 0;
    for (i = 0; i < kSquadSlots; i++) {
        gTower.mSlots[i].mTime = 0;
        gTower.mSlots[i].mState = kSlotEmpty;
        gTower.mSlots[i].mStep = 0;
        gTower.mSlots[i].mGuard = NULL;
    }
    for (i = 0; i < kSquadSlots; i++) {
        gTower.mOrder[i] = i;
    }
    gTower.mFrames = 0;
    gTower.mReturn = 0;
    gTowerAlarm.mStep = 0;
    gTowerAlarm.mLeast = 0;
    gTower.mMap = MapOfBits(maps);
    at = ScriptFind('v');
    if (at != NULL) {
        gTower.mZoneCount = ScriptReadShortList(at, gTower.mZones);
    } else {
        gTower.mZoneCount = 1;
        gTower.mZones[0] = 0;
    }
    gTower.mZone = 0;
    gTowerAlarm.x8_ = 0;
    gTower.mTable.mCount = 1;
    gTower.mTable.mPairs[0].mKey = 0;
    gTower.mTable.mPairs[0].mValue = 0;
    gTower.mTable.mKey = maps;
    if (ScriptFind('e') != NULL) {
        gTower.mCalmScript = ScriptValue(ScriptMore());
    } else {
        gTower.mCalmScript = -1;
    }
    if (ScriptFind('t') != NULL) {
        gTower.mStartScript = ScriptValue(ScriptMore());
    } else {
        gTower.mStartScript = -1;
    }
    if (ScriptFind('u') != NULL) {
        gTower.mNoiseScript = ScriptValue(ScriptMore());
    } else {
        gTower.mNoiseScript = -1;
    }
    gTower.mCount = 0;
    at = ScriptFind('n');
    if (at != NULL) {
        gTower.mCount = ScriptCallAll(at);
    }
    gTower.x00_ = 0;
    gTower.x04_ = 0;
    gTower.x118_ = 0;
    gTower.mStatusBefore = GameStatus(0x80);
}

void* NewTower(s32 name, s32 maps) {
    Actor* self = ActorNew(4, 0x2000, 0x24, 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TowerUpdate, (ActorFunc)TowerEnd);
        TowerInit(self, name, maps);
    }
    return self;
}
