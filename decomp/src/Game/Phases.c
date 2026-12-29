#include "Game/Particles.h"
#include "Game/RayGlow.h"

/* What an effect does now: see Game/Particles.h. */

void PhasesInit(Phases* phases, void* owner, PhaseFuncs* funcs, s32 count) {
    phases->mOwner = owner;
    phases->mFuncs = funcs;
    phases->mPhase = 0;
    phases->mCount = count;
    phases->mFrames = 0;
    phases->mTime = 0.0f;
}

void PhasesBegin(Phases* phases, s32 phase) {
    phases->mPhase = phase;
    phases->mFrames = 0;
    phases->mTime = 0.0f;
    if (phases->mFuncs[phases->mPhase].mBegin != NULL) {
        phases->mFuncs[phases->mPhase].mBegin(phases->mOwner);
    }
}

u8 PhasesRun(Phases* phases) {
    u8 goesOn;

    if (phases->mFuncs[phases->mPhase].mUpdate != NULL) {
        goesOn = phases->mFuncs[phases->mPhase].mUpdate(phases->mOwner);
        if (goesOn) {
            phases->mFrames++;
            phases->mTime += FrameTime();
        }
        return goesOn;
    }
    return 0;
}
