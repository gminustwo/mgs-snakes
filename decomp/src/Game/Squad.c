#include "Game/Squad.h"

#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/JailGuard.h"

/* The guards of one place as a whole: the alarm, where new ones come from, and by where Snake is and how many are dead a state that
 * they all go by. */

typedef struct SquadActor {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    s32 mName;                      /* 0x20 */
    s32 x24_;
} SquadActor;
CHECK_SIZEOF(SquadActor, 0x28);

s32 SquadAdd(Genome* guard) {
    s32 i;

    for (i = 0; i < kSquadSlots; i++) {
        if (gSquad.mSlots[i].mGuard == NULL) {
            gSquad.mSlots[i].mGuard = guard;
            gSquad.mSlots[i].mState = kSlotLives;
            return i;
        }
    }
    return -1;
}

void SquadRemove(s32 number) {
    gSquad.mSlots[number].mGuard = NULL;
    gSquad.mSlots[number].mState = kSlotOut;
}

void SquadSetLeast(s32 alarm) {
    gSquadAlarm.mLeast = alarm;
}

void SquadTellPlace(void) {
    gSquad.mSnakePlace = gSnakeSeenPlace;
    gSquad.mSnakeAt = gSnakeSeenAt;
    gSquad.mSnakeMap = gSnakeSeenMap;
}

s32 SquadTableFind(s32 key, s32 pair) {
    SquadTable* table = &gSquad.mTable;
    s32 i;

    if (table->mKey == key) {
        for (i = 0; i < table->mCount; i++) {
            if (table->mPairs[i].mKey == pair) {
                return table->mPairs[i].mValue;
            }
        }
    } else {
        return 0;
    }
    return -1;
}

s32 SquadIsAlarmed(void) {
    return gSquad.mAlarmWait > 0;
}

void SquadGuardDied(void) {
    gSquad.mAlarmWait = 5;
    gSquad.mDead++;
}

void SquadRaiseAlarm(void) {
    if (gSquad.mAlarmStart == 0) {
        gSquad.mAlarmWait = 5;
        gSquad.mAlarmStart = 1;
    }
}

/* The next guard comes from the zone with the greatest angle to Snake (a guess: they wanted the distance). */
static void SquadChooseZone(void) {
    s32 which;
    s32 most;
    s32 i;

    most = 0;
    which = 0;
    for (i = 0; i < gSquad.mZoneCount; i++) {
        MapZone* zone = fn_7F033764(gSquad.mMap->mGround, gSquad.mZones[i]);
        Angles there;
        Angles snake;
        s32 angle;

        there.x = zone->x;
        there.y = gSnakePosition.y;
        there.z = zone->z;
        FloatsToShorts(&gSnakePosition.x, &snake.x);
        angle = fn_7F0A94E8(&there.x, &snake.x);
        if (angle > most) {
            most = angle;
            which = i;
        }
    }
    gSquad.mZone = which;
}

/* Of all that want to talk the one nearest to Snake counts, and then nobody for a second. */
static void SquadTalk(Squad* squad) {
    s32 i;
    s32 what;
    s32 nearest;

    if (--gSquadCall < 0) {
        gSquadCall = 0;
    }
    if (gSquadCall > 0) {
        return;
    }
    what = 0;
    nearest = 100000;
    for (i = 0; i < squad->mCount; i++) {
        if (squad->mSlots[i].mState == kSlotLives) {
            Genome* guard = squad->mSlots[i].mGuard;

            if (guard->x1b10_ != 0 && guard->mSnakeDistance < nearest) {
                what = guard->x1b10_;
                nearest = guard->mSnakeDistance;
            }
            guard->x1b10_ = 0;
        }
    }
    if (what != 0) {
        gSquadCall = 60;
    }
}

static void SquadReplace(SquadSlot* slot, s32 number) {
    switch (slot->mStep) {
    case 0:
        if (slot->mState == kSlotOut) {
            slot->mStep = 1;
            slot->mTime = 1;
            gSquad.mMissing++;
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
        switch (gSquad.mAlarmStep) {
        case 0:
            if (gSquad.mFlags & 1) {
                SquadChooseZone();
                slot->mState = kSlotLives;
                slot->mStep = 0;
            }
            break;
        case 1:
            if (gSquad.mMissing < 0) {        /* never */
                SquadChooseZone();
                slot->mState = kSlotLives;
                slot->mStep = 0;
            }
            break;
        }
        break;
    }
}

static void SquadSetAlarm(s32 alarm, Squad* squad) {
    if (squad->mAlarm - alarm > 4) {
        squad->mAlarm -= 4;
    } else {
        squad->mAlarm = alarm;
    }
    if (squad->mAlarm < gSquadAlarm.mLeast) {
        squad->mAlarm = gSquadAlarm.mLeast;
    }
    SquadSetLeast(0);
}

static void SquadSetJamming(s32 on);

static void SquadRunAlarm(Squad* squad) {
    switch (squad->mAlarmStep) {
    case 0:
        if (gSquadState == 1 || gSquadState == 2 || gSquadState == 11 || gSquad.mAlarmStart == 1 || gSquad.mNoise >= 10) {
            gSquad.mAlarmStart = 2;
            squad->mAlarm = 4;
            gState->x16a_++;
            gState->x13e_ = 1;
            gState->x4ec_ = 0x400;
            squad->mAlarmStep = 1;
            if (gSquad.mScripts[0] >= 0) {
                ScriptCall(gSquad.mScripts[0], NULL);
            }
        }
        if (gSquad.mDead == gSquad.mCount) {
            SquadSetJamming(0);
            squad->mAlarmStep = 2;
            squad->mCalmTime = 0;
        }
        break;
    case 1:
        if (squad->mAlarm <= 0) {
            if (gState->x4ec_ >= 0) {
                gState->x4ec_ -= 0x10;
            } else {
                SquadSetJamming(0);
                squad->mAlarmStep = 2;
                squad->mCalmTime = 0;
            }
        } else if (gSquadState == 0 || gSquadState == 3 || gSquadState == 10) {
            if (gState->x4ec_ > 0x110) {
                gState->x4ec_ -= 0x10;
            }
            if (gState->x4ec_ < 0x100) {
                gState->x4ec_ += 0x10;
            } else {
                gState->x4ec_ -= 4;
            }
        } else {
            gState->x4ec_ = 0x400;
        }
        break;
    case 2:
        squad->mCalmTime--;
        break;
    }
    gSquadAlarm.mStep = squad->mAlarmStep;
}

static void SquadSetJamming(s32 on) {
    gState->x13e_ = on;
}

static void SquadRunGuards(SquadActor* self) {
    s32 i;
    s32 alarm = 0;

    for (i = 0; i < gSquad.mCount; i++) {
        if (gSquad.mSlots[i].mState == kSlotLives) {
            alarm = Max(alarm, gSquad.mSlots[i].mGuard->mAlarm);
        } else if (gSquad.mSlots[i].mState == kSlotOut) {
            SquadReplace(&gSquad.mSlots[i], i);
        }
    }
    SquadTalk(&gSquad);
    SquadSetAlarm(alarm, &gSquad);
    SquadRunAlarm(&gSquad);
    gSquad.mFlags = 0;
    if (--gSquad.mAlarmWait < 0) {
        gSquad.mAlarmWait = 0;
    }
}

/* Snake's place is known while he is inside one zone, not between two. */
static void SquadFindSnake(void) {
    s32 place = lbl_80580B20;
    s32 zone = place & 0xFF;

    if (zone == (place >> 8 & 0xFF) && zone != 0xFF) {
        gSnakeSeenPlace = place;
        FloatsToShorts(&gSnakePosition.x, &gSnakeSeenAt.x);
        gSnakeSeenMap = lbl_80580AA8;
    }
}

/* Where Snake is: on the way through the middle, */
static s32 SnakeIsOnWay(s32 whole) {
    if (gSnakePosition.x < 4500.0f) {
        return 0;
    }
    if (gSnakePosition.x > 7500.0f) {
        return 0;
    }
    if (gSnakePosition.z < -16000.0f) {
        return 0;
    }
    if (whole == 1 && gSnakePosition.z > 6000.0f) {
        return 0;
    }
    return 1;
}

/* at its end, */
static s32 SnakeIsAtEnd(s32 wide) {
    if (wide == 0) {
        if (gSnakePosition.z > -15000.0f) {
            return 0;
        }
    } else {
        if (gSnakePosition.z > -13000.0f) {
            return 0;
        }
    }
    return 1;
}

/* or 0: beside it, 1, 2: behind it. */
static s32 SnakeIsBeside(s32 where) {
    if (where == 0) {
        if (gSnakePosition.x < 4500.0f && gSnakePosition.z < 6000.0f) {
            return 1;
        }
        if (gSnakePosition.x > 7500.0f && gSnakePosition.z < 6000.0f) {
            return 1;
        }
    }
    if (where == 1) {
        if (gSnakePosition.x > 7500.0f && gSnakePosition.x > -23000.0f && gSnakePosition.z < -19000.0f) {
            return 1;
        }
    }
    if (where == 2) {
        if (gSnakePosition.z < -22900.0f) {
            return 1;
        }
    }
    return 0;
}

/* The state of the first guard who lives, of three. */
#define FOLLOW_WITH_FIRST()                            \
    if (gSquad.mSlots[0].mState == kSlotLives) {       \
        gSquadState = 11;                              \
    } else if (gSquad.mSlots[1].mState == kSlotLives) { \
        gSquadState = 12;                              \
    } else if (gSquad.mSlots[2].mState == kSlotLives) { \
        gSquadState = 13;                              \
    }

#define GO_BACK_BY_DEAD()    \
    switch (dead) {          \
    case 0:                  \
        gSquadState = 1;     \
        break;               \
    case 1:                  \
        gSquadState = 4;     \
        break;               \
    case 2:                  \
        gSquadState = 7;     \
        break;               \
    }                        \
    gSquad.mStateTime = 0

static void SquadRunState(SquadActor* self) {
    s32 dead = gSquad.mDead;
    s32 i;

    fn_7F0B9990(2, 16, 0xB5, 0);
    switch (gSquadState) {
    case 0:
        if (dead != 0) {
            gSquadState = 2;
            gSquad.mStateTime = 0;
        } else if (SnakeIsOnWay(1)) {
            gSquadState = 1;
            gSquad.mStateTime = 0;
        } else if (SnakeIsBeside(0)) {
            gSquadState = 10;
            gSquad.mStateTime = 0;
        } else if (SnakeIsBeside(1) || SnakeIsBeside(2)) {
            FOLLOW_WITH_FIRST();
            gSquad.mStateTime = 0;
        }
        break;
    case 1:
        if (dead != 0) {
            gSquadState = 2;
            gSquad.mStateTime = 0;
        } else if (SnakeIsAtEnd(0)) {
            gSquadState = 9;
            gSquad.mStateTime = 0;
        } else if (!SnakeIsOnWay(0)) {
            gSquadState = 0;
            gSquad.mStateTime = 0;
        } else if (SnakeIsBeside(0)) {
            gSquadState = 10;
            gSquad.mStateTime = 0;
        } else if (SnakeIsBeside(1) || SnakeIsBeside(2)) {
            FOLLOW_WITH_FIRST();
        }
        break;
    case 2:
        if (dead > 2) {
            gSquadState = 8;
            gSquad.mStateTime = 0;
        }
        if (gSquad.mStateTime > 300) {
            gSquadState = 3;
            gSquad.mStateTime = 0;
        }
        break;
    case 3:
        if (dead > 1) {
            gSquadState = 5;
            gSquad.mStateTime = 0;
        } else if (SnakeIsOnWay(0)) {
            if (gSquad.mStateTime > 240 || SnakeIsOnWay(1)) {
                gSquadState = 4;
                gSquad.mStateTime = 0;
            }
        } else if (SnakeIsAtEnd(0)) {
            gSquadState = 9;
            gSquad.mStateTime = 0;
        } else {
            gSquad.mStateTime = 0;
        }
        break;
    case 4:
        if (dead > 1) {
            gSquadState = 5;
            gSquad.mStateTime = 0;
        } else if (!SnakeIsOnWay(0)) {
            gSquadState = 3;
            gSquad.mStateTime = 0;
        } else if (SnakeIsAtEnd(0)) {
            gSquadState = 9;
            gSquad.mStateTime = 0;
        } else {
            gSquad.mStateTime = 0;
        }
        break;
    case 5:
        if (dead > 2) {
            gSquadState = 8;
            gSquad.mStateTime = 0;
        }
        if (gSquad.mStateTime > 120) {
            gSquadState = 6;
            gSquad.mStateTime = 0;
        }
        break;
    case 6:
        if (dead > 2) {
            gSquadState = 8;
            gSquad.mStateTime = 0;
        } else if (gSquad.mStateTime > 1) {
            gSquadState = 7;
            gSquad.mStateTime = 0;
        }
        break;
    case 7:
        if (dead > 2) {
            gSquadState = 8;
            gSquad.mStateTime = 0;
        } else if (gSquad.mStateTime > 120) {
            gSquadState = 5;
            gSquad.mStateTime = 0;
        } else if (SnakeIsAtEnd(0)) {
            gSquadState = 9;
            gSquad.mStateTime = 0;
        }
        break;
    case 8:
        if (dead > 2) {
            gSquadState = 15;
            gSquad.mStateTime = 0;
        }
        break;
    case 9:
        if (!SnakeIsAtEnd(1)) {
            GO_BACK_BY_DEAD();
        }
        if (gSquad.mMissing > 2) {
            gSquadState = 8;
            gSquad.mStateTime = 0;
        }
        if (SnakeIsBeside(1) || SnakeIsBeside(2)) {
            gSquadState = 10;
            gSquad.mStateTime = 0;
        }
        break;
    case 10:
        if (!SnakeIsBeside(0)) {
            GO_BACK_BY_DEAD();
        }
        if (gSquad.mMissing > 2) {
            gSquadState = 8;
            gSquad.mStateTime = 0;
        }
        if (SnakeIsBeside(1) || SnakeIsBeside(2)) {
            FOLLOW_WITH_FIRST();
        }
        break;
    case 11:
    case 12:
    case 13:
        if (!SnakeIsAtEnd(1) || !SnakeIsBeside(1) && !SnakeIsBeside(2)) {
            GO_BACK_BY_DEAD();
        }
        if (SnakeIsBeside(1) || SnakeIsBeside(2)) {
            FOLLOW_WITH_FIRST();
        }
        break;
    case 14:
        if (gSquad.mStateTime > 120) {
            gSquadState = 0;
            gSquad.mStateTime = 0;
        }
        break;
    case 15:
        if (gSquadAlarm.mStep == 2) {
            gSquadState = 16;
            for (i = 0; i < kSquadSlots; i++) {
                if (gSquad.mSlots[i].mGuard != NULL) {
                    gSquadState = 15;
                }
            }
        }
        break;
    case 16:
        break;
    }
    gSquad.mStateTime++;
}

static void SquadUpdate(SquadActor* self) {
    SquadRunState(self);
    SquadFindSnake();
    SquadRunGuards(self);
    gSquad.mFrames++;
    gSquad.mFrames++;
    if (gState->x13e_ == 0 && gSquadState == 16) {
        ActorEnd(self);
    }
}

static void SquadEnd(SquadActor* self) {
    if (gSquad.mEndScript >= 0 && gSquadState == 16) {
        ScriptCall(gSquad.mEndScript, NULL);
    }
}

static s32 SquadReadScripts(void) {
    s32 count;
    s32 i;
    char* at;

    for (i = 0; i < kSquadSlots; i++) {
        gSquad.mScripts[i] = -1;
    }
    count = 0;
    at = ScriptFind('a');
    if (at != NULL) {
        while (at != NULL) {
            if (count >= kSquadSlots) {
                return -1;
            }
            gSquad.mScripts[count] = ScriptValue(at);
            at = ScriptMore();
            count++;
        }
    }
    return count;
}

static void SquadInit(SquadActor* self, s32 name, s32 maps) {
    s32 i;
    char* at;

    self->mName = name;
    gSquadState = 0;
    gSquad.x24_ = 0;
    gSquad.mAlarm = 0;
    gSquad.mStateTime = 0;
    gSquad.mMissing = 0;
    gSquad.mAlarmWait = 0;
    gSquad.mDead = 0;
    gSquad.mAlarmStart = 0;
    for (i = 0; i < kSquadSlots; i++) {
        gSquad.mSlots[i].mTime = 0;
        gSquad.mSlots[i].mState = kSlotEmpty;
        gSquad.mSlots[i].mStep = 0;
        gSquad.mSlots[i].mGuard = NULL;
    }
    for (i = 0; i < kSquadSlots; i++) {
        gSquad.mOrder[i] = i;
    }
    gSquad.mFrames = 0;
    gSquad.mAlarmStep = 0;
    gSquad.mNoise = 0;
    gSquadAlarm.mStep = 0;
    gSquadAlarm.mLeast = 0;
    gSquad.mMap = MapOfBits(maps);
    if (ScriptFind('e') != NULL) {
        gSquad.mEndScript = ScriptValue(ScriptMore());
    } else {
        gSquad.mEndScript = -1;
    }
    SquadReadScripts();
    at = ScriptFind('v');
    if (at != NULL) {
        gSquad.mZoneCount = ScriptReadShortList(at, gSquad.mZones);
    } else {
        gSquad.mZoneCount = 1;
        gSquad.mZones[0] = 0;
    }
    for (i = 0; i < gSquad.mZoneCount; i++) {
    }
    gSquad.mZone = 0;
    gSquadAlarm.x8_ = 0;
    gSquad.mCount = 0;
    at = ScriptFind('n');
    if (at != NULL) {
        gSquad.mCount = ScriptCallAll(at);
    }
    gSquad.x00_ = 0;
    gSquad.x04_ = 0;
    gSquad.x114_ = 0;
}

void* NewSquad(s32 name, s32 maps) {
    SquadActor* self = ActorNew(4, 0x2000, sizeof(SquadActor), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SquadUpdate, (ActorFunc)SquadEnd);
        SquadInit(self, name, maps);
    }
    return self;
}
