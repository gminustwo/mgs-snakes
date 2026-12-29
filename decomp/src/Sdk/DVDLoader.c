#include "Runtime/String.h"
#include "Sdk/DVDPriv.h"

/* Does what the console's own loader does with a disk: reads who it is, its header and its table of files. */

static u8 sHeaderRoom[0x3F];
static DVDCommandBlock sBlock;
static s32 sStep;
static DVDHeader* sHeader;
static DVDDiskID* sDiskID;

#define ALIGN_32(address) (((u32)(address) + 31) & ~31)

static void DVDLoaderRead(s32 result, DVDCommandBlock* block) {
    if (result > 0) {
        switch (sStep) {
        case 0:
            sStep = 1;
            DVDLoaderReadAsync(block, sHeader, sizeof(DVDHeader), kDvdHeaderPlace, DVDLoaderRead);
            break;
        case 1:
            sStep = 2;
            DVDLoaderReadAsync(block, sHeader->mTableTo, (sHeader->mTableLength + 31) & ~31, sHeader->mTable, DVDLoaderRead);
            break;
        }
    } else if (result != -1 && result == -4) {      /* the disk was changed */
        sStep = 0;
        DVDReset();
        DVDReadDiskID(block, sDiskID, DVDLoaderRead);
    }
}

void DVDLoadFileTable(void) {
    u8 id[0x3F];
    OSBootInfo* boot;
    DVDDiskID* disk;
    OSGetArenaHi();
    sDiskID = (DVDDiskID*)ALIGN_32(id);
    sHeader = (DVDHeader*)ALIGN_32(sHeaderRoom);
    DVDReset();
    DVDReadDiskID(&sBlock, sDiskID, DVDLoaderRead);
    while (DVDGetDriveStatus() != 0) {}
    boot = (OSBootInfo*)0x80000000;
    disk = (DVDDiskID*)0x80000000;
    boot->mFileTable = sHeader->mTableTo;
    boot->mFileTableMaxLength = sHeader->mTableMaxLength;
    memcpy(disk, sDiskID, sizeof(DVDDiskID));
    OSReport("\n");
    OSReport("  Game Name ... %c%c%c%c\n", disk->mGame[0], disk->mGame[1], disk->mGame[2], disk->mGame[3]);
    OSReport("  Company ..... %c%c\n", disk->mCompany[0], disk->mCompany[1]);
    OSReport("  Disk # ...... %d\n", disk->mDisk);
    OSReport("  Game ver .... %d\n", disk->mVersion);
    OSReport("  Streaming ... %s\n", disk->mStreaming == 0 ? "OFF" : "ON");
    OSReport("\n");
    OSSetArenaHi(sHeader->mTableTo);
}
