#ifndef TYPES_H
#define TYPES_H

typedef unsigned char u8;
typedef unsigned short u16;
#ifdef LONG_WORDS       /* a unit's setting ("-d", "LONG_WORDS"): some of Nintendo's libraries were written with long, which other registers show */
typedef unsigned long u32;
typedef long s32;
#else
typedef unsigned int u32;
typedef int s32;
#endif
typedef unsigned long long u64;
typedef signed char s8;
typedef short s16;
typedef long long s64;
typedef float f32;
typedef double f64;

#ifndef NULL
#define NULL 0
#endif

/* A function in a header. The game's compiler kept them as functions, one copy in each file that uses them; the test build keeps them too,
   to compare calls. */
#ifdef TEST_BUILD
#define INLINE __attribute__((noinline, weak))
#else
#define INLINE static inline
#endif

#ifdef __MWERKS__           /* the game's own compiler, for tools/match.py: C of 1989 */
#define CHECK_SIZEOF(T, n)
#define CHECK_OFFSETOF(T, m, n)
#else
#ifdef __cplusplus
#define CHECK_ static_assert
#else
#define CHECK_ _Static_assert
#endif
#define CHECK_SIZEOF(T, n) CHECK_(sizeof(T) == (n), #T " has the wrong size")
#define CHECK_OFFSETOF(T, m, n) CHECK_(__builtin_offsetof(T, m) == (n), #T "." #m " is misplaced")
#endif

#endif
