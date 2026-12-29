#include "Sdk/AXArt.h"
#include "Sdk/OS.h"

void ArtSoundInit(ArtSound* sound, AXVoice* voice, u32 rate) {
    sound->mParts = NULL;
    sound->mVoice = voice;
    sound->mRate = rate;
}

/* Sets the voice up by the parts there are, and has it updated from now on. */
void ArtSoundAdd(ArtSound* sound) {
    ArtPart* part;
    s32 pitch, volume, volumeA, volumeB;
    u8 pan, span, source;
    u16 left, right;
    f32 ratio;
    AXVoice* voice;
    s32 enabled;

    AXSetVoiceDelayOn(sound->mVoice);
    part = sound->mParts;
    ratio = sound->mRate / 32000.0f;
    volumeB = 0;
    volumeA = 0;
    volume = 0;
    pitch = 0;
    pan = 0x40;
    span = 0x7F;
    source = 1;
    left = right = 0;
    while (part != NULL) {
        switch (part->mType) {
        case 0:
            break;
        case kArt3D:
            Art3DUpdate((Art3D*)part);
            ratio += ((Art3D*)part)->mPitch;
            pan = ((Art3D*)part)->mPan;
            span = ((Art3D*)part)->mSpan;
            volume += ((Art3D*)part)->mVolume;
            left = ((Art3D*)part)->mDelayLeft;
            right = ((Art3D*)part)->mDelayRight;
            source = ((Art3D*)part)->mSource;
            break;
        case kArtPanning:
            pan = ((ArtPanning*)part)->mPan;
            span = ((ArtPanning*)part)->mSpan;
            break;
        case kArtTime:
            left = ((ArtTime*)part)->mLeft;
            right = ((ArtTime*)part)->mRight;
            break;
        case kArtSource:
            source = ((ArtSource*)part)->mSource;
            break;
        case kArtPitch:
            pitch += ((ArtValue*)part)->mValue;
            break;
        case kArtPitchRamp:
            pitch += ((ArtRamp*)part)->mValue;
            break;
        case kArtPitchWave:
            pitch += (s32)(((ArtWave*)part)->mDepth * ((ArtWave*)part)->mWave.mValue);
            break;
        case kArtVolume:
            volume += ((ArtValue*)part)->mValue;
            break;
        case kArtVolumeA:
            volumeA += ((ArtValue*)part)->mValue;
            break;
        case kArtVolumeB:
            volumeB += ((ArtValue*)part)->mValue;
            break;
        case kArtVolumeRamp:
            volume += ((ArtRamp*)part)->mValue;
            break;
        case kArtVolumeARamp:
            volumeA += ((ArtRamp*)part)->mValue;
            break;
        case kArtVolumeBRamp:
            volumeB += ((ArtRamp*)part)->mValue;
            break;
        case kArtVolumeWave:
            volume += (s32)(((ArtWave*)part)->mDepth * ((ArtWave*)part)->mWave.mValue);
            break;
        case kArtVolumeAWave:
            volumeA += (s32)(((ArtWave*)part)->mDepth * ((ArtWave*)part)->mWave.mValue);
            break;
        case kArtVolumeBWave:
            volumeB += (s32)(((ArtWave*)part)->mDepth * ((ArtWave*)part)->mWave.mValue);
            break;
        case kArtLowPass:
            ArtLowPassUpdate((ArtLowPass*)part, sound->mVoice);
            break;
        }
        part = part->mNext;
    }
    ratio *= ArtPitchFactor(pitch >> 16);
    voice = sound->mVoice;
    AXSetVoiceSrcType(voice, source);
    AXSetVoiceSrcRatio(voice, ratio);
    AXSetVoiceDelayGoal(voice, left, right);
    MIXInitChannel(sound->mVoice, 0, volume >> 16, volumeA >> 16, volumeB >> 16, pan, span, 0);

    enabled = OSDisableInterrupts();
    if (gArtSounds != NULL) {
        gArtSounds->mBefore = sound;
        sound->mNext = gArtSounds;
    } else {
        sound->mNext = NULL;
    }
    sound->mBefore = NULL;
    gArtSounds = sound;
    OSRestoreInterrupts(enabled);
}

void ArtSoundRemove(ArtSound* sound) {
    s32 enabled = OSDisableInterrupts();

    if (sound == gArtSounds) {
        gArtSounds = sound->mNext;
        if (gArtSounds != NULL) gArtSounds->mBefore = NULL;
    } else {
        ArtSound* before = sound->mBefore;
        ArtSound* next = sound->mNext;

        before->mNext = next;
        if (next != NULL) next->mBefore = before;
    }
    OSRestoreInterrupts(enabled);
    MIXReleaseChannel(sound->mVoice);
}

void Art3DInit(Art3D* part) {
    part->mPart.mType = kArt3D;
    part->mAngleX = part->mAngleY = part->mDistance = part->mSpeed = part->mChanged = 0;
    part->mPan = 0x40;
    part->mSpan = 0x7F;
    part->mSource = 1;
    part->mDelayLeft = part->mDelayRight = 0;
    part->mPitch = 1.0f;
    part->mVolume = -960 << 16;
}

void ArtPanningInit(ArtPanning* part) {
    part->mPart.mType = kArtPanning;
    part->mPan = 0x40;
    part->mSpan = 0x7F;
}

void ArtPitchInit(ArtValue* part) {
    part->mPart.mType = kArtPitch;
    part->mValue = 0;
}

void ArtVolumeAInit(ArtValue* part) {
    part->mPart.mType = kArtVolumeA;
    part->mValue = 0;
}

void ArtVolumeRampInit(ArtRamp* part) {
    part->mPart.mType = kArtVolumeRamp;
    part->mStep = part->mGoal = part->mValue = 0;
}
