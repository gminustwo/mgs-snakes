#include "Sdk/AXArt.h"

void ArtSoundUpdate(ArtSound* sound) {
    ArtPart* part;
    s32 pitch, volume, volumeA, volumeB;
    u8 pan, span, source;
    u16 left, right;
    f32 ratio;
    AXVoice* voice;

    part = sound->mParts;
    ratio = sound->mRate / 32028.0f;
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
            ArtRampStep((ArtRamp*)part);
            pitch += ((ArtRamp*)part)->mValue;
            break;
        case kArtPitchWave:
            WaveStep(&((ArtWave*)part)->mWave);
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
            ArtVolumeRampStep((ArtRamp*)part);
            volume += ((ArtRamp*)part)->mValue;
            break;
        case kArtVolumeARamp:
            ArtVolumeRampStep((ArtRamp*)part);
            volumeA += ((ArtRamp*)part)->mValue;
            break;
        case kArtVolumeBRamp:
            ArtVolumeRampStep((ArtRamp*)part);
            volumeB += ((ArtRamp*)part)->mValue;
            break;
        case kArtVolumeWave:
            WaveStep(&((ArtWave*)part)->mWave);
            volume += (s32)(((ArtWave*)part)->mDepth * ((ArtWave*)part)->mWave.mValue);
            break;
        case kArtVolumeAWave:
            WaveStep(&((ArtWave*)part)->mWave);
            volumeA += (s32)(((ArtWave*)part)->mDepth * ((ArtWave*)part)->mWave.mValue);
            break;
        case kArtVolumeBWave:
            WaveStep(&((ArtWave*)part)->mWave);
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
    MIXSetInput(voice, volume >> 16);
    MIXSetAuxA(voice, volumeA >> 16);
    MIXSetAuxB(voice, volumeB >> 16);
    MIXSetPan(voice, pan);
    MIXSetSPan(voice, span);
}
