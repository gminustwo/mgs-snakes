#ifndef LIB_ZLIB_H
#define LIB_ZLIB_H

#include "Game/Unpack.h"
#include "Runtime/String.h"

/* What the files of zlib's inflate share (its zutil.h, infblock.h, inftrees.h, infcodes.h, inffast.h and infutil.h in one).

  zlib -- interface of the 'zlib' general purpose compression library, version 1.1.3, July 9th, 1998
  Copyright (C) 1995-1998 Jean-loup Gailly and Mark Adler

  This software is provided 'as-is', without any express or implied warranty. In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose, including commercial applications, and to alter it and
  redistribute it freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not claim that you wrote the original software. If you use this
     software in a product, an acknowledgment in the product documentation would be appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.

  Jean-loup Gailly        Mark Adler
  jloup@gzip.org          madler@alumni.caltech.edu

   THIS IS AN ALTERED VERSION. The game allocates nothing: its states lie in the memory the caller gives (Unpack.mData), one after the
   other, and the states of the codes are one static variable. The stream has no functions for memory and other names for its fields. */

#define Z_OK 0
#define Z_STREAM_END 1
#define Z_NEED_DICT 2
#define Z_STREAM_ERROR (-2)
#define Z_DATA_ERROR (-3)
#define Z_MEM_ERROR (-4)
#define Z_BUF_ERROR (-5)
#define Z_VERSION_ERROR (-6)
#define Z_FINISH 4

enum { MAX_WBITS = 15, PRESET_DICT = 0x20, Z_DEFLATED = 8 };
#define ZLIB_VERSION "1.1.3"

typedef u32 (*check_func)(u32 check, const u8* buf, u32 len);
u32 adler32(u32 adler, const u8* buf, u32 len);                         /* 7F2F0258 */

/* a table of codes: a code's length, what it means, and its value or where the next table is */
typedef struct inflate_huft {
    union {
        struct {
            u8 Exop;                /* 0x0  extra bits or what to do */
            u8 Bits;                /* 0x1  in this code or subcode */
        } what;
    } word;
    u32 base;                       /* 0x4  literal, length base, distance base or offset of the table */
} inflate_huft;
CHECK_SIZEOF(inflate_huft, 8);
#define exop word.what.Exop
#define bits word.what.Bits

enum { MANY = 1440 };               /* entries that the tables of one block take at most */

s32 inflate_trees_bits(u32* c, u32* bb, inflate_huft** tb, inflate_huft* hp, Unpack* z);        /* 7F2F2C78 */
s32 inflate_trees_dynamic(u32 nl, u32 nd, u32* c, u32* bl, u32* bd, inflate_huft** tl, inflate_huft** td, inflate_huft* hp,
                          Unpack* z);                                                           /* 7F2F2D18 */
s32 inflate_trees_fixed(u32* bl, u32* bd, inflate_huft** tl, inflate_huft** td, Unpack* z);     /* 7F2F2E94 */

struct inflate_codes_state;

/* inflate_block_mode */
enum { TYPE, LENS, STORED, TABLE, BTREE, DTREE, CODES, DRY, DONE, BAD };

typedef struct inflate_blocks_state {
    u8 mode;                        /* 0x00 */
    union {
        u32 left;                   /* 0x04  STORED: bytes left to copy */
        struct {
            u32 table;              /* 0x04  lengths of the tables (14 bits) */
            u32 index;              /* 0x08 */
            u32* blens;             /* 0x0C  bit lengths of codes */
            u32 bb;                 /* 0x10 */
            inflate_huft* tb;       /* 0x14 */
        } trees;
        struct {
            struct inflate_codes_state* codes;      /* 0x04 */
        } decode;
    } sub;
    u32 last;                       /* 0x18  1: DRY comes after this block, 0: TYPE */
    u32 bitk;                       /* 0x1C  bits in bitb */
    u32 bitb;                       /* 0x20 */
    inflate_huft* hufts;            /* 0x24  MANY of them for the trees */
    u8* window;                     /* 0x28 */
    u8* end;                        /* 0x2C  one byte after it */
    u8* read;                       /* 0x30 */
    u8* write;                      /* 0x34 */
    check_func checkfn;             /* 0x38 */
    u32 check;                      /* 0x3C */
} inflate_blocks_state;
CHECK_SIZEOF(inflate_blocks_state, 0x40);

void inflate_blocks_reset(inflate_blocks_state* s, Unpack* z, u32* c);                          /* 7F2F03CC */
inflate_blocks_state* inflate_blocks_new(Unpack* z, check_func c, u32 w);                       /* 7F2F0464 */
s32 inflate_blocks(inflate_blocks_state* s, Unpack* z, s32 r);                                  /* 7F2F04EC */
s32 inflate_blocks_free(inflate_blocks_state* s, Unpack* z);                                    /* 7F2F1210 */

struct inflate_codes_state* inflate_codes_new(u32 bl, u32 bd, inflate_huft* tl, inflate_huft* td, Unpack* z);   /* 7F2F1238 */
s32 inflate_codes(inflate_blocks_state* s, Unpack* z, s32 r);                                   /* 7F2F1260 */
void inflate_codes_free(struct inflate_codes_state* c, Unpack* z);                              /* 7F2F1B94  nothing to do */

s32 inflate_fast(u32 bl, u32 bd, inflate_huft* tl, inflate_huft* td, inflate_blocks_state* s, Unpack* z);       /* 7F2F1B98 */
s32 inflate_flush(inflate_blocks_state* s, Unpack* z, s32 r);                                   /* 7F2F2ECC */

/* inflate_trees.c's and others' masks for the lower bits */
extern u32 inflate_mask[17];        /* 7F487B30 */

/* the next piece of the caller's memory */
#define TAKE(z, to, type, size) { to = (type)(z)->mData; (z)->mData = (u8*)(z)->mData + (size); }

/* update pointers and return */
#define UPDBITS { s->bitb = b; s->bitk = k; }
#define UPDIN { z->mFromLeft = n; z->mFromDone += p - z->mFrom; z->mFrom = p; }
#define UPDOUT { s->write = q; }
#define UPDATE { UPDBITS UPDIN UPDOUT }
#define LEAVE { UPDATE return inflate_flush(s, z, r); }
/* get bytes and bits */
#define LOADIN { p = z->mFrom; n = z->mFromLeft; b = s->bitb; k = s->bitk; }
#define NEEDBYTE { if (n) r = Z_OK; else LEAVE }
#define NEXTBYTE (n--, *p++)
#define NEEDBITS(j) { while (k < (j)) { NEEDBYTE; b |= ((u32)NEXTBYTE) << k; k += 8; } }
#define DUMPBITS(j) { b >>= (j); k -= (j); }
/* output bytes */
#define WAVAIL (u32)(q < s->read ? s->read - q - 1 : s->end - q)
#define LOADOUT { q = s->write; m = (u32)WAVAIL; }
#define WRAP { if (q == s->end && s->read != s->window) { q = s->window; m = (u32)WAVAIL; } }
#define FLUSH { UPDOUT r = inflate_flush(s, z, r); LOADOUT }
#define NEEDOUT { if (m == 0) { WRAP if (m == 0) { FLUSH WRAP if (m == 0) LEAVE } } r = Z_OK; }
#define OUTBYTE(a) { *q++ = (u8)(a); m--; }
/* load local pointers */
#define LOAD { LOADIN LOADOUT }

#endif
