#include "Engine/GameState.h"
#include "Engine/ByteOrder.h"
#include "Engine/ScriptCode.h"
#include "Runtime/String.h"

/* The scripts' variables. The code names one with 32 bits, the highest byte first:
 *   bits 28 to 31: kScriptVar >> 4 or kScriptArray >> 4 (the number of elements and the index follow)
 *   24 to 27: its type
 *   20 to 23: where it is, 8: gState, 1: sTemps, else gScriptVars
 *   16 to 19: the bit, for kVarBit
 *   0 to 15: the offset
 */

enum { kVarShort = 1, kVarByte = 2, kVarByte2 = 3, kVarBit = 4, kVarInt = 6, kVarCode = 8, kVarInt2 = 9 };

#define IN_STATE(code) (((code) & 0xF00000) == 0x800000)
#define IN_TEMPS(code) (((code) & 0xF00000) == 0x100000)
#define IS_ARRAY(code) (((code) >> 24 & 0xF0) == kScriptArray)

static u32 ScriptReadBig32(char* at);

static GameState sState;                /* 805A18F8 */
static GameState sStateSaved;           /* 805A345C */
static u8 sScriptVars[kScriptVarsSize]; /* 805A4FC0 */
static u8 sScriptVarsSaved[kScriptVarsSize];    /* 805A6BC0 */
static u8 sTemps[0x200];                /* 805A16F8  gone with the stage */

GameState* gState = &sState;
GameState* gStateSaved = &sStateSaved;
u8* gScriptVars = sScriptVars;
u8* gScriptVarsSaved = sScriptVarsSaved;

void GameStateClear(void) {
    memset(gScriptVars, 0, kScriptVarsSize);
    memset(gState, 0, sizeof(GameState));
}

void GameStateNewGame(void) {
    s16 kept = gState->x15b2_;

    memset(gScriptVars, 0, kScriptVarsSize);
    memset(&gState->mStage, 0, (u8*)gState->x157c_ - (u8*)&gState->mStage);
    memset(gState->x15a8_, 0, sizeof(GameState) - ((u8*)gState->x15a8_ - (u8*)gState));
    gState->x15b2_ = kept;
    GameStateSave();
}

void GameStateSave(void) {
    memcpy(gStateSaved, gState, sizeof(GameState));
    memcpy(gScriptVarsSaved, gScriptVars, kScriptVarsSize);
}

void GameStateRestore(void) {
    memcpy(gState, gStateSaved, sizeof(GameState));
    memcpy(gScriptVars, gScriptVarsSaved, kScriptVarsSize);
}

void GameStateSaveField(void* field, s32 size) {
    memcpy((u8*)gStateSaved + ((u8*)field - (u8*)gState), field, size);
}

void* GameStateSavedField(void* field) {
    return (u8*)gStateSaved + ((u8*)field - (u8*)gState);
}

void ScriptClearTemps(void) {
    memset(sTemps, 0, sizeof(sTemps));
}

static void VarLoad(u8* at, u32 code, s32 index, s32* value, u8 highFirst) {
    switch (code >> 24 & 0xF) {
    case kVarInt:
    case kVarInt2:
        *value = ReadLittle32((char*)at + index * 4);
        if (highFirst) {
            ByteOrderFixS32(value);
        }
        break;
    case kVarCode:
        *value = ScriptRead24((char*)at + index * 4);
        break;
    case kVarShort:
        *value = (s16)((u16*)at)[index];
        break;
    case kVarByte:
    case kVarByte2:
        *value = at[index];
        break;
    case kVarBit:
        index += code >> 16 & 0xF;
        at += index / 8;
        *value = (*at & 1 << index % 8) != 0;
        break;
    }
}

char* ScriptReadVar(char* at, s32* kind, s32* value) {
    s32 index, swapped, count, unused;
    s32 offset;
    u32 top;
    u8* vars;
    char* next;
    u32 code;
    u8 highFirst;

    code = ScriptReadBig32(at);
    top = code >> 24;
    *kind = top & 0xF;
    if (IN_STATE(code)) {
        vars = (u8*)gState;
        highFirst = 1;
    } else if (IN_TEMPS(code)) {
        vars = sTemps;
        highFirst = 1;
    } else {
        vars = gScriptVars;
        highFirst = 1;
    }
    offset = code & 0xFFFF;
    swapped = offset;
    swapped = ByteOrderFixS16(&swapped);
    vars += offset;
    if ((top & 0xF0) == kScriptArray) {
        at += 4;
        at = ScriptRead(at, &unused, &count);
        next = ScriptRead(at, &unused, &index);
    } else {
        index = 0;
        next = at + 4;
    }
    VarLoad(vars, code, index, value, highFirst);
    return next;
}

static u32 ScriptReadBig32(char* at) {
    return ((u8*)at)[3] | (((u8*)at)[0] << 24 | ((u8*)at)[1] << 16 | ((u8*)at)[2] << 8);
}

static void VarStore(u8* at, u32 code, s32 index, s32 value) {
    s32 byte, bit;

    switch (code >> 24 & 0xF) {
    case kVarInt:
    case kVarInt2:
        ((s32*)at)[index] = value;
        break;
    case kVarCode:
        at += index * 4;
        at[2] = value >> 16;
        at[1] = value >> 8;
        at[0] = value;
        break;
    case kVarShort:
        ((s16*)at)[index] = value;
        break;
    case kVarByte:
    case kVarByte2:
        at[index] = value;
        break;
    case kVarBit:
        index += code >> 16 & 0xF;
        byte = index / 8;
        bit = 1 << index % 8;
        if (value != 0) {
            at[byte] |= bit;
        } else {
            at[byte] &= ~bit;
        }
        break;
    }
}

char* ScriptWriteVar(char* at, s32 value) {
    s32 index, count, unused;
    u32 code;
    u8* vars;
    char* next;

    code = ScriptReadBig32(at);

    if (IN_STATE(code)) {
        vars = (u8*)gState;
    } else if (IN_TEMPS(code)) {
        vars = sTemps;
    } else {
        vars = gScriptVars;
    }
    vars += code & 0xFFFF;
    if (IS_ARRAY(code)) {
        next = ScriptRead(at + 4, &unused, &count);
        next = ScriptRead(next, &unused, &index);
    } else {
        index = 0;
        next = at + 4;
    }
    VarStore(vars, code, index, value);
    return next;
}

char* ScriptReadRef(char* at, ScriptRef* ref) {
    s32 count, unused, index;
    char* next;

    memcpy(ref, at, 4);
    if ((ref->mCode[0] & 0xF0) == kScriptArray) {
        next = ScriptRead(at + 4, &unused, &count);
        next = ScriptRead(next, &unused, &index);
        ref->mCount = count;
        ref->mIndex = index;
    } else {
        ref->mCount = 1;
        next = at + 4;
        ref->mIndex = 0;
    }
    return next;
}

void ScriptRefSet(ScriptRef* ref, s32 index, s32 value) {
    u32 code = ScriptReadBig32((char*)ref->mCode);
    u8* vars;

    if (IN_STATE(code)) {
        vars = (u8*)gState;
    } else if (IN_TEMPS(code)) {
        vars = sTemps;
    } else {
        vars = gScriptVars;
    }
    vars += code & 0xFFFF;
    if (IS_ARRAY(code)) {
        index += ref->mIndex;
    }
    VarStore(vars, code, index, value);
}

s32 ScriptRefGet(ScriptRef* ref, s32 index) {
    s32 value;
    u8 highFirst = 0;
    u32 code = ScriptReadBig32((char*)ref->mCode);
    u8* vars;

    if (IN_STATE(code)) {
        vars = (u8*)gState;
        highFirst = 1;
    } else if (IN_TEMPS(code)) {
        vars = sTemps;
    } else {
        vars = gScriptVars;
        highFirst = 1;
    }
    vars += code & 0xFFFF;
    if (IS_ARRAY(code)) {
        index += ref->mIndex;
    }
    VarLoad(vars, code, index, &value, highFirst);
    return value;
}

char* ScriptSaveVar(char* at) {
    ScriptRef ref;
    char* next;
    s32 index = 0;
    s32 value;
    u32 code;
    u8* vars;

    next = ScriptReadRef(at, &ref);
    value = ScriptRefGet(&ref, 0);
    code = ScriptReadBig32((char*)ref.mCode);
    if (IN_STATE(code)) {
        vars = (u8*)gStateSaved;
    } else {
        vars = gScriptVarsSaved;
    }
    vars += code & 0xFFFF;
    if (IS_ARRAY(code)) {
        index = ref.mIndex;
    }
    VarStore(vars, code, index, value);
    return next;
}

s32 ScriptSavedVar(char* at) {
    ScriptRef ref;
    s32 value;
    s32 index = 0;
    u32 code;
    u8* vars;
    u8 highFirst;

    ScriptReadRef(at, &ref);
    code = ScriptReadBig32((char*)ref.mCode);
    if (IN_STATE(code)) {
        vars = (u8*)gStateSaved;
        highFirst = 1;
    } else {
        vars = gScriptVarsSaved;
        highFirst = 1;
    }
    vars += code & 0xFFFF;
    if (IS_ARRAY(code)) {
        index = ref.mIndex;
    }
    VarLoad(vars, code, index, &value, highFirst);
    return value;
}

GameState* GameStateSaved(void) {
    return gStateSaved;
}

u8* ScriptVarsSaved(void) {
    return gScriptVarsSaved;
}
