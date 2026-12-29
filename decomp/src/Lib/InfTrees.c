#include "Lib/Zlib.h"
#include "Lib/InfFixed.h"

/* inftrees.c -- generate Huffman trees for efficient decoding
 * Copyright (C) 1995-1998 Mark Adler
 * For conditions of distribution and use, see copyright notice in Lib/Zlib.h; altered for this project */

/* Tables for deflate from PKZIP's appnote.txt. */
static const u32 cplens[31] = {     /* Copy lengths for literal codes 257..285 */
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258, 0, 0
};
/* see note #13 above about 258 */
static const u32 cplext[31] = {     /* Extra bits for literal codes 257..285 */
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0, 112, 112     /* 112==invalid */
};
static const u32 cpdist[30] = {     /* Copy offsets for distance codes 0..29 */
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
    8193, 12289, 16385, 24577
};
static const u32 cpdext[30] = {     /* Extra bits for distance codes */
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
};

/* If BMAX needs to be larger than 16, then h and x[] should be uLong. */
#define BMAX 15                     /* maximum bit length of any code */

/* Given a list of code lengths and a maximum table size, make a set of tables to decode that set of codes. Return Z_OK on success,
   Z_BUF_ERROR if the given code set is incomplete (the tables are still built in this case), Z_DATA_ERROR if the input is invalid (an
   over-subscribed set of lengths), or Z_MEM_ERROR if not enough memory.
   b: code lengths in bits (all assumed <= BMAX); n: number of codes (assumed <= 288); s: number of simple-valued codes (0..s-1);
   d: list of base values for non-simple codes; e: list of extra bits for non-simple codes; t: result: starting table; m: maximum
   lookup bits, returns actual; hp: space for trees; hn: hufts used in space; v: working area: values in order of bit length */
static s32 huft_build(u32* b, u32 n, u32 s, const u32* d, const u32* e, inflate_huft** t, u32* m, inflate_huft* hp, u32* hn, u32* v) {
    u32 a;                          /* counter for codes of length k */
    u32 c[BMAX + 1];                /* bit length count table */
    u32 f;                          /* i repeats in table every f entries */
    s32 g;                          /* maximum code length */
    s32 h;                          /* table level */
    u32 i;                          /* counter, current code */
    u32 j;                          /* counter */
    s32 k;                          /* number of bits in current code */
    s32 l;                          /* bits per table (returned in m) */
    u32 mask;                       /* (1 << w) - 1, to avoid cc -O bug on HP */
    u32* p;                         /* pointer into c[], b[], or v[] */
    inflate_huft* q;                /* points to current table */
    struct inflate_huft r;          /* table entry for structure assignment */
    inflate_huft* u[BMAX];          /* table stack */
    s32 w;                          /* bits before this table == (l * h) */
    u32 x[BMAX + 1];                /* bit offsets, then code stack */
    u32* xp;                        /* pointer into x */
    s32 y;                          /* number of dummy codes added */
    u32 z;                          /* number of entries in current table */

    /* Generate counts for each bit length */
    p = c;
#define C0 *p++ = 0;
#define C2 C0 C0 C0 C0
#define C4 C2 C2 C2 C2
    C4                              /* clear c[]--assume BMAX+1 is 16 */
    p = b;
    i = n;
    do {
        c[*p++]++;                  /* assume all entries <= BMAX */
    } while (--i);
    if (c[0] == n) {                /* null input--all zero length codes */
        *t = NULL;
        *m = 0;
        return Z_OK;
    }

    /* Find minimum and maximum length, bound *m by those */
    l = *m;
    for (j = 1; j <= BMAX; j++)
        if (c[j])
            break;
    k = j;                          /* minimum code length */
    if ((u32)l < j)
        l = j;
    for (i = BMAX; i; i--)
        if (c[i])
            break;
    g = i;                          /* maximum code length */
    if ((u32)l > i)
        l = i;
    *m = l;

    /* Adjust last length count to fill out codes, if needed */
    for (y = 1 << j; j < i; j++, y <<= 1)
        if ((y -= c[j]) < 0)
            return Z_DATA_ERROR;
    if ((y -= c[i]) < 0)
        return Z_DATA_ERROR;
    c[i] += y;

    /* Generate starting offsets into the value table for each length */
    x[1] = j = 0;
    p = c + 1;
    xp = x + 2;
    while (--i) {                   /* note that i == g from above */
        *xp++ = (j += *p++);
    }

    /* Make a table of values in order of bit lengths */
    p = b;
    i = 0;
    do {
        if ((j = *p++) != 0)
            v[x[j]++] = i;
    } while (++i < n);
    n = x[g];                       /* set n to length of v */

    /* Generate the Huffman codes and for each, make the table entries */
    x[0] = i = 0;                   /* first Huffman code is zero */
    p = v;                          /* grab values in bit order */
    h = -1;                         /* no tables yet--level -1 */
    w = -l;                         /* bits decoded == (l * h) */
    u[0] = NULL;                    /* just to keep compilers happy */
    q = NULL;                       /* ditto */
    z = 0;                          /* ditto */

    /* go through the bit lengths (k already is bits in shortest code) */
    for (; k <= g; k++) {
        a = c[k];
        while (a--) {
            /* here i is the Huffman code of length k bits for value *p */
            /* make tables up to required level */
            while (k > w + l) {
                h++;
                w += l;             /* previous table always l bits */

                /* compute minimum size table less than or equal to l bits */
                z = g - w;
                z = z > (u32)l ? l : z;             /* table size upper limit */
                if ((f = 1 << (j = k - w)) > a + 1) {   /* try a k-w bit table */
                                                    /* too few codes for k-w bit table */
                    f -= a + 1;                     /* deduct codes from patterns left */
                    xp = c + k;
                    if (j < z)
                        while (++j < z) {           /* try smaller tables up to z bits */
                            if ((f <<= 1) <= *++xp)
                                break;              /* enough codes to use up j bits */
                            f -= *xp;               /* else deduct codes from patterns */
                        }
                }
                z = 1 << j;                         /* table entries for j-bit table */

                /* allocate new table */
                if (*hn + z > MANY)                 /* (note: doesn't matter for fixed) */
                    return Z_MEM_ERROR;             /* not enough memory */
                u[h] = q = hp + *hn;
                *hn += z;

                /* connect to last table, if there is one */
                if (h) {
                    x[h] = i;                       /* save pattern for backing up */
                    r.bits = (u8)l;                 /* bits to dump before this table */
                    r.exop = (u8)j;                 /* bits in this table */
                    j = i >> (w - l);
                    r.base = (u32)(q - u[h - 1] - j);   /* offset to this table */
                    u[h - 1][j] = r;                /* connect to last table */
                } else
                    *t = q;                         /* first table is returned result */
            }

            /* set up table entry in r */
            r.bits = (u8)(k - w);
            if (p >= v + n)
                r.exop = 128 + 64;                  /* out of values--invalid code */
            else if (*p < s) {
                r.exop = (u8)(*p < 256 ? 0 : 32 + 64);  /* 256 is end-of-block */
                r.base = *p++;                      /* simple code is just the value */
            } else {
                r.exop = (u8)(e[*p - s] + 16 + 64); /* non-simple--look up in lists */
                r.base = d[*p++ - s];
            }

            /* fill code-like entries with r */
            f = 1 << (k - w);
            for (j = i >> w; j < z; j += f)
                q[j] = r;

            /* backwards increment the k-bit code i */
            for (j = 1 << (k - 1); i & j; j >>= 1)
                i ^= j;
            i ^= j;

            /* backup over finished tables */
            mask = (1 << w) - 1;                    /* needed on HP, cc -O bug */
            while ((i & mask) != x[h]) {
                h--;                                /* don't need to update q */
                w -= l;
                mask = (1 << w) - 1;
            }
        }
    }

    /* Return Z_BUF_ERROR if we were given an incomplete table */
    return y != 0 && g != 1 ? Z_BUF_ERROR : Z_OK;
}

/* c: 19 code lengths; bb: bits tree desired/actual depth; tb: bits tree result; hp: space for trees */
s32 inflate_trees_bits(u32* c, u32* bb, inflate_huft** tb, inflate_huft* hp, Unpack* z) {
    s32 r;
    u32 hn = 0;                     /* hufts used in space */
    u32 v[19];                      /* work area for huft_build */

    r = huft_build(c, 19, 19, NULL, NULL, tb, bb, hp, &hn, v);
    if (r == Z_DATA_ERROR)
        z->mMessage = "oversubscribed dynamic bit lengths tree";
    else if (r == Z_BUF_ERROR || *bb == 0) {
        z->mMessage = "incomplete dynamic bit lengths tree";
        r = Z_DATA_ERROR;
    }
    return r;
}

/* nl: number of literal/length codes; nd: number of distance codes; c: that many (total) code lengths; bl, bd: literal and distance
   desired/actual bit depth; tl, td: the resulting trees */
s32 inflate_trees_dynamic(u32 nl, u32 nd, u32* c, u32* bl, u32* bd, inflate_huft** tl, inflate_huft** td, inflate_huft* hp, Unpack* z) {
    s32 r;
    u32 hn = 0;                     /* hufts used in space */
    u32 v[288];                     /* work area for huft_build */

    /* build literal/length tree */
    r = huft_build(c, nl, 257, cplens, cplext, tl, bl, hp, &hn, v);
    if (r != Z_OK || *bl == 0) {
        if (r == Z_DATA_ERROR)
            z->mMessage = "oversubscribed literal/length tree";
        else if (r != Z_MEM_ERROR) {
            z->mMessage = "incomplete literal/length tree";
            r = Z_DATA_ERROR;
        }
        return r;
    }

    /* build distance tree */
    r = huft_build(c + nl, nd, 0, cpdist, cpdext, td, bd, hp, &hn, v);
    if (r != Z_OK || (*bd == 0 && nl > 257)) {
        if (r == Z_DATA_ERROR)
            z->mMessage = "oversubscribed distance tree";
        else if (r == Z_BUF_ERROR) {
            z->mMessage = "incomplete distance tree";
            r = Z_DATA_ERROR;
        } else if (r != Z_MEM_ERROR) {
            z->mMessage = "empty distance tree with lengths";
            r = Z_DATA_ERROR;
        }
        return r;
    }
    return Z_OK;
}

s32 inflate_trees_fixed(u32* bl, u32* bd, inflate_huft** tl, inflate_huft** td, Unpack* z) {
    *bl = fixed_bl;
    *bd = fixed_bd;
    *tl = fixed_tl;
    *td = fixed_td;
    return Z_OK;
}
