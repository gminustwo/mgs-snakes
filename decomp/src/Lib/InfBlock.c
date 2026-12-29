#include "Lib/Zlib.h"

/* infblock.c -- interpret and process block types to last block
 * Copyright (C) 1995-1998 Mark Adler
 * For conditions of distribution and use, see copyright notice in Lib/Zlib.h; altered for this project */

/* Table for deflate from PKZIP's appnote.txt: order of the bit length code lengths */
static const u32 border[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

void inflate_blocks_reset(inflate_blocks_state* s, Unpack* z, u32* c) {
    if (c != NULL) {
        *c = s->check;
    }
    if (s->mode == CODES) {
        inflate_codes_free(s->sub.decode.codes, z);
    }
    s->mode = TYPE;
    s->bitk = 0;
    s->bitb = 0;
    s->read = s->write = s->window;
    if (s->checkfn != NULL) {
        z->mCheck = s->check = (*s->checkfn)(0L, NULL, 0);
    }
}

inflate_blocks_state* inflate_blocks_new(Unpack* z, check_func c, u32 w) {
    inflate_blocks_state* s;

    TAKE(z, s, inflate_blocks_state*, sizeof(inflate_blocks_state));
    TAKE(z, s->hufts, inflate_huft*, MANY * sizeof(inflate_huft));
    TAKE(z, s->window, u8*, w);
    s->end = s->window + w;
    s->checkfn = c;
    s->mode = TYPE;
    inflate_blocks_reset(s, z, NULL);
    return s;
}

s32 inflate_blocks(inflate_blocks_state* s, Unpack* z, s32 r) {
    u32 t;                          /* temporary storage */
    u32 b;                          /* bit buffer */
    u32 k;                          /* bits in bit buffer */
    u8* p;                          /* input data pointer */
    u32 n;                          /* bytes available there */
    u8* q;                          /* output window write pointer */
    u32 m;                          /* bytes to end of window or read pointer */

    /* copy input/output information to locals (UPDATE macro restores) */
    LOAD

    /* process input based on current state */
    while (1) switch (s->mode) {
    case TYPE:
        NEEDBITS(3)
        t = (u32)b & 7;
        s->last = t & 1;
        switch (t >> 1) {
        case 0:                     /* stored */
            DUMPBITS(3)
            t = k & 7;              /* go to byte boundary */
            DUMPBITS(t)
            s->mode = LENS;         /* get length of stored block */
            break;
        case 1:                     /* fixed */
            {
                u32 bl, bd;
                inflate_huft *tl, *td;

                inflate_trees_fixed(&bl, &bd, &tl, &td, z);
                s->sub.decode.codes = inflate_codes_new(bl, bd, tl, td, z);
                if (s->sub.decode.codes == NULL) {
                    r = Z_MEM_ERROR;
                    LEAVE
                }
            }
            DUMPBITS(3)
            s->mode = CODES;
            break;
        case 2:                     /* dynamic */
            DUMPBITS(3)
            s->mode = TABLE;
            break;
        case 3:                     /* illegal */
            DUMPBITS(3)
            s->mode = BAD;
            z->mMessage = "invalid block type";
            r = Z_DATA_ERROR;
            LEAVE
        }
        break;
    case LENS:
        NEEDBITS(32)
        if ((((~b) >> 16) & 0xFFFF) != (b & 0xFFFF)) {
            s->mode = BAD;
            z->mMessage = "invalid stored block lengths";
            r = Z_DATA_ERROR;
            LEAVE
        }
        s->sub.left = (u32)b & 0xFFFF;
        b = k = 0;                  /* dump bits */
        s->mode = s->sub.left ? STORED : (s->last ? DRY : TYPE);
        break;
    case STORED:
        if (n == 0)
            LEAVE
        NEEDOUT
        t = s->sub.left;
        if (t > n) t = n;
        if (t > m) t = m;
        memcpy(q, p, t);
        p += t;
        n -= t;
        q += t;
        m -= t;
        if ((s->sub.left -= t) != 0)
            break;
        s->mode = s->last ? DRY : TYPE;
        break;
    case TABLE:
        NEEDBITS(14)
        s->sub.trees.table = t = (u32)b & 0x3FFF;
        if ((t & 0x1F) > 29 || ((t >> 5) & 0x1F) > 29) {
            s->mode = BAD;
            z->mMessage = "too many length or distance symbols";
            r = Z_DATA_ERROR;
            LEAVE
        }
        s->sub.trees.blens = z->mData;      /* free until the next block */
        DUMPBITS(14)
        s->sub.trees.index = 0;
        s->mode = BTREE;
    case BTREE:
        while (s->sub.trees.index < 4 + (s->sub.trees.table >> 10)) {
            NEEDBITS(3)
            s->sub.trees.blens[border[s->sub.trees.index++]] = (u32)b & 7;
            DUMPBITS(3)
        }
        while (s->sub.trees.index < 19)
            s->sub.trees.blens[border[s->sub.trees.index++]] = 0;
        s->sub.trees.bb = 7;
        t = inflate_trees_bits(s->sub.trees.blens, &s->sub.trees.bb, &s->sub.trees.tb, s->hufts, z);
        if (t != Z_OK) {
            r = t;
            if (r == Z_DATA_ERROR)
                s->mode = BAD;
            LEAVE
        }
        s->sub.trees.index = 0;
        s->mode = DTREE;
    case DTREE:
        while (t = s->sub.trees.table, s->sub.trees.index < 258 + (t & 0x1F) + ((t >> 5) & 0x1F)) {
            inflate_huft* h;
            u32 i, j, c;

            t = s->sub.trees.bb;
            NEEDBITS(t)
            h = s->sub.trees.tb + ((u32)b & inflate_mask[t]);
            t = h->bits;
            c = h->base;
            if (c < 16) {
                DUMPBITS(t)
                s->sub.trees.blens[s->sub.trees.index++] = c;
            } else {                /* c == 16..18 */
                i = c == 18 ? 7 : c - 14;
                j = c == 18 ? 11 : 3;
                NEEDBITS(t + i)
                DUMPBITS(t)
                j += (u32)b & inflate_mask[i];
                DUMPBITS(i)
                i = s->sub.trees.index;
                t = s->sub.trees.table;
                if (i + j > 258 + (t & 0x1F) + ((t >> 5) & 0x1F) || (c == 16 && i < 1)) {
                    s->mode = BAD;
                    z->mMessage = "invalid bit length repeat";
                    r = Z_DATA_ERROR;
                    LEAVE
                }
                c = c == 16 ? s->sub.trees.blens[i - 1] : 0;
                do {
                    s->sub.trees.blens[i++] = c;
                } while (--j);
                s->sub.trees.index = i;
            }
        }
        s->sub.trees.tb = NULL;
        {
            u32 bl, bd;
            inflate_huft *tl, *td;
            struct inflate_codes_state* c;

            bl = 9;                 /* must be <= 9 for lookahead assumptions */
            bd = 6;                 /* must be <= 9 for lookahead assumptions */
            t = s->sub.trees.table;
            t = inflate_trees_dynamic(257 + (t & 0x1F), 1 + ((t >> 5) & 0x1F), s->sub.trees.blens, &bl, &bd, &tl, &td, s->hufts, z);
            if (t != Z_OK) {
                if (t == (u32)Z_DATA_ERROR)
                    s->mode = BAD;
                r = t;
                LEAVE
            }
            if ((c = inflate_codes_new(bl, bd, tl, td, z)) == NULL) {
                r = Z_MEM_ERROR;
                LEAVE
            }
            s->sub.decode.codes = c;
        }
        s->mode = CODES;
    case CODES:
        UPDATE
        if ((r = inflate_codes(s, z, r)) != Z_STREAM_END)
            return inflate_flush(s, z, r);
        r = Z_OK;
        inflate_codes_free(s->sub.decode.codes, z);
        LOAD
        if (!s->last) {
            s->mode = TYPE;
            break;
        }
        s->mode = DRY;
    case DRY:
        FLUSH
        if (s->read != s->write)
            LEAVE
        s->mode = DONE;
    case DONE:
        r = Z_STREAM_END;
        LEAVE
    case BAD:
        r = Z_DATA_ERROR;
        LEAVE
    default:
        r = Z_STREAM_ERROR;
        LEAVE
    }
}

s32 inflate_blocks_free(inflate_blocks_state* s, Unpack* z) {
    inflate_blocks_reset(s, z, NULL);
    return Z_OK;
}
