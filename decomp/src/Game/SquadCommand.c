#include "Game/SquadCommand.h"
#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Game/Breath.h"
#include "Game/Caption.h"
#include "Game/Escort.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/Items.h"
#include "Game/JailGuard.h"
#include "Game/Map.h"
#include "Game/MenuFont.h"
#include "Game/PadVibration.h"
#include "Game/ScriptEvents.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/SquadMembers.h"
#include "Game/SquadRadio.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/WatcherList.h"
#include "Sound/Voice.h"

/* What all guards of a stage do together: the alarm, the search after it and the time of caution, reports by radio, and where Snake is
 * looked for. A script's command makes it. What the numbers mean is a guess in many places. */

typedef struct SquadCommand {
    Actor* mNext;                   /* 0x00  an Actor's first fields */
    u8 mActor[0x1C];
    WatcherSquad* mSquad;           /* 0x20 */
} SquadCommand;
CHECK_SIZEOF(SquadCommand, 0x24);

enum { kAlarmFull = 0x400, kSearchTime = 1200, kReports = 8 };

enum {                              /* GameState.x13e_; the names are guesses */
    kSquadCalm,
    kSquadAlarm,
    kSquadSearches,
    kSquadIsCareful
};

#define kGone 0x100080004000LL      /* WatcherActs.mFlags: he doesn't count any more */


void fn_7F22EE5C(void);                                     /* ends what the second view shows (a guess) */

static void SquadFollowSnake(WatcherSquad* self) {
    s32 zone = lbl_80580B20 & 0xFF;
    s32 zone2 = lbl_80580B20 >> 8 & 0xFF;

    self->x5e8_ = 1;
    if (zone == zone2 && zone != 0xFF && !(gSnakeStatus & 0x2000) && gSnakeControl != NULL) {
        self->mPlace = lbl_80580B20;
        self->mMap = gSnakeControl->mMap;
        self->mAt = gSnakePosition;
    }
    if (zone == 0xFF || zone2 == 0xFF) {
        self->mSnakeHasPlace = 0;
    } else {
        self->mSnakeHasPlace = 1;
    }
    if ((gSnakeStatus & 0x1000) && !(gSnakeStatus & 0x2000)) {
        Vec4 at = gSnakePosition;
        MapZone* middle;
        s32 place;

        at.y += 1000.0f;
        place = fn_7F1025F8(gSnakeControl->mMap, &at, -1);
        self->x5e8_ = 1;
        middle = fn_7F033764(gSnakeControl->mMap, place & 0xFF);
        self->mAt.x = middle->x;
        self->mAt.y = middle->y;
        self->mAt.z = middle->z;
        self->mPlace = place;
        self->mMap = gSnakeControl->mMap;
    }
}

/* How many have none of these flags. */
static s32 SquadCountWithout(u64 flags) {
    WatcherTeam* team;
    WatcherSquad* squad = &gWatcherSquad;
    WatcherWork* work;
    WatcherGroup* group;
    s32 m, i, k;
    s32 count = 0;

    for (i = 0; i < squad->mTeamCount; i++) {
        team = squad->mTeams[i];
        for (k = 0; k < team->mCount; k++) {
            group = team->mGroups[k];
            for (m = 0; m < group->mCount; m++) {
                work = group->mMembers[m];
                if (work != NULL && !(work->x32c_ & 1) && !(work->x330_ & 0x400) && !(work->mActs->mFlags & flags)) {
                    count++;
                }
            }
        }
    }
    return count;
}

static void SquadHears(WatcherSquad* self) {
    if (SquadCountWithout(kGone) != 0) {
        if (!(self->mOrders & 3)) {
            self->mWanted = gNoisePlace;
            self->mWantedMap = gNoiseMap;
        }
        if (self->mNoiseWait == 0) {
            self->mNoiseWait = 60;
            self->mNoises++;
            if (!(lbl_80571100 & 0x100) && self->mNoises > 6) {
                fn_7F16E364(1);
            }
            if (!(self->mOptions & 0x800) && (gState->mFlags & 0x800)) {
                self->mFlags |= 4;
            }
        }
    }
}

static void SquadAnswerNoise(WatcherSquad* self) {
    if (self->mNoiseWait > 0) {
        if (gState->x13e_ == kSquadAlarm) {
            self->mNoiseWait = 1;
        }
        if (self->mNoiseWait == 1) {
            fn_7F1701E4(kAlarmFull);
        }
        self->mNoiseWait--;
    }
}

static void SquadListen(WatcherSquad* self) {
    self->mNoise = lbl_80556E14;
    self->mNoiseDistance = 0;
    if ((self->mFlags & 0x100000) || (self->mOptions & 0x4000)) {
        self->mNoise = 0;
    } else {
        switch (self->mNoise) {
        case 5:
        case 6:
        case 9:
            fn_7F1709B8(self);
            break;
        case 11:
            SquadHears(self);
            break;
        case 2:
        case 3:
        case 4:
        case 8:
        case 10:
            break;
        default:
            self->mNoise = 0;
            break;
        }
    }
    SquadAnswerNoise(self);
}

static void SquadClear274(WatcherSquad* self) {
    self->x274_ = 0;
    self->x28c_ = -1;
}

static void SquadLookAtAll(WatcherSquad* self) {
    s32 i, k, m;

    self->mUpCount = 0;
    self->mBusyCount = 0;
    GameStatusClear(8);
    for (i = 0; i < self->mTeamCount; i++) {
        WatcherTeam* team = self->mTeams[i];

        for (k = 0; k < team->mCount; k++) {
            WatcherGroup* group = team->mGroups[k];

            for (m = 0; m < group->mCount; m++) {
                WatcherWork* work = group->mMembers[m];

                if (work != NULL) {
                    if (!(work->mActs->mFlags & 0x40000000)) {
                        self->mUpCount++;
                    }
                    if (self->mBusyCount < 24 && ((work->mActs->mFlags & 0x400080000401CLL) || (work->x324_ & 0x100))) {
                        self->mBusy[self->mBusyCount] = work;
                        self->mBusyCount++;
                    }
                    if (work->x186_ == 3) {
                        GameStatusSet(8);
                    }
                }
            }
        }
    }
    if (self->mSeen & 1) {
        lbl_80556CAC |= 1;
        if (!(self->mOptions & 0x800) && (gState->mFlags & 0x800)) {
            self->mFlags |= 4;
        }
        if (GameStatus(1) == 0) {
            ScriptEventCall(kScriptEventQ);
            GameStatusSet(1);
            ScriptEventCall(kScriptEventS);
        }
    } else {
        GameStatusClear(1);
    }
    if (self->mSeen & 2) {
        GameStatusSet(4);
    } else {
        GameStatusClear(4);
    }
    if (!(self->mOptions & 0x800) && (gState->mFlags & 0x800) && (self->mFlags & 4)) {
        if (lbl_80571124 == 0) {
            PlayOver(NULL);
        }
        if (lbl_80571124 == 30) {
            PlayOverContinue(NULL);
        }
        lbl_80571124++;
    }
}

static void SquadCountGone(WatcherSquad* self) {
    s32 lies = WatcherLiesCount();
    s32 remains = WatcherRemainsCount();

    self->mGoneCount = lies + remains + self->mUpCount;
}

static void SquadAlarm(WatcherSquad* self) {
    WatcherWork* work;
    WatcherTeam* team;
    WatcherGroup* group;
    s32 k, m, i;

    self->mAlarmMost = 0;
    for (i = 0; i < self->mTeamCount; i++) {
        team = self->mTeams[i];
        for (k = 0; k < team->mCount; k++) {
            group = team->mGroups[k];
            for (m = 0; m < group->mCount; m++) {
                work = group->mMembers[m];
                if (work != NULL && !(work->x330_ & 0x400)) {
                    if (self->mAlarmMost < work->mAlarm) {
                        self->mAlarmMost = work->mAlarm;
                    }
                }
            }
        }
    }
    if (self->mAlarmMost < self->mAlarmLeast) {
        self->mAlarmMost = self->mAlarmLeast;
    }
    self->mAlarmLeast = 0;
    self->mAlarm -= 0x10;
    if (self->mAlarm < 0) {
        self->mAlarm = 0;
    }
    if (self->mAlarm < self->mAlarmMost) {
        self->mAlarm = self->mAlarmMost;
    }
    if (self->mFlags & 8) {
        self->mAlarm = kAlarmFull;
    }
    if (self->mFlags & 0x20) {
        if (gWatcherSquad.xec_ < gWatcherSquad.xee_ || self->mUpCount != 0) {
            self->mAlarm = kAlarmFull;
        }
    }
    gState->x4ec_ = self->mAlarm;
}

static void SquadSearch(WatcherSquad* self) {
    WatcherWork* work;
    WatcherTeam* team;
    WatcherGroup* group;
    s32 k, m, i;

    self->mSearchMost = 0;
    for (i = 0; i < self->mTeamCount; i++) {
        team = self->mTeams[i];
        for (k = 0; k < team->mCount; k++) {
            group = team->mGroups[k];
            for (m = 0; m < group->mCount; m++) {
                work = group->mMembers[m];
                if (work != NULL && !(work->x330_ & 0x400)) {
                    if (self->mSearchMost < work->x25e_) {
                        self->mSearchMost = work->x25e_;
                    }
                }
            }
        }
    }
    self->mSearch = self->mSearchMost;
    if (self->mSearch < 0) {
        self->mSearch = 0;
    }
}

static void SquadCaution(WatcherSquad* self) {
    lbl_80556E28 = self->mCaution;
}

static void SquadForget(WatcherSquad* self) {
    WatcherWork* work;
    WatcherTeam* team;
    WatcherGroup* group;
    s32 k, m, i;

    for (i = 0; i < self->mTeamCount; i++) {
        team = self->mTeams[i];
        for (k = 0; k < team->mCount; k++) {
            group = team->mGroups[k];
            for (m = 0; m < group->mCount; m++) {
                work = group->mMembers[m];
                if (work != NULL) {
                    work->x324_ = 0;
                }
            }
        }
    }
}

/* Of which kinds nobody is left: traits 1 and 2, and all others. What sets them apart is unknown. */
static void SquadCountKinds(WatcherSquad* self) {
    s32 kind1 = 0;
    s32 others = 0;
    WatcherWork* work;
    WatcherTeam* team;
    WatcherGroup* group;
    s32 i, k, m;
    s32 kind2 = 0;

    if (self->xe8_ >= self->xea_ || self->xec_ >= self->xee_) {
        for (i = 0; i < self->mTeamCount; i++) {
            team = self->mTeams[i];
            for (k = 0; k < team->mCount; k++) {
                group = team->mGroups[k];
                for (m = 0; m < group->mCount; m++) {
                    work = group->mMembers[m];
                    if (work != NULL && !(work->x32c_ & 1) && !(work->mActs->mFlags & kGone)) {
                        if (work->mActs->mTraits & 2) {
                            kind2++;
                        } else if (work->mActs->mTraits & 1) {
                            kind1++;
                        } else {
                            others++;
                        }
                    }
                }
            }
        }
        if (kind2 == 0) {
            fn_7F16E364(0x10);
        }
        if (kind1 == 0) {
            fn_7F16E364(0x20);
        }
        if (others == 0) {
            fn_7F16E364(0x40);
        }
    }
}

static void SquadThink(WatcherSquad* self) {
    s32 number;

    lbl_8057111C = -1;
    switch (gState->x13e_) {
    case kSquadCalm:
        if (gWatcherSquad.mCaution > 0) {
            gState->x13e_ = kSquadIsCareful;
            if (self->mAlarm < kAlarmFull) {
                lbl_80556CAC |= 0x20;
            }
        }
        if (self->mAlarm >= kAlarmFull) {
            ScriptEventCall(kScriptEventQ);
            self->mAlarm = kAlarmFull;
            gState->x13e_ = kSquadAlarm;
            lbl_80556CAC |= 2;
            self->mAlarmPlace = lbl_80580B20;
            lbl_80571100 |= 1;
            fn_7F22EE5C();
            self->xec_ = 0;
            self->xf4_ = 0;
            fn_7F16E730();
            fn_7F173514();
            fn_7F16E290();
            ScriptEventCall(kScriptEventS);
        }
        break;
    case kSquadAlarm:
        number = fn_7F16CDD0(&self->mWanted);
        if (number >= 0) {
            lbl_8057111C = number;
        }
        if (self->mAlarm <= 0) {
            ScriptEventCall(kScriptEventQ);
            self->mAlarmPlace = lbl_80580B20;
            SquadForget(self);
            self->mOrders = 0;
            self->x50_ = 0;
            if (self->mOptions & 0x40) {
                gState->x13e_ = kSquadCalm;
                self->mNoises = 0;
            } else {
                self->mSearchTime = kSearchTime;
                gState->x13e_ = kSquadSearches;
            }
            ScriptEventCall(kScriptEventS);
        } else {
            if (self->mOrders & 1) {
                self->mWanted = self->mAt;
                self->mWantedMap = self->mMap;
            } else if (self->mOrders & 2) {
                if (self->mAlly == NULL && (lbl_80571100 & 0x80)) {
                    self->mAlly = fn_7F37E8C8();
                }
                self->mWanted = self->mAlly->mPosition;
                self->mWantedMap = self->mAlly->mMap;
            }
            SquadCountKinds(self);
        }
        break;
    case kSquadSearches:
        if (gGameStatus & 2) {
            self->x50_ |= 1;
        }
        if (self->mSearchTime <= 0) {
            self->mSearchTime = 0;
            if (self->mSearch <= 0 && !(gGameStatus & 1)) {
                ScriptEventCall(kScriptEventQ);
                self->mSearch = 0;
                self->mNoises = 0;
                gState->x13e_ = kSquadIsCareful;
                self->mCaution = lbl_80571120;
                fn_7F16F1B8(-2, -2, -2);
                fn_7F16D914(kRadioMore | kRadioNotThen, NULL);
                gGameStatus &= ~2;
                ScriptEventCall(kScriptEventS);
            }
        }
        if (self->mAlarm >= kAlarmFull) {
            ScriptEventCall(kScriptEventQ);
            self->mAlarm = kAlarmFull;
            gState->x13e_ = kSquadAlarm;
            lbl_80556CAC |= 2;
            self->mAlarmPlace = lbl_80580B20;
            self->xec_ = 0;
            self->xf4_ = 0;
            fn_7F16F1B8(-2, -2, -2);
            gGameStatus &= ~2;
            fn_7F16E290();
            ScriptEventCall(kScriptEventS);
        }
        self->mSearchTime--;
        break;
    case kSquadIsCareful:
        if (self->mCaution <= 0 && !(gGameStatus & 1)) {
            ScriptEventCall(kScriptEventQ);
            gState->x13e_ = kSquadCalm;
            self->mCaution = 0;
            fn_7F16D914(0x10814007, NULL);
            ScriptEventCall(kScriptEventS);
        }
        if (GameStatus(0x80000000) == 0 && self->mAlarm >= kAlarmFull) {
            ScriptEventCall(kScriptEventQ);
            self->mAlarm = kAlarmFull;
            gState->x13e_ = kSquadAlarm;
            lbl_80556CAC |= 2;
            self->mAlarmPlace = lbl_80580B20;
            self->xec_ = 0;
            self->xf4_ = 0;
            fn_7F16E730();
            fn_7F173514();
            fn_7F16E290();
            ScriptEventCall(kScriptEventS);
        }
        if (!(self->mFlags & 0x10)) {
            gWatcherSquad.mCaution--;
        }
        if (gWatcherSquad.mCaution < 0) {
            gWatcherSquad.mCaution = 0;
        }
        break;
    }
}

static void SquadPlaceText(WatcherSquad* self) {
    if (!(gSnakeStatus & 0x80000000)) {
        fn_7F0B9990(0, 242, 4, 0);
    }
}

static u8 sNearShake[] = {5, 6, 0, 0};
static u8 sMineShake[] = {7, 9, 0, 0};
static u8 sShake1[] = {7, 20, 0, 0};
static u8 sShake2[] = {7, 20, 0, 0};

void fn_7F171C94(void) {
    NewPadVibration(sShake1, 1);
    NewPadVibration(sShake2, 2);
}

#define DIFFERENCE(a, b) ((a) - (b) >= 0 ? (a) - (b) : -((a) - (b)))

/* A guard is near: the pad shakes every "wait" frames, with a sound every second time while Snake moves. */
#define SHAKE(table, wait, volume)                                                                                            \
    if (DIFFERENCE(gFrames, lbl_80571104) > (wait)) {                                                                         \
        NewPadVibration(table, kAdds | 1);                                                                                    \
        lbl_80571104 = gFrames;                                                                                               \
        if (gSnakeStatus & 0x40000000003LL) {                                                                                 \
            if (lbl_80571108) {                                                                                               \
                SoundPlay(32, volume, 10);                                                                                    \
                lbl_80571108 = 0;                                                                                             \
            } else {                                                                                                          \
                lbl_80571108 = 1;                                                                                             \
            }                                                                                                                 \
        }                                                                                                                     \
    }

/* With item 25 in his hand Snake feels guards that are near. */
static void SquadWarnSnake(WatcherSquad* self) {
    s32 distance;
    s32 wait, volume;

    if (gState->x13e_ != kSquadAlarm && !(gGameStatus & 1)) {
        fn_7F16F778(&gSnakePosition, 0x100080006004LL, &distance);
        if (SnakeItemInUse() == 25) {
            if (self->mOptions & 0x1000) {
                SHAKE(sMineShake, 16, 63)
            } else if (distance < 2000) {
                SHAKE(sNearShake, 16, 63)
            } else if (distance < 10000) {
                wait = (distance - 2000) / 125 + 16;
                volume = (distance - 2000) * 63 / 16000 + 31;
                SHAKE(sNearShake, wait, volume)
            }
        }
    }
}

static s32 SquadIsWell(s32 name) {
    WatcherWork* work = fn_7F16E968(name);

    if (work == NULL) {
        return 0;
    }
    return (work->mActs->mFlags & 0x4000000004000LL) == 0;
}

/* 1: there is a guard that fn_7F129460 is true for, and he isn't asleep. */
static s32 SquadHasKind2(void) {
    WatcherSquad* squad = &gWatcherSquad;
    WatcherTeam* team;
    WatcherGroup* group;
    s32 i, k, m;

    for (i = 0; i < squad->mTeamCount; i++) {
        team = squad->mTeams[i];
        for (k = 0; k < team->mCount; k++) {
            group = team->mGroups[k];
            for (m = 0; m < group->mCount; m++) {
                if (group->mMembers[m] != NULL && fn_7F129460(group->mMembers[m]->mActs)) {
                    if (group->mMembers[m]->mActs->mFlags & 0x4000) {
                        if (group->mMembers[m]->mActs->mOut != 2) {
                            return 1;
                        }
                    } else {
                        return 1;
                    }
                }
            }
        }
    }
    return 0;
}

static void SquadReports(WatcherSquad* self) {
    s32 i;
    s32 name;
    WatcherWork* work;

    for (i = 0; i < kReports; i++) {
        if (self->mReportTimes[i] > 0) {
            if (self->mReportFlags[i] & 2) {
                if (self->mReportTimes[i] == 900) {
                    if (SquadIsWell(self->mReportNames[i])) {
                        fn_7F16E968(self->mReportNames[i]);
                        self->mReportTimes[i] = 0;
                    } else {
                        fn_7F16D914(0x10814006, NULL);
                    }
                }
                if (self->mReportTimes[i] == 600) {
                    if (SquadIsWell(self->mReportNames[i])) {
                        fn_7F16E968(self->mReportNames[i]);
                        self->mReportTimes[i] = 0;
                    } else {
                        work = fn_7F16E968(self->mReportNames[i]);
                        if (work != NULL && (work->x32c_ & 0x2000000) && (work->mActs->mTouchFlags & 2LL) &&
                            !(work->mFace.xac_ & 0x10000)) {
                            work->x328_ |= 0x10;
                            self->mReportTimes[i] = 0;
                        } else {
                            fn_7F16D914(0x1081400A, NULL);
                        }
                    }
                }
                if (self->mReportTimes[i] == 300) {
                    fn_7F16D914(0x914000, NULL);
                }
                if (self->mReportTimes[i] == 1) {
                    self->mReportsDone |= 1 << i;
                }
            } else if (self->mReportFlags[i] & 4) {
                if (self->mReportTimes[i] == 300) {
                    fn_7F16D914(0x1081400E, NULL);
                }
                if (self->mReportTimes[i] == 1) {
                    self->mReportsDone |= 1 << i;
                }
            } else if (self->mReportFlags[i] & 8) {
                if (self->mReportTimes[i] == 300) {
                    fn_7F16D914(0xC14000, NULL);
                }
                if (self->mReportTimes[i] == 1) {
                    self->mReportsDone |= 1 << i;
                }
            } else if (self->mReportFlags[i] & 0x20) {
                if (self->mReportTimes[i] == 600) {
                    fn_7F16D914(0x1081400A, NULL);
                }
                if (self->mReportTimes[i] == 300) {
                    fn_7F16D914(0xC14000, NULL);
                }
                if (self->mReportTimes[i] == 1) {
                    self->mReportsDone |= 1 << i;
                }
            } else {
                if (self->mReportTimes[i] == 600) {
                    fn_7F16D914(0x1081400A, NULL);
                }
                if (self->mReportTimes[i] == 300) {
                    if (SquadHasKind2()) {
                        fn_7F16D914(0x914000, NULL);
                    } else {
                        fn_7F16D914(0x914100, NULL);
                    }
                }
                if (self->mReportTimes[i] == 1) {
                    self->mReportsDone |= 1 << i;
                }
            }
            self->mReportTimes[i]--;
        }
    }
    if (self->mReportsDone != 0) {
        SquadHasKind2();
    }
    for (i = 0; i < kReports; i++) {
        if (self->mReportsWatched >> i & 1) {
            name = gWatcherSquad.mReportNames[i];
            work = fn_7F16E968(name);
            if (work == NULL) {
                if (WatcherLiesFind(name) == NULL) {
                    fn_7F16E678(name);
                    self->mReportsWatched &= ~(1 << i);
                }
            } else if (!(work->mActs->mFlags & 0x4000)) {
                fn_7F16E678(name);
                self->mReportsWatched &= ~(1 << i);
            }
        }
    }
}

s32 fn_7F1724E0(WatcherSquad* squad, s32 team, s32 group, u64 flags) {
    WatcherGroup* of = squad->mTeams[team]->mGroups[group];
    s32 i;

    for (i = 0; i < of->mCount; i++) {
        WatcherWork* work = of->mMembers[i];

        if (work != NULL && (work->mActs->mFlags & flags)) {
            return 1;
        }
    }
    return 0;
}

static void SquadRadio(WatcherSquad* self) {
    SquadReports(self);
}

static void SquadCommandUpdate(SquadCommand* self) {
    fn_7F1706F0(self->mSquad);
    fn_7F1706F4(self->mSquad);
    SquadFollowSnake(self->mSquad);
    SquadListen(self->mSquad);
    SquadClear274(self->mSquad);
    SquadLookAtAll(self->mSquad);
    SquadCountGone(self->mSquad);
    SquadAlarm(self->mSquad);
    SquadSearch(self->mSquad);
    SquadCaution(self->mSquad);
    SquadThink(self->mSquad);
    SquadWarnSnake(self->mSquad);
    SquadRadio(self->mSquad);
    fn_7F16DE54();
    SquadPlaceText(self->mSquad);
    self->mSquad->mSeen = 0;
}

static void SquadCommandEnd(SquadCommand* self) {
    GameStatusClear(1);
    GameStatusClear(8);
    CaptionHide();
    fn_80050B54(gRadioVoice, 5);
    if (gState->x13e_ == kSquadAlarm || gState->x13e_ == kSquadSearches) {
        lbl_80556E28 = lbl_80571120;
    }
}

/* These read an option's values; how many there are. */
static s32 SquadReadCalls(WatcherCall* to) {
    s32 count = 0;

    while (ScriptMore() != NULL) {
        to->x0_ = ScriptNextNumber();
        to->x2_ = ScriptNextNumber();
        to->mScript = ScriptNextNumber();
        to++;
        count++;
    }
    return count;
}

static s32 SquadReadNamed(RadioNamed* to) {
    s32 count = 0;

    while (ScriptMore() != NULL) {
        to->x0_ = ScriptNextNumber();
        to->x2_ = ScriptNextNumber();
        to->mSound = ScriptNextNumber();
        to->mText = ScriptNextNumber();
        to++;
        count++;
    }
    return count;
}

static s32 SquadReadPlaces(RadioPlace* to) {
    s32 count = 0;

    while (ScriptMore() != NULL) {
        s32 first = fn_7F16E2E4();
        s32 zone = (s8)ScriptNextNumber();

        to->mZone = zone + first;
        to->x4_ = ScriptNextNumber();
        to->x6_ = ScriptNextNumber();
        to->mSound = ScriptNextNumber();
        to->mTime = ScriptNextNumber() / 5;
        to++;
        count++;
    }
    return count;
}

static s32 SquadSetText(s32 line, s32 text) {
    s32 before = gRadioTexts[line];

    gRadioTexts[line] = text;
    return before;
}

/* The script's blocks have the other byte order. */
#define SWAP2(x) (((x) & 0xFF) << 8 | ((x) & 0xFF00) >> 8)
#define SWAP(x) (SWAP2(x) << 16 | SWAP2((x) >> 16))

static s32 SquadCommandInit(SquadCommand* self, s32 map, s32 name) {
    s32 k, bit, value;
    s32* at;
    s32 i;
    WatcherSquad* squad;

    lbl_80571124 = 0;
    self->mSquad = &gWatcherSquad;
    squad = self->mSquad;
    squad->mName = name;
    squad->mAlarm = 0;
    squad->mSearch = 0;
    squad->mCaution = 0;
    squad->x44_ = 0;
    squad->mAlarmMost = 0;
    squad->mSearchMost = 0;
    squad->x40_ = 1;
    squad->mFlags = 0;
    squad->mOrders = 0;
    squad->x50_ = 0;
    squad->mNoiseTeam = -1;
    squad->mNoiseGroup = -1;
    squad->mNoiseMember = -1;
    squad->mNoiseWait = 0;
    squad->mNoises = 0;
    squad->mReportsDone = 0;
    squad->mReportsWatched = 0;
    for (i = 0; i < kReports; i++) {
        squad->mReportTimes[i] = 0;
    }
    squad->mSeen = 0;
    squad->mBusyCount = 0;
    bit = MapBit(MapNumber(map));
    squad->mPlace = (lbl_80580B20 & 0xFF) | (lbl_80580B20 & 0xFF) << 8;
    squad->mAt = gSnakePosition;
    squad->mMap = gSnakeControl->mMap;
    squad->x640_ = lbl_7F493220;
    lbl_80571100 = 0;
    lbl_80571118 = 0;
    lbl_80571114 = &squad->mFlags;
    lbl_80571120 = 3600;
    fn_7F1704DC(squad);
    WatcherListsInit();
    lbl_8057F6B0 = 0;
    value = ScriptNumber('d', -1);
    if (value > 0) {
        bit = value;
    }
    lbl_80571120 = ScriptFind('h') != NULL ? ScriptNextNumber() : 3600;
    value = ScriptNumber('g', -1);
    if (value < 0) {
        value = 0;
    }
    squad->mFlags |= value << 28;
    if (ScriptFind('r') != NULL) {
        value = fn_7F174920(squad->mPlaces, squad->mPlaceMaps);
        squad->mPlaceCount = value;
        if (value >= 16) {
            return -1;
        }
        for (i = value - 1; i >= 0; i--) {
            squad->mPlaces[i].y += 500.0f;
        }
    } else {
        squad->mPlaces[0] = lbl_7F493220;
        squad->mPlaceMaps[0] = bit;
    }
    if (ScriptFind('A') != NULL) {
        value = fn_7F174920(squad->mPlaces2, squad->mPlaceMaps2);
        squad->mPlaceCount2 = value;
        if (value >= 16) {
            return -1;
        }
        for (i = value - 1; i >= 0; i--) {
            squad->mPlaces2[i].y += 500.0f;
        }
    } else {
        squad->mPlaces2[0] = lbl_7F493220;
        squad->mPlaceMaps2[0] = bit;
    }
    if (ScriptFind('c') != NULL) {
        if ((squad->mPointCount = fn_7F174920(squad->mPoints, squad->mPointMaps)) >= 8) {
            return -1;
        }
        squad->mNextPoint = 0;
    } else {
        squad->mPoints[0] = lbl_7F493220;
        squad->mPlaceMaps[0] = bit;     /* the game's mistake: mPointMaps is meant */
    }
    i = 0;
    if (ScriptFind('e') != NULL) {
        i = SquadReadCalls(squad->mCalls);
        if (i >= 16) {
            return -1;
        }
    }
    squad->mCalls[i].mScript = -1;
    i = 0;
    if (ScriptFind('f') != NULL) {
        i = SquadReadNamed(gRadioNamed);
        if (i >= 16) {
            return -1;
        }
    }
    gRadioNamed[i].mSound = -1;
    for (k = 0; k < i + 1; k++) {       /* a guess: it printed them */
    }
    for (k = 0; k < 32; k++) {
        squad->x654_[k] = 0;
    }
    i = 0;
    if (ScriptFind('j') != NULL) {
        i = SquadReadPlaces(gRadioPlaces);
        if (i >= 16) {
            return -1;
        }
    }
    gRadioPlaces[i].mSound = -1;
    if (ScriptFind('p') != NULL) {
        if ((squad->mEventCount = fn_7F16CF2C(squad->mEvents)) >= 32) {
            return -1;
        }
    } else {
        squad->mEventCount = 0;
    }
    squad->mEventCount2 = 0;
    for (i = 0; i < squad->mEventCount; i++) {
    }
    if (ScriptFind('v') != NULL) {
        at = (s32*)ScriptNextBlock();
        value = SWAP(at[0]);
        i = 0;
        while (value >= 0) {
            gRadioSounds[i] = SWAP(at[0]);
            value = SWAP(at[1]);
            SquadSetText(i, value);
            i++;
            at += 2;
            if (i > 512) {
                return -1;
            }
        }
    }
    for (i = 0; i < 16; i++) {
        gRadioAnswers[i].mCount = 0;
    }
    if (ScriptFind('x') != NULL) {
        at = (s32*)ScriptNextBlock();
        value = SWAP(*at);
        i = 0;
        k = 0;
        while (value != -1) {
            if (value != -2) {
                gRadioAnswers[k].mSounds[i++] = value;
                at++;
                value = SWAP(*at);
                gRadioAnswers[k].mCount = i;
            } else {
                at++;
                value = SWAP(*at);
                i = 0;
                k++;
            }
        }
    }
    gRadioLines2[0] = 0;
    gRadioPlaceName = 0;
    gRadioClear = 0;
    gRadioClearText = 0;
    gRadioOther = 0;
    if (ScriptFind('y') != NULL) {
        at = (s32*)ScriptNextBlock();
        value = SWAP(*at);
        i = 0;
        while (value >= 0) {
            gRadioLines2[i++] = value;
            at++;
            value = SWAP(*at);
        }
        if (value == -2) {
            at++;
            gRadioClear = SWAP(*at);
            at++;
            value = SWAP(*at);
            gRadioClearText = value;
            if (value >= 0) {
                at++;
                value = SWAP(*at);
            }
        }
        if (value == -3) {
            at++;
            gRadioOther = SWAP(*at);
            at++;
            value = SWAP(*at);
            lbl_805722E8 = value;
        }
    }
    fn_7F16DDE0();
    squad->mOptions = ScriptNumber('s', 0);
    value = ScriptNumber('m', -1);
    if (value >= 0) {
        switch (value) {
        case kSquadAlarm:
            squad->mAlarm = kAlarmFull;
            gState->x13e_ = kSquadAlarm;
            lbl_80556CAC |= 2;
            squad->mWanted = gSnakePosition;
            squad->mWantedMap = gSnakeControl->mMap;
            break;
        case kSquadSearches:
            squad->mSearchTime = kSearchTime;
            gState->x13e_ = kSquadSearches;
            squad->mWanted = gSnakePosition;
            squad->mWantedMap = gSnakeControl->mMap;
            break;
        case kSquadIsCareful:
            if (squad->mOptions & 0x80) {
                fn_7F16F938(lbl_80571120);
            } else if (lbl_80556E20 < lbl_80571120) {
                fn_7F16F938(lbl_80556E20);
            } else {
                fn_7F16F938(lbl_80571120);
            }
            gState->x13e_ = kSquadIsCareful;
            break;
        }
    }
    lbl_80571110 = ScriptNumber('z', 18000);
    lbl_8057110C = ScriptNumber('o', 1800);
    squad->xec_ = 0;
    squad->xe8_ = 0;
    squad->xee_ = ScriptNumber('b', 16);
    squad->xea_ = ScriptNumber('k', 64);
    squad->xe6_ = 64;
    squad->xf4_ = 0;
    squad->xf0_ = 0;
    squad->xf6_ = ScriptNumber('t', 0);
    squad->xf2_ = ScriptNumber('u', 64);
    squad->xf8_ = 0;
    squad->xfa_ = 0;
    squad->x1c_ = ScriptNumber('n', 0);
    if (squad->mOptions & 1) {
        lbl_80571100 |= 2;
    }
    if (squad->mOptions & 0x100000) {
        squad->mAlly = fn_7F0A8C1C();
        if (squad->mAlly != NULL) {
            lbl_80571100 |= 0x40;
        }
    }
    if (squad->mOptions & 0x200000) {
        squad->mAlly = fn_7F37E8C8();
        lbl_80571100 |= 0x80;
    }
    if (squad->mOptions & 0x400000) {
        lbl_80571100 |= 0x100;
    }
    for (i = 0; i < 8; i++) {
        squad->x54_[i] = 0;
    }
    if (ScriptFind('l') != NULL) {
        for (i = 0; i < 8; i++) {
            if (ScriptMore() == NULL) {
                break;
            }
            squad->x54_[i] = ScriptNextNumber();
        }
    }
    if (ScriptFind('w') != NULL) {
        fn_7F174A24();
    }
    if (ScriptFind('a') != NULL) {
        fn_7F174A24();
    }
    return 0;
}

void* fn_7F173370(s32 name, s32 map) {
    SquadCommand* self = ActorNew(6, 0x4000, sizeof(SquadCommand), 0x10);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SquadCommandUpdate, (ActorFunc)SquadCommandEnd);
        if (SquadCommandInit(self, map, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
