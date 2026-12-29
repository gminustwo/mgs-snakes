#ifndef RUNTIME_STRING_H
#define RUNTIME_STRING_H

#include "types.h"

/* The compiler's library (string.h, stdio.h, stdlib.h). */

s32 strcmp(const char* a, const char* b);                   /* 80014918 */
u32 strlen(const char* text);                               /* 80014B68 */
char* strcpy(char* to, const char* from);                   /* 80014AB0 */
char* strcat(char* to, const char* from);                   /* 80014A40 */
void* memset(void* at, s32 value, u32 size);                /* 800050B4 */
void* memcpy(void* to, const void* from, u32 size);         /* 8000519C */
void* memmove(void* to, const void* from, u32 size);        /* 800121E0 */
s32 memcmp(const void* a, const void* b, u32 size);         /* 8001213C  -1, 0 or 1 */
s32 sprintf(char* to, const char* format, ...);             /* 8001258C */

s32 fn_80014B84(const char* text);                          /* atoi (a guess): sets errno to 0x22 when the number is too large */
extern s32 lbl_8027DFB8;                                    /* errno */

s32 rand(void);                                             /* 800147F8  0 to 0x7FFF */
void srand(u32 seed);                                       /* 800147F0 */

void* memchr(const void* data, s32 value, u32 size);        /* 800121B4 */
void* memrchr(const void* data, s32 value, u32 size);       /* 80012188  the last one instead of the first */
char* strchr(const char* text, s32 c);                      /* 800148A8 */
s32 strncmp(const char* a, const char* b, u32 size);        /* 800148D8 */
char* strncpy(char* to, const char* from, u32 size);        /* 80014A6C */
u32 wcstombs(char* out, const u16* text, u32 size);         /* 80012024 */
void qsort(void* items, unsigned long count, unsigned long size, s32 (*compare)(const void* a, const void* b));     /* 80014684 */
s32 tolower(s32 c);                                         /* 80011634 */

/* The copies behind memmove, for 32 bytes and more. "Words": both blocks are off a word by the same amount. */
void MemoryCopyBackward(u8* to, const u8* from, u32 size);          /* 800122AC */
void MemoryCopyForward(u8* to, const u8* from, u32 size);           /* 80012358 */
void MemoryCopyWordsBackward(u8* to, const u8* from, u32 size);     /* 80012418 */
void MemoryCopyWordsForward(u8* to, const u8* from, u32 size);      /* 800124C0 */

/* A text as a source of characters: what a function that reads numbers asks for the next one. */
typedef struct TextSource {
    const char* mAt;
    s32 mEnded;                     /* its end was asked for */
} TextSource;
enum { kTextNext, kTextBack, kTextEnded };
typedef s32 (*CharSource)(void* data, s32 c, s32 what);
s32 TextSourceStep(void* data, s32 c, s32 what);                        /* 80014818 */
u32 ReadUnsigned(s32 base, s32 most, CharSource next, void* data, s32* used, s32* negative, s32* tooLarge);       /* 80014C44 */

enum { kCharDigit = 0x10, kCharBlank = 0x06, kCharUpper = 0x80, kCharLetter = 0xC0 };
extern const u8 gCharKinds[256];                                        /* 801DECD0  bits, for the 256 characters */
extern const u8 gLowerCase[256];                                        /* 801DEDD0 */
extern const u8 gUpperCase[256];                                        /* 801DEED0 */

#endif
