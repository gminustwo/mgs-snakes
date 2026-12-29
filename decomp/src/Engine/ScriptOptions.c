#include "Engine/ScriptCode.h"

/* What the C code of a command reads its options with, and the stacks of the interpreter. */

ScriptWork gScript;                 /* 805A1600 */

static void ScriptClearArgs(void) {
    gScript.mTop = gScript.mStack;
}

s32* ScriptPushArgs(ScriptArgs* args, s32 locals) {
    s32* before;

    if (args == NULL) {
        return NULL;
    }
    before = gScript.mTop;
    gScript.mTop += locals;
    *gScript.mTop = (s32)args;
    gScript.mTop++;
    return before;
}

void ScriptPopArgs(s32* top) {
    if (top != NULL) {
        gScript.mTop = top;
    }
}

s32 ScriptGetArg(s32 number) {
    if (number == 0) {
        return gScript.mResult;
    }
    return ((ScriptArgs*)gScript.mTop[-1])->mValues[number - 1];
}

s32 ScriptGetLocal(s32 number) {
    return *(gScript.mTop - 1 - number);
}

void ScriptSetLocal(s32 number, s32 value) {
    *(gScript.mTop - 1 - number) = value;
}

static void ScriptClearOptions(void) {
    gScript.mOptionsTop = gScript.mOptions;
}

void ScriptPushOptions(char* at) {
    *gScript.mOptionsTop++ = at;
}

void ScriptPopOptions(void) {
    gScript.mOptionsTop--;
}

void ScriptGoOnAt(char* at) {
    gScript.mAt = at;
}

char* ScriptFind(char letter) {
    s32 kind;
    char* value;
    char* at = gScript.mOptionsTop[-1];

    for (;;) {
        at = ScriptRead(at, &kind, &value);
        if (kind == kScriptEnd) {
            return NULL;
        }
        if ((kind & 0xF0) == kScriptOption && kind >> 16 == letter) {
            gScript.mAt = value;
            return value;
        }
    }
}

s32 ScriptNextOption(void) {
    s32 kind;
    char* value;
    char* at = gScript.mAt;

    if (at == NULL || *at == 0) {
        return 0;
    }
    for (;;) {
        at = ScriptRead(at, &kind, &value);
        if (kind == kScriptEnd) {
            return 0;
        }
        if ((kind & 0xF0) == kScriptOption) {
            gScript.mAt = value;
            return kind >> 16;
        }
    }
}

s32 ScriptValue(char* at) {
    s32 kind, value;

    gScript.mAt = ScriptRead(at, &kind, &value);
    return value;
}

s32 ScriptInts(char* at, s32* out) {
    s32 kind, value, i;

    for (i = 0; i < 3; i++) {
        at = ScriptRead(at, &kind, &value);
        out[i] = value;
    }
    gScript.mAt = at;
    return 0;
}

s32 ScriptShorts(char* at, s16* out) {
    s32 kind, value, i;

    for (i = 0; i < 3; i++) {
        at = ScriptRead(at, &kind, &value);
        out[i] = value;
    }
    gScript.mAt = at;
    return 0;
}

s32 ScriptFloats(char* at, f32* out, s32 count) {
    s32 kind = kScriptNumber;
    s32 value, i;

    for (i = 0; i < count; i++) {
        at = ScriptRead(at, &kind, &value);
        out[i] = value;
    }
    gScript.mAt = at;
    return 0;
}

s32 ScriptFloats3(char* at, f32* out) {
    return ScriptFloats(at, out, 3);
}

s32 ScriptFloats4(char* at, f32* out) {
    return ScriptFloats(at, out, 4);
}

char* ScriptString(char* at) {
    s32 kind;
    char* value;

    if (at == NULL) {
        return NULL;
    }
    if ((gScript.mAt = ScriptRead(at, &kind, &value)) == NULL) {
        return NULL;
    }
    return value;
}

s32 ScriptShort(char* at) {
    s32 value = ScriptRead16(at + 1);

    gScript.mAt = at + 3;
    return value;
}

void ScriptNextRef(ScriptRef* ref) {
    gScript.mAt = ScriptReadRef(ScriptMore(), ref);
}

char* ScriptMore(void) {
    char* at = gScript.mAt;

    if (at == NULL) {
        return NULL;
    }
    if (*at == 0 || (*at & 0xF0) == kScriptOption) {
        return NULL;
    }
    return at;
}

s32 ScriptNextNumber(void) {
    return ScriptValue(ScriptMore());
}

s32 ScriptNextVector(s32* out) {
    return ScriptInts(ScriptMore(), out);
}

s32 ScriptNextAngles(s16* out) {
    return ScriptShorts(ScriptMore(), out);
}

char* ScriptNextString(void) {
    return ScriptString(ScriptMore());
}

char* ScriptNextBlock(void) {
    return ScriptString(ScriptMore());
}

s32 ScriptNextShort(void) {
    return ScriptShort(ScriptMore());
}

s32 ScriptNumber(char letter, s32 other) {
    if (ScriptFind(letter) != NULL) {
        return ScriptValue(ScriptMore());
    }
    return other;
}

void ScriptClearStacks(void) {
    ScriptClearArgs();
    ScriptClearOptions();
}
