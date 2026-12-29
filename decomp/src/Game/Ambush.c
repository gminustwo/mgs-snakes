#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Ambush.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/JailGuard.h"
#include "Game/SoundPlace.h"

/* The squad's actor: a clock that says where its guards go, who of them is the nearest, the alarm, and the end when three are dead. */

typedef struct AmbushActor {
    ActorListEnd mActor;            /* 0x00 */
    s32 mName;                      /* 0x20 */
    s32 x24_;
} AmbushActor;
CHECK_SIZEOF(AmbushActor, 0x28);


extern s32 gAmbushCall;             /* 80561958  frames until one of them may talk again (a guess) */

s32 AmbushAdd(Ambusher* guard) {
    s32 i;

    for (i = 0; i < kSquadSlots; i++) {
        if (gAmbush.mSlots[i].mGuard == NULL) {
            gAmbush.mSlots[i].mGuard = guard;
            gAmbush.mSlots[i].mState = kSlotLives;
            return i;
        }
    }
    return -1;
}

void AmbushRemove(s32 number) {
    gAmbush.mSlots[number].mGuard = NULL;
    gAmbush.mSlots[number].mState = kSlotOut;
}

void AmbushSetLeast(s32 alarm) {
    gAmbushAlarm.mLeast = alarm;
}

void AmbushTellPlace(void) {
    gAmbush.mSnakePlace = gAmbushSeenPlace;
    gAmbush.mSnakeAt = gAmbushSeenAt;
    gAmbush.mSnakeMap = gAmbushSeenMap;
}

s32 AmbushTableFind(s32 key, s32 pair) {
    SquadTable* table = &gAmbush.mTable;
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

/* The zone where the next guard comes. The game compares directions here, not distances. */
static void AmbushChooseZone(void) {
    Angles at;
    Angles snake;
    s32 best;
    s32 most;
    s32 i;

    most = 0;
    best = 0;
    for (i = 0; i < gAmbush.mZoneCount; i++) {
        MapZone* zone = fn_7F033764(gAmbush.mMap->mGround, gAmbush.mZones[i]);
        s32 way;

        at.x = zone->x;
        at.y = gSnakePosition.y;
        at.z = zone->z;
        FloatsToShorts(&gSnakePosition.x, &snake.x);
        way = fn_7F0A94E8(&at.x, &snake.x);
        if (way > most) {
            most = way;
            best = i;
        }
    }
    gAmbush.mZone = best;
}

static s32 sKeepsAway[kSquadSlots] = {3000, 4000, 7000, 8000, 8000, 8000, 8000, 8000};

/* Sorts them by how near Snake is; the first come close, the others stay behind. */
static void AmbushSort(Ambush* self) {
    s32 k;
    s32 i;
    s32 last;
    s32 now;
    s32 number;
    s32 distances[kSquadSlots];

    for (i = 0; i < self->mCount; i++) {
        Ambusher* guard = self->mSlots[gAmbush.mOrder[i]].mGuard;

        if (guard != NULL) {
            distances[i] = guard->mSnakeDistance;
        }
    }
    now = self->mCount - 1;
    while (now >= 0) {
        last = -1;
        for (i = 1; i <= now; i++) {
            s32 distance = distances[i - 1];

            if (distances[i - 1] > distances[i]) {
                distances[i - 1] = distances[i];
                distances[i] = distance;
                number = gAmbush.mOrder[i - 1];
                gAmbush.mOrder[i - 1] = gAmbush.mOrder[i];
                gAmbush.mOrder[i] = number;
                last = i - 1;
            }
        }
        now = last;
    }
    for (k = 0; k < self->mCount; k++) {
        Ambusher* guard;

        number = gAmbush.mOrder[k];
        guard = self->mSlots[number].mGuard;
        if (guard != NULL) {
            guard->mKeepsAway = sKeepsAway[number];
        }
    }
}

/* One of those who want to say something may, the nearest one. Here nothing comes of it. */
static void AmbushTalk(Ambush* self) {
    s32 i;
    s32 what;
    s32 nearest;

    if (--gAmbushCall < 0) {
        gAmbushCall = 0;
    }
    if (gAmbushCall > 0) {
        return;
    }
    what = 0;
    nearest = 100000;
    for (i = 0; i < self->mCount; i++) {
        if (self->mSlots[i].mState == kSlotLives) {
            Ambusher* guard = self->mSlots[i].mGuard;

            if (guard->x1b10_ != 0 && guard->mSnakeDistance < nearest) {
                what = guard->x1b10_;
                nearest = guard->mSnakeDistance;
            }
            guard->x1b10_ = 0;
        }
    }
    if (what != 0) {
        gAmbushCall = 30;
    }
}

/* Somebody new comes for one who died. */
static void AmbushSlotUpdate(AmbushSlot* slot, s32 number) {
    switch (slot->mStep) {
    case 0:
        if (slot->mState == kSlotOut) {
            slot->mStep = 1;
            slot->mTime = 1;
            gAmbush.mMissing++;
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
        switch (gAmbush.mReturn) {
        case 0:
            if (gAmbush.mFlags & 1) {
                AmbushChooseZone();
                slot->mState = kSlotLives;
                slot->mStep = 0;
            }
            break;
        case 1:
            if (gAmbush.mMissing < 0) {
                AmbushChooseZone();
                slot->mState = kSlotLives;
                slot->mStep = 0;
            }
            break;
        }
        break;
    }
}

static void AmbushLowerAlarm(s32 alarm, Ambush* self) {
    if (self->mAlarm - alarm > 4) {
        self->mAlarm -= 4;
    } else {
        self->mAlarm = alarm;
    }
    if (self->mAlarm < gAmbushAlarm.mLeast) {
        self->mAlarm = gAmbushAlarm.mLeast;
    }
    AmbushSetLeast(0);
}

static void AmbushSetShown(s32 on) {
    gState->x13e_ = on;
}

static void AmbushAlarmUpdate(Ambush* self) {
    switch (self->mReturn) {
    case 0:
        if (self->mAlarm >= 4) {
            self->mAlarm = 4;
            gState->x13e_ = 1;
            gState->x4ec_ = 0x400;
            self->mReturn = 1;
            gState->x16a_++;
            SoundPlay(0, 63, 0x4B5);
            self->mMissing = 0;
        }
        break;
    case 1:
        if (self->mAlarm <= 0) {
            if (gState->x4ec_ >= 0) {
                gState->x4ec_ -= 16;
            } else {
                self->mReturn = 2;
            }
        }
        break;
    case 2:
        self->mCalmTime--;
        if (self->mCalmTime <= 0) {
            AmbushSetShown(0);
            self->mReturn = 0;
            self->mCalmTime = 0;
        }
        if (self->mAlarm >= 4) {
            self->mAlarm = 4;
            AmbushSetShown(1);
            self->mReturn = 1;
            SoundPlay(0, 63, 0x4B5);
            self->mMissing = 0;
        }
        break;
    }
    gAmbushAlarm.mStep = self->mReturn;
}

static void AmbushThink(AmbushActor* self) {
    s32 i;
    s32 alarm = 0;

    for (i = 0; i < gAmbush.mCount; i++) {
        if (gAmbush.mSlots[i].mState == kSlotLives) {
            alarm = Max(alarm, gAmbush.mSlots[i].mGuard->mAlarm);
        } else if (gAmbush.mSlots[i].mState == kSlotOut) {
            AmbushSlotUpdate(&gAmbush.mSlots[i], i);
        }
    }
    AmbushTalk(&gAmbush);
    AmbushLowerAlarm(alarm, &gAmbush);
    AmbushAlarmUpdate(&gAmbush);
    AmbushSort(&gAmbush);
    gAmbush.mFlags = 0;
}

/* Remembers where Snake is while he is on the map. */
static void AmbushSeeSnake(void) {
    s32 place = lbl_80580B20;

    if ((place & 0xFF) == ((place >> 8) & 0xFF) && (place & 0xFF) != 0xFF) {
        gAmbushSeenPlace = place;
        FloatsToShorts(&gSnakePosition.x, &gAmbushSeenAt.x);
        gAmbushSeenMap = lbl_80580AA8;
    }
}

#define STATE(frames, next)                 \
    if (gAmbush.mStateTime > (frames)) {    \
        gAmbushState = (next);              \
        gAmbush.mStateTime = 0;             \
    }                                       \
    if (gAmbush.mMissing >= 3) {            \
        gAmbushState = kAmbushOver;         \
    }                                       \
    break

static void AmbushStateUpdate(void) {
    s32 i;

    fn_7F0B9990(2, 16, 181, 0);
    switch (gAmbushState) {
    case 0:
        STATE(360, 1);
    case 1:
        STATE(120, 2);
    case 2:
        STATE(180, 3);
    case 3:
        STATE(360, 4);
    case 4:
        STATE(120, 5);
    case 5:
        STATE(180, 6);
    case 6:
        STATE(360, 7);
    case 7:
        STATE(120, 8);
    case 8:
        STATE(180, 9);
    case 9:
        STATE(360, 10);
    case 10:
        STATE(120, 11);
    case 11:
        STATE(180, 0);
    case kAmbushFails:
        STATE(180, 0);
    case kAmbushOver:
        if (gAmbushAlarm.mStep == 0) {
            gAmbushState = kAmbushEnds;
            for (i = 0; i < kSquadSlots; i++) {
                if (gAmbush.mSlots[i].mGuard != NULL) {
                    gAmbushState = kAmbushOver;
                }
            }
        }
        if (gPlayStopWait == 0 && gState->mLife > 0 && gAmbush.mEndScript >= 0) {
            ScriptCall(gAmbush.mEndScript, NULL);
            gAmbush.mEndScript = -1;
        }
        break;
    case kAmbushEnds:
        break;
    }
    gAmbush.mStateTime++;
}

static void AmbushUpdate(AmbushActor* self) {
    AmbushStateUpdate();
    AmbushSeeSnake();
    AmbushThink(self);
    gAmbush.mFrames++;
    if (gState->x13e_ == 0 && gAmbushState == kAmbushEnds) {
        ActorEnd(self);
    }
}

static void AmbushEnd(AmbushActor* self) {
}

static void AmbushInit(AmbushActor* self, s32 name, s32 maps) {
    s32 i;
    char* at;

    self->mName = name;
    gAmbushState = 0;
    gAmbush.x20_ = 0;
    gAmbush.mAlarm = 0;
    gAmbush.mStateTime = 0;
    for (i = 0; i < kSquadSlots; i++) {
        gAmbush.mSlots[i].mTime = 0;
        gAmbush.mSlots[i].mState = kSlotEmpty;
        gAmbush.mSlots[i].mStep = 0;
        gAmbush.mSlots[i].mGuard = NULL;
    }
    for (i = 0; i < kSquadSlots; i++) {
        gAmbush.mOrder[i] = i;
    }
    gAmbush.mFrames = 0;
    gAmbush.mReturn = 0;
    gAmbushAlarm.mStep = 0;
    gAmbushAlarm.mLeast = 0;
    gAmbush.mMap = MapOfBits(maps);
    at = ScriptFind('v');
    if (at != NULL) {
        gAmbush.mZoneCount = ScriptReadShortList(at, gAmbush.mZones);
    } else {
        gAmbush.mZoneCount = 1;
        gAmbush.mZones[0] = 0;
    }
    gAmbush.mZone = 0;
    gAmbush.mMissing = 0;
    gAmbushAlarm.x8_ = 0;
    if (ScriptFind('e') != NULL) {
        gAmbush.mEndScript = ScriptValue(ScriptMore());
    } else {
        gAmbush.mEndScript = -1;
    }
    gAmbush.mCount = 0;
    at = ScriptFind('n');
    if (at != NULL) {
        gAmbush.mCount = ScriptCallAll(at);
    }
    gAmbush.x00_ = 0;
    gAmbush.x04_ = 0;
    gAmbush.x110_ = 0;
}

void* NewAmbush(s32 name, s32 maps) {
    AmbushActor* self = ActorNew(4, 0x2000, sizeof(AmbushActor), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)AmbushUpdate, (ActorFunc)AmbushEnd);
        AmbushInit(self, name, maps);
    }
    return self;
}
