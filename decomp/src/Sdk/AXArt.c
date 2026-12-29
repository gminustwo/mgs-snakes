#include "Sdk/AXArt.h"

ArtSound* gArtSounds;

void ArtInit(void) {
    gArtSounds = NULL;
    Art3DSetDistanceScale(40.0f);
    Art3DSetSpeedScale(20.0f);
}

void ArtUpdate(void) {
    ArtSound* sound;

    for (sound = gArtSounds; sound != NULL; sound = sound->mNext) ArtSoundUpdate(sound);
}
