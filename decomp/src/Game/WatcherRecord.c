#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Script.h"

/* The guards as Snake left them, 96 in the saved state: the newest takes the place of the oldest. They are forgotten when Snake has been
 * in a number of other stages since (GameState.x1574_). */

enum { kRecords = 96 };

enum {                              /* WatcherRecord.mState */
    kRecordAsleep = 1,
    kRecordStunned = 2,
    kRecordOther = 5                /* another kind of actor, known by xc_ and not by its name */
};

#define RECORDS ((WatcherRecord*)gState->mWatchers)

/* How many stages ago that was; the count goes from 0 to 127. */
#define STAGES_SINCE(now, record) (((now) + 0x80 - (record)->mWhen) & 0x7F)

/* The place of the one there is already for the same guard, -1: none. */
static s32 RecordFind(const WatcherRecord* wanted) {
    WatcherRecord* record = RECORDS;
    s32 i;

    for (i = 0; i < kRecords; record++, i++) {
        if (record->mState == kRecordOther) {
            if (record->mStage == wanted->mStage && record->xc_ == wanted->xc_) {
                return i;
            }
        } else {
            if (record->mStage == wanted->mStage && record->mName == wanted->mName) {
                return i;
            }
        }
    }
    return -1;
}

/* A script command. Its numbers: the stage, how long Snake was away from it (a guess), and the count of stages. Those who sleep are
 * nearer to waking up. */
s32 RecordsPass(char* at) {
    s32 stage, frames, now, i;
    WatcherRecord* record;

    if (ScriptMore() == NULL) {
        return -1;
    }
    stage = ScriptNextNumber();
    if (ScriptMore() == NULL) {
        return -1;
    }
    frames = ScriptNextNumber();
    if (ScriptMore() == NULL) {
        return -1;
    }
    now = ScriptNextNumber();
    record = RECORDS;
    for (i = 0; i < kRecords; i++, record++) {
        if (record->mStage != stage) {
            if (STAGES_SINCE(now, record) >= gState->x1574_) {
                record->mStage = 0;
            } else if (record->mState == kRecordAsleep || record->mState == kRecordStunned || record->mState == kRecordOther) {
                record->mSleepTime -= frames;
                if (record->mSleepTime < 0) {
                    record->mSleepTime = 0;
                    record->mState = 0;
                }
            }
        } else if (record->mState == kRecordOther) {
            record->mSleepTime -= frames;
            if (record->mSleepTime < 0) {
                record->mSleepTime = 0;
                record->mState = 0;
            }
        }
    }
    return 0;
}

void fn_7F14ADBC(WatcherRecord* to, s32 stage, s32 map, s32 name, const Vec4* at, s32 yaw, s32 state, s32 lies, s32 sleepTime,
                 s32 pockets, s32 life, s32 faint, s32 wounds, s32 xc) {
    to->mStage = stage;
    to->mMap = map;
    to->mName = name;
    to->xc_ = xc;
    to->x = at->x;
    to->y = at->y;
    to->z = at->z;
    to->mYaw = yaw;
    to->mState = state;
    to->mSleepTime = sleepTime;
    to->mLies = lies;
    to->mLife = life;
    to->mFaint = faint;
    to->mWounds = wounds;
    to->mPockets = pockets;
    to->mWhen = gState->x4f2_;
}

void fn_7F14AE34(const WatcherRecord* record) {
    WatcherRecord* records = RECORDS;
    WatcherRecord* to;
    s32 index;

    index = RecordFind(record);
    if (index < 0) {
        index = gState->x1576_ + 1;
        if (index >= kRecords) {
            index = 0;
        }
        gState->x1576_ = index;
        to = &records[index];
    } else {
        to = &records[index];
    }
    *to = *record;
}

WatcherRecord* fn_7F14AED8(s32 stage, s32 name) {
    WatcherRecord* record = RECORDS;
    s32 i;

    for (i = 0; i < kRecords; i++, record++) {
        if (record->mStage == stage && record->mName == name) {
            if (STAGES_SINCE(gState->x4f2_, record) <= gState->x1574_ || record->mWhen == 0) {
                return record;
            }
        }
    }
    return NULL;
}

/* The same by xc_. */
WatcherRecord* fn_7F14AF44(s32 stage, s32 name) {
    WatcherRecord* record = RECORDS;
    s32 i;

    for (i = 0; i < kRecords; i++, record++) {
        if (record->mStage == stage && record->xc_ == name) {
            if (STAGES_SINCE(gState->x4f2_, record) <= gState->x1574_ || record->mWhen == 0) {
                return record;
            }
        }
    }
    return NULL;
}
