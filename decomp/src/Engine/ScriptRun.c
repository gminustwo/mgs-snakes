#include "Engine/ScriptCode.h"

/* Runs a script: its blocks are commands (C functions), calls of the script's own functions and expressions. */

static ScriptCommands* sCommandLists;   /* 805A8BC0 */
static ScriptTexts sTexts;              /* 805A8BC4 */
static ScriptCode sCode;                /* 805A8BD4 */
s32 gScriptVersion;                     /* 805A8BE4 */

void ScriptClearCommands(void) {
    sCommandLists = NULL;
}

s32 ScriptAddCommands(ScriptCommands* commands) {
    commands->mNext = sCommandLists;
    sCommandLists = commands;
    return 0;
}

s32 ScriptRemoveCommands(ScriptCommands* commands) {
    ScriptCommands* list;
    ScriptCommands* before;

    if (sCommandLists == commands) {
        sCommandLists = commands->mNext;
    }
    list = before = sCommandLists;
    for (; list != NULL; before = list, list = list->mNext) {
        if (list == commands) {
            before->mNext = list->mNext;
            return 0;
        }
    }
    return -1;
}

static const ScriptCommand* ScriptFindCommand(s32 name) {
    ScriptCommands* list;
    s32 i;
    const ScriptCommand* command;

    for (list = sCommandLists; list != NULL; list = list->mNext) {
        command = list->mCommands;
        for (i = list->mCount; i > 0; i--) {
            if (command->mName == name) {
                return command;
            }
            command++;
        }
    }
    return NULL;
}

static s32 ScriptRunCommand(char* at) {
    const ScriptCommand* command = ScriptFindCommand(ScriptRead24(at));
    s32 length, result;

    at = ScriptReadCount(at + 3, &length);
    ScriptPushOptions(at + length);
    ScriptGoOnAt(at);
    result = command->mRun(at);
    ScriptPopOptions();
    return result;
}

void ScriptSetLanguage(s32 language) {
    gScript.mLanguage = language << 24;
}

static ScriptFunction* ScriptCountFunctions(ScriptFunction* function, s32* count) {
    s32 n = 0;

    while (function->mName != 0) {
        function++;
        n++;
    }
    *count = n;
    return function + 1;
}


static char* ScriptFunctionCode(u32 name, s32* locals) {
    ScriptFunction* function = ScriptFindFunction(sCode.mFunctions, name, sCode.mCount);

    if (function != NULL) {
        *locals = function->mCode >> 24;
        return sCode.mCode + (function->mCode & 0xFFFFFF);
    }
    return NULL;
}

/* A function can exist once for each language. */
static char* ScriptFunctionFind(s32 name, s32* locals) {
    char* code;

    code = ScriptFunctionCode(name, locals);
    if (code != NULL) {
        return code;
    }
    code = ScriptFunctionCode(name | gScript.mLanguage, locals);
    if (code != NULL) {
        return code;
    }
    return NULL;
}

s32 ScriptCall(s32 name, ScriptArgs* args) {
    s32 length, locals;
    char* code = ScriptReadLength(ScriptFunctionFind(name, &locals), &length);

    return ScriptRunLocals(code, args, locals);
}

static s32 ScriptRunCall(char* at) {
    s32 values[16];
    ScriptArgs args;
    s32 kind, value, count, name;

    name = ScriptRead24(at);
    count = 0;
    at += 3;
    for (;;) {
        at = ScriptRead(at, &kind, &value);
        if (kind == kScriptEnd) {
            break;
        }
        values[count] = value;
        count++;
    }
    args.mCount = count;
    args.mValues = values;
    return ScriptCall(name, &args);
}

ScriptFunction* ScriptFindFunction(ScriptFunction* functions, u32 name, s32 count) {
    s32 low = 0;
    s32 high = count - 1;
    s32 middle;

    while (low < high) {
        middle = (low + high) / 2;
        if (functions[middle].mName < name) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    functions += low;
    if (name == functions->mName) {
        return functions;
    }
    return NULL;
}

char* ScriptGetText(s32 number) {
    u32 offset = ReadLittle32(sTexts.mOffsets + number * 4);

    return sTexts.mStrings + (offset & 0x7FFFFFFF);
}

s32 ScriptLoad(void* data) {
    s32 count;
    char* at = data;

    gScriptVersion = ReadLittle32(at);
    at += 4;
    data = ScriptCountFunctions((ScriptFunction*)at, &count);
    sCode.mFunctions = (ScriptFunction*)at;
    sCode.mCount = count;
    at = data;
    sTexts.mStart = at;
    sTexts.mOffsets = at + ReadLittle32(at + 4);
    sTexts.mStrings = at + ReadLittle32(at + 8);
    sTexts.mFont = at + ReadLittle32(at + 12);
    at += ReadLittle32(at);
    sCode.mCode = at + 4;
    sCode.mMain = at + ReadLittle32(at) + 8;
    return 0;
}

void* ScriptFont(void) {
    return sTexts.mFont + 4;
}

void ScriptGetFile(ScriptFile* file) {
    file->mCode = sCode;
    file->mTexts = sTexts;
}

void ScriptSetFile(ScriptFile* file) {
    sCode = file->mCode;
    sTexts = file->mTexts;
}

static s32 ScriptRunCode(char* at);

s32 ScriptRunBlock(char* code, ScriptArgs* args, s32 locals) {
    s32* top = ScriptPushArgs(args, locals);
    s32 result = ScriptRunCode(code);

    ScriptPopArgs(top);
    return result;
}

static s32 ScriptRunCode(char* at) {
    s32 length;
    char* body;

    while (at != NULL) {
        switch (*at & 0xF0) {
        case kScriptCommand:
            body = ScriptReadLength(at, &length);
            if (ScriptRunCommand(body) == 1) {
                return 1;
            }
            at = body + length;
            break;
        case kScriptCall:
            body = ScriptReadLength(at, &length);
            gScript.mResult = ScriptRunCall(body);
            at = body + length;
            break;
        case kScriptExpression:
            body = ScriptReadLength(at, &length);
            gScript.mResult = ScriptEvaluate(body, NULL);
            at = body + length;
            break;
        case kScriptEnd:
            goto end;
        }
    }
end:
    return 0;
}

s32 ScriptRun(char* code, ScriptArgs* args) {
    if (ScriptRunBlock(code, args, 0) == 1) {
        return gScript.mResult;
    }
    gScript.mResult = 0;
    return 0;
}

s32 ScriptRunLocals(char* code, ScriptArgs* args, s32 locals) {
    if (ScriptRunBlock(code, args, locals) == 1) {
        return gScript.mResult;
    }
    gScript.mResult = 0;
    return 0;
}

static ScriptArgs sNoArgs = {0, NULL};

s32 ScriptRunMain(void) {
    s32 length;

    return ScriptRun(ScriptReadLength(sCode.mMain, &length), &sNoArgs);
}
