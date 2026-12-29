#include "Sdk/OS.h"
#include "Sdk/PPCArch.h"

/* The start-up code's last step before main, and the end behind it. What comes before it in the file (the caches, the hardware) lies with
   the start-up code. */

typedef void (*Constructor)(void);
extern const Constructor lbl_80062240[];    /* what to call first, up to a NULL: this program has none */

static void RunConstructors(void);

#ifdef __MWERKS__
#pragma peephole off                        /* as it is behind an asm function */
#endif

void InitUser(void) {
    RunConstructors();
}

static void RunConstructors(void) {
    const Constructor* constructor;

    for (constructor = lbl_80062240; *constructor != NULL; constructor++) (*constructor)();
}

void ExitProcess(void) {
    PPCHalt();
}
