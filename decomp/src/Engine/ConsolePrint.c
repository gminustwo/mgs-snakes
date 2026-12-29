#include "Engine/ConsolePrint.h"

#include "Game/Boot.h"
#include "Runtime/Stdio.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"

enum { kLineSize = 128 };

static s32 sQuiet;                  /* nobody sets it */
static s32 sLineCount;
static void (*sCall)(void);
static char sRemembered[0x200];     /* the lines one after the other, from the start again when it is full */

static void PrintText(const char* text);

static char* sLines[16];            /* where the last ones began */
static char* sNext = sRemembered;
static void (*sPrint)(const char* text) = PrintText;

static void Remember(const char* text) {
    char* to = sNext;
    sLines[sLineCount] = to;
    sLineCount = (sLineCount + 1) % 16;
    for (;;) {
        *to = *text;
        to++;
        if (to == sRemembered + sizeof(sRemembered)) to = sRemembered;
        if (*text == '\0') break;
        text++;
    }
    sNext = to;
}

void fn_8000D0C8(void (*call)(void)) {
    sCall = call;
}

void fn_8000D0D4(s32 unused) {}

static void PrintPlain(const char* text) {
    fn_800065BC("%s", text);
}

static void PrintText(const char* text) {
    PrintPlain(text);
}

/* Too long a line has already overwritten what lies behind it: stop here. */
#define CRASH() (*(volatile s32*)1 = 0)

s32 fn_8000D128(const char* format, ...) {
    char line[kLineSize];
    va_list list;
    va_start(list, format);
    vsprintf(line, format, list);
    va_end(list);
    if (strlen(line) >= kLineSize) {
        fn_8000D128("PRINTF OVER FLOW !! : %s\n", line);
        CRASH();
    }
    if (!sQuiet) sPrint(line);
    return 0;
}

s32 fn_8000D214(const char* format, ...) {
    char line[kLineSize];
    va_list list;
    va_start(list, format);
    vsprintf(line, format, list);
    va_end(list);
    if (strlen(line) >= kLineSize) {
        OSReport("PRINTF OVER FLOW !! : %s\n", line);
        fn_8000D128("PRINTF OVER FLOW !! : %s\n", line);
        CRASH();
    }
    Remember(line);
    if (!sQuiet) sPrint(line);
    return 0;
}

void fn_8000D31C(const char* format, ...) {
    va_list list;
    va_start(list, format);
    va_end(list);
}
