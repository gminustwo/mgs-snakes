#ifndef RUNTIME_STDIO_H
#define RUNTIME_STDIO_H

#include "types.h"

/* Functions with a variable number of arguments, and the library's printing. */
#ifdef __MWERKS__
typedef struct VaList {
    char mInts, mFloats;            /* 0x0  registers used up */
    char* mOnStack;                 /* 0x4 */
    char* mRegisters;               /* 0x8 */
} VaList;
typedef VaList va_list[1];
#define va_start(list, last) (void)__builtin_va_info(&list)
#define va_end(list)
#else
typedef __builtin_va_list va_list;
#define va_start(list, last) __builtin_va_start(list, last)
#define va_end(list) __builtin_va_end(list)
#endif

s32 fn_8000D214(const char* format, ...);                       /* for the makers: prints a line; returns 0 */
void exit(s32 status);                                         /* 8000E4EC */
void* malloc(u32 size);                                        /* 8000E64C */
void free(void* p);                                            /* 8000E5DC */
s32 vsprintf(char* to, const char* format, va_list list);       /* 8001266C */
struct CFile;
s32 fprintf(struct CFile* file, const char* format, ...);      /* 8001277C  file: see Runtime/Files.h */
s32 vprintf(const char* format, va_list list);                  /* 800126E4 */

/* The next argument of a list, as the compiler does it. */
struct VaList;
void* fn_8000DADC(struct VaList* list, s32 kind);               /* __va_arg: where it is; kind 1: 4 bytes, 2: 8 bytes, 3: a double */
#define VA_NEXT(list, type, kind) (*(type*)fn_8000DADC((struct VaList*)(list), kind))
#define VA_WORD(list, type) VA_NEXT(list, type, 1)
#define VA_LONG_LONG(list) VA_NEXT(list, s64, 2)
#define VA_DOUBLE(list) VA_NEXT(list, f64, 3)

#endif
