#ifndef GAME_DATAFILES_H
#define GAME_DATAFILES_H

#include "types.h"

/* The big files on the disk. A place in them is a number of sectors (a guess) from the start of the disk. */

enum { kDataFileStage, kDataFileCodec, kDataFileFace, kDataFileMovie, kDataFileVox, kDataFileDemo, kDataFiles };

typedef struct DataFile {
    const char* mName;                                      /* 0x0 */
    s32 mPlace;                                             /* 0x4  below 0: it isn't there */
    s32 x8_;
} DataFile;
CHECK_SIZEOF(DataFile, 0xC);
extern DataFile gDataFiles[kDataFiles + 1];                  /* 7F47A630  Game/DataFiles.c; the last one has no name */

s32 DataFilePlace(s32 file, s32 offset);                    /* 7F0180B4  -1: there is no such file. The highest byte is not used */

#endif
