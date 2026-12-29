#ifndef GAME_DATAREAD_H
#define GAME_DATAREAD_H

#include "Engine/DiscReader.h"

/* The beginning and end of the work with the big files (Game/DataFiles.h). Some of it is empty in this version. */
void fn_7F0FEDB4(s32 r3);                       /* empty */
void fn_7F0FEDB8(void* memory);                 /* empty */
void DiscCloseAll(DiscName* names);             /* 7F0FEDBC  the other way of DiscOpenAll */
void DataFilesInit(void);                       /* 7F0FEE10 */
void fn_7F0FEE48(const char* stage);            /* empty */
void fn_7F0FEE4C(void);                         /* does nothing */

/* Game/DataRead.c */
void fn_7F0FCF70(void);                         /* empty */
void DataRead(s32 file, s32 offset, s32 size, void* to);        /* 7F0FCF74  nothing while the disk is busy */
s32 DataReadStatus(void);                       /* 7F0FCFD8  0: done */

#endif
