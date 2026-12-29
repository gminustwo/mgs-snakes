#ifndef SDK_SAVEREGISTERS_H
#define SDK_SAVEREGISTERS_H

#include "Sdk/OS.h"

/* How the handler of an exception begins: the vector has kept r3 to r5 and the special registers, the rest is kept here. */
#ifdef __MWERKS__
#define SAVE_GQRS(context) \
    mfspr r0, GQR1; stw r0, context->mGqr[1]; \
    mfspr r0, GQR2; stw r0, context->mGqr[2]; \
    mfspr r0, GQR3; stw r0, context->mGqr[3]; \
    mfspr r0, GQR4; stw r0, context->mGqr[4]; \
    mfspr r0, GQR5; stw r0, context->mGqr[5]; \
    mfspr r0, GQR6; stw r0, context->mGqr[6]; \
    mfspr r0, GQR7; stw r0, context->mGqr[7]
#define SAVE_REGISTERS(context) \
    stw r0, context->mGpr[0]; \
    stw r1, context->mGpr[1]; \
    stw r2, context->mGpr[2]; \
    stmw r6, context->mGpr[6]; \
    SAVE_GQRS(context)
#endif

#endif
