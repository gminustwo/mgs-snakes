#include "Game/WatcherPocket.h"

#include "Engine/Memory.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Game/Map.h"

/* What falls down when somebody is shaken: functions of the stage's script put it there, each with its chance. A dog tag is kept the same
 * way (TagPocket). */

enum { kPocketMost = 4 };

void fn_7F14AFB0(WatcherPocket* pocket, s32 name) {
    s32 i = 0;

    while (ScriptMore() != NULL) {
        pocket->mScripts[i] = ScriptNextNumber();
        pocket->mChances[i] = ScriptNextNumber();
        i++;
        if (i >= kPocketMost) {
            break;
        }
    }
    pocket->mMost = i;
    pocket->mCount = 0;
    pocket->mOwner = name;
    pocket->x20_ = 0;
}

/* 1: the next one falls down there. chance: that many times the usual one; flags: 8: he lies in water or the like (a guess). */
s32 fn_7F14B02C(WatcherPocket* pocket, Vec4* at, s32 flags, s32 number, f32 chance) {
    s32 index = pocket->mCount;
    ScriptArgs args;
    s32 values[8];

    if (index >= pocket->mMost) {
        return 0;
    }
    if (gFrames % 100 >= (s32)(pocket->mChances[index] * chance)) {
        return 0;
    }
    values[0] = MapNameOfBits(gCurrentMap);
    values[1] = at->x;
    values[2] = at->y;
    values[3] = at->z;
    values[4] = 0;
    if (flags & 8) {
        values[4] = 1;
    }
    values[5] = number;
    values[6] = (s32)pocket->mName;
    values[7] = pocket->mOwner;
    args.mCount = 8;
    args.mValues = values;
    if (pocket->mScripts[index] != 0) {
        ScriptCall(pocket->mScripts[index], &args);
    }
    pocket->mCount++;
    return 1;
}

s32 fn_7F14B18C(WatcherPocket* pocket, Vec4* at, s32 flags, f32 chance) {
    if (HeapFreeSize(2) < 0x100000) {
        return 0;
    }
    fn_7F14B02C(pocket, at, flags, 0, chance);
    return 0;
}
