#include "Sdk/AXArt.h"

void ArtRampStep(ArtRamp* ramp) {
    if (ramp->mValue != ramp->mGoal) {
        ramp->mValue += ramp->mStep;
        if (ramp->mStep > 0) {
            if (ramp->mValue > ramp->mGoal) ramp->mValue = ramp->mGoal;
        } else if (ramp->mStep < 0) {
            if (ramp->mValue < ramp->mGoal) ramp->mValue = ramp->mGoal;
        }
    }
}

void ArtVolumeRampStep(ArtRamp* ramp) {
    if (ramp->mValue != ramp->mGoal) {
        ramp->mValue += ramp->mStep;
        if (ramp->mStep > 0) {
            if (ramp->mValue > ramp->mGoal) ramp->mValue = ramp->mGoal;
        } else if (ramp->mStep < 0) {
            if (ramp->mValue < ramp->mGoal) ramp->mValue = ramp->mGoal;
        }
    }
}
