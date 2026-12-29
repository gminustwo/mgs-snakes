#ifndef LIB_SKSTUFF_H
#define LIB_SKSTUFF_H

#include "Lib/VorbisFile.h"

/* What the streams use of the Vorbis decoder (skstuff.c, the name from its message). */

OggVorbis_File* OggNew(void);                                                           /* only memory for one */
s32 OggOpen(void* stream, OggVorbis_File* file);                                        /* 0, or -1 if it is no Vorbis stream */
s32 OggRead(OggVorbis_File* file, char* left, char* right, s32 bytes, s32* link);       /* like ov_read; right may be NULL */
s32 OggClose(OggVorbis_File* file);
void OggReadComments(void* stream);                                                     /* an OggVorbis_File */
s32 OggGetFormat(OggVorbis_File* file, s32* channels);                                  /* returns the samples per second */

#endif
