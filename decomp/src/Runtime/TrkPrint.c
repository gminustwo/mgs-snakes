#include "Runtime/Trk.h"
#include "Sdk/OS.h"

void TrkPrint(const char* text) {
    s32 error = 0;
    s32 connected;
    char c;
    char letter[2];
    while (error == 0 && (c = *text++) != 0) {
        connected = TrkIsConnected();
        letter[0] = c;
        letter[1] = 0;
        TrkSetConnected(0);         /* so that the text goes nowhere else */
        OSReport(letter);
        TrkSetConnected(connected);
        error = 0;
    }
}

void TrkInitBoard(void) {
}
