#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Game/Effects.h"

/* The dog tags that Snake has collected: a bit for each. */

#define TAG_BITS(state) ((s32*)(void*)(state)->mDogTags)

enum { kItemDogTags = 33 };         /* a guess: the item that shows them */

/* Part of the game's start (its table of commands or tasks says when). */
void fn_7F37CD7C(void) {
    s32 i;

    for (i = 0; i < 32; i++) {
        TAG_BITS(gState)[i] = 0;
    }
}

/* He gets one, and keeps it even if he dies now. */
void fn_7F37CDAC(s32 number) {
    TAG_BITS(gState)[number / 32] |= 1 << number % 32;
    GameStateSaveField(&TAG_BITS(gState)[number / 32], sizeof(s32));
    GameStateSaveField(&gState->mOwn.mItems[kItemDogTags], sizeof(s16));
    GameStateSaveField(&gState->mUsual.mItems[kItemDogTags], sizeof(s16));
}

s32 fn_7F37CE50(s32 number) {
    return (TAG_BITS(gState)[number / 32] & 1 << number % 32) != 0;
}

s32 fn_7F37CE98(s32 number) {
    u8* saved = (u8*)GameStateSaved();
    s32* bits = (s32*)(saved + ((u8*)gState->mDogTags - (u8*)gState));

    return (bits[number / 32] & 1 << number % 32) != 0;
}

/* A command of the scripts. */
void fn_7F37CF10(char* at) {
    fn_7F37CDAC(ScriptNextNumber());
}
