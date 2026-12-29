#include "Runtime/Files.h"
#include "Runtime/Stdio.h"
#include "Sdk/OS.h"

typedef void (*ExitCall)(void);

enum { kLockExit = 0 };

void RunGlobalDestructors(void);            /* GlobalDestructors.c */
extern ExitCall gExitCalls[];               /* the ones the linker collected, up to a null */

s32 gAborting;
static s32 sAtExitCount;
void (*lbl_8027DFA8)(void);
static ExitCall sCloseConsole;              /* nobody sets it */
static ExitCall sAtExit[64];                /* nobody adds any */

static inline void Leave(void) {
    LibraryLock(kLockExit);
    while (sAtExitCount > 0) sAtExit[--sAtExitCount]();
    LibraryUnlock(kLockExit);
    LibraryFreeLocks();
    if (sCloseConsole != NULL) {
        sCloseConsole();
        sCloseConsole = NULL;
    }
    ExitProcess();
}

void exit(s32 status) {
    ExitCall* call;
    if (!gAborting) {
        LibraryLock(kLockExit);             /* the calls registered with atexit ran here (a guess) */
        LibraryUnlock(kLockExit);
        RunGlobalDestructors();
        for (call = gExitCalls; *call != NULL; call++) (*call)();
        if (lbl_8027DFA8 != NULL) {
            lbl_8027DFA8();
            lbl_8027DFA8 = NULL;
        }
    }
    Leave();
}
