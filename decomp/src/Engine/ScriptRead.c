#include "Engine/ScriptCode.h"

/* Reads the script's code. Its numbers have their lowest byte first and stand at any address. */

static s32 ScriptLength24(char* at);
static s32 ScriptLength16(char* at);

char* ScriptReadLength(char* at, s32* length) {
    s32 n = *(u8*)at & 0xF;

    switch (n) {
    case 13:
        *length = ((u8*)at)[1];
        return at + 2;
    case 14:
        *length = ScriptLength16(at + 1);
        return at + 3;
    case 15:
        *length = ScriptLength24(at + 1);
        return at + 4;
    default:
        *length = n;
        return at + 1;
    }
}

static s32 ScriptLength24(char* at) {
    return ((u8*)at)[2] << 16 | ((u8*)at)[1] << 8 | ((u8*)at)[0];
}

static s32 ScriptLength16(char* at) {
    return (u16)(((u8*)at)[1] << 8 | ((u8*)at)[0]);
}

char* ScriptReadCount(char* at, s32* count) {
    s32 n = *(u8*)at;

    if (n & 0x80) {
        *count = ScriptLength16(at) & 0x7FFF;
        return at + 2;
    }
    *count = n;
    return at + 1;
}

char* ScriptRead(char* at, s32* kind, void* value) {
    u8* p = (u8*)at;
    s32* out = value;
    s32 length;
    u8 code = *p;
    s32 type = code & 0xF0;

    if ((code & 0xC0) == kScriptSmall) {
        *kind = kScriptNumber;
        *out = (*p & ~kScriptSmall) - 1;
        p++;
    } else if (type == 0) {
        *kind = code;
        p++;
        switch (code) {
        case kScriptEnd:
            p = NULL;
            break;
        case kScriptShort:
            *out = ScriptRead16((char*)p);
            p += 2;
            break;
        case 9:
        case 10:
        case 13:
            *out = ReadLittle32((char*)p);
            p += 4;
            break;
        case 6:
        case 8:
            *out = ScriptRead24((char*)p);
            p += 3;
            break;
        case 2:
        case 3:
        case 4:
            *out = ScriptReadByte((char*)p);
            p++;
            break;
        case kScriptString:
            *out = (s32)(p + 1);
            p += *p + 1;
            break;
        case kScriptText:
            *out = (s32)ScriptGetText(ScriptLength16((char*)p));
            *kind = kScriptString;
            p += 2;
            break;
        }
    } else {
        *kind = type;
        switch (type) {
        case kScriptVar:
        case kScriptArray:
            return ScriptReadVar(at, kind, out);
        case kScriptArg:
            if ((*p & 0xF) == 0xF) {
                *out = ScriptGetArg(p[1] + 0xF);
                p++;
            } else {
                *out = ScriptGetArg(*p & 0xF);
            }
            *kind = kScriptNumber;
            p++;
            break;
        case kScriptLocal:
            *out = ScriptGetLocal(*p & 0xF);
            *kind = kScriptNumber;
            p++;
            break;
        case kScriptBlock:
            p = (u8*)ScriptReadLength((char*)p, &length);
            *out = (s32)p;
            p += length;
            break;
        case kScriptExpression:
            p = (u8*)ScriptReadLength((char*)p, &length);
            *out = ScriptEvaluate((char*)p, NULL);
            p += length;
            break;
        case kScriptOption:
            p = (u8*)ScriptReadLength((char*)p, &length);
            *kind |= *p << 16;
            *out = (s32)(p + 1);
            p += length;
            break;
        }
    }
    return (char*)p;
}

s32 ScriptRead24(char* at) {
    return ((u8*)at)[2] << 16 | ((u8*)at)[1] << 8 | ((u8*)at)[0];
}

s32 ScriptRead16(char* at) {
    return (s16)(((u8*)at)[1] << 8 | ((u8*)at)[0]);
}
