#ifndef ENGINE_CONSOLEPRINT_H
#define ENGINE_CONSOLEPRINT_H

#include "types.h"

/* The makers' printing (fn_8000D214 is in Runtime/Stdio.h). */

s32 fn_8000D128(const char* format, ...);               /* prints a line, but doesn't remember it */
void fn_8000D31C(const char* format, ...);              /* does nothing */
void fn_8000D0C8(void (*call)(void));                   /* sets a call that nobody makes */
void fn_8000D0D4(s32 unused);                           /* does nothing */

#endif
