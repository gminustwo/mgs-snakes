#include "Game/DataRead.h"
#include "Game/DataFiles.h"

void fn_7F0FCF70(void) {
}

void DataRead(s32 file, s32 offset, s32 size, void* to) {
    while (DiscStatus() != kDiscIdle) {
    }
    DiscRead(to, gDataFiles[file].mPlace + offset, size);
}

s32 DataReadStatus(void) {
    return DiscStatus();
}
