#ifndef ENGINE_BOOTPAGER_H
#define ENGINE_BOOTPAGER_H

#include "Sdk/OS.h"
#include "types.h"

/* The part of the paged memory (Sdk/VM.h) that brings the pages: src/Engine/BootPager.c. */
void VMSetup(u32 poolSize, u32 aramStart, u32 aramSize);    /* 800055E0  main memory for the pages, and their place in the sound memory */
u32 VMGetFrameCount(void);                  /* 800056A0  pages that fit in main memory */
u32 VMGetAramSize(void);                    /* 800056B0 */
u32 VMGetAramStart(void);                   /* 800056C0 */
void VMStoreAll(void);                      /* 800059A0  every page that changed goes to the sound memory and stays */
void VMFetchFault(OSContext* context, u32 address);         /* 800059C8  never returns */

#endif
