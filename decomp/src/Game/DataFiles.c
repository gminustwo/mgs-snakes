#include "Game/DataFiles.h"
#include "Game/DataRead.h"
#include "Game/StageLoad.h"
#include "Game/StreamBuffer.h"

/* The third number would be the PlayStation 2's (a guess). */
DataFile gDataFiles[kDataFiles + 1] = {
    {"stage.dat", 0, 0},
    {"shared/codec.dat", 0, 0},
    {"shared/face.dat", 0, 0},
    {"shared/movie.dat", 0, 0},
    {"shared/vox.dat", 0, 0},
    {"demo.dat", 0, 0},
    {NULL, 0, 0}
};

void fn_7F0FEDB4(s32 r3) {
}

void fn_7F0FEDB8(void* memory) {
}

void DiscCloseAll(DiscName* names) {
    while (names->mName != NULL) {
        if (names->mHandle != -1) {
            DiscClose(names->mHandle);
            names->mHandle = -1;
        }
        names++;
    }
}

void DataFilesInit(void) {
    DiscReaderStart();
    DiscOpenAll((DiscName*)gDataFiles);
    fn_7F0FCF70();
    StagesFind();
    StreamBuffersInit();
}

void fn_7F0FEE48(const char* stage) {
}

void fn_7F0FEE4C(void) {
    fn_7F0FEDB4(0);
}
