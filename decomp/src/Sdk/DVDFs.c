#include "Runtime/String.h"
#include "Sdk/DVDPriv.h"

/* The files of a disk by their names. The loader leaves the disk's table of them in memory. */

typedef struct DVDEntry {
    u32 mKindAndName;               /* 0x0  the high byte isn't 0 for a folder; the rest says where in the names its name is */
    u32 mStart;                     /* 0x4  on the disk; of a folder: the entry of the folder around it */
    u32 mLength;                    /* 0x8  of a folder: the entry after its last one */
} DVDEntry;
CHECK_SIZEOF(DVDEntry, 0xC);

static OSBootInfo* sBoot;
static DVDEntry* sEntries;
static char* sEntryNames;
static u32 sEntryCount;
static u32 sCurrentDir;
u32 gDvdLongNames;              /* allows more than 8.3 characters; OSInit sets it before any file is opened */

#define NAME_OF(entry) (sEntryNames + (sEntries[entry].mKindAndName & 0xFFFFFF))
#define IS_FOLDER(entry) ((sEntries[entry].mKindAndName & 0xFF000000) == 0 ? 0 : 1)

static inline s32 IsFolder(u32 entry) { return IS_FOLDER(entry); }

void DVDFsInit(void) {
    sBoot = (OSBootInfo*)0x80000000;
    sEntries = (DVDEntry*)sBoot->mFileTable;
    if (sEntries) {
        sEntryCount = sEntries[0].mLength;
        sEntryNames = (char*)&sEntries[sEntryCount];
    }
}

/* Whether the path goes on with this name, in capitals or not. */
static inline s32 IsSame(const char* path, const char* name) {
    while (*name != '\0') {
        if (tolower(*path++) != tolower(*name++)) return 0;
    }
    if (*path == '/' || *path == '\0') return 1;
    return 0;
}

s32 DVDConvertPathToEntrynum(const char* path) {
    const char* at;
    s32 isFolder;
    u32 length;
    u32 folder;
    u32 i;
    const char* whole = path;
    const char* ending;
    s32 isLong;
    s32 hasEnding;
    folder = sCurrentDir;
    while (1) {
        if (*path == '\0') return folder;
        if (*path == '/') {
            folder = 0;
            path++;
            continue;
        }
        if (*path == '.') {
            if (path[1] == '.') {
                if (path[2] == '/') {
                    folder = sEntries[folder].mStart;
                    path += 3;
                    continue;
                }
                if (path[2] == '\0') return sEntries[folder].mStart;
            } else if (path[1] == '/') {
                path += 2;
                continue;
            } else if (path[1] == '\0') {
                return folder;
            }
        }

        if (gDvdLongNames == 0) {
            hasEnding = 0;
            isLong = 0;
            for (at = path; *at != '\0' && *at != '/'; at++) {
                if (*at == '.') {
                    if (at - path > 8 || hasEnding == 1) {
                        isLong = 1;
                        break;
                    }
                    ending = at + 1;
                    hasEnding = 1;
                } else if (*at == ' ') {
                    isLong = 1;
                }
            }
            if (hasEnding == 1 && at - ending > 3) isLong = 1;
            if (isLong) {
                OSPanic("dvdfs.c", 383,
                        "DVDConvertEntrynumToPath(possibly DVDOpen or DVDChangeDir or DVDOpenDir): specified directory or "
                        "file (%s) doesn't match standard 8.3 format. This is a temporary restriction and will be removed soon\n",
                        whole);
            }
        } else {
            for (at = path; *at != '\0' && *at != '/'; at++) {}
        }

        isFolder = *at == '\0' ? 0 : 1;
        length = at - path;
        for (i = folder + 1; i < sEntries[folder].mLength; i = IsFolder(i) ? sEntries[i].mLength : i + 1) {
            if (IsFolder(i) == 0 && isFolder == 1) continue;
            if (IsSame(path, NAME_OF(i)) == 1) goto found;
        }
        return -1;

    found:
        if (!isFolder) return i;
        folder = i;
        path += length + 1;
    }
}

s32 DVDFastOpen(s32 entry, DVDFileInfo* file) {
    if (entry < 0 || entry >= sEntryCount || IS_FOLDER(entry)) return 0;
    file->mStart = sEntries[entry].mStart;
    file->mLength = sEntries[entry].mLength;
    file->mCallback = NULL;
    file->mBlock.mStatus = 0;
    return 1;
}

s32 DVDOpen(const char* path, DVDFileInfo* file) {
    s32 entry;
    char folder[0x80];
    entry = DVDConvertPathToEntrynum(path);
    if (entry < 0) {
        DVDGetCurrentDir(folder, sizeof(folder));
        OSReport("Warning: DVDOpen(): file '%s' was not found under %s.\n", path, folder);
        return 0;
    }
    if (IS_FOLDER(entry)) return 0;
    file->mStart = sEntries[entry].mStart;
    file->mLength = sEntries[entry].mLength;
    file->mCallback = NULL;
    file->mBlock.mStatus = 0;
    return 1;
}

s32 DVDClose(DVDFileInfo* file) {
    DVDCancel(&file->mBlock);
    return 1;
}

static inline u32 CopyName(char* to, const char* from, u32 size) {
    u32 left = size;
    while (left != 0 && *from != '\0') {
        *to++ = *from++;
        left--;
    }
    return size - left;
}

/* Returns how long the path is; as long as there is room if it doesn't fit. */
static u32 DVDEntryToPath(u32 entry, char* path, u32 size) {
    const char* name;
    u32 at;
    if (entry == 0) return 0;
    name = NAME_OF(entry);
    at = DVDEntryToPath(sEntries[entry].mStart, path, size);
    if (at == size) return at;
    path[at++] = '/';
    at += CopyName(path + at, name, size - at);
    return at;
}

static inline s32 FolderToPath(u32 folder, char* path, u32 size) {
    u32 at = DVDEntryToPath(folder, path, size);
    if (at == size) {
        path[size - 1] = '\0';
        return 0;
    }
    if (IsFolder(folder)) {
        if (at == size - 1) {
            path[at] = '\0';
            return 0;
        }
        path[at++] = '/';
    }
    path[at] = '\0';
    return 1;
}

s32 DVDGetCurrentDir(char* path, u32 size) { return FolderToPath(sCurrentDir, path, size); }

static void DVDFileReadDone(s32 result, DVDCommandBlock* block);

s32 DVDReadAsyncPrio(DVDFileInfo* file, void* to, s32 size, s32 offset, DVDCallback callback, s32 priority) {
    if (!(0 <= offset && offset < file->mLength))
        OSPanic("dvdfs.c", 746, "DVDReadAsync(): specified area is out of the file  ");
    if (!(0 <= offset + size && offset + size < file->mLength + 32))
        OSPanic("dvdfs.c", 752, "DVDReadAsync(): specified area is out of the file  ");
    file->mCallback = callback;
    DVDReadAbsAsyncPrio(&file->mBlock, to, size, file->mStart + offset, DVDFileReadDone, priority);
    return 1;
}

static void DVDFileReadDone(s32 result, DVDCommandBlock* block) {
    DVDFileInfo* file = (DVDFileInfo*)block;
    if (file->mCallback) file->mCallback(result, file);
}

static void DVDWaitedReadDone(s32 result, DVDCommandBlock* block);

s32 DVDReadPrio(DVDFileInfo* file, void* to, s32 size, s32 offset, s32 priority) {
    DVDCommandBlock* block;
    s32 status;
    s32 enabled;
    s32 result;
    if (!(0 <= offset && offset < file->mLength))
        OSPanic("dvdfs.c", 816, "DVDRead(): specified area is out of the file  ");
    if (!(0 <= offset + size && offset + size < file->mLength + 32))
        OSPanic("dvdfs.c", 822, "DVDRead(): specified area is out of the file  ");
    block = &file->mBlock;
    if (!DVDReadAbsAsyncPrio(block, to, size, file->mStart + offset, DVDWaitedReadDone, priority)) return -1;
    enabled = OSDisableInterrupts();
    while (1) {
        status = ((volatile DVDCommandBlock*)block)->mStatus;
        if (status == 0) {
            result = block->mDoneLength;
            break;
        }
        if (status == -1) {
            result = -1;
            break;
        }
        if (status == 10) {
            result = -3;
            break;
        }
        OSSleepThread(&gDvdWaiting);
    }
    OSRestoreInterrupts(enabled);
    return result;
}

static void DVDWaitedReadDone(s32 result, DVDCommandBlock* block) { OSWakeupThread(&gDvdWaiting); }
