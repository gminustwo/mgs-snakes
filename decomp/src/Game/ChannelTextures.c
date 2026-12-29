#include "Game/ChannelTextures.h"

/* Which maps a channel shows (and draws with the textures of), and five words that nothing else in the game touches. (That the two functions are from one file
 * is a guess: they are neighbors.) */


static s32 sUnused0, sUnused1, sUnused2, sUnused3, sUnused4;

void ChannelSetMaps(s32 channel, s32 maps) {
    gChannelMaps[channel] = maps;
}

void UnusedClear(void) {
    sUnused4 = 0;
    sUnused3 = 0;
    sUnused2 = 0;
    sUnused1 = 0;
    sUnused0 = 0;
}
