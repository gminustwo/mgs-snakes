#include "Engine/DrawCall.h"

/* The orders of what cutscenes draw over the picture: a scene says 0 to 3. */
s32 fn_7F234510(s32 kind) {
    s32 orders[4] = {0x80, 0x88, 0x90, 0x98};

    return orders[kind];
}
