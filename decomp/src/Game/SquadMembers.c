#include "Game/SquadRadio.h"

#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/MapBoxes.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/StageSound.h"
#include "Game/Status.h"
#include "Game/StreamPlayer.h"
#include "Game/SquadMembers.h"
#include "Game/WatcherHurt.h"
#include "Game/WatcherList.h"
#include "Runtime/String.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* What the usual guards of a stage do together, first half (the second is Game/SquadCommand.c, one source file in the game): what they say
 * over the radio, who they are, what is reported, and where new ones come from. */


extern s32 lbl_80556DBC;
extern s32 lbl_80556DC8;

static s32 fn_7F16FF38(const Vec4* at);

/* One member after the other. */
#define FOR_MEMBERS(work)                             \
    for (i = 0; i < squad->mTeamCount; i++) {         \
        team = squad->mTeams[i];                      \
        for (j = 0; j < team->mCount; j++) {          \
            group = team->mGroups[j];                 \
            for (k = 0; k < group->mCount; k++) {     \
                work = group->mMembers[k];
#define END_MEMBERS }}}

/* 1: one of them is in the box */
static s32 fn_7F16CC98(const MapRoutes* routes) {
    WatcherSquad* squad = &gWatcherSquad;
    WatcherTeam* team;
    WatcherGroup* group;
    WatcherWork* work;
    s32 i, j, k;

    FOR_MEMBERS(work)
        if (work != NULL && !(work->x32c_ & 1) && !(work->mActs->mFlags & 0x100080000000LL)) {
            const Vec4* at = &work->mControl->mPosition;

            if (!(at->x < routes->mMin.x) && !(at->x > routes->mMax.x) && !(at->y < routes->mMin.y) && !(at->y > routes->mMax.y)
                && !(at->z < routes->mMin.z) && !(at->z > routes->mMax.z)) {
                return 1;
            }
        }
    END_MEMBERS
    return 0;
}

s32 fn_7F16CDD0(const Vec4* at) {
    MapRoutes* routes = gMaps->mWays->mRoutes;
    s32 i;

    for (i = fn_7F16E2E4(); i < gMaps->mWays->mRoutesCount; i++, routes++) {
        s32 flags = gWatcherSquad.x654_[i];

        if (!(flags & 1) && ((flags & 2) || !fn_7F16CC98(routes))) {
            if (!(at->x < routes->mMin.x) && !(at->x > routes->mMax.x) && !(at->y < routes->mMin.y) && !(at->y > routes->mMax.y)
                && !(at->z < routes->mMin.z) && !(at->z > routes->mMax.z)) {
                return i;
            }
        }
    }
    return -1;
}

MapRoutes* fn_7F16CED4(s32 number) {
    return &gMaps->mWays->mRoutes[number];
}

MapRoutePoint* fn_7F16CEF4(s32 map, s32 route, s32 point) {
    MapWays* ways = gMaps->mWays;
    MapRoutes* routes = ways->mRoutes;
    MapRoute* at;

    routes += map;
    at = routes->mRoutes;
    at += route;
    return &at->mPoints[point];
}

/* Reads such a list from the script; returns how many. */
s32 fn_7F16CF2C(WatcherEvent* events) {
    s32 count = 0;

    while (ScriptMore() != NULL) {
        s32 number;
        s32 first = fn_7F16E2E4();

        number = ScriptNextNumber();
        number += first;
        events->x0_ = number;
        events->x2_ = ScriptNextNumber();
        events->x4_ = ScriptNextNumber();
        events->mScript = ScriptNextNumber();
        events++;
        count++;
    }
    return count;
}

static s32 fn_7F16CFA0(s32 line) {
    return gRadioTexts[line];
}

static s32 fn_7F16CFB4(s32 line) {
    s32 text = fn_7F16CFA0(line);

    if (text == 100) {
        text = -1;
    }
    return text;
}

static s32 fn_7F16CFE0(s32 text) {
    s32 stream = -1;

    if (text >= 0) {
        stream = StreamPlayVoice(text, 0, kStreamFirst);
    }
    return stream;
}

void fn_7F16D01C(s32 sound, WatcherWork* work) {
    if (GameStatus(0x80000000)) {
        return;
    }
    if (work->x330_ & 0x400) {
        return;
    }
    if (gShoutTime <= 0) {
        gShout = sound;
        gShoutBy = work;
        gShoutTime = 30;
    }
}

void fn_7F16D090(s32 sound, WatcherWork* work) {
    if (GameStatus(0x80000000)) {
        return;
    }
    if (gShoutTime <= 0) {
        gShout = sound;
        gShoutBy = work;
        gShoutTime = 30;
    }
}

/* Which of gRadioAnswers names the place where Snake is, -1: none. The boxes are those of the maps. */
static s32 fn_7F16D0F8(void) {
    if (gRadioAnswers[0].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x3A30EC)) {
        return 0;
    }
    if (gRadioAnswers[1].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x3A30ED)) {
        return 1;
    }
    if (gRadioAnswers[2].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x3A30EE)) {
        return 2;
    }
    if (gRadioAnswers[3].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x3A30EF)) {
        return 3;
    }
    if (gRadioAnswers[4].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x3A30F0)) {
        return 4;
    }
    if (gRadioAnswers[5].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x3A30F1)) {
        return 5;
    }
    if (gRadioAnswers[6].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x3A30F2)) {
        return 6;
    }
    if (gRadioAnswers[7].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x3A30F3)) {
        return 7;
    }
    if (gRadioAnswers[8].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x3A30F4)) {
        return 8;
    }
    if (gRadioAnswers[9].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x3A30F5)) {
        return 9;
    }
    if (gRadioAnswers[10].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x461DD7)) {
        return 10;
    }
    if (gRadioAnswers[11].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x461DD8)) {
        return 11;
    }
    /* The last four answer with other numbers than their own, as in the game. */
    if (gRadioAnswers[12].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x461DD9)) {
        return 8;
    }
    if (gRadioAnswers[13].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x461DDA)) {
        return 9;
    }
    if (gRadioAnswers[14].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x461DDB)) {
        return 10;
    }
    if (gRadioAnswers[15].mCount != 0 && MapBoxHoldsAnywhere(&gSnakePosition, 0x461DDC)) {
        return 11;
    }
    return -1;
}

static s32 fn_7F16D494(s32 line) {
    s32 answer = line / 4;
    s32 which = line % 4;

    if (which >= gRadioAnswers[answer].mCount) {
        return gRadioAnswers[0].mSounds[0];
    }
    return gRadioAnswers[answer].mSounds[which];
}

/* The answer for the place where Snake is. */
static s32 fn_7F16D4E4(void) {
    s32 which;
    s32 place = fn_7F16D0F8();

    if (place < 0) {
        return 0x10816004;
    }
    which = fn_7F173B30(gRadioAnswers[place].mCount);
    return place * 4 + which | 0x11000000;
}

static s32 fn_7F16D540(s32 number) {
    return gRadioNamed[number].mSound;
}

static s32 fn_7F16D558(s32 number) {
    return gRadioNamed[number].mText;
}

s32 fn_7F16D570(s32 a, s32 b, s32 voice, WatcherWork* work) {
    s32 i;
    RadioNamed* named;

    named = gRadioNamed;
    i = 0;
    while (named->mSound > 0) {
        if (named->x0_ == a && named->x2_ == b) {
            s32 time = fn_7F16D914(voice | i, work);

            if (time < 0) {
                time = 0xF0;
            }
            return time;
        }
        named++;
        i++;
    }
    return -1;
}

static s32 fn_7F16D5EC(s32 number) {
    return gRadioPlaces[number].mSound;
}

s32 fn_7F16D604(s32 zone, s32 a, s32 b, s32 voice, WatcherWork* work) {
    s32 i;
    RadioPlace* place;

    place = gRadioPlaces;
    i = 0;
    while (place->mSound > 0) {
        if (place->mZone == zone && place->x4_ == a && place->x6_ == b) {
            return fn_7F16D914(voice | i, work);
        }
        place++;
        i++;
    }
    return -1;
}

static s32 fn_7F16D684(s32 line) {
    return gRadioLines2[line];
}

static s32 fn_7F16D698(s32 line) {
    return gRadioLines2[line + 1];
}

static s32 fn_7F16D6B0(void) {
    s32 text = gRadioClearText;

    if (text < 0) {
        text = -1;
    }
    return text;
}

static s32 fn_7F16D6CC(void) {
    return gRadioPlaceName | 0x2000000;
}

/* What headquarters answers to that. */
static void fn_7F16D6DC(s32 voice) {
    switch (voice) {
    case 0x2C000000:
        gRadioNextCount = 1;
        gRadioNext[0] = fn_7F16D4E4();
        break;
    case 0x20008003:
    case 0x2C000002:
        gRadioNextCount = 1;
        gRadioNext[0] = fn_7F16D4E4();
        break;
    case 0x2C000004:
        gRadioNextCount = 1;
        gRadioNext[0] = fn_7F16D4E4();
        break;
    case 0x0C000010:
        break;
    case 0x2C000003:
        break;
    case 0x0C000011:
    case 0x18A00005:
    case 0x1C000006:
    case 0x1C000007:
    case 0x1C000008:
    case 0x1C00000B:
    case 0x1C00000D:
        gRadioNextCount = 1;
        gRadioNext[0] = fn_7F16D6CC();
        break;
    case 0x1C000009:
    case 0x1C00000A:
        gRadioNextCount = 2;
        if (gWatcherSquad.xe8_ < gWatcherSquad.xea_ && gWatcherSquad.xec_ < gWatcherSquad.xee_) {
            gRadioNext[0] = fn_7F16D6CC();
        } else {
            gRadioNext[0] = 0x1081400F;
        }
        gRadioNext[1] = 0x0C00000E;
        break;
    case 0x0C000031:
        gRadioNextCount = 1;
        gRadioNext[0] = 0x1081400D;
        break;
    case 0x00914000:
        if (!(gState->mFlags & 0x1000)) {
            gRadioNext[0] = 0x1081400E;
        }
        break;
    case 0x00914100:
        break;
    }
}

static s32 sRadioWanted = -1;       /* 7F47C470  what fn_7F16DE54 is to say as soon as the voice is free, */
static s32 sRadioSound = -1;        /* 7F47C474  and its sound */

s32 fn_7F16D914(s32 voice, WatcherWork* work) {
    s32 base;
    s32 level;
    s32 line;
    s32 sound;
    s32 text;

    if (work != NULL && work->x330_ & 0x400) {
        return -1;
    }
    if (GameStatus(0x80000000)) {
        return -1;
    }
    if (fn_7F170398() & 0x20) {
        return -1;
    }
    if (fn_7F170398() & 0x400 && voice & kRadioNotThen && !(voice & kRadioDuringAlarm)) {
        return -1;
    }
    if (work != NULL) {
        if (work->mActs->mTraits & 0x200000) {
            return -1;
        }
        fn_7F16E678(work->x138_);
    }
    level = (voice & 0xF0000000) >> 28;
    if (gRadioTime > 0 && fn_80051BB0(gRadioVoice, 0, 0) && gRadioLevel >= level) {
        return -1;
    }
    gRadioSpeaker = work;
    gRadioLevel = level;
    base = voice & 0xFFF;
    if (voice & kRadioMore) {
        base += 8 * 56;
    }
    if (work != NULL && !(voice & kRadioByName) && !(voice & kRadioByPlace)) {
        line = base + work->x26c_ * 56;
        if (work->mActs->mTraits & 0x4000) {
            line += 4 * 56;
        }
    } else {
        line = base;
    }
    if (voice & kRadioAnswer) {
        sound = fn_7F16D494(line);
        text = fn_7F16D698(line);
    } else if (voice & kRadioHeadquarters) {
        sound = fn_7F16D684(line);
        if (sound == 0) {
            sound = gRadioSounds[0x1C5];
        }
        text = fn_7F16D698(line);
    } else if (voice & kRadioAllClear) {
        sound = gRadioClear;
        if (sound == 0) {
            sound = gRadioSounds[0x1CB];
        }
        text = fn_7F16D6B0();
    } else if (voice & kRadioOther) {
        sound = gRadioOther;
        text = fn_7F16D6B0();
    } else if (voice & kRadioByName) {
        sound = fn_7F16D540(line);
        text = fn_7F16D558(line);
    } else if (voice & kRadioByPlace) {
        sound = fn_7F16D5EC(line);
        text = fn_7F16D558(line);       /* the other table's text: the game's mistake */
    } else {
        sound = gRadioSounds[line];
        text = fn_7F16CFB4(line);
    }
    if (sound < 3000 || sound > 3687) {
        return -1;
    }
    gRadioTime = fn_80051C34((u16)sound);
    if (text == 0) {
        text = -1;
    }
    gRadioText = text;
    sRadioWanted = voice;
    sRadioSound = sound;
    if (!(voice & kRadioNoClick)) {
        SoundPlay(0x20, 0x3F, 99);
    }
    fn_7F16D6DC(voice);
    return gRadioTime;
}

void fn_7F16DC0C(WatcherWork* work) {
    if (gRadioSpeaker == work && !(gRadioFlags & kRadioNoWatch) || work == NULL) {
        if (gRadioFlags & kRadioCutsAll) {
            fn_80050B54(gRadioVoice, 5);
            StreamStop(gRadioStream);
            gRadioSpeaker = NULL;
            return;
        }
        if (work != NULL && !(gRadioFlags & kRadioNoClick)) {
            if (work->x32c_ & 0x2000000) {
                fn_7F16E4C0(work->x138_, &work->mStart, work->mStartMap, 3600, 2);
            } else {
                fn_7F16E4C0(work->x138_, &work->mControl->mPosition, work->mControl->mMap, 900, 1);
            }
        }
        fn_80050B54(gRadioVoice, 5);
        StreamStop(gRadioStream);
        sRadioSound = -1;
        sRadioWanted = -1;
        gRadioSpeaker = NULL;
        gRadioLevel = -1;
        gRadioNextCount = 0;
    } else if (work != NULL) {
        if (gState->x13e_ != 1 && gState->x13e_ != 2 && work->x32c_ & 0x1000000) {
            fn_7F16E4C0(work->x138_, &work->mStart, work->mStartMap, 3600, 2);
        }
    }
}

void fn_7F16DD8C(WatcherWork* work) {
    fn_7F16DC0C(work);
    fn_7F16E678(work->x138_);
}

s32 fn_7F16DDC0(void) {
    return gRadioTime;
}

s32 fn_7F16DDD0(void) {
    return gRadioLevel;
}

void fn_7F16DDE0(void) {
    gShoutTime = 0;
    gShout = 0;
    gShoutBy = NULL;
    gRadioSpeaker = NULL;
    gRadioLevel = -1;
    gRadioTime = 0;
    gRadioFlags = 0;
    gRadioNextCount = 0;
    sRadioWanted = -1;
    sRadioSound = -1;
    gRadioVoice = 0;
}

void fn_7F16DE54(void) {
    GameStatus(0x80000000);
    if (gShoutTime == 30) {
        SoundPlayAt(gShout + gShoutBy->x26c_, &gShoutBy->mControl->mPosition, 1);
    }
    if (--gShoutTime < 0) {
        gShoutTime = 0;
    }
    if (gRadioTime > 0) {
        if (--gRadioTime == 0) {
            if (fn_80051BB0(gRadioVoice, 0, 0) || StreamState(gRadioStream) != 3) {
                gRadioTime = 1;
            }
        }
        if (gRadioTime == 0) {
            if (gRadioFlags & kRadioNoClickAfter) {
                SoundPlay(0x20, 0x3F, 99);
            }
            gRadioSpeaker = NULL;
            gRadioLevel = -1;
            if (gRadioNextCount > 0) {
                gRadioNextCount--;
                fn_7F16D914(gRadioNext[gRadioNextCount], NULL);
            }
        } else if (gRadioFlags & kRadioFromHim && gRadioSpeaker != NULL) {
            fn_7F176740(gRadioVoice, 0, &gRadioSpeaker->mControl->mPosition, 4, 67);
        }
    }
    if (sRadioSound >= 0) {
        if (fn_80051BB0(gRadioVoice, 0, 0)) {
            fn_80050B54(gRadioVoice, 5);
            StreamStop(gRadioStream);
        } else {
            u8 volume = 90;
            u16 sound = sRadioSound;
            Vec4* at = NULL;
            s32 percent;

            gRadioFlags = sRadioWanted;
            if (gRadioFlags & kRadioFromHim && gRadioSpeaker != NULL) {
                s32 level = SoundVolumeAt(&gRadioSpeaker->mControl->mPosition, 1);

                at = &gRadioSpeaker->mControl->mPosition;
                volume = SoundVolumePercent(level, 100);
                volume = volume > 67 ? volume : 67;
            }
            gRadioStream = fn_7F16CFE0(gRadioText);
            gRadioVoice = fn_800501FC(sound, volume, at, 0, 0, 0, 0x12, 0, 0x40000, 0x20);
            if (gRadioVoice != 0) {
                percent = fn_7F39701C();
                if (percent != 0) {
                    s32 level = fn_80052050(percent * 50 / 100);

                    fn_80051168(gRadioVoice, level);
                }
            }
            sRadioSound = -1;
            sRadioWanted = -1;
        }
    }
}

s32 fn_7F16E180(u16 line, u8 volume, const Vec4* at, u16 sound, s32 level) {
    s32 plays = fn_80051BB0(gCallVoice, 0, 0);
    s32 voice = 0;

    if (plays && gCallLevel < level) {
        fn_80050B54(gCallVoice, 10);
        plays = 0;
    }
    if (!plays) {
        voice = fn_800501FC(line, volume, at, 0, 0, 0, 0x13, 0, 0, 0x20);
        gCallVoice = voice;
        gCallLevel = level;
    }
    return voice;
}

void fn_7F16E250(u8 frames, s32 level) {
    if (gCallLevel <= level) {
        fn_80050B54(gCallVoice, frames);
    }
}

void fn_7F16E290(void) {
    if (!GameStatus(1) && !(gWatcherSquad.mSeen & 1)) {
        lbl_80556DBC++;
    }
}

s32 fn_7F16E2E4(void) {
    return lbl_80556DC8;
}

void fn_7F16E2F4(s32 time) {
    gWatcherSquad.mSearchTime = time;
}

s32 fn_7F16E304(WatcherWork* a, WatcherWork* b) {
    if (a->x130_ != b->x130_) {
        return 0;
    }
    return a->x132_ == b->x132_;
}

s32 fn_7F16E334(WatcherWork* work) {
    return fn_7F170200(work->x130_, work->x132_)->mCount;
}

void fn_7F16E364(s32 flags) {
    gWatcherSquad.mOrders |= flags;
}

s32 fn_7F16E37C(void) {
    return gWatcherSquad.mOrders;
}

s32 fn_7F16E38C(const Vec4* at) {
    WatcherSquad* squad = &gWatcherSquad;
    if (AbsF(at->x - squad->x640_.x) > 5.0f) {
        return 1;
    }
    if (AbsF(at->y - squad->x640_.y) > 5.0f) {
        return 1;
    }
    if (AbsF(at->z - squad->x640_.z) > 5.0f) {
        return 1;
    }
    return 0;
}

void fn_7F16E450(Vec4* at) {
    gWatcherSquad.x640_ = *at;
}

s32 fn_7F16E47C(WatcherWork* work, s32 which) {
    WatcherGroup* group = fn_7F170200(work->x130_, work->x132_);

    return group->xc_[which];
}

s32 fn_7F16E4C0(s32 name, Vec4* at, s32 map, s32 time, s32 flags) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 i;

    if (squad->mOptions & 0x600) {
        return -1;
    }
    if (flags & 0x10) {
        return -1;
    }
    if (gState->x13e_ == 1) {
        return -1;
    }
    for (i = 0; i < 8; i++) {
        if (squad->mReportNames[i] == name) {
            if (squad->mReportsDone & 1 << i) {
                return i;
            }
            if (squad->mReportTimes[i] > 0) {
                if (squad->mReportTimes[i] > 1000 && squad->mReportTimes[i] > time) {
                    squad->mReportTimes[i] = time;
                }
                return i;
            }
        }
    }
    for (i = 0; i < 8; i++) {
        if (!(squad->mReportsDone & 1 << i) && squad->mReportNames[i] == 0) {
            squad->mReportPlaces[i] = *at;
            squad->mReportMaps[i] = map;
            squad->mReportTimes[i] = time;
            squad->mReportNames[i] = name;
            squad->mReportFlags[i] = flags;
            return i;
        }
    }
    return -1;
}

static s32 fn_7F16E634(u32 name) {
    s32 i;

    for (i = 0; i < 8; i++) {
        if (gWatcherSquad.mReportNames[i] == name) {
            return i;
        }
    }
    return -1;
}

void fn_7F16E678(s32 name) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 i = fn_7F16E634(name);

    if (i >= 0) {
        squad->mReportsDone &= ~(1 << i);
        squad->mReportTimes[i] = 0;
        squad->mReportNames[i] = 0;
        squad->mReportFlags[i] = 0;
    }
}

void fn_7F16E6E4(s32 name) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 i = fn_7F16E634(name);

    if (i >= 0) {
        squad->mReportsWatched |= 1 << i;
    }
}

void fn_7F16E730(void) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 i;

    squad->mReportsDone = 0;
    for (i = 0; i < 8; i++) {
        squad->mReportTimes[i] = 0;
        squad->mReportNames[i] = 0;
        squad->mReportFlags[i] = 0;
    }
}

s32 fn_7F16E774(s32 name) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 i = fn_7F16E634(name);

    if (i < 0) {
        return 0;
    }
    return squad->mReportsDone & 1 << i;
}

s32 fn_7F16E7C4(void) {
    s32 i;

    for (i = 0; i < 8; i++) {
        if (gWatcherSquad.mReportsDone & 1 << i) {
            return gWatcherSquad.mReportNames[i];
        }
    }
    return -1;
}

Vec4* fn_7F16E814(s32 name) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 i = fn_7F16E634(name);

    if (i < 0) {
        return NULL;
    }
    return &squad->mReportPlaces[i];
}

s32 fn_7F16E860(s32 name) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 i = fn_7F16E634(name);

    if (i < 0) {
        return 0;
    }
    return squad->mReportMaps[i];
}

s32 fn_7F16E8AC(s32 name) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 i = fn_7F16E634(name);

    if (i < 0) {
        return 0;
    }
    return squad->mReportFlags[i];
}

s32 fn_7F16E8F8(s32 a, s32 b, WatcherWork* work) {
    WatcherSquad* squad = &gWatcherSquad;
    WatcherCall* call = squad->mCalls;

    while (call->mScript > 0) {
        if (call->x0_ == a && call->x2_ == b) {
            ScriptCallWith(call->mScript, work->mControl->mName);
            return 1;
        }
        call++;
    }
    return 0;
}

WatcherWork* fn_7F16E968(s32 name) {
    WatcherSquad* squad = &gWatcherSquad;
    WatcherTeam* team;
    WatcherGroup* group;
    WatcherWork* work;
    s32 i, j, k;

    FOR_MEMBERS(work)
        if (work != NULL && work->x138_ == name) {
            return work;
        }
    END_MEMBERS
    return NULL;
}

WatcherWork* fn_7F16EA18(u32 name) {
    WatcherSquad* squad = &gWatcherSquad;
    WatcherTeam* team;
    WatcherGroup* group;
    WatcherWork* work;
    s32 i, j, k;

    FOR_MEMBERS(work)
        if (work != NULL && work->mControl->mName == name) {
            return work;
        }
    END_MEMBERS
    return NULL;
}

void fn_7F16EACC(s32 name) {
    WatcherSquad* squad = &gWatcherSquad;
    WatcherTeam* team;
    WatcherGroup* group;
    WatcherWork* work;
    s32 i, j, k;

    FOR_MEMBERS(work)
        if (work != NULL && work->x330_ & 0x400) {
            if (work->x284_ == name) {
                work->x284_ = 0;
            }
            if (work->x288_ == name) {
                work->x288_ = 0;
            }
        }
    END_MEMBERS
}

/* The first who is held (a guess). */
static WatcherWork* fn_7F16EB9C(void) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 k;
    WatcherTeam* team;
    WatcherWork* work;
    WatcherGroup* group;
    s32 j;
    s32 i;

    FOR_MEMBERS(work)
        if (work != NULL && work->mActs->mFlags & 0x2000) {
            return group->mMembers[k];
        }
    END_MEMBERS
    return NULL;
}

/* The script's commands. */
s32 fn_7F16EC78(char* at) {
    WatcherWork* work = WatcherLiesSeen();

    if (work != NULL) {
        work->x330_ |= 0x1000;
    }
    return 1;
}

s32 fn_7F16ECB0(char* at) {
    WatcherWork* work = WatcherLiesSeen();

    if (work != NULL) {
        work->x330_ &= ~0x1000;
    }
    return 1;
}

s32 fn_7F16ECE8(char* at) {
    ScriptRef ref;
    WatcherWork* work = WatcherLiesSeen();
    s32 model = 0;

    if (work == NULL) {
        work = fn_7F16EB9C();
    }
    if (work != NULL) {
        model = work->mFiles.mModel;
    }
    if (ScriptMore() == NULL) {
        return -1;
    }
    ScriptNextRef(&ref);
    ScriptRefSet(&ref, 0, model);
    return 1;
}

s32 fn_7F16ED5C(char* at) {
    ScriptRef ref;
    WatcherWork* work;

    if (ScriptMore() == NULL) {
        return -1;
    }
    work = fn_7F170428(ScriptNextNumber());
    if (work == NULL) {
        return -1;
    }
    if (ScriptMore() == NULL) {
        return -1;
    }
    ScriptNextRef(&ref);
    ScriptRefSet(&ref, 0, work->mControl->mPosition.x);
    if (ScriptMore() == NULL) {
        return -1;
    }
    ScriptNextRef(&ref);
    ScriptRefSet(&ref, 0, work->mControl->mPosition.y);
    if (ScriptMore() == NULL) {
        return -1;
    }
    ScriptNextRef(&ref);
    ScriptRefSet(&ref, 0, work->mControl->mPosition.z);
    return 1;
}

s32 fn_7F16EE64(char* at) {
    ScriptRef ref;
    WatcherWork* work;

    if (ScriptMore() == NULL) {
        return -1;
    }
    work = fn_7F170428(ScriptNextNumber());
    if (work == NULL) {
        return -1;
    }
    if (ScriptMore() == NULL) {
        return -1;
    }
    ScriptNextRef(&ref);
    ScriptRefSet(&ref, 0, work->mControl->mRotation.y & 0xFFF);
    return 1;
}

s32 fn_7F16EEEC(char* at) {
    ScriptRef ref;
    WatcherWork* work;
    WatcherWay* way;

    if (ScriptMore() == NULL) {
        return -1;
    }
    work = fn_7F170428(ScriptNextNumber());
    if (work == NULL) {
        return -1;
    }
    way = work->mWay;
    if (way == NULL) {
        return -1;
    }
    if (ScriptMore() == NULL) {
        return -1;
    }
    ScriptNextRef(&ref);
    ScriptRefSet(&ref, 0, way->mPatrol);
    if (ScriptMore() == NULL) {
        return -1;
    }
    ScriptNextRef(&ref);
    ScriptRefSet(&ref, 0, way->mNow);
    if (ScriptMore() == NULL) {
        return -1;
    }
    ScriptNextRef(&ref);
    ScriptRefSet(&ref, 0, way->mCommands[way->mNow]);
    return 1;
}

s32 fn_7F16EFEC(s32 number) {
    return gWatcherSquad.x9dc_[number];
}

s32 fn_7F16F004(s32 number) {
    return gWatcherSquad.x9fc_[number];
}

s32 fn_7F16F01C(char* at) {
    s32 numbers[16];
    s32 count, i;

    if (ScriptFind('p') != NULL) {
        gWatcherSquad.mEventCount2 = fn_7F16CF2C(gWatcherSquad.mEvents2);
        if (gWatcherSquad.mEventCount2 >= 32) {
            return -1;
        }
    } else {
        gWatcherSquad.mEventCount2 = 0;
    }
    at = ScriptFind('i');
    if (at != NULL) {
        count = fn_7F174A8C(at, numbers);
        for (i = 0; i < count; i++) {
            gWatcherSquad.x9dc_[i] = numbers[i];
        }
    }
    return 1;
}

s32 fn_7F16F0D8(char* at) {
    WatcherWork* work;
    s32 patrol;
    s32 point;

    if (ScriptMore() == NULL) {
        return -1;
    }
    work = fn_7F170428(ScriptNextNumber());
    if (work == NULL) {
        return -1;
    }
    patrol = ScriptNumber('r', -1);
    if (patrol < 0) {
        return 0;
    }
    point = ScriptNumber('p', 0);
    gWatcherSquad.x9dc_[work->mNumber] = patrol;
    gWatcherSquad.x9fc_[work->mNumber] = point;
    return 1;
}

void fn_7F16F17C(void) {
    s32 i;

    gWatcherSquad.mEventCount2 = 0;
    for (i = 0; i < 16; i++) {
        gWatcherSquad.x9dc_[i] = i;
        gWatcherSquad.x9fc_[i] = 0;
    }
}

void fn_7F16F1B8(s32 a, s32 b, s32 c) {
    WatcherEvent* event;
    s32 i;

    event = gWatcherSquad.mEvents;
    for (i = 0; i < gWatcherSquad.mEventCount; i++, event++) {
        if (event->x0_ == a && event->x2_ == b && event->x4_ == c) {
            fn_7F174790(event->mScript, NULL);
        }
    }
    event = gWatcherSquad.mEvents2;
    for (i = 0; i < gWatcherSquad.mEventCount2; i++, event++) {
        if (event->x0_ == a && event->x2_ == b && event->x4_ == c) {
            fn_7F174790(event->mScript, NULL);
        }
    }
}

void fn_7F16F298(s32 flags) {
    gWatcherSquad.mSeen |= flags;
}

s32 fn_7F16F2B0(void) {
    return gWatcherSquad.mNoise;
}

s32 fn_7F16F2C0(WatcherWork* work) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 distance;
    s32 length;

    if (work->mActs->mTraits & 0x200) {
        return 0;
    }
    switch (squad->mNoise) {
    case 3:
        if (!fn_7F12AAE8(work)) {
            return 0;
        }
        if (fn_7F129B3C(work->mControl->mMap, &work->mControl->mPosition, &gSnakePosition)) {
            return 0;
        }
        break;
    case 5:
        if (work->x130_ != squad->mNoiseTeam) {
            return 0;
        }
        if (work->x132_ != squad->mNoiseGroup) {
            return 0;
        }
        if (work->mNumber != squad->mNoiseMember) {
            return 0;
        }
        length = work->x234_;
        if (gState->x13e_ == 0) {
            length = work->x32c_ & 0x40 ? 1000 : length;
        }
        if ((u32)squad->mNoiseDistance > length / 4) {
            return 0;
        }
        break;
    case 6:
    case 9:
        if (work->x130_ != squad->mNoiseTeam) {
            return 0;
        }
        if (work->x132_ != squad->mNoiseGroup) {
            return 0;
        }
        if (work->mNumber != squad->mNoiseMember) {
            return 0;
        }
        break;
    case 8:
    case 10:
        if (work->mActs->mTraits & 0x200000 && AbsF(work->mControl->mPosition.y - gNoisePlace.y) > 2000.0f) {
            return 0;
        }
        distance = fn_7F1742F8(&work->mControl->mPosition, &gNoisePlace);
        length = work->x234_;
        if (gState->x13e_ == 0) {
            length = work->x32c_ & 0x40 ? 1000 : length;
        }
        if (squad->mNoise == 10) {
            length *= 2;
        }
        if (distance > length) {
            return 0;
        }
        break;
    case 11:
        break;
    }
    return squad->mNoise;
}

WatcherWork* fn_7F16F504(WatcherWork* work) {
    WatcherSquad* squad = &gWatcherSquad;
    WatcherThing thing;
    WatcherWork* other;
    s32 i;

    for (i = 0; i < squad->mBusyCount; i++) {
        other = squad->mBusy[i];
        if (work != other && !(other->mActs->mTraits & 0x400000)) {
            fn_7F130060(&thing, &other->mControl->mPosition, &other->mControl->mPlace, 0, &other->mControl->mMap);
            fn_7F12C780(work, &thing, work->mControl->mMap | other->mControl->mMap);
            if (thing.mSeen == 3 && (work->x32c_ & 0x8000000 || thing.mDistance < work->mLookLength)) {
                return other;
            }
        }
    }
    return NULL;
}

s32 fn_7F16F5E0(WatcherWork* work) {
    return fn_7F1217EC(work);
}

s32 fn_7F16F600(s32 team, s32 group) {
    WatcherGroup* members = gWatcherSquad.mTeams[team]->mGroups[group];
    s32 flags = 0;
    s32 i;

    for (i = 0; i < members->mCount; i++) {
        WatcherWork* work = members->mMembers[i];

        if (work != NULL) {
            flags |= work->x320_;
        }
    }
    return flags;
}

WatcherWork* fn_7F16F65C(WatcherWork* work, u64 flags, s32* distance) {
    WatcherSquad* squad = &gWatcherSquad;
    WatcherTeam* team;
    WatcherGroup* group;
    WatcherWork* other;
    WatcherWork* nearest = NULL;
    s32 i, j, k;

    *distance = 1000000;
    FOR_MEMBERS(other)
        if (other != NULL && other != work && other->x320_ & flags) {
            s32 way = fn_7F1742F8(&work->mControl->mPosition, &other->mControl->mPosition);

            if (way < *distance) {
                *distance = way;
                nearest = other;
            }
        }
    END_MEMBERS
    return nearest;
}

/* The nearest one to a point who isn't out and has none of these in mFlags. */
WatcherWork* fn_7F16F778(const Vec4* at, u64 flags, s32* distance) {
    WatcherSquad* squad = &gWatcherSquad;
    WatcherTeam* team;
    WatcherGroup* group;
    WatcherWork* work;
    WatcherWork* nearest = NULL;
    s32 i, j, k;

    *distance = 1000000;
    FOR_MEMBERS(work)
        if (work != NULL && !(work->x32c_ & 1) && work->mActs->mFlags != 0x1000 && !(work->mActs->mFlags & flags)) {
            s32 way = fn_7F1742F8(at, &work->mControl->mPosition);

            if (way < *distance) {
                *distance = way;
                nearest = work;
            }
        }
    END_MEMBERS
    return nearest;
}

void fn_7F16F8B0(s32 team, s32 group) {
    gWatcherSquad.mTeams[team]->mGroups[group]->x08_++;
}

s32 fn_7F16F8E0(s32 team, s32 group) {
    return gWatcherSquad.mTeams[team]->mGroups[group]->x08_;
}

WatcherWork* fn_7F16F908(s32 team, s32 group, s32 number) {
    return gWatcherSquad.mTeams[team]->mGroups[group]->mMembers[number];
}

void fn_7F16F938(s32 alarm) {
    gWatcherSquad.mCaution = alarm;
}

s32 fn_7F16F948(void) {
    return gWatcherSquad.mCaution;
}

void fn_7F16F958(Vec4* at, s32* map) {
    *at = gWatcherSquad.mPoints[gWatcherSquad.mNextPoint];
    *map = gWatcherSquad.mPointMaps[gWatcherSquad.mNextPoint];
}

/* Where new ones come from: option 'r', or 'A'. */
#define PLACE_COUNT(isFirst) ((isFirst) ? gWatcherSquad.mPlaceCount : gWatcherSquad.mPlaceCount2)
#define PLACE(isFirst, i) ((isFirst) ? &gWatcherSquad.mPlaces[i] : &gWatcherSquad.mPlaces2[i])
#define PLACE_MAP(isFirst, i) ((isFirst) ? gWatcherSquad.mPlaceMaps[i] : gWatcherSquad.mPlaceMaps2[i])

/* One of them that isn't in sight; isNear: also one that is near to Snake. */
void fn_7F16F9A4(Vec4* at, s32* map, s32 isSecond, s32 isNear) {
    s32 isFirst = !isSecond;
    s32 count = PLACE_COUNT(isFirst);
    s32 number = rand() % count;
    s32 i;

    for (i = 0; i < count; i++) {
        if (fn_7F1742F8(PLACE(isFirst, number), &gSnakePosition) > 8000) {
            if (!(gShownGrounds & PLACE_MAP(isFirst, number))) {
                break;
            }
            if (ChannelsMissPoint(PLACE(isFirst, number), 0) & 1) {
                break;
            }
        } else if (isNear) {
            if (ChannelsMissPoint(PLACE(isFirst, number), 0) & 1) {
                break;
            }
        }
        if (++number >= count) {
            number = 0;
        }
    }
    *at = *PLACE(isFirst, number);
    *map = PLACE_MAP(isFirst, number);
}

/* The same among all: if none will do, the farthest where nobody stands. */
void fn_7F16FB9C(Vec4* at, s32* map, s32 isNear) {
    s32 number;
    Vec4* place;
    s32 list = 0;
    s32 isFound = 0;
    s32 farNumber = 0;
    s32 farList = 0;
    s32 far = -1;
    s32 count, isFirst, i;

    count = gWatcherSquad.mPlaceCount;
    number = rand() % count;
    for (i = 0; i < count; i++) {
        s32 distance;

        place = &gWatcherSquad.mPlaces[number];
        distance = fn_7F1742F8(place, &gSnakePosition);
        if (distance > far) {
            far = distance;
            farNumber = number;
            farList = 0;
        }
        if (distance > 8000) {
            if (!(gShownGrounds & gWatcherSquad.mPlaceMaps[number])) {
                isFound = 1;
                break;
            }
            if (ChannelsMissPoint(place, 0) & 1) {
                isFound = 1;
                break;
            }
        } else if (isNear) {
            if (fn_7F10B744(gShownGrounds, &gSnakePosition, place, 0x8F, 0x3000000, 0) && ChannelsMissPoint(place, 0) & 1) {
                isFound = 1;
                break;
            }
        }
        if (++number >= count) {
            number = 0;
        }
    }
    if (i >= count) {
        s32 n, all;

        all = gWatcherSquad.mPlaceCount2;
        if (all > 0) {
            list = 1;
            number = rand() % all;
            for (n = 0; n < all; n++) {
                s32 distance;

                place = &gWatcherSquad.mPlaces2[number];
                distance = fn_7F1742F8(place, &gSnakePosition);
                if (distance > far) {
                    far = distance;
                    farNumber = number;
                    farList = 1;
                }
                if (distance > 8000) {
                    if (!(gShownGrounds & gWatcherSquad.mPlaceMaps2[number])) {
                        isFound = 1;
                        break;
                    }
                    if (ChannelsMissPoint(place, 0) & 1) {
                        isFound = 1;
                        break;
                    }
                } else if (isNear) {
                    if (fn_7F10B744(gShownGrounds, &gSnakePosition, place, 0x8F, 0x3000000, 0) && ChannelsMissPoint(place, 0) & 1) {
                        isFound = 1;
                        break;
                    }
                }
                if (++number >= all) {
                    number = 0;
                }
            }
        }
    }
    if (!isFound) {
        s32 all;
        Vec4* places;
        s32 n;

        list = farList;
        isFirst = !list;
        number = farNumber;
        n = 0;
        all = PLACE_COUNT(isFirst);
        if (isFirst) {
            places = gWatcherSquad.mPlaces;
        } else {
            places = gWatcherSquad.mPlaces2;
        }
        do {
            if (!fn_7F16FF38(&places[number])) {
                break;
            }
            if (++number >= all) {
                number = 0;
            }
        } while (++n < all);
    }
    isFirst = !list;
    *at = *PLACE(isFirst, number);
    *map = PLACE_MAP(isFirst, number);
}

/* 1: somebody stands there */
static s32 fn_7F16FF38(const Vec4* at) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 i;
    WatcherTeam* team;
    s32 j;
    WatcherGroup* group;
    s32 k;
    WatcherWork* work;

    for (i = 0; i < squad->mTeamCount; i++) {
        team = gWatcherSquad.mTeams[i];
        for (j = 0; j < team->mCount; j++) {
            group = team->mGroups[j];
            for (k = 0; k < group->mCount; k++) {
                work = group->mMembers[k];
                if (work != NULL && fn_7F1742F8(at, &work->mControl->mPosition) < 500) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

s32 fn_7F170008(s32 on) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 i;
    WatcherTeam* team;
    s32 j;
    WatcherGroup* group;
    s32 k;
    WatcherWork* work;

    for (i = 0; i < squad->mTeamCount; i++) {
        team = gWatcherSquad.mTeams[i];
        for (j = 0; j < team->mCount; j++) {
            group = team->mGroups[j];
            for (k = 0; k < group->mCount; k++) {
                work = group->mMembers[k];
                if (work != NULL) {
                    if (on) {
                        work->x330_ |= 0x100000;
                    } else {
                        work->x330_ &= ~0x100000;
                    }
                }
            }
        }
    }
    return 0;
}

/* 1: one more may come, and he is counted */
s32 fn_7F1700CC(WatcherWork* work) {
    if (!(work->x328_ & 1)) {
        if (gState->x13e_ == 0) {
            return 0;
        }
        if (gState->x13e_ == 3) {
            return 0;
        }
        if (gState->x13e_ == 2) {
            return 0;
        }
    }
    if (gWatcherSquad.mGoneCount >= gWatcherSquad.xe6_) {
        return 0;
    }
    if (gWatcherSquad.xe8_ >= gWatcherSquad.xea_) {
        return 0;
    }
    if (gWatcherSquad.xec_ >= gWatcherSquad.xee_) {
        return 0;
    }
    gWatcherSquad.xec_++;
    gWatcherSquad.xe8_++;
    return 1;
}

void fn_7F170180(Vec4* at, s32* map) {
    *at = gWatcherSquad.mWanted;
    *map = gWatcherSquad.mWantedMap;
}

void fn_7F1701B4(Vec4* at, s32 map) {
    gWatcherSquad.mWanted = *at;
    gWatcherSquad.mWantedMap = map;
}

void fn_7F1701E4(s32 alarm) {
    gWatcherSquad.mAlarmLeast = alarm;
}

WatcherSquad* fn_7F1701F4(void) {
    return &gWatcherSquad;
}

WatcherGroup* fn_7F170200(s32 team, s32 group) {
    return gWatcherSquad.mTeams[team]->mGroups[group];
}

/* -1: there is no room */
s32 fn_7F170224(WatcherSquad* squad, WatcherTeam* team) {
    s32 i;

    if (squad->mTeamCount >= kWatcherTeams) {
        return -1;
    }
    squad->mTeams[squad->mTeamCount] = team;
    team->mNumber = squad->mTeamCount;
    team->mCount = 0;
    for (i = 0; i < kWatcherGroups; i++) {
        team->mGroups[i] = NULL;
    }
    squad->mTeamCount++;
    return 0;
}

s32 fn_7F170284(WatcherTeam* team, WatcherGroup* group) {
    s32 i;

    if (team->mCount >= kWatcherGroups) {
        return -1;
    }
    team->mGroups[team->mCount] = group;
    group->mNumber = team->mCount;
    group->mCount = 0;
    group->x08_ = 0;
    for (i = 0; i < kWatcherMembers; i++) {
        group->mMembers[i] = NULL;
    }
    team->mCount++;
    return 0;
}

/* His number there, -1: there is no room */
static s32 fn_7F1702E8(WatcherWork* work, s32 team, s32 group) {
    WatcherGroup* to = gWatcherSquad.mTeams[team]->mGroups[group];
    s32 i;

    for (i = 0; i < kWatcherMembers; i++) {
        if (to->mMembers[i] == NULL) {
            break;
        }
    }
    if (i == kWatcherMembers) {
        return -1;
    }
    to->mMembers[i] = work;
    if (i >= to->mCount) {
        to->mCount = i + 1;
    }
    return i;
}

s32 fn_7F17036C(void) {
    if (gWatcherSquad.x40_ < 0) {
        gWatcherSquad.x40_ = 1;
    }
    return gWatcherSquad.x40_++;
}

s32 fn_7F170398(void) {
    return gWatcherSquad.mOptions;
}

/* He belongs to the team and group that were made last. */
void fn_7F1703A8(WatcherWork* work) {
    work->x130_ = gWatcherSquad.mTeamCount - 1;
    work->x132_ = gWatcherSquad.mTeams[work->x130_]->mCount - 1;
    work->mNumber = fn_7F1702E8(work, work->x130_, work->x132_);
    work->x138_ = fn_7F17036C();
    work->x13c_ = -1;
    work->mSquad = fn_7F1701F4();
}

WatcherWork* fn_7F170428(u32 name) {
    WatcherSquad* squad = &gWatcherSquad;
    WatcherTeam* team;
    WatcherGroup* group;
    WatcherWork* work;
    s32 i;
    s32 j;
    s32 k;

    for (i = 0; i < squad->mTeamCount; i++) {
        team = gWatcherSquad.mTeams[i];
        for (j = 0; j < team->mCount; j++) {
            group = team->mGroups[j];
            for (k = 0; k < group->mCount; k++) {
                work = group->mMembers[k];
                if (work != NULL && work->mControl->mName == name) {
                    return work;
                }
            }
        }
    }
    return NULL;
}

void fn_7F1704DC(WatcherSquad* squad) {
    s32 i;

    squad->mTeamCount = 0;
    for (i = 0; i < kWatcherTeams; i++) {
        squad->mTeams[i] = NULL;
    }
    squad->mAlarmLeast = 0;
}

/* One who is held (a guess), and isn't touched by 8 */
static void fn_7F17050C(void) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 k;
    WatcherTeam* team;
    WatcherWork* work;
    WatcherGroup* group;
    s32 j;
    s32 i;

    FOR_MEMBERS(work)
        if (work != NULL && work->mActs->mFlags & 0x2000 && !(work->mActs->mTouchFlags & 8LL)) {
            group->mMembers[k]->x328_ |= 0x20;
            return;
        }
    END_MEMBERS
}

static void fn_7F17060C(void) {
    WatcherSquad* squad = &gWatcherSquad;
    s32 k;
    WatcherTeam* team;
    WatcherWork* work;
    WatcherGroup* group;
    s32 j;
    s32 i;

    FOR_MEMBERS(work)
        if (work != NULL && work->mActs->mFlags & 0x2000) {
            group->mMembers[k]->x328_ |= 2;
            return;
        }
    END_MEMBERS
}

void fn_7F1706F0(WatcherSquad* squad) {
}

/* Messages, the last one first. */
void fn_7F1706F4(WatcherSquad* squad) {
    Message* message;
    s32 count = MessagesFor(squad->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            squad->mFlags |= 0x800000;
            break;
        case 1:
            squad->mFlags &= ~0x800000;
            break;
        case 2:
            squad->mNextPoint = message->mWords[1] & 0xFF;
            break;
        case 3:
            gRadioPlaceName = message->mWords[1] & 0xFF;
            break;
        case 4:
            fn_7F17050C();
            break;
        case 19:
            if (!WatcherLiesEndOne()) {
                fn_7F17060C();
            }
            break;
        case 5:
            squad->mFlags |= 8;
            break;
        case 6:
            squad->mFlags &= ~8;
            break;
        case 7:
            squad->mFlags |= 0x10;
            break;
        case 8:
            squad->mFlags &= ~0x10;
            break;
        case 16:
            squad->mFlags |= 0x20;
            break;
        case 17:
            squad->mFlags &= ~0x20;
            break;
        case 9:
            squad->x654_[message->mWords[1] + fn_7F16E2E4()] |= 1;
            break;
        case 10:
            squad->x654_[message->mWords[1] + fn_7F16E2E4()] &= ~1;
            break;
        case 11:
            squad->x654_[message->mWords[1] + fn_7F16E2E4()] |= 2;
            break;
        case 12:
            squad->x654_[message->mWords[1] + fn_7F16E2E4()] &= ~2;
            break;
        case 13:
            squad->mFlags |= 0x100000;
            break;
        case 14:
            squad->mFlags &= ~0x100000;
            break;
        case 15:
            squad->mFlags |= 8;
            fn_7F16E364(1);
            break;
        case 18:
            fn_7F16E364(1);
            break;
        case 20:
            lbl_80571100 |= 0x100;
            break;
        case 21:
            lbl_80571100 &= ~0x100;
            break;
        case 22:
            if (gState->mFlags & 0x800) {
                squad->mFlags |= 4;
            } else {
                squad->mWanted = squad->mAt;
                squad->mWantedMap = squad->mMap;
                fn_7F1701E4(0x400);
            }
            break;
        }
        message--;
    }
}

/* Who hears the noise best. */
void fn_7F1709B8(WatcherSquad* squad) {
    s32 j, k, i;
    s32 nearest = 1000000;

    squad->mNoiseTeam = -1;
    for (i = 0; i < squad->mTeamCount; i++) {
        WatcherTeam* team = squad->mTeams[i];

        for (j = 0; j < team->mCount; j++) {
            WatcherGroup* group = team->mGroups[j];

            for (k = 0; k < group->mCount; k++) {
                WatcherWork* work = group->mMembers[k];
                s32 distance, length;

                if (work == NULL) {
                    continue;
                }
                if (work->mActs->mTraits & 0x200000 && AbsF(work->mControl->mPosition.y - gNoisePlace.y) > 2000.0f) {
                    continue;
                }
                if (work->mActs->mFlags & 0x4100000004008LL || work->x32c_ & 1) {
                    continue;
                }
                if (!fn_7F173918(gNoiseMaps, work->mControl->mMapBit)) {
                    continue;
                }
                distance = fn_7F1742F8(&work->mControl->mPosition, &gNoisePlace);
                if (nearest <= distance) {
                    continue;
                }
                nearest = distance;
                length = work->x234_;
                if (gState->x13e_ == 0) {
                    length = work->x32c_ & 0x40 ? 1000 : length;
                }
                if (squad->mNoise == 9) {
                    length *= 2;
                }
                if (distance < length) {
                    squad->mNoiseTeam = i;
                    squad->mNoiseGroup = j;
                    squad->mNoiseMember = k;
                    squad->mNoiseDistance = distance;
                }
            }
        }
    }
}
