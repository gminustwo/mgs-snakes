#ifndef SDK_OSREGISTERS_H
#define SDK_OSREGISTERS_H

#include "Sdk/OS.h"
#include "Sdk/SaveRegisters.h"

/* Waits until everything before it is done. */
#ifdef __MWERKS__
#define PPC_SYNC() asm { sync }
#else
#define PPC_SYNC() __builtin_ppc_sync()
#endif

/* Notes of the system in low memory. */
#ifdef __MWERKS__
OSContext* gPhysicalContext : 0x800000C0;           /* gThreadContext for the exceptions' vectors, without address translation */
OSContext* gThreadContext : 0x800000D4;
OSContext* gFpuContext : 0x800000D8;                /* whose floats are in the processor */
OSThreadQueue gAllThreads : 0x800000DC;                /* all of them, linked by mInAll */
OSThread* gCurrentThread : 0x800000E4;
u8 gRebooted : 0x800030E2;                          /* the program was started again by OSReboot */
u8* gLeftEnd : 0x812FDFEC;                          /* what a program that starts another one leaves for it in memory */
u8* gLeftStart : 0x812FDFF0;
#else
#define gPhysicalContext (*(OSContext**)0x800000C0)
#define gThreadContext (*(OSContext**)0x800000D4)
#define gFpuContext (*(OSContext**)0x800000D8)
#define gAllThreads (*(OSThreadQueue*)0x800000DC)
#define gCurrentThread (*(OSThread**)0x800000E4)
#define gRebooted (*(u8*)0x800030E2)
#define gLeftEnd (*(u8**)0x812FDFEC)
#define gLeftStart (*(u8**)0x812FDFF0)
#endif

#endif
