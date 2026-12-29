#include "Lib/Zlib.h"

/* infutil.c -- data and routines common to blocks and codes
 * Copyright (C) 1995-1998 Mark Adler
 * For conditions of distribution and use, see copyright notice in Lib/Zlib.h; altered for this project */

/* And'ing with mask[n] masks the lower n bits */
u32 inflate_mask[17] = {
    0x0000,
    0x0001, 0x0003, 0x0007, 0x000F, 0x001F, 0x003F, 0x007F, 0x00FF,
    0x01FF, 0x03FF, 0x07FF, 0x0FFF, 0x1FFF, 0x3FFF, 0x7FFF, 0xFFFF
};

/* copy as much as possible from the sliding window to the output area */
s32 inflate_flush(inflate_blocks_state* s, Unpack* z, s32 r) {
    u32 n;
    u8* p;
    u8* q;

    /* local copies of source and destination pointers */
    p = z->mTo;
    q = s->read;

    /* compute number of bytes to copy as far as end of window */
    n = (u32)((q <= s->write ? s->write : s->end) - q);
    if (n > z->mToLeft) n = z->mToLeft;
    if (n && r == Z_BUF_ERROR) r = Z_OK;

    /* update counters */
    z->mToLeft -= n;
    z->mToDone += n;

    /* update check information */
    if (s->checkfn != NULL)
        z->mCheck = s->check = (*s->checkfn)(s->check, q, n);

    /* copy as far as end of window */
    memcpy(p, q, n);
    p += n;
    q += n;

    /* see if more to copy at beginning of window */
    if (q == s->end) {
        /* wrap pointers */
        q = s->window;
        if (s->write == s->end)
            s->write = s->window;

        /* compute bytes to copy */
        n = (u32)(s->write - q);
        if (n > z->mToLeft) n = z->mToLeft;
        if (n && r == Z_BUF_ERROR) r = Z_OK;

        /* update counters */
        z->mToLeft -= n;
        z->mToDone += n;

        /* update check information */
        if (s->checkfn != NULL)
            z->mCheck = s->check = (*s->checkfn)(s->check, q, n);

        /* copy */
        memcpy(p, q, n);
        p += n;
        q += n;
    }

    /* update pointers */
    z->mTo = p;
    s->read = q;

    /* done */
    return r;
}
