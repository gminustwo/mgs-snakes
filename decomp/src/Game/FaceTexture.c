#include "Game/Picture.h"

/* The last function of the codec's faces (Game/CodecFace.c), which alone calls it: one of their textures is another one here. */
void fn_7F1A03F4(Picture* picture, u32 texture, s32 set) {
    if (texture == 0xEE2901) {
        texture = 0xB3E4FB;
    }
    fn_7F2E3F94(picture, texture, set);
}
