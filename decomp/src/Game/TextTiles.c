#include "Engine/Memory.h"
#include "Game/Font.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"

/* A picture with two pixels a byte, drawn line by line, is put in the order the graphics chip wants: tiles of 8 x 8, the left one of two
   pixels in the high half. */

enum { kTile = 8 };

void TextPictureTile(TextPicture* picture) {
    u8* lines[kTile];
    u32* at[kTile];
    u32* to;
    s32 k, y;
    s32 size;
    u32 words;
    s32 i;
    u32 x;

    if (picture != NULL && picture->mIsNew) {
        words = (u32)picture->mPitch >> 2;
        size = picture->mPitch * picture->mHeight;
        for (k = 0; k < kTile; k++) {
            lines[k] = GV_AllocMemory(picture->mPitch);
        }
        to = (u32*)picture->mPixels;
        for (y = 0; y < picture->mHeight; y += kTile) {
            u8* from = (u8*)to;

            for (i = 0; i < kTile; i++) {
                at[i] = (u32*)lines[i];
                memcpy(at[i], from, picture->mPitch);
                from += picture->mPitch;
            }
            for (x = 0; x < words; x++) {
                for (i = 0; i < kTile; i++) {
                    u32 pixels = *at[i]++;

                    *to++ = ((pixels << 4) & 0xF0F0F0F0) | ((pixels >> 4) & 0x0F0F0F0F);
                }
            }
        }
        DCFlushRange(picture->mPixels, size);
        for (i = 0; i < kTile; i++) {
            GV_FreeMemory(lines[i]);
        }
    }
}
