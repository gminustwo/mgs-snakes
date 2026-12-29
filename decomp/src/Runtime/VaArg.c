#include "Runtime/Stdio.h"

#ifndef __MWERKS__
typedef struct VaList {
    char mInts, mFloats;
    char* mOnStack;
    char* mRegisters;
} VaList;
#endif

enum { kByAddress = 0, kWord = 1, kLongWord = 2, kDouble = 3 };

/* What va_arg calls. The first eight words and the first eight doubles lie where the registers were kept, the rest where the caller
   put it. */
void* fn_8000DADC(VaList* list, s32 kind) {
    char* used = &list->mInts;
    s32 number = list->mInts;
    s32 last = 8;
    s32 size = 4;
    s32 taken = 1;
    s32 skip = 0;
    s32 floats = 0;
    s32 each = 4;
    char* at;
    if (kind == kDouble) {
        used = &list->mFloats;
        number = list->mFloats;
        size = 8;
        floats = 8 * sizeof(u32);
        each = 8;
    }
    if (kind == kLongWord) {
        size = 8;
        last = 7;
        if (number & 1) skip = 1;
        taken = 2;
    }
    if (number < last) {
        number += skip;
        at = list->mRegisters + floats + number * each;
        *used = number + taken;
    } else {
        *used = 8;
        at = (char*)(((u32)list->mOnStack + (size - 1)) & ~(size - 1));
        list->mOnStack = at + size;
    }
    if (kind == kByAddress) at = *(char**)at;
    return at;
}
