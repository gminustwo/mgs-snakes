#include "Game/PadRepeat.h"

void fn_7F306FA4(PadRepeat* repeat, s32 first, s32 every, s32 isOff) {
    u32 buttons = GvPads[0].mButtons;
    u32 pressed = GvPads[0].mPressed;
    u32 bit = 1;
    s32* frames;

    repeat->mButtons = buttons;
    repeat->mPressed = pressed;
    repeat->mRepeated = pressed;
    for (frames = repeat->mFrames; frames < &repeat->mFrames[32]; frames++, bit <<= 1) {
        if (buttons & bit) {
            (*frames)++;
            if (*frames > first) {
                if (!isOff) {
                    *frames -= every;
                    repeat->mRepeated |= bit;
                } else {
                    *frames -= 1;
                }
            }
        } else {
            *frames = 0;
        }
    }
}
