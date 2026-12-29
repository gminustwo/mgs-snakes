#include "Game/MantisBoss.h"

/* What the stage's script asks about the fight with Psycho Mantis. */

static s32 sAsked = 6;

static s32 MantisIsFree(Mantis* mantis) {
    return mantis->mPhase != 4 && mantis->mPhase != 5;
}

/* A script command without arguments. -1 once when he is in the phase sAsked, 0 when he is free or not there. */
s32 MantisQuery(void) {
    if (lbl_805577F0 != NULL) {
        if (MantisIsFree(lbl_805577F0)) {
            Mantis* mantis = lbl_805577F0;

            if (mantis->mPhase == sAsked && mantis->x1144_ == 0) {
                mantis->x1144_ = 1;
                return -1;
            }
            mantis->mSway = 0;
        }
        return lbl_805577F0->mSway;
    }
    return 0;
}
