#ifndef SDK_DEBUGGERPORT_H
#define SDK_DEBUGGERPORT_H

#include "types.h"

/* The two drivers that the debugger's part (Runtime/Trk.h) can talk to the other computer with. */

typedef void (*DbgInterruptFn)(s32 interrupt, void* context);

/* A chip on the third channel of the serial bus. It has two buffers of 4 KB for each direction and passes on a number, which holds the
   size of what is in a buffer. */
s32 DbgPortIsStub(void);                                                    /* 80047F58  0 */
void DbgPortUnreserve(void);                                                /* 80047F60  empty */
void DbgPortReserve(void);                                                  /* 80047F64  empty */
s32 DbgPortWrite(const void* data, u32 size);                               /* 80047F68  0 */
s32 DbgPortRead(void* data, u32 size);                                      /* 800481C8  0 */
s32 DbgPortPoll(void);                                                      /* 80048254  how many bytes wait */
void DbgPortEnableInterrupts(void);                                         /* 800482F0 */
void DbgPortInit(volatile u8** pending, DbgInterruptFn interrupt);          /* 80048344 */

/* The same for the development hardware, all of it empty in the game. */
void DbgStubInit(volatile u8** pending, DbgInterruptFn interrupt);          /* 800489E0 */
void DbgStubEnableInterrupts(void);                                         /* 800489E4 */
s32 DbgStubPoll(void);                                                      /* 800489E8  0 */
s32 DbgStubRead(void* data, u32 size);                                      /* 800489F0  0 */
s32 DbgStubWrite(const void* data, u32 size);                               /* 800489F8  0 */
void DbgStubReserve(void);                                                  /* 80048A00 */
void DbgStubUnreserve(void);                                                /* 80048A04 */
s32 DbgStubIsStub(void);                                                    /* 80048A08  1 */

#endif
