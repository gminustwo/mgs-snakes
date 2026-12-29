#include "Runtime/Trk.h"

s32 TrkContinueProgram(void) {
    TrkSetStopped(0);
    TrkBeforeRun();
    TrkRunProgram();
    TrkAfterRun();
    return 0;
}
