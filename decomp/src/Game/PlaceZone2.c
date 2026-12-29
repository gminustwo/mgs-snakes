#include "Game/Ground.h"

/* The greater one of a place's zones. Alone here: which file it was in isn't known. */
s32 fn_7F0F7714(s32 place) {
    return (place >> 8) & 0xFF;
}
