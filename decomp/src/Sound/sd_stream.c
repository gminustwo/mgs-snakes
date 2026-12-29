#include "Runtime/String.h"
#include "Sdk/OS.h"
#include "Sound/Sounds.h"
#include "Sound/StreamParts.h"

/* What lies between the sounds and sd_stream2.c, and has its data apart from both: a file of its own (its name is a guess). */

static u32 sNextId;

void StreamIdsInit(void) {
    sNextId = 1000001;
}

u32 StreamNextId(void) {
    u32 id = sNextId++;
    if (sNextId == 0) sNextId++;
    return id;
}

s32 StreamLevel(u8 percent) {
    s32 level;
    if (percent > 100) percent = 100;
    if (percent > 25) {
        level = (percent / 4 - 25) * 10;
    } else {
        level = (percent - 100) * 10;
        level = level < -960 ? -960 : level;
    }
    return level;
}

void StreamGetVoices(u32 id, SoundVoice** first, SoundVoice** second) {
    SoundStream* stream = SoundStreamFind(id);
    if (stream != NULL) {
        if (first != NULL) *first = &stream->mVoice;
        if (stream->mPair != NULL) {
            if (second != NULL) *second = &stream->mPair->mVoice;
        } else {
            if (second != NULL) *second = NULL;
        }
    } else {
        if (first != NULL) *first = NULL;
        if (second != NULL) *second = NULL;
    }
}

#define kMayPlay 2

/* Of all the shared sounds the two with the highest levels keep their streams or get one; the others are faded and give theirs back. */
void StreamsChoose(void) {
    Sound* best[kMayPlay];
    Sound** worst;
    Sound** at;
    Sound* sound;
    SoundStream* stream;
    s32 count;
    s32 i;
    s32 k;

    if (gSoundsAllowed != NULL && !gSoundsAllowed()) return;
    worst = NULL;
    sound = gSounds;
    count = 0;
    memset(best, 0, sizeof(best));
    for (i = 0; i < kSounds; i++, sound++) {
        if (sound->mUsed && (sound->mFlags & kSoundStream) && (sound->mFlags & kSoundShared)) {
            sound->mFlags &= ~kSoundChosen;
            stream = SoundStreamFind(sound->mStream);
            if (stream != NULL) {
                stream->mFlags |= kStreamPassedOver;
                count++;
            }
            if (!(sound->mFlags & kSoundEnds)) {
                for (k = 0, at = best; k < kMayPlay; k++, at++) {
                    if (*at != NULL && worst != NULL) {
                        if ((*worst)->mLevel > (*at)->mLevel) worst = at;
                    } else {
                        worst = at;
                        break;
                    }
                    if (*at != NULL && (*at)->mNumber == sound->mNumber) {
                        worst = at;
                        break;
                    }
                }
                if (*worst == NULL || sound->mLevel > (*worst)->mLevel) *worst = sound;
            }
        }
    }
    {
        Sound** kept;
        s32 k;
        for (kept = best, k = 0; k < kMayPlay; k++, kept++) {
            if (*kept != NULL) {
                stream = SoundStreamFind((*kept)->mStream);
                (*kept)->mFlags |= kSoundChosen;
                if (stream != NULL) {
                    stream->mFlags &= ~kStreamPassedOver;
                    stream->mFlags |= kStreamChosen;
                }
            }
        }
    }
    for (i = 0, sound = gSounds; i < kSounds; i++, sound++) {
        if (sound->mUsed && (sound->mFlags & kSoundStream) && (sound->mFlags & kSoundShared) && !(sound->mFlags & kSoundEnds)) {
            stream = SoundStreamFind(sound->mStream);
            if (sound->mFlags & kSoundChosen) {
                if (stream != NULL) {
                    if (sound->mFlags & kSoundRests) fn_80050A88(sound, 0, 3, 0);
                } else {
                    OSRestoreInterrupts(OSDisableInterrupts());
                    if (count < kMayPlay && fn_80051974(sound)) count++;
                }
            } else if (stream != NULL) {
                fn_80050A88(sound, -904, 3, kSoundRests);
            }
        }
    }
    OSRestoreInterrupts(OSDisableInterrupts());
}
