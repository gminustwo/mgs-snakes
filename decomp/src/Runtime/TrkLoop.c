#include "Runtime/Trk.h"

void TrkMainLoop(void) {
    TrkEvent event;
    s32 done = 0;
    s32 polled = 0;
    while (!done) {
        if (TrkGetEvent(&event)) {
            polled = 0;
            switch (event.mKind) {
            case kTrkNothing:
                break;
            case kTrkRequest:
                TrkDispatch(TrkGetBuffer(event.mBuffer));
                break;
            case kTrkQuit:
                done = 1;
                break;
            case kTrkBreakpoint:
            case kTrkExceptionStop:
                TrkOnStopped(&event);
                break;
            case kTrkSupport:
                TrkHandleSupport();
                break;
            }
            TrkFreeEvent(&event);
        } else if (!polled || *gTrkInputPending) {
            polled = 1;
            TrkPollInput();
        } else {
            if (!TrkIsStopped()) TrkContinueProgram();
            polled = 0;
        }
    }
}
