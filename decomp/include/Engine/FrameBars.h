#ifndef ENGINE_FRAMEBARS_H
#define ENGINE_FRAMEBARS_H

#include "types.h"

/* For the makers: bars at the bottom of the screen that show how long the parts of a frame take (Engine/FrameBars.c). */
void FrameBarsInit(void);                       /* 80049D60 */
void FrameBarsSetWait(s32 pictures);            /* 80049EF0  which of the three marks is lit: a frame lasts that many pictures */
void FrameBarsDraw(void);                       /* 8004A6CC */
void FrameBarsSetDrawColor(u32 color);          /* 8004AB90 */
void FrameBarsSetFrameColor(u32 color);         /* 8004ABA0 */

/* The stopwatches. */
void FrameBarsFrameBegin(void);                 /* 8004A71C  the whole frame, from its beginning */
void FrameBarsFrameEnd(void);                   /* 8004A75C  to the end of its drawing; the next begins */
void FrameBarsPlaceBegin(void);                 /* 8004A7F4  the wait until the frame before is drawn */
void FrameBarsPlaceEnd(void);                   /* 8004A834 */
void FrameBarsChipStarts(void);                 /* 8004A8AC  how long the chip stood after a picture */
void FrameBarsDrawBegin(void);                  /* 8004A924  the chip's work */
void FrameBarsDrawEnd(void);                    /* 8004A950 */
void FrameBarsReady(void);                      /* 8004AA00  how long the finished picture waits, */
void FrameBarsShown(void);                      /* 8004AA40  until the television gets it; from there the chip stands */
void FrameBarsRetraceBegin(void);               /* 8004AAD8  the wait for the television */
void FrameBarsRetraceEnd(void);                 /* 8004AB18 */
void FrameBarsSortedBegin(void);                /* 8004ABB0  the drawing of transparent parts */
void FrameBarsSortedEnd(void);                  /* 8004ABF0 */

#endif
