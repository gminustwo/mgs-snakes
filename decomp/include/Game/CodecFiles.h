#ifndef GAME_CODECFILES_H
#define GAME_CODECFILES_H

#include "types.h"

/* The files of a conversation on the codec: faces, motions, texts, read together from one of the big files (Game/CodecFiles.c). */
void CodecFilesForget(void);                        /* 7F18C1AC */
void* CodecFilesRead(u32 place);                    /* 7F18C1DC  begins to; place: size and offset in one. NULL: no memory */
s32 CodecFilesStatus(void);                         /* 7F18C29C  0: done */
void CodecFilesLoad(void);                          /* 7F18C2BC  once they are read */
void CodecFilesFree(void);                          /* 7F18C38C */
void* CodecFileFind(s32 name, s32 kind);            /* 7F18C488  kind: a small letter, as for ResourceId; NULL: not there */
void* CodecFileFindE(s32 name);                     /* 7F18C518  of kind 'e' */

#endif
