#include "Runtime/String.h"

s32 tolower(s32 c) { return c == -1 ? -1 : gLowerCase[(u8)c]; }
