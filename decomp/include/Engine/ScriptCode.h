#ifndef ENGINE_SCRIPTCODE_H
#define ENGINE_SCRIPTCODE_H

#include "Game/Texts.h"

/* What the files of the interpreter share with each other: see Engine/Script.h for the rest. */

/* Engine/ScriptExpression.c */
s32 ScriptEvaluate(char* at, s32* out);                     /* 7F3C5F88 */
u8 ScriptReadByte(char* at);                                /* 7F3C60B4 */

/* Engine/ScriptRead.c */
char* ScriptReadLength(char* at, s32* length);              /* 7F3C6168  returns what follows; as long as the value says */
char* ScriptReadCount(char* at, s32* count);                /* 7F3C6230  7 or 15 bits */
s32 ScriptRead24(char* at);                                 /* 7F3C64E0 */
s32 ScriptRead16(char* at);                                 /* 7F3C64FC */

/* Engine/ScriptOptions.c */
s32* ScriptPushArgs(ScriptArgs* args, s32 locals);          /* 7F3C6524  returns the stack before */
void ScriptPopArgs(s32* top);                               /* 7F3C6564 */
s32 ScriptGetArg(s32 number);                               /* 7F3C657C  from 1; 0: the last result */
s32 ScriptGetLocal(s32 number);                             /* 7F3C65B8 */
void ScriptSetLocal(s32 number, s32 value);                 /* 7F3C65D8 */
void ScriptPushOptions(char* at);                           /* 7F3C660C */
void ScriptPopOptions(void);                                /* 7F3C6628 */
void ScriptClearStacks(void);                               /* 7F3C6B90 */

/* Engine/ScriptVariables.c */
char* ScriptReadVar(char* at, s32* kind, s32* value);       /* 7F3C6EC8 */
char* ScriptWriteVar(char* at, s32 value);                  /* 7F3C70A4 */

/* Engine/ScriptCommands.c, Engine/ScriptRun.c */
void ScriptAddOwnCommands(void);                            /* 7F3C5E0C */
void ScriptClearCommands(void);                             /* 7F3C74C8 */
char* ScriptGetText(s32 number);                            /* 7F3C7850 */

extern s32 gScriptVersion;          /* the file's first word: a save is only read with the scripts it was made with */

#endif
