#ifndef SDK_UART_H
#define SDK_UART_H

#include "types.h"

/* The console that printed text goes to on development hardware: a serial line behind an adapter on the serial bus. */

void UARTFindAdapter(s32 channel, u32 device);      /* uses the one there, if it is one */
u32 InitializeUART(u32 baud);
s32 WriteUARTN(void* text, u32 size);

#endif
