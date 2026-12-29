#include "Game/Target.h"

/* For a target that was hit: tells the attack. */

void fn_7F33B7CC(Target* attack, Target* target) {
    attack->x80_ = target->x80_;
    attack->mHit |= attack->mFlags & 0x9F;
    if (attack->mFunc != NULL) {
        attack->mFunc(attack, target, attack->mData);
    }
}
