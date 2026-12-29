#include "Engine/System.h"
#include "Game/MantisThing.h"
#include "Game/SoundPlace.h"
#include "Sound/Playing.h"

/* The sounds of things that fly about. Many things ask for the same one at once: it starts once, and again only after a while. */

typedef struct SpacedSound {
    u16 mSound;                     /* 0x0 */
    u16 mAllowed;                   /* 0x2  how often it may start in between */
    u16 mStarted;                   /* 0x4 */
    s32 mFrame;                     /* 0x8  when it began */
} SpacedSound;
CHECK_SIZEOF(SpacedSound, 0xC);

enum { kSpacedSounds = 25 };

static SpacedSound sSounds[kSpacedSounds] = {
    {0x6C3, 1}, {0x6C4, 1}, {0x6C5, 1}, {0x6C6, 1}, {0x6C7, 1}, {0x6C8, 1}, {0x6C9, 1}, {0x6CA, 1}, {0x6CB, 1}, {0x6D2, 1},
    {0x840, 1}, {0x6D9, 1}, {0x6DA, 1}, {0x848, 1}, {0x7C6, 1}, {0x6DB, 1}, {0x21F, 1}, {0x206, 2}, {0x8A2, 1}, {0x0E0, 2},
    {0x0DF, 1}, {0x04E, 1}, {0x56A, 1}, {0x2BA, 2}, {0x87A, 2}
};


void SoundPlaySpaced(s32 sound, const Vec4* at, s32 kind, s32 frames) {
    s32 now = gFrames;
    s32 i;

    for (i = 0; i < kSpacedSounds; i++) {
        if ((u16)sound == sSounds[i].mSound) {
            if (sSounds[i].mFrame + frames < now || sSounds[i].mStarted < sSounds[i].mAllowed) {
                if (sSounds[i].mFrame + frames < now) {
                    sSounds[i].mStarted = 1;
                } else {
                    sSounds[i].mStarted++;
                }
                sSounds[i].mFrame = now;
                fn_800511A4(SoundStartAt((u16)sound, at, kind, 0, 0x800), 5);
            }
            return;
        }
    }
}
