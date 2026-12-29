#ifndef GAME_FADEPICTURE_H
#define GAME_FADEPICTURE_H

#include "types.h"

/* The messages of the actor that NewFadePicture makes. Both have s32[2]: ?, how long it takes (300 a second). */
enum {
    kPictureComes = 0,
    kPictureGoes = 1
};

void* NewFadePicture(s32 x, s32 y, f32 scaleX, f32 scaleY, s32 texture);        /* 7F3F1C98  not seen until it is told to come */

#endif
