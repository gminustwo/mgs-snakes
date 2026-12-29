#ifndef SDK_AM_H
#define SDK_AM_H

#include "types.h"

/* The sound memory for the samples: a stack of at most 15 pieces. The names are the library's where a message has them (AMPushBuffered),
   the others are in its manner. */

void AMInit(u32 memory, u32 size);                      /* 8002D288  begins with 256 bytes of silence */
u32 AMGetZeroBuffer(void);                              /* 8002D278  where that lies */
u32 AMPush(void* data, u32 length);                     /* 8002CEF4  copies it there and waits; where it is, or 0: no room */
u32 AMPushBuffered(const char* path, void* buffer, u32 size, void (*done)(const char* path), s32 background);     /* 8002CFEC  the same for a
                                                           file, through a buffer; background: comes back at once, done tells the end */
void AMPop(void);                                       /* 8002D20C  forgets the last one, unless files are still on their way */

#endif
