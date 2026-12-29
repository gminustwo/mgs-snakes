#include "Engine/ScriptCode.h"

/* The commands of the script language itself. */

static char* ScriptChooseIf(char* at) {
    s32 kind, value;
    char* block;

test:
    at = ScriptRead(at, &kind, &value);
body:
    at = ScriptRead(at, &kind, &block);
    if (value != 0) {
        return block;
    }
    at = ScriptRead(at, &kind, &value);
    if (at != NULL) {
        at = (char*)value;
        kind >>= 16;
        if (kind == 'e') {
            value = 1;
            goto body;
        }
        if (kind == 'i') {
            goto test;
        }
    }
    return NULL;
}

static s32 ScriptIf(char* at) {
    char* block = ScriptChooseIf(at);

    if (block != NULL) {
        return ScriptRunBlock(block, NULL, 0);
    }
    return 0;
}

static s32 ScriptSwitch(char* at) {
    char* block = NULL;
    s32 kind, value, option;

    ScriptGoOnAt(ScriptRead(at, &kind, &value));
    for (;;) {
        option = ScriptNextOption();
        if (option == 0) {
            return 0;
        }
        if (option == 'c') {
            s32 number = ScriptNextNumber();

            if (number == value) {
                ScriptRead(ScriptMore(), &kind, &block);
                break;
            }
        } else if (option == 'd') {
            ScriptRead(ScriptMore(), &kind, &block);
            break;
        }
    }
    return ScriptRunBlock(block, NULL, 0);
}

static s32 ScriptEval(char* at) {
    s32 kind, value;

    ScriptRead(at, &kind, &value);
    gScript.mResult = value;
    return 0;
}

static s32 ScriptReturn(char* at) {
    if (ScriptMore() != NULL) {
        gScript.mResult = ScriptNextNumber();
    } else {
        gScript.mResult = 0;
    }
    return 1;
}

/* It wrote its values somewhere once. */
static s32 ScriptPrint(char* at) {
    s32 kind;
    u8* text;

    while (at != NULL) {
        at = ScriptRead(at, &kind, &text);
        if (kind == kScriptEnd) {
            break;
        }
        if (kind == kScriptString) {
            continue;
        }
        if (kind == kScriptText) {
            u8* c;

            for (c = text; *c != 0; c++) {
            }
        }
    }
    return 0;
}

static s32 ScriptCallCommand(char* at) {
    s32 values[16];
    ScriptArgs args;
    s32 kind, value, count, name;

    name = ScriptNextNumber();
    at = ScriptMore();
    count = 0;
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

static const ScriptCommand sCommands[] = {
    {0x000D86, ScriptIf},           /* the hashes of their names (NameHash): if */
    {0xA65DB5, ScriptSwitch},       /* switch */
    {0x34648C, ScriptEval},         /* eval */
    {0x3311EC, ScriptCallCommand},  /* call */
    {0x8BE398, ScriptReturn},       /* return */
    {0x3AB23B, ScriptPrint},        /* print */
};

static ScriptCommands sOwnCommands = {NULL, 6, sCommands};

void ScriptAddOwnCommands(void) {
    ScriptAddCommands(&sOwnCommands);
}
