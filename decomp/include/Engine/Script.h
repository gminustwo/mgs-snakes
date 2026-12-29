#ifndef ENGINE_SCRIPT_H
#define ENGINE_SCRIPT_H

#include "Engine/Math.h"

/* A stage's script. A command reads its options by their letters, then one value after the other. */

char* ScriptFind(char letter);                              /* 7F3C664C  NULL: the command has no such option. Reading goes on there */
char* ScriptMore(void);                                     /* 7F3C6A18  NULL: the option has no more values */
s32 ScriptNextNumber(void);                                 /* 7F3C6A54 */
char* ScriptNextString(void);                               /* 7F3C6AE0 */
s32 ScriptNextVector(s32* out);                             /* 7F3C6A78 */
s32 ScriptNextAngles(s16* out);                             /* 7F3C6AAC */
s32 ScriptNumber(char letter, s32 other);                   /* 7F3C6B4C */
char* ScriptString(char* at);                               /* 7F3C694C */
char* ScriptRead(char* at, s32* kind, void* value);         /* 7F3C6284  returns where the next value is */

/* The commands of one part of the game, by the hash of their names. */
typedef s32 (*ScriptCommandFunc)(char* at);

typedef struct ScriptCommand {
    s32 mName;                                              /* 0x0 */
    ScriptCommandFunc mRun;                                 /* 0x4 */
} ScriptCommand;

typedef struct ScriptCommands {
    struct ScriptCommands* mNext;                           /* 0x0 */
    s32 mCount;                                             /* 0x4 */
    const ScriptCommand* mCommands;                         /* 0x8 */
} ScriptCommands;

s32 ScriptAddCommands(ScriptCommands* commands);            /* 7F3C74D8 */
s32 ScriptRemoveCommands(ScriptCommands* commands);         /* 7F3C74F0  -1: not on the list */

/* More ways to read an option's values. Those with "Next" go on after the last one read, the others begin at "at". */
s32 ScriptNextOption(void);                                 /* 7F3C66C8  its letter, 0: no more. Reading goes on there */
s32 ScriptValue(char* at);                                  /* 7F3C674C */
s32 ScriptInts(char* at, s32* out);                         /* 7F3C6780  three */
s32 ScriptShorts(char* at, s16* out);                       /* 7F3C67EC  three */
s32 ScriptFloats(char* at, f32* out, s32 count);            /* 7F3C6858  whole numbers as floats */
s32 ScriptFloats3(char* at, f32* out);                      /* 7F3C6904 */
s32 ScriptVector(char* at, Vec4* out);                      /* 7F1747B8  Game/GuardTools.c; -1: no more values. "at" isn't used */
s32 ScriptFloats4(char* at, f32* out);                      /* 7F3C6928 */
char* ScriptNextBlock(void);                                /* 7F3C6B04  the same code as ScriptNextString; guess: for code */
s32 ScriptNextShort(void);                                  /* 7F3C6B28  a plain 16-bit constant */
s32 ScriptShort(char* at);                                  /* 7F3C69A0 */
void ScriptGoOnAt(char* at);                                /* 7F3C6640 */

/* What a value is: a byte in front of it. From 0x10 on the low half of that byte belongs to the value. */
enum {
    kScriptEnd = 0,
    kScriptShort = 1,
    kScriptByte = 2,                /* 3 and 4 are read the same way */
    kScriptString = 7,              /* length, characters */
    kScriptCode = 8,                /* 6 and 8: 24 bits, the hash of a name */
    kScriptNumber = 9,              /* 32 bits; 10 and 13 are read the same way */
    kScriptText = 14,               /* number of a string in the file's table; comes out as kScriptString */
    kScriptVar = 0x10,
    kScriptArray = 0x20,            /* a variable, how many there are, an index */
    kScriptExpression = 0x30,
    kScriptArg = 0x40,              /* 0: the last result, else the function's argument */
    kScriptOption = 0x50,           /* | letter << 16 */
    kScriptCommand = 0x60,
    kScriptCall = 0x70,
    kScriptBlock = 0x80,
    kScriptLocal = 0x90,
    kScriptOperator = 0xA0,         /* to 0xBF, only in expressions */
    kScriptSmall = 0xC0             /* to 0xFF: -1 to 62 */
};

/* What a script function is called with. */
typedef struct ScriptArgs {
    s16 mCount;                                             /* 0x0 */
    s32* mValues;                                           /* 0x4 */
} ScriptArgs;

/* The interpreter's state. The same stack holds the arguments and the locals of the functions that run. */
typedef struct ScriptWork {
    char* mAt;                                              /* 0x00  the option's next value */
    s32 mResult;                                            /* 0x04  of the last function, expression or "return" */
    s32 mLanguage;                                          /* 0x08  GameLanguage << 24: goes before a function's name */
    char** mOptionsTop;                                     /* 0x0C */
    char* mOptions[24];                                     /* 0x10  the options of the commands that run */
    s32* mTop;                                              /* 0x70 */
    s32 mStack[32];                                         /* 0x74  locals, then the ScriptArgs* */
} ScriptWork;
CHECK_SIZEOF(ScriptWork, 0xF4);
extern ScriptWork gScript;                                  /* 805A1600 */

s32 ScriptRunBlock(char* code, ScriptArgs* args, s32 locals);   /* 7F3C7A38  1: "return" was met */
s32 ScriptRun(char* code, ScriptArgs* args);                    /* 7F3C7B70  what the block returned, or 0 */
s32 ScriptRunLocals(char* code, ScriptArgs* args, s32 locals);  /* 7F3C7BC0 */
s32 ScriptCall(s32 name, ScriptArgs* args);                     /* 7F3C7728  a function of the stage's script */
s32 ScriptRunMain(void);                                        /* 7F3C7C0C */

/* A variable as the script's code names it. */
typedef struct ScriptRef {
    u8 mCode[4];                                            /* 0x0  highest byte first, see Engine/ScriptVariables.c */
    u16 mCount;                                             /* 0x4  of an array */
    u16 mIndex;                                             /* 0x6 */
} ScriptRef;

void ScriptNextRef(ScriptRef* ref);                         /* 7F3C69DC */
char* ScriptReadRef(char* at, ScriptRef* ref);              /* 7F3C7174  returns what follows */
void ScriptRefSet(ScriptRef* ref, s32 index, s32 value);    /* 7F3C7204 */
s32 ScriptRefGet(ScriptRef* ref, s32 index);                /* 7F3C72AC */
char* ScriptSaveVar(char* at);                              /* 7F3C7364  copies one variable to the saved state */
s32 ScriptSavedVar(char* at);                               /* 7F3C7410  its value there */
void ScriptClearTemps(void);                                /* 7F3C6DB0 */

/* A script file, found in memory. */
typedef struct ScriptFunction {
    s32 mName;                                              /* 0x0 */
    u32 mCode;                                              /* 0x4  number of locals << 24 | offset */
} ScriptFunction;
ScriptFunction* ScriptFindFunction(ScriptFunction* functions, u32 name, s32 count);     /* 7F3C77F8  also for other lists of pairs that
    begin with a name and are sorted by it */

typedef struct ScriptTexts {
    char* mStart;                                           /* 0x0 */
    char* mOffsets;                                         /* 0x4 */
    char* mStrings;                                         /* 0x8 */
    char* mFont;                                            /* 0xC  its size, the font */
} ScriptTexts;

typedef struct ScriptCode {
    ScriptFunction* mFunctions;                             /* 0x0  sorted by name */
    s32 mCount;                                             /* 0x4 */
    char* mCode;                                            /* 0x8 */
    char* mMain;                                            /* 0xC */
} ScriptCode;

typedef struct ScriptFile {
    ScriptCode mCode;                                       /* 0x00 */
    ScriptTexts mTexts;                                     /* 0x10 */
} ScriptFile;

s32 ScriptLoad(void* data);                                 /* 7F3C7898 */
void* ScriptFont(void);                                     /* 7F3C797C */
void ScriptGetFile(ScriptFile* file);                       /* 7F3C7990 */
void ScriptSetFile(ScriptFile* file);                       /* 7F3C79E4 */
void ScriptSetLanguage(s32 language);                       /* 7F3C7614 */
void ScriptSetName(s32 name);                               /* 7F3C60F4  hash of the script that a stage's file is taken for */
void ScriptInit(void);                                      /* 7F3C6100 */
void ScriptReset(void);                                     /* 7F3C6148 */
/* An option's numbers, up to the last one; returns how many there are. The first parameter isn't used. */
INLINE s32 ScriptReadBytes(char* at, s8* to) {
    s32 count = 0;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        *to = ScriptValue(at);
        to++;
        count++;
    }
    return count;
}

INLINE s32 ScriptReadShortList(char* at, s16* to) {
    s32 count = 0;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        *to = ScriptValue(at);
        to++;
        count++;
    }
    return count;
}

INLINE s32 ScriptReadInts(char* at, s32* to) {
    s32 count = 0;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        *to = ScriptValue(at);
        to++;
        count++;
    }
    return count;
}

/* Calls all functions that an option names; returns how many there are. */
INLINE s32 ScriptCallAll(char* at) {
    s32 count = 0;

    while (at != NULL) {
        s32 name = ScriptValue(at);

        at = ScriptMore();
        ScriptCall(name, NULL);
        count++;
    }
    return count;
}

/* All the values that are left, the first may be "at" (it isn't looked at); returns how many. */
s32 fn_7F174A8C(char* at, s32* out);
s32 ScriptFirstAndRest(s32* first, s32* out);               /* 7F174ADC */
void ScriptCallWith(s32 name, s32 value);                   /* 7F174B54  one argument */

#endif
