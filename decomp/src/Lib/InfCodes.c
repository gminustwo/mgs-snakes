#include "Lib/Zlib.h"

/* infcodes.c -- process literals and length/distance pairs
 * Copyright (C) 1995-1998 Mark Adler
 * For conditions of distribution and use, see copyright notice in Lib/Zlib.h; altered for this project */

/* inflate_codes_mode; waiting for "i:"=input, "o:"=output, "x:"=nothing */
enum {
    START,                          /* x: set up for LEN */
    LEN,                            /* i: get length/literal/eob next */
    LENEXT,                         /* i: getting length extra (have base) */
    DIST,                           /* i: get distance next */
    DISTEXT,                        /* i: getting distance extra */
    COPY,                           /* o: copying bytes in window, waiting for space */
    LIT,                            /* o: got literal, waiting for output space */
    WASH,                           /* o: got eob, possibly still output waiting */
    END,                            /* x: got eob and all data flushed */
    BADCODE                         /* x: got error */
};

typedef struct inflate_codes_state {
    u8 mode;                        /* 0x00 */
    u32 len;                        /* 0x04 */
    union {
        struct {
            inflate_huft* tree;     /* 0x08  pointer into tree */
            u32 need;               /* 0x0C  bits needed */
        } code;                     /*       if LEN or DIST, where in tree */
        u32 lit;                    /* 0x08  if LIT, literal */
        struct {
            u32 get;                /* 0x08  bits to get for extra */
            u32 dist;               /* 0x0C  distance back to copy from */
        } copy;                     /*       if EXT or COPY, where and how much */
    } sub;
    u8 lbits;                       /* 0x10  ltree bits decoded per branch */
    u8 dbits;                       /* 0x11  dtree bits decoder per branch */
    inflate_huft* ltree;            /* 0x14  literal/length/eob tree */
    inflate_huft* dtree;            /* 0x18  distance tree */
} inflate_codes_state;
CHECK_SIZEOF(inflate_codes_state, 0x1C);

static inflate_codes_state sCodes;

inflate_codes_state* inflate_codes_new(u32 bl, u32 bd, inflate_huft* tl, inflate_huft* td, Unpack* z) {
    inflate_codes_state* c = &sCodes;

    c->mode = START;
    c->lbits = (u8)bl;
    c->dbits = (u8)bd;
    c->ltree = tl;
    c->dtree = td;
    return c;
}

s32 inflate_codes(inflate_blocks_state* s, Unpack* z, s32 r) {
    u32 j;                          /* temporary storage */
    inflate_huft* t;                /* temporary pointer */
    u32 e;                          /* extra bits or operation */
    u32 b;                          /* bit buffer */
    u32 k;                          /* bits in bit buffer */
    u8* p;                          /* input data pointer */
    u32 n;                          /* bytes available there */
    u8* q;                          /* output window write pointer */
    u32 m;                          /* bytes to end of window or read pointer */
    u8* f;                          /* pointer to copy strings from */
    inflate_codes_state* c = s->sub.decode.codes;   /* codes state */

    /* copy input/output information to locals (UPDATE macro restores) */
    LOAD

    /* process input and output based on current state */
    while (1) switch (c->mode) {
    case START:
        if (m >= 258 && n >= 10) {
            UPDATE
            r = inflate_fast(c->lbits, c->dbits, c->ltree, c->dtree, s, z);
            LOAD
            if (r != Z_OK) {
                c->mode = r == Z_STREAM_END ? WASH : BADCODE;
                break;
            }
        }
        c->sub.code.need = c->lbits;
        c->sub.code.tree = c->ltree;
        c->mode = LEN;
    case LEN:
        j = c->sub.code.need;
        NEEDBITS(j)
        t = c->sub.code.tree + ((u32)b & inflate_mask[j]);
        DUMPBITS(t->bits)
        e = (u32)(t->exop);
        if (e == 0) {               /* literal */
            c->sub.lit = t->base;
            c->mode = LIT;
            break;
        }
        if (e & 16) {               /* length */
            c->sub.copy.get = e & 15;
            c->len = t->base;
            c->mode = LENEXT;
            break;
        }
        if ((e & 64) == 0) {        /* next table */
            c->sub.code.need = e;
            c->sub.code.tree = t + t->base;
            break;
        }
        if (e & 32) {               /* end of block */
            c->mode = WASH;
            break;
        }
        c->mode = BADCODE;          /* invalid code */
        z->mMessage = "invalid literal/length code";
        r = Z_DATA_ERROR;
        LEAVE
    case LENEXT:
        j = c->sub.copy.get;
        NEEDBITS(j)
        c->len += (u32)b & inflate_mask[j];
        DUMPBITS(j)
        c->sub.code.need = c->dbits;
        c->sub.code.tree = c->dtree;
        c->mode = DIST;
    case DIST:
        j = c->sub.code.need;
        NEEDBITS(j)
        t = c->sub.code.tree + ((u32)b & inflate_mask[j]);
        DUMPBITS(t->bits)
        e = (u32)(t->exop);
        if (e & 16) {               /* distance */
            c->sub.copy.get = e & 15;
            c->sub.copy.dist = t->base;
            c->mode = DISTEXT;
            break;
        }
        if ((e & 64) == 0) {        /* next table */
            c->sub.code.need = e;
            c->sub.code.tree = t + t->base;
            break;
        }
        c->mode = BADCODE;          /* invalid code */
        z->mMessage = "invalid distance code";
        r = Z_DATA_ERROR;
        LEAVE
    case DISTEXT:
        j = c->sub.copy.get;
        NEEDBITS(j)
        c->sub.copy.dist += (u32)b & inflate_mask[j];
        DUMPBITS(j)
        c->mode = COPY;
    case COPY:
        f = (u32)(q - s->window) < c->sub.copy.dist ? s->end - (c->sub.copy.dist - (q - s->window)) : q - c->sub.copy.dist;
        while (c->len) {
            NEEDOUT
            OUTBYTE(*f++)
            if (f == s->end)
                f = s->window;
            c->len--;
        }
        c->mode = START;
        break;
    case LIT:
        NEEDOUT
        OUTBYTE(c->sub.lit)
        c->mode = START;
        break;
    case WASH:
        if (k > 7) {                /* return unused byte, if any */
            k -= 8;
            n++;
            p--;                    /* can always return one */
        }
        FLUSH
        if (s->read != s->write)
            LEAVE
        c->mode = END;
    case END:
        r = Z_STREAM_END;
        LEAVE
    case BADCODE:                   /* x: got error */
        r = Z_DATA_ERROR;
        LEAVE
    default:
        r = Z_STREAM_ERROR;
        LEAVE
    }
}

void inflate_codes_free(inflate_codes_state* c, Unpack* z) {
}
