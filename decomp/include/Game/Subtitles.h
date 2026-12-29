#ifndef GAME_SUBTITLES_H
#define GAME_SUBTITLES_H

#include "Game/Stream.h"

extern s32 lbl_80557604;            /* the name of the stream whose text is shown */
extern s32 lbl_80557608;            /* a number of the text */

void* NewSubtitles(Stream* stream, s32 kind);       /* 7F0248F0  NULL: a more important one's are on */
s32 SubtitlesInit(void);                            /* 7F024A00 */

#endif
