#include "Sdk/AX.h"
#include "Sdk/OS.h"

static const char* sVersion = "<< Dolphin SDK - AX\trelease build: Jul 29 2003 16:15:36 (0x2301) >>";

void AXInit(void) { AXInitEx(0); }

void AXInitEx(u32 mode) {
    OSRegisterVersion(sVersion);
    AXInitStacks();
    AXInitVoices();
    AXInitDepop();
    AXInitAux();
    AXInitCommands();
    AXOutInit(mode);
}
