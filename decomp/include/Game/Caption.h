#ifndef GAME_CAPTION_H
#define GAME_CAPTION_H

#include "types.h"

void* NewCaption(void);                             /* 7F01C814  there is one, for the whole stage */
void CaptionShow(s32 name, const char* text);       /* 7F01C8C0  name: of the stream it goes with */
void CaptionHide(void);                             /* 7F01C970 */
void CaptionSetY(s32 y);                            /* 7F01C998 */
void CaptionOff(void);                              /* 7F01C9AC  no more of them */
s32 TextLayoutWidth(void* work);                    /* 7F01C9E0  of the text that TextLayout has drawn */

#endif
