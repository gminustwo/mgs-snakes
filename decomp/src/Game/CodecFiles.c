#include "Engine/Display.h"
#include "Engine/Resource.h"
#include "Engine/Texture.h"
#include "Game/CodecFiles.h"
#include "Game/CodecTools.h"
#include "Game/DataRead.h"

/* The files that belong to one conversation on the codec, in one piece: a table, then from the next sector on the files. */

typedef struct CodecFileEntry {
    s32 mName;                      /* 0x0  the hash of its name, in the top byte its kind: 0 is 'a', 25 'z', 0x7F: the end (a guess) */
    s32 mOffset;                    /* 0x4  from the first file on */
} CodecFileEntry;

typedef struct CodecFileTable {
    s32 mCount;                     /* 0x0 */
    CodecFileEntry mEntries[1];     /* 0x4 */
} CodecFileTable;

enum { kSector = 2048, kCodecFile = 2, kFifoSize = 0xFA000 };

#define FILES_START(table) ((s32)((table)->mCount * sizeof(CodecFileEntry) + 4 + kSector - 1) / kSector * kSector)

/* sMemoryFrom */
enum { kFromFifo = 1, kFromHeap = 2 };

static char* sFiles;                /* 80573058  the table, in sMemory at a multiple of 128 */
static char* sMemory;               /* 8057305C */
static s32 sMemoryFrom;             /* 80573060 */


void CodecFilesForget(void) {
    sMemory = NULL;
    sFiles = NULL;
}

static s32 CodecPlaceSplit(u32 place, u32* offset, u32* size) {
    *offset = place & 0xFFFFF;
    *size = (place >> 20) * kSector;
    return 0;
}

void* CodecFilesRead(u32 place) {
    u32 offset, size;
    char* memory;

    CodecPlaceSplit(place, &offset, &size);
    if (size > 0xAF000) {
        memory = CodecAlloc(size + 0x80);
        sMemoryFrom = kFromHeap;
    } else {
        /* the queue of the graphics chip gives some of its own away */
        memory = fn_8004DBCC(kFifoSize - (size + 0x80));
        sMemoryFrom = kFromFifo;
    }
    if (memory == NULL) {
        return NULL;
    }
    sMemory = memory;
    sFiles = (char*)((u32)(memory + 0x7F) & ~0x7F);
    DataRead(kCodecFile, offset, size, sFiles);
    return sFiles;
}

s32 CodecFilesStatus(void) {
    return DataReadStatus();
}

void CodecFilesLoad(void) {
    CodecFileTable* table = (CodecFileTable*)sFiles;
    s32 i;
    s32 start = FILES_START(table);

    for (i = 0; i < table->mCount; i++) {
        if ((table->mEntries[i].mName & 0xFF000000) != 0x7F000000) {
            if (table->mEntries[i].mName >> 24 == 't' - 'a') {
                TextureArchiveAdd((TextureFile*)(sFiles + table->mEntries[i].mOffset + start), table->mEntries[i].mName,
                                  CodecAlloc(sizeof(TextureArchive)));
            } else {
                LoadFile(sFiles + table->mEntries[i].mOffset + start, table->mEntries[i].mName, 0);
            }
        }
    }
}

void CodecFilesFree(void) {
    CodecFileTable* table;
    TextureArchive* archive;
    s32 i;
    s32 start;

    if (sMemory != NULL) {
        table = (CodecFileTable*)sFiles;
        start = FILES_START(table);
        for (i = 0; i < table->mCount; i++) {
            switch (table->mEntries[i].mName >> 24) {
            case 't' - 'a':
                archive = TextureArchiveRemove((TextureFile*)(sFiles + table->mEntries[i].mOffset + start));
                if (archive != NULL) {
                    CodecFreeLater(archive);
                }
                break;
            }
        }
        if (sMemoryFrom == kFromFifo) {
            fn_8004DBCC(kFifoSize);
        } else if (sMemoryFrom == kFromHeap) {
            CodecFree(sMemory);
        }
        sMemory = NULL;
        sFiles = NULL;
    }
}

void* CodecFileFind(s32 name, s32 kind) {
    s32 i;
    CodecFileTable* table = (CodecFileTable*)sFiles;
    s32 id, found, start;

    if (table == NULL) {
        return NULL;
    }
    id = (kind - 'a') << 24 | name;
    start = FILES_START(table);
    found = -1;
    for (i = 0; i < table->mCount; i++) {
        if (id == table->mEntries[i].mName) {
            found = table->mEntries[i].mOffset;
            break;
        }
    }
    if (found < 0) {
        return NULL;
    }
    return &((char*)table)[found + start];
}

void* CodecFileFindE(s32 name) {
    void* file = CodecFileFind(name, 'e');

    if (file == NULL) {
        return NULL;
    }
    return file;
}
