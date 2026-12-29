#ifndef GAME_CODEC_H
#define GAME_CODEC_H

#include "types.h"

/* The codec: the radio's screen, on which two people talk (Game/Codec.c). Functions without a name have their address as one. */

s32 fn_7F18DB28(void);                                      /* the frequency of the last conversation, -1: none since it was opened */
s32 fn_7F18DB38(void);                                      /* how many conversations there were since then */
void fn_7F18DB48(s32 side, void* face);                     /* the actor of a face (Game/CodecFace.c) */
void fn_7F18E980(s32 result);                               /* what the script waits for is done */
s32 fn_7F1905F8(s32 movie, s32 flags);                      /* plays one of the movies; the stream's number, -1: there is no such one */
void fn_7F1912FC(s32 on);                                   /* the sign that somebody calls may be seen */
void fn_7F191328(s32 on);                                   /* 1: no calls. Counted: as many 0 allow them again */

/* for the script (tables of other files point at them) */
void* NewCodec(void);                                       /* 7F191520 */
void CodecLockCommand(char* at);                            /* 7F19136C */
s32 CodecMemoryCommand(char* at);                           /* 7F191870 */
s32 CodecCommand(char* at);                                 /* 7F19194C */

#endif
