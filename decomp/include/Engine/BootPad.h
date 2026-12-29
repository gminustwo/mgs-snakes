#ifndef ENGINE_BOOTPAD_H
#define ENGINE_BOOTPAD_H

#include "Sdk/PAD.h"

/* The controllers as the main program reads them for the game's module. */
u32 BootPadsRead(PADStatus* pads);                      /* 80007204  all four; asks the library once for each picture. Returns what PADRead did */
void BootPadsReset(u32 mask);                           /* 800072AC  looks for controllers again */

#endif
