#ifndef SDK_START_H
#define SDK_START_H

#include "types.h"

/* What runs before the program: src/Sdk/Start.c. */

typedef struct StartCopy {          /* a part of the program that may have to move */
    void* mFrom;
    void* mTo;
    u32 mSize;                      /* 0: the end of the table */
} StartCopy;

typedef struct StartClear {         /* variables that start as 0 */
    void* mData;
    u32 mSize;
} StartClear;

extern const StartCopy gStartCopies[];      /* 80005544  made by the linker: every part lies where it should be */
extern const StartClear gStartClears[];     /* 800055B0 */
extern u8 lbl_8028EB38[];                   /* the top of the main stack, where it begins */
extern u8 lbl_802864A0[];                   /* what r2 points to: small constants */
extern u8 lbl_80285DC0[];                   /* what r13 points to: small variables */

void __start(void);                         /* the program's first instruction */
void InitData(void);
void CodeFlush(void* code, u32 size);       /* new instructions: to memory, and out of the instruction cache */
void InitUser(void);                     /* what the program's own files want to have done first */

#endif
