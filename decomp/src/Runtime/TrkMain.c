#include "Runtime/Trk.h"

static s32 sError;

s32 TrkMain(void) {
    TrkLog(1, "TRK_Main \n");
    sError = TrkInit();
    if (sError == 0) {
        TrkGreet();
        TrkMainLoop();
    }
    return sError = TrkTerminate();
}
