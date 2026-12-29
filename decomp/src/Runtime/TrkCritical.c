#include "Runtime/Trk.h"
#include "Sdk/OS.h"

void TrkInitCritical(TrkCritical* critical) {}

void TrkEnter(TrkCritical* critical) { critical->mEnabled = OSDisableInterrupts(); }

void TrkLeave(TrkCritical* critical) { OSRestoreInterrupts(critical->mEnabled); }
