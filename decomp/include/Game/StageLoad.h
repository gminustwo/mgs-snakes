#ifndef GAME_STAGELOAD_H
#define GAME_STAGELOAD_H

#include "types.h"

/* Loads the files of a stage from "stage.dat". A thread reads them, and unpacks them if they are packed (zlib). */

typedef struct StageFile {
    s32 mKind;                      /* 0x0  0x7F0000xx begins a group of files, 0x7Exxxxxx: the group before is packed, xxxxxx bytes on the disk.
                                            Others: a file's number */
    s32 mSize;                      /* 0x4  a group's; a file's: where in the group it begins */
} StageFile;
CHECK_SIZEOF(StageFile, 0x8);

typedef struct StageGroup {
    StageFile* mFile;               /* 0x0  NULL: no more */
    u8* mMemory;                    /* 0x4 */
    s32 mSector;                    /* 0x8  counted from the stage's first */
} StageGroup;
CHECK_SIZEOF(StageGroup, 0xC);

typedef struct StageLoad {
    s32 mWhere;                     /* 0x00  see Engine/DiscReader.h */
    u8* mMemory;                    /* 0x04 */
    s32 mReadState;                 /* 0x08 */
    s32 mState;                     /* 0x0C */
    s32 mHeadSize;                  /* 0x10 */
    s32 mCount;                     /* 0x14  of the files, groups included */
    s32* mHead;                     /* 0x18  mCount, the StageFiles */
    StageGroup* mGroups;            /* 0x1C */
    StageGroup* mReading;           /* 0x20 */
    u8* mReadTo;                    /* 0x24 */
    StageGroup* mNext;              /* 0x28  its memory is there, it is read after mReading */
    u8* mNextMemory;                /* 0x2C */
    StageGroup* mUsing;             /* 0x30  its files are handed out */
    s32 mMode;                      /* 0x34  for LoadFile */
    StageFile* mFile;               /* 0x38  the next one */
    s32 mName;                      /* 0x3C  NameHash */
} StageLoad;
CHECK_SIZEOF(StageLoad, 0x40);

void StagesFind(void);                          /* 7F0FD7BC  reads the list of the stages */
StageLoad* StageLoadBegin(const char* name);    /* 7F0FDD98 */
s32 StageLoadUpdate(StageLoad* load);           /* 7F0FDF34  0: all is there */
void StageLoadEnd(StageLoad* load);             /* 7F0FE380 */

#endif
