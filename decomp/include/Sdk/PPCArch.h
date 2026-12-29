#ifndef SDK_PPCARCH_H
#define SDK_PPCARCH_H

#include "types.h"

/* The processor's special registers. */

u32 PPCMfmsr(void);                 /* the machine state */
void PPCMtmsr(u32 value);
u32 PPCMfhid0(void);
void PPCMthid0(u32 value);
u32 PPCMfl2cr(void);                /* the second cache */
void PPCMtl2cr(u32 value);
void PPCMtdec(u32 value);           /* the decrementer: an exception when it goes below 0 */
void PPCSync(void);
void PPCHalt(void);
void PPCMtmmcr0(u32 value);         /* what the performance counters count, and the counters */
void PPCMtmmcr1(u32 value);
void PPCMtpmc1(u32 value);
void PPCMtpmc2(u32 value);
void PPCMtpmc3(u32 value);
void PPCMtpmc4(u32 value);
u32 PPCMffpscr(void);               /* the floats' state */
void PPCMtfpscr(u32 value);
u32 PPCMfhid2(void);
void PPCMthid2(u32 value);
u32 PPCMfwpar(void);                /* where the write gather pipe goes */
void PPCMtwpar(u32 value);
void PPCDisableSpeculation(void);   /* HID0: no loads ahead of time */
void PPCSetFpNonIEEEMode(void);

#endif
