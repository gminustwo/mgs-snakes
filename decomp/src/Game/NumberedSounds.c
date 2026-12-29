#include "Engine/Script.h"
#include "Game/MaterialSounds.h"
#include "Runtime/String.h"

enum { kNumbers = 8, kFirstNumber = 0x1000001 };

static MaterialSound sSounds[kNumbers];

static void NumberedSoundsClear(void) {
    memset(sSounds, 0, sizeof(sSounds));
}

s32 NumberedSoundsCommand(char* at) {
    s32 i;

    NumberedSoundsClear();
    if (ScriptFind('d') != NULL) {
        for (i = 0; i < kNumbers; i++) {
            sSounds[i].mSound = ScriptNextNumber();
            sSounds[i].mResult = ScriptNextNumber();
        }
    }
    return 0;
}

/* Any other number gets the first one's. */
u16 NumberedSoundGet(s32 number, u8* result) {
    s32 i = number - kFirstNumber;
    u16 sound;

    if (i < 0 || i > kNumbers - 1) {
        i = 0;
    }
    sound = sSounds[i].mSound;
    if (result != NULL) {
        *result = sSounds[i].mResult;
    }
    return sound;
}
