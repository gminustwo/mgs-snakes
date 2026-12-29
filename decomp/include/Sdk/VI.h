#ifndef SDK_VI_H
#define SDK_VI_H

#include "types.h"

/* The picture on its way to the television. */

struct GXRenderModeObj;

/* What a mode is made of (GXRenderModeObj::mTvMode): one of these times 4, */
enum { kViNtsc, kViPal, kViMpal, kViDebug, kViDebugPal, kViEurgb60 };
/* and how the lines are sent. */
enum { kViInterlaced, kViOneField, kViProgressive, kVi3D };

typedef void (*VIRetraceCallback)(u32 count);

VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback function);      /* 8002AE74  both return the last one */
VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback function);     /* 8002AEB8 */
void VIInit(void);                                          /* 8002B19C */
void VIWaitForRetrace(void);                                   /* 8002B64C  waits for the next picture */
void VIConfigure(const struct GXRenderModeObj* mode);       /* 8002BB14  as its message says */
void VIConfigurePan(u16 fromX, u16 fromY, u16 width, u16 height);           /* 8002C33C  the part of the buffer that is shown */
void VIFlush(void);                                         /* 8002C6D0  the settings so far count from the next picture on */
void VISetNextFrameBuffer(void* pixels);                    /* 8002C800 */
void VISetBlack(s32 black);                                 /* 8002C86C */
u32 VIGetRetraceCount(void);                                /* 8002C8E8  the television's frames since the start */
u32 VIGetCurrentLine(void);                                 /* 8002C958 */
u32 VIGetTvFormat(void);                                    /* 8002C9F0  kViNtsc, kViPal or kViMpal */
u32 VIGetDTVStatus(void);                                   /* 8002CA58  whether the cable for progressive pictures is in */

#endif
