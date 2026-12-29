#ifndef ENGINE_DISPLAY_H
#define ENGINE_DISPLAY_H

#include "types.h"

/* The main program's display library: the picture's memory, the chip's queue, the television's pictures, what the console's screens need.
   Engine/CR_System.c, CR_SystemView.c and SystemMemory.c; its data and the rest of it are in Engine/CRSystem.h. A quarter is one of the
   four parts of a memory for copies of the screen, 4: all of them. */

/* CR_System */
void fn_8004AC68(void* memory, u32 size);       /* sets everything up, with this memory to give out */
void fn_8004B44C(void);                         /* the stopwatches leave out what comes now (CRSystem.mUntimed) */
void fn_8004B460(void);                         /* the chip forgets its textures, and what was copied in this frame counts as new */
void fn_8004B588(s32 part, s32 clear);          /* fn_8004B784 for a part of a whole memory, 4: all of it */
void fn_8004B784(s32 quarter, s32 clear);       /* what a quarter of fn_8004C6F0's memory is cleared with (a guess) */
void fn_8004B7D8(s32 quarter, s32 clear);       /* the same for fn_8004C45C's memory */
void fn_8004B850(s32 quarter, s32 taken);       /* a quarter of that is in use, or free again */
void fn_8004B8A8(s32 show);                     /* ends a frame. 1: the television gets it, 0: not, -1: it isn't even counted */
s32 fn_8004BA98(void);                          /* whether at most one frame is on its way */
void fn_8004BACC(void);                         /* begins a frame */
void fn_8004BB44(void);                         /* takes the progressive display mode */
void fn_8004BCB0(void);                         /* how the paired-single loads and stores convert, for the thread that calls it */
void fn_8004C2F0(s32 frames);                   /* waits for so many of the television's pictures */
void fn_8004C388(void);                         /* forgets those that have passed */
u8* fn_8004C3D0(void);                          /* a whole memory for copies, or NULL (a guess) */
u8* fn_8004C45C(s32 quarter);                   /* memory for a picture that stays (a guess) */
u8* fn_8004C490(s32 quarter, u8 mipmap, u8 clear);      /* copies the screen to it at half the size */
u32 fn_8004C5CC(void);                          /* the frame buffer's pixel format */
s32 fn_8004C5F4(void);                          /* frames that aren't shown yet (a guess) */
u8* fn_8004C6F0(void);                          /* memory for a copy of the screen */
void fn_8004C788(void);                         /* waits for the graphics chip (a guess) */
void fn_8004C820(void);                         /* CRSystem.mPhase becomes 1 */
void fn_8004C830(s32 copy, u8 clear);           /* the drawing is over: copies the picture out for the television */
u8* fn_8004C8F0(void);                          /* the picture that the television shows now, as a texture */
u8* fn_8004C964(s32 height);                    /* the middle of it, that many lines */
void* fn_8004CA18(void);                        /* the frame buffer that is shown */
void fn_8004CD08(u8* pixels, void* to);         /* makes a texture of a picture */
u32 fn_8004D070(void);                          /* the picture's width */
u32 fn_8004D084(void);                          /* and its height */

/* CR_SystemView */
void fn_8004D6B4(void* packed, s32 width, s32 height, u32 size);        /* shows a packed picture (JPEG or so) in the middle (guesses) */
void fn_8004D870(void);                         /* flat drawing in pixels: begins, */
void fn_8004D990(void);                         /* and ends (guesses) */
void fn_8004DA68(s32 x, s32 y);                 /* how far the picture is shifted on the screen */
void fn_8004DA88(s32* x, s32* y);
void fn_8004DAA4(f32 x, f32 y, f32 width, f32 height, f32 zNear, f32 zFar);     /* the viewport */
void fn_8004DB50(void);                         /* GXSetCopyFilter with the television mode's numbers */
s32 fn_8004DBAC(void);                          /* not 0: the disk drive is not to be used now, */
void fn_8004DBBC(s32 error);                    /* as this function says (a guess: the lid, or a reset) */
void* fn_8004DBCC(u32 size);                    /* gives the chip's queue another size; what is behind it now */

/* SystemMemory */
void fn_8004DDC0(void* p, const char* file, s32 line);          /* gives back what fn_8004DD4C gave */

#endif
