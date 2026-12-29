#include "Game/StormSquad.h"

#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BodyTie.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/SquadMembers.h"
#include "Game/Status.h"
#include "Game/Storm.h"
#include "Game/StormTools.h"
#include "Sdk/MTX.h"

/* The leader of the guards of Game/StormSquad.h, made by a script's command. He is seen by nobody: he puts them in order by how far each
 * has to walk to Snake, and keeps what they share. While they search he runs their raid (Game/WatcherRaid.h). What the numbers mean is
 * a guess in many places. */

typedef struct StormLeader {
    ActorListEnd mActor;            /* 0x000  an Actor's first fields */
    s32 mName;                      /* 0x020 */
    u8 x24_[0x4];
    StormSquad mSquad;              /* 0x028 */
} StormLeader;
CHECK_SIZEOF(StormLeader, 0x308);

enum {                              /* StormSquad.mState */
    kSquadCalm = 0,
    kSquadAlarm = 1,
    kSquadSearch = 2
};

enum {                              /* StormSquad.mFlags; Snake's: what he does, or where he is */
    kSquadSnake1 = 0x1,
    kSquadSnake2 = 0x2,
    kSquadSearches = 0x8,           /* they look into the zones around */
    kSquadSnakeInBox = 0x80,
    kSquadSnake100 = 0x100,
    kSquadSnake200 = 0x200
};

enum { kZoneFlag8 = 0x8, kZoneFlag40 = 0x40 };

#define kSnakeIsAway 0x4000000000000000LL       /* gSnakeStatus; a guess */
#define kActsOut 0x6004                         /* WatcherActs.mFlags: he is held, hit or the like (a guess) */

/* He is hurt or held, and still on his feet (a guess). */
void fn_7F374634(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    if (storm->mFlags & 0x40) {
        if (work->x1c4_ != NULL) {
            if (work->x1c4_->x308_ != 18) {
                storm->mFlags &= ~0x40;
            }
        } else {
            storm->mFlags &= ~0x40;
        }
    }
}

static void BoxClear(StormSquad* self, s32* any) {
    self->mMax = lbl_7F493220;
    self->mMin = self->mMax;
    *any = 0;
}

/* The box grows around those who see Snake from near. */
static void BoxAdd(StormSquad* self, WatcherWork* work, s32* any) {
    StormMember* storm = work->mStorm;
    Vec4 at;

    storm->mFlags &= ~0x1000;
    if (work->mSnakeDistance >= work->mLookLength + 1000) {
        return;
    }
    if (work->x186_ != 3) {
        return;
    }
    if (work->mActs->mFlags & kActsOut || !(work->mActs->mLife > 0)) {
        return;
    }
    storm->mFlags |= 0x1000;
    at = work->mControl->mPosition;
    if (*any == 0) {
        *any = 1;
        self->mMax = at;
        self->mMin = self->mMax;
        self->mMin.x -= 500.0f;
        self->mMin.y -= 500.0f;
        self->mMin.z -= 500.0f;
        self->mMax.x += 500.0f;
        self->mMax.y += 500.0f;
        self->mMax.z += 500.0f;
    } else {
        if (at.x - 500.0f < self->mMin.x) {
            self->mMin.x = at.x - 500.0f;
        }
        if (at.y - 500.0f < self->mMin.y) {
            self->mMin.y = at.y - 500.0f;
        }
        if (at.z - 500.0f < self->mMin.z) {
            self->mMin.z = at.z - 500.0f;
        }
        if (500.0f + at.x > self->mMax.x) {
            self->mMax.x = 500.0f + at.x;
        }
        if (500.0f + at.y > self->mMax.y) {
            self->mMax.y = 500.0f + at.y;
        }
        if (500.0f + at.z > self->mMax.z) {
            self->mMax.z = 500.0f + at.z;
        }
    }
}

static void SearchBegin(StormSquad* self) {
    Vec4 at;
    s32 map;
    s32 i;

    for (i = 0; i < self->mTeam.mCount; i++) {
        WatcherRaidInit(&self->mRaids[i]);
    }
    fn_7F170180(&at, &map);
    self->x238_ = fn_7F1025F8(MapBit(map), &at, -1);
    if (fn_7F37A12C(self->x238_)) {
        WatcherWork* first = fn_7F37A734(self->mGroups[0].mMembers[0], 0);

        self->x238_ = fn_7F37A798(self->x238_, first->mControl->mPlace);
    }
    self->x208_ = 0;
}

static void ReadMessages(StormLeader* self) {
    Message* message;
    s32 i, count;

    count = MessagesFor(self->mName, &message);
    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 1:
            self->mSquad.x226_ = message->mWords[1];
            break;
        }
        message++;
    }
}

static void SearchRun(StormSquad* self) {
    s32 j, group, i;

    for (i = 0; i < self->mTeam.mCount; i++) {
        WatcherRaidRun(&self->mRaids[i]);
    }
    if (self->mFlags & kSquadSearches) {
        for (group = 0; group < self->mTeam.mCount; group++) {
            for (j = 0; j < self->mGroups[group].mCount; j++) {
                self->mGroups[group].mMembers[j]->x25e_ = 0;
            }
        }
    }
}

static void SetNear(StormSquad* self);
static void SetFar(StormSquad* self);

/* From when one of them sees Snake they don't hold on to each other any more (a guess). */
static void Measure(StormSquad* self) {
    s32 j;
    WatcherWork* work;
    s32 i;
    s32 count;

    self->x232_++;
    for (j = 0; j < self->mTeam.mCount; j++) {
    }
    if (self->x219_ == 0 && self->x21e_ != 0) {
        self->x219_ = 1;
        for (i = 0; i < self->mTeam.mCount; i++) {
            count = self->mGroups[i].mCount;
            for (j = 0; j < count; j++) {
                work = self->mGroups[i].mMembers[j];
                if (work->x3a4_ != NULL) {
                    BodyTieFree(work->x3a4_);
                    work->x3a4_ = NULL;
                }
            }
        }
    }
    switch (self->x219_) {
    case 0:
        SetFar(self);
        break;
    case 1:
        SetNear(self);
        break;
    default:
        SetNear(self);
        break;
    }
}

static void SetNear(StormSquad* self) {
    self->x21d_ = 60;
    if (self->mGroups[0].mMembers[0] != NULL) {
        self->x22c_ = self->mGroups[0].mMembers[0]->mLookLength * 3 / 4;
    } else {
        self->x22c_ = 4500;
    }
    if (gSnakeStatus & 0x4000000000LL) {
        self->x22c_ /= 4;
    }
    if (gSnakeStatus & kSnakeIsAway) {
        if (self->x22c_ < 2000) {
            self->x22c_ = 2000;
        }
    }
    self->x21b_ = 4;
    self->x21a_ = 60;
    self->x21c_ = 3;
}

static void SetFar(StormSquad* self) {
    self->x21d_ = 18;
    self->x22c_ = self->mGroups[0].mMembers[0]->mLookLength;
    self->x21b_ = 4;
    self->x21a_ = 0;
    self->x21c_ = 2;
}

/* Where they go, who is the nearest there, and how far each is from the one before him. Those who can't fight come last. */
static void SortMembers(StormSquad* self) {
    WatcherSquad* squad = self->mSquad;
    WatcherWork* work = self->mGroups[0].mMembers[0];
    StormMember* storm;
    Vec4 at;
    s32 ways[kStormMembers];
    s32 order[kStormMembers];
    u64 flags[kStormMembers];
    s32 place;
    s32 i, j, k;
    s32 count;
    s32 nearest;
    s32 way;
    s32 swap;

    if (squad->mWantedMap == 0) {
        if (fn_7F16E37C() & 2) {
            at = self->x2c4_->mPosition;
            place = self->x2c4_->mPlace;
        } else {
            at = gSnakePosition;
            place = lbl_80580B20;
        }
    } else {
        if (fn_7F37A12C(lbl_80580B20) && gState->x13e_ == 2 && PlaceZone(self->x238_) != 0xFF) {
            place = self->x238_;
            fn_7F379A0C(fn_7F1328C4(self->x238_), &at);
        } else if (self->mFlags & (kSquadSnake1 | kSquadSnake2 | kSquadSnake100)) {
            at = gSnakePosition;
            place = lbl_80580B20;
        } else {
            place = fn_7F1025F8(squad->mWantedMap, &squad->mWanted, -1);
            at = squad->mWanted;
        }
        if (PlaceZone(place) == 0xFF) {
            place = lbl_80580B20;
            at = gSnakePosition;
        }
    }
    self->mSnakePlace = place;
    for (i = 0; i < self->mTeam.mCount; i++) {
        count = self->mGroups[i].mCount;
        for (j = 0; j < count; j++) {
            work = self->mGroups[i].mMembers[j];
            storm = work->mStorm;
            storm->mFlags &= ~0x80;
            storm->mWalk = fn_7F1329C4(&work->mState->mAt, &at, work->mControl->mPlace, place, 200000);
            if (self->x219_ == 0) {
                if (storm->mWalk < work->mStormSquad->x22c_ + 1000) {
                    self->x219_ = 1;
                }
            }
        }
    }
    for (i = 0; i < self->mTeam.mCount; i++) {
        count = self->mGroups[i].mCount;
        for (j = 0; j < count; j++) {
            work = self->mGroups[i].mMembers[j];
            order[j] = j;
            flags[j] = work->mActs->mFlags;
            ways[j] = work->mStorm->mWalk;
            if ((!(work->mActs->mTraits & 0x20) && work->x30c_ == 0x46) || (work->mActs->mTraits & 0x20 && work->x304_ == 6) ||
                (!(self->mFlags & (kSquadSnake1 | kSquadSnake2 | kSquadSnake100)) && !(work->mActs->mTraits & 0x20) &&
                 work->x30c_ == 0x37) ||
                work->mActs->mFlags & 0x400000000000000LL) {
                ways[j] += 8000;
            }
            if ((work->mActs->mWake == -1 && work->mActs->mFlags & 0x4000) || (flags[j] & kActsOut && work->mActs->mLife > 0)) {
                if (work->mActs->mTraits & 0x20) {
                    ways[j] += 20000;
                } else {
                    ways[j] += 8000;
                }
            }
        }
        for (j = 1; j < count; j++) {
            for (k = j; k >= 1 && ways[k - 1] > ways[k]; k--) {
                swap = ways[k];
                ways[k] = ways[k - 1];
                ways[k - 1] = swap;
                swap = order[k];
                order[k] = order[k - 1];
                order[k - 1] = swap;
            }
        }
        if (self->x232_ < 60) {
            for (j = 0; j < count; j++) {
                order[j] = self->mGroups[i].mMembers[j]->mStorm->mOrder = self->mGroups[i].mMembers[j]->mNumber;
            }
        } else {
            for (j = 0; j < count; j++) {
                self->mGroups[i].mMembers[order[j]]->mStorm->mOrder = j;
            }
        }
        for (j = 0; j < count; j++) {
            if (j == 0) {
                storm = self->mGroups[i].mMembers[order[j]]->mStorm;
                storm->x24_ = storm->mWalk;
                storm->x30_ = 0;
            } else {
                WatcherState* state;
                s32 from;

                self->mGroups[i].mMembers[order[j]]->mStorm->x24_ = self->mGroups[i].mMembers[order[j]]->mStorm->mWalk;
                from = self->mGroups[i].mMembers[order[j]]->mControl->mPlace;
                state = self->mGroups[i].mMembers[order[j]]->mState;
                nearest = 0xFF;
                for (k = j - 1; k >= 0; k--) {
                    way = fn_7F1329C4(&state->mAt, &self->mGroups[i].mMembers[order[k]]->mState->mAt, from,
                                      self->mGroups[i].mMembers[order[k]]->mControl->mPlace, 10000);
                    if (self->mGroups[i].mMembers[order[j]]->mStorm->x24_ > way) {
                        self->mGroups[i].mMembers[order[j]]->mStorm->x24_ = way;
                        nearest = k;
                    }
                }
                if (nearest == 0xFF) {
                    nearest = 0;
                }
                storm = self->mGroups[i].mMembers[order[j]]->mStorm;
                storm->x30_ = flags[order[nearest]];
                if (flags[order[nearest]] & kActsOut && work->mActs->mLife > 0) {
                    storm->x24_ = 25000;
                }
            }
            for (k = count - 1; k >= 0; k--) {
                WatcherWork* last = self->mGroups[i].mMembers[order[k]];

                if (!(last->mActs->mFlags & kActsOut) && !fn_7F379AB8(last)) {
                    last->mStorm->mFlags |= 0x80;
                    break;
                }
            }
            if (self->mGroups[i].mMembers[order[j]]->mStorm->mFlags & 0x1000) {
                self->x2c8_ = self->mGroups[i].mMembers[order[j]]->mNumber;
            }
            if (self->x219_ == 0) {
                if (j == 0) {
                    self->mGroups[i].mMembers[order[0]]->x1c4_ = self->mGroups[i].mMembers[order[count - 1]];
                } else {
                    self->mGroups[i].mMembers[order[j]]->x1c4_ = self->mGroups[i].mMembers[order[j - 1]];
                    way = fn_7F1329C4(&self->mGroups[i].mMembers[order[j]]->mState->mAt,
                                      &self->mGroups[i].mMembers[order[j - 1]]->mState->mAt,
                                      self->mGroups[i].mMembers[order[j]]->mControl->mPlace,
                                      self->mGroups[i].mMembers[order[j - 1]]->mControl->mPlace, 10000);
                    self->mGroups[i].mMembers[order[j]]->mStorm->x24_ = way;
                }
            }
        }
    }
}

static void CopySeen(StormSquad* self) {
    s32 j, i;

    for (i = 0; i < self->mTeam.mCount; i++) {
        self->x218_[i] = 0;
        for (j = 0; j < self->mGroups[i].mCount; j++) {
            self->mGroups[i].mMembers[j]->mStorm->x22_ = self->mGroups[i].mMembers[j]->x184_;
        }
    }
}

/* What Snake does counts from when somebody could see it. */
static void FollowSnake(StormSquad* self) {
    s32 isNear = 0;
    s32 comesBack = 0;
    s32 i;
    u64 status;
    WatcherWork* work;
    s32 j;
    StormMember* storm;

    status = gSnakeStatus & 0x1082;
    if (fn_7F1328C4(lbl_80580B20)->mFlags & kZoneFlag8) {
        status |= 2;
    }
    if (status != (self->mSnakeStatus & 0x1082)) {
        if (self->x21e_ == 0 && self->x1f8_ == 0) {
            for (i = 0; i < self->mTeam.mCount; i++) {
                for (j = 0; j < self->mGroups[i].mCount; j++) {
                    work = self->mGroups[i].mMembers[j];
                    storm = work->mStorm;
                    if (work->x32c_ & 0x10000000 || !(gSnakeStatus & kSnakeIsAway)) {
                        if (storm->mWalk < work->mLookLength) {
                            isNear = 1;
                            break;
                        }
                        if (work->x330_ & 0x2000) {
                            comesBack = 1;
                            break;
                        }
                    }
                }
                if (comesBack == 1) {
                    break;
                }
            }
        }
        if (self->x21e_ != 0 || self->x1f8_ != 0 || isNear || comesBack) {
            if (gSnakeStatus & 0x1000) {
                self->mFlags |= kSquadSnake2;
            }
            if (gSnakeStatus & 2 || fn_7F1328C4(lbl_80580B20)->mFlags & kZoneFlag8) {
                self->mFlags |= kSquadSnake1;
            }
            if (gSnakeStatus & 0x80) {
                self->mFlags |= kSquadSnake100;
            }
            if (gSnakeStatus & 0x1082) {
                fn_7F16E364(1);
            }
        }
    }
    if (fn_7F1328C4(lbl_80580B20)->mFlags & kZoneFlag40) {
        if (self->x21e_ != 0 || self->x1f8_ != 0) {
            self->mFlags |= kSquadSnake200;
        }
    } else {
        self->mFlags &= ~kSquadSnake200;
    }
    if (gSnakeStatus & kSnakeIsAway) {
        self->mFlags &= ~(kSquadSnake1 | kSquadSnake2 | kSquadSnake100 | kSquadSnake200);
    }
    if (fn_7F16E37C() & 1 && gState->x4ec_ == 0x400 && gSnakeStatus & 0x1000) {
        self->mFlags |= kSquadSnake2;
    }
    if (!(gSnakeStatus & 0x1000)) {
        self->mFlags &= ~kSquadSnake2;
    }
    if (!(gSnakeStatus & 2) && !(fn_7F1328C4(lbl_80580B20)->mFlags & kZoneFlag8)) {
        self->mFlags &= ~kSquadSnake1;
    }
    if (!(gSnakeStatus & 0x80)) {
        self->mFlags &= ~kSquadSnake100;
    }
}

static void FollowSnake1(StormSquad* self) {
    s32 i, j;

    if (!(gSnakeStatus & 2) && !(fn_7F1328C4(lbl_80580B20)->mFlags & kZoneFlag8)) {
        self->mFlags &= ~kSquadSnake1;
    } else if (!(self->mFlags & kSquadSnake1)) {
        for (i = 0; i < self->mTeam.mCount; i++) {
            for (j = 0; j < self->mGroups[i].mCount; j++) {
                WatcherWork* work = self->mGroups[i].mMembers[j];
                StormMember* storm = work->mStorm;

                if (work->x32c_ & 0x10000000 || !(gSnakeStatus & kSnakeIsAway)) {
                    if (work->x324_ & 0x40 && storm->mWalk < work->mLookLength) {
                        if (!(lbl_80571100 & 0x100)) {
                            self->mFlags |= kSquadSnake1;
                        }
                        fn_7F16E364(1);
                        return;
                    }
                }
            }
        }
    }
}

static void TakeFlag20(StormSquad* self) {
    if (self->mFlags & 0x20) {
        self->mFlags &= ~0x20;
    }
    if (self->x224_ & 0x20) {
        self->mFlags |= 0x20;
        self->x224_ &= ~0x20;
    }
}

static void AlarmRun(StormSquad* self) {
    s32 any = 0;
    s32 j, i;
    s32 sees;
    s32 isLost;

    BoxClear(self, &any);
    self->x2c8_ = -1;
    self->mFlags &= ~0x400;
    if (self->x220_ != 0) {
        self->x220_--;
    }
    if (self->mSnakePlaceLast != lbl_80580B20) {
        self->x228_ = 0;
        self->mFlags &= ~0x40;
        fn_7F1328C4(lbl_80580B20);
    } else if (self->x228_ < 0xFFFFFFFF) {
        self->x228_++;
    }
    self->mSnakePlaceLast = lbl_80580B20;
    self->x214_ = 0;
    self->x1f8_ = 0;
    sees = 0;
    if (self->x225_ != 0) {
        self->x225_--;
    }
    if (self->x220_ != 0) {
        self->x220_--;
    }
    for (i = 0; i < self->mTeam.mCount; i++) {
        for (j = 0; j < self->mGroups[i].mCount; j++) {
            WatcherWork* work = self->mGroups[i].mMembers[j];
            StormMember* storm = work->mStorm;

            if (work->mActs->mTraits & 8 && storm->mOrder < 2) {
                self->x214_++;
            }
            if (storm->mFlags & 0x2000) {
                self->mFlags |= 0x400;
            }
            if (fn_7F16E37C() & 1) {
                if (work->x186_ == 3) {
                    sees++;
                    storm->x3a_++;
                } else {
                    storm->x3a_ = 0;
                }
            } else if (fn_7F16E37C() & 2) {
                if (work->x194_.mSeen == 3) {
                    sees++;
                    storm->x3a_++;
                } else {
                    storm->x3a_ = 0;
                }
            }
            if (storm->mFlags & 8 || storm->mFlags & 0x10) {
                self->x1f8_++;
            }
            BoxAdd(self, work, &any);
        }
    }
    if (self->x21e_ != 0 && sees == 0 && gState->x4ec_ != 0x400) {
        isLost = 1;
    } else {
        isLost = 0;
    }
    self->x21e_ = sees;
    if (gSnakeStatus & 0x800) {
        self->x200_ = SnakeStance();
    } else {
        self->x200_ = 0;
    }
    SortMembers(self);
    CopySeen(self);
    FollowSnake(self);
    FollowSnake1(self);
    TakeFlag20(self);
    Measure(self);
    if (self->x208_ > 0) {
        self->x208_--;
    }
    if (isLost) {
        fn_7F37A734(self->mGroups[0].mMembers[0], 0);
    }
}

static void AlarmBegin(StormSquad* self) {
    self->mState = kSquadAlarm;
    self->x208_ = 0;
    self->x220_ = 0;
}

static Vec4 sTie = {80.0f, 0.0f, -120.0f, 0.0f};

/* Each holds on to the one before him (a guess). */
static void SetMembers(StormSquad* self) {
    s32 i, j;

    for (i = 0; i < 1; i++) {
        for (j = 0; j < kStormMembers; j++) {
            if (i < self->mTeam.mCount && j < self->mGroups[i].mCount) {
                WatcherWork* work = self->mGroups[i].mMembers[j];
                StormMember* storm = work->mStorm;

                self->mPlaces[i][j] = &work->mControl->mPlace;
                work->mStormSquad = self;
                storm->mOrder = work->mNumber;
                if (j == 0) {
                    work->x1c4_ = self->mGroups[i].mMembers[self->mGroups[i].mCount - 1];
                } else {
                    work->x1c4_ = self->mGroups[i].mMembers[j - 1];
                    work->x3a4_ = NULL;
                    work->x3a4_ = NewBodyTie(work->mActs->mBody, 10, work->x1c4_->mActs->mBody, 7, &sTie);
                }
            } else {
                self->mPlaces[i][j] = NULL;
            }
        }
        self->x218_[i] = 1;
    }
    self->x220_ = 0;
    self->x225_ = 0;
    self->x21d_ = 18;
    if (self->mGroups[0].mCount > 0) {
        self->x22c_ = self->mGroups[0].mMembers[0]->mLookLength;
    }
    self->x21b_ = 4;
    self->x232_ = 0;
    self->x21a_ = 0;
    self->x21c_ = 2;
    self->mSnakeStatus = 0;
    self->mFlags = 0;
    self->x224_ = 0;
    self->x228_ = 0;
    self->mSnakePlaceLast = 0;
    self->x230_ = 6000;
    self->x238_ = lbl_80580B20;
    self->x208_ = 0;
    self->x23c_ = 0;
    self->x1f8_ = 0;
    self->mBox = 0;
    self->x2c8_ = -1;
    self->mSound = -1;
    self->mSoundWait = 0;
    self->mSoundPlace = -1;
    self->x219_ = 1;
    self->mSnakePlace = lbl_80580B20;
}

static s32 IsInBox(const Vec4* min, const Vec4* max, const Vec4* at) {
    if (min->x <= at->x && at->x <= max->x && min->y <= at->y && at->y <= max->y && min->z <= at->z && at->z <= max->z) {
        return 1;
    }
    return 0;
}

/* The point on the other side of the middle. */
static void Mirror(const Vec4* at, const Vec4* middle, Vec4* to) {
    to->x = middle->x - (at->x - middle->x);
    to->y = middle->y - (at->y - middle->y);
    to->z = middle->z - (at->z - middle->z);
}

/* A line through "at", across the way there: its two ends. */
static void LineAcross(const Vec4* from, Vec4* at, Vec4* ends, f32 half) {
    Vec4 line[2];
    Vec4 turned[2];
    Vec4 way;
    Angles angles;
    s32 yaw;

    PSVEC4Subtract(from, at, &way);
    yaw = VecYaw(&way);
    angles.x = 0;
    angles.y = yaw;
    angles.z = 0;
    line[0] = line[1] = lbl_7F493220;
    line[0].x = half;
    line[1].x = -half;
    TransformMake(at, &angles);
    TransformPoints(line, turned, 2);
    ends[0] = turned[0];
    ends[1] = turned[1];
}

/* While Snake is in one of the boxes they take him for being on its other side. */
static void WatchBoxes(StormSquad* self) {
    s32 i;
    StormBox* boxes = self->mBoxes;

    if (gSnakeStatus & 0x5002) {
        self->mFlags &= ~kSquadSnakeInBox;
        self->mBoxPlace = -1;
        return;
    }
    if (self->mFlags & kSquadSnakeInBox || self->x21e_ != 0) {
        for (i = 0; i < self->mBoxCount; i++) {
            StormBox* box = &boxes[i];

            if (lbl_80580AA8 == box->mMap && IsInBox(&box->mMin, &box->mMax, &gSnakePosition)) {
                s32 place;
                MapZone* zone;
                Vec4 middle;
                f32 half;

                gCurrentMap = lbl_80580AA8;
                Mirror(&gSnakePosition, &box->mMiddle, &self->mBoxAt);
                self->mBoxAt.y = box->mMin.y;
                place = fn_7F1025F8(gSnakeControl->mMap, &self->mBoxAt, self->mBoxPlace);
                if (fn_7F1027E8(place, self->mBoxPlace) >= 3) {
                    self->mBoxPlace = place;
                }
                if (PlaceZone(self->mBoxPlace) == 0xFF) {
                    if (self->mFlags & kSquadSnakeInBox) {
                        self->mBoxEnds[0] = gSnakePosition;
                        self->mBoxEnds[1] = gSnakePosition;
                    }
                    self->mFlags &= ~kSquadSnakeInBox;
                    self->mBoxPlace = -1;
                    return;
                }
                zone = fn_7F1328C4(self->mBoxPlace);
                if (zone->mFlags & 9) {
                    if (self->mFlags & kSquadSnakeInBox) {
                        self->mBoxEnds[0] = gSnakePosition;
                        self->mBoxEnds[1] = gSnakePosition;
                    }
                    self->mFlags &= ~kSquadSnakeInBox;
                    self->mBoxPlace = -1;
                    return;
                }
                middle.x = zone->x;
                middle.y = zone->y;
                middle.z = zone->z;
                half = zone->mHalfX;
                if (half > zone->mHalfZ) {
                    half = zone->mHalfZ;
                }
                half -= 250.0f;
                LineAcross(&gSnakePosition, &middle, self->mBoxEnds, half);
                self->mFlags |= kSquadSnakeInBox;
                self->mBox = i;
                return;
            }
        }
        if (self->mFlags & kSquadSnakeInBox) {
            self->mBoxEnds[0] = gSnakePosition;
            self->mBoxEnds[1] = gSnakePosition;
        }
        self->mFlags &= ~kSquadSnakeInBox;
        self->mBoxPlace = -1;
    }
}

static void StormLeaderUpdate(StormLeader* self) {
    StormSquad* squad = &self->mSquad;

    if (self->mSquad.mSoundWait > 0) {
        squad->mSoundWait = self->mSquad.mSoundWait - 1;
    }
    ReadMessages(self);
    if (self->mSquad.mBoxCount != 0) {
        WatchBoxes(squad);
    }
    switch (squad->mState) {
    case kSquadCalm:
        if (gState->x13e_ == 1) {
            AlarmBegin(squad);
        }
        if (gState->x13e_ == 2) {
            squad->mState = kSquadSearch;
            SearchBegin(squad);
        }
        if (gState->x13e_ == 0) {
            squad->mState = kSquadCalm;
        }
        if (gState->x13e_ == 3) {
            squad->mState = kSquadCalm;
        }
        break;
    case kSquadAlarm:
        AlarmRun(squad);
        if (gState->x13e_ == 2) {
            squad->mState = kSquadSearch;
            SearchBegin(squad);
        }
        if (gState->x13e_ == 0) {
            squad->mState = kSquadCalm;
        }
        if (gState->x13e_ == 3) {
            squad->mState = kSquadCalm;
        }
        break;
    case kSquadSearch:
        SortMembers(squad);
        Measure(squad);
        SearchRun(squad);
        if (gState->x13e_ == 0) {
            squad->mState = kSquadCalm;
        }
        if (gState->x13e_ == 1) {
            squad->mState = kSquadAlarm;
            AlarmBegin(squad);
            if (lbl_80571100 & 2 && gSnakeStatus & 0x80 && fn_7F16E37C() & 1) {
                squad->mFlags |= kSquadSnake100;
            }
        }
        if (gState->x13e_ == 3) {
            squad->mState = kSquadCalm;
        }
        break;
    }
    if (squad->x20c_ > 0) {
        squad->x20c_--;
    }
    if (squad->mState != kSquadSearch) {
        squad->x210_ = 0;
    } else if (squad->x210_ > 0) {
        squad->x210_--;
    }
    squad->mSnakeStatus = gSnakeStatus;
    if (fn_7F1328C4(lbl_80580B20)->mFlags & kZoneFlag8) {
        squad->mSnakeStatus |= 2;
    }
    if (squad->mState != kSquadSearch) {
        squad->mFlags &= ~(0x4 | kSquadSearches);
    }
    if (squad->mState != kSquadAlarm) {
        squad->x2c8_ = -1;
    }
}

static void StormLeaderEnd(StormLeader* self) {
    if (self->mSquad.mBoxes != NULL) {
        GV_FreeMemory(self->mSquad.mBoxes);
    }
}

/* Option 'e': a function of the script for each group, that makes its members; there is room for one. */
static s32 ReadGroups(StormLeader* self, char* at) {
    WatcherGroup* group;
    s32 count = 0;
    s32 name;
    StormSquad* squad = &self->mSquad;

    while (ScriptMore() != NULL) {
        char* next;

        if (count >= 1) {
            return -1;
        }
        group = &squad->mGroups[count];
        if (fn_7F170284(&squad->mTeam, group) < 0) {
            return -1;
        }
        name = ScriptNextNumber();
        next = ScriptMore();
        ScriptCall(name, NULL);
        ScriptGoOnAt(next);
        squad->mRaids[count].mGroup = group;
        squad->mRaids[count].x04_ = squad->mSquad->x14_;
        count++;
    }
    return count;
}

static void Middle(const Vec4* min, const Vec4* max, Vec4* to) {
    to->x = (min->x + max->x) / 2.0f;
    to->y = (min->y + max->y) / 2.0f;
    to->z = (min->z + max->z) / 2.0f;
}

static s32 StormLeaderInit(StormLeader* self, s32 map, s32 name) {
    StormBox* box;
    StormBox* boxes = NULL;
    StormSquad* squad = &self->mSquad;
    char* at;
    s32 j, i;

    self->mSquad.mBoxes = NULL;
    self->mName = name;
    squad->mSquad = fn_7F1701F4();
    squad->x215_ = ScriptNumber('s', 0);
    squad->x214_ = 0;
    if (fn_7F170224(squad->mSquad, &squad->mTeam) < 0) {
        return -1;
    }
    at = ScriptFind('e');
    if (at != NULL) {
        if (ReadGroups(self, at) < 0) {
            return -1;
        }
    }
    switch (gState->x13e_) {
    case 0:
        squad->mState = kSquadCalm;
        break;
    case 1:
        squad->mState = kSquadAlarm;
        break;
    case 2:
        SearchBegin(squad);
        squad->mState = kSquadSearch;
        break;
    case 3:
        squad->mState = kSquadCalm;
        break;
    default:
        squad->mState = kSquadCalm;
        break;
    }
    if (ScriptFind('w') != NULL) {
        squad->x20c_ = ScriptNextNumber();
    } else {
        squad->x20c_ = 240;
    }
    squad->x210_ = 0;
    if (gState->x13e_ == 2) {
        if (ScriptFind('a') != NULL) {
            squad->x210_ = ScriptNextNumber();
        }
    }
    squad->x226_ = ScriptNumber('s', 0);
    self->mSquad.mBoxCount = 0;
    self->mSquad.mBoxAt = lbl_7F493220;
    self->mSquad.mBoxEnds[0] = lbl_7F493220;
    self->mSquad.mBoxEnds[1] = lbl_7F493220;
    self->mSquad.mBoxPlace = -1;
    if (ScriptFind('c') != NULL) {
        if (ScriptMore() != NULL) {
            self->mSquad.mBoxCount = ScriptNextNumber();
            boxes = GV_AllocMemory(self->mSquad.mBoxCount * sizeof(StormBox));
            if (boxes == NULL) {
                return -1;
            }
            for (i = 0; i < self->mSquad.mBoxCount; i++) {
                if (ScriptMore() != NULL) {
                    PlaceControl control __attribute__((aligned(16)));

                    box = &boxes[i];
                    for (j = 0; j < 2; j++) {
                        if (ScriptMore() != NULL) {
                            s32 values[4];

                            ScriptInts(ScriptMore(), values);
                            IntsToVec4(values, &(&box->mMin)[j]);
                        } else {
                            return -1;
                        }
                    }
                    Middle(&box->mMin, &box->mMax, &box->mMiddle);
                    control.mControl.mPosition = box->mMiddle;
                    fn_7F023EA8(&control.mControl);
                    box->mMap = control.mControl.mMapBit;
                } else {
                    return -1;
                }
            }
        }
        self->mSquad.mBoxes = boxes;
    }
    SetMembers(squad);
    return 0;
}

void* fn_7F376C3C(s32 name, s32 map) {
    StormLeader* self = ActorNew(6, 0x4000, sizeof(StormLeader), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StormLeaderUpdate, (ActorFunc)StormLeaderEnd);
        if (StormLeaderInit(self, map, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
