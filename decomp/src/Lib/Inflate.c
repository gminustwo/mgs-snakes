#include "Lib/Zlib.h"

/* inflate.c -- zlib interface to inflate modules
 * Copyright (C) 1995-1998 Mark Adler
 * For conditions of distribution and use, see copyright notice in Lib/Zlib.h; altered for this project */

/* inflate_mode */
enum {
    METHOD,                         /* waiting for method byte */
    FLAG,                           /* waiting for flag byte */
    DICT4,                          /* four dictionary check bytes to go */
    DICT3,                          /* three */
    DICT2,                          /* two */
    DICT1,                          /* one */
    DICT0,                          /* waiting for inflateSetDictionary */
    BLOCKS,                         /* decompressing blocks */
    CHECK4,                         /* four check bytes to go */
    CHECK3,                         /* three */
    CHECK2,                         /* two */
    CHECK1,                         /* one */
    ALLDONE,                        /* finished check, done; zlib's DONE */
    WRONG                           /* got an error--stay here; zlib's BAD */
};

typedef struct internal_state {
    u8 mode;                        /* 0x00 */
    union {
        u32 method;                 /* 0x04  if FLAG, method byte */
        struct {
            u32 was;                /* 0x04  computed check value */
            u32 need;               /* 0x08  stream check value */
        } check;                    /*       if CHECK, check values to compare */
        u32 marker;                 /* 0x04  if BAD, inflateSync's marker bytes count */
    } sub;
    s32 nowrap;                     /* 0x0C  flag for no wrapper */
    u32 wbits;                      /* 0x10  log2(window size)  (8..15, defaults to 15) */
    inflate_blocks_state* blocks;   /* 0x14 */
} internal_state;
CHECK_SIZEOF(internal_state, 0x18);

#define STATE(z) ((internal_state*)(z)->mState)

s32 inflateReset(Unpack* z) {
    if (z == NULL || z->mState == NULL) {
        return Z_STREAM_ERROR;
    }
    z->mFromDone = z->mToDone = 0;
    z->mMessage = NULL;
    STATE(z)->mode = STATE(z)->nowrap ? BLOCKS : METHOD;
    inflate_blocks_reset(STATE(z)->blocks, z, NULL);
    return Z_OK;
}

s32 inflateEnd(Unpack* z) {
    if (STATE(z)->blocks != NULL) {
        inflate_blocks_free(STATE(z)->blocks, z);
    }
    z->mState = NULL;
    return Z_OK;
}

s32 inflateInit2_(Unpack* z, s32 w, const char* version, s32 stream_size) {
    if (version == NULL || version[0] != ZLIB_VERSION[0] || stream_size != sizeof(Unpack)) {
        return Z_VERSION_ERROR;
    }

    /* initialize state */
    if (z == NULL) {
        return Z_STREAM_ERROR;
    }
    z->mMessage = NULL;
    TAKE(z, z->mState, void*, sizeof(internal_state));
    STATE(z)->blocks = NULL;

    /* handle undocumented nowrap option (no zlib header or check) */
    STATE(z)->nowrap = 0;
    if (w < 0) {
        w = -w;
        STATE(z)->nowrap = 1;
    }

    /* set window size */
    if (w < 8 || w > 15) {
        inflateEnd(z);
        return Z_STREAM_ERROR;
    }
    STATE(z)->wbits = (u32)w;

    /* create inflate_blocks state */
    if ((STATE(z)->blocks = inflate_blocks_new(z, STATE(z)->nowrap ? NULL : adler32, (u32)1 << w)) == NULL) {
        inflateEnd(z);
        return Z_MEM_ERROR;
    }

    /* reset state */
    inflateReset(z);
    return Z_OK;
}

s32 inflateInit_(Unpack* z, const char* version, s32 stream_size) {
    return inflateInit2_(z, MAX_WBITS, version, stream_size);
}

#undef NEEDBYTE
#undef NEXTBYTE
#define NEEDBYTE { if (z->mFromLeft == 0) return r; r = f; }
#define NEXTBYTE (z->mFromLeft--, z->mFromDone++, *z->mFrom++)

s32 inflate(Unpack* z, s32 f) {
    s32 r;
    u32 b;

    if (z == NULL || z->mState == NULL || z->mFrom == NULL) {
        return Z_STREAM_ERROR;
    }
    f = f == Z_FINISH ? Z_BUF_ERROR : Z_OK;
    r = Z_BUF_ERROR;
    while (1) switch (STATE(z)->mode) {
    case METHOD:
        NEEDBYTE
        if (((STATE(z)->sub.method = NEXTBYTE) & 0xF) != Z_DEFLATED) {
            STATE(z)->mode = WRONG;
            z->mMessage = "unknown compression method";
            STATE(z)->sub.marker = 5;       /* can't try inflateSync */
            break;
        }
        if ((STATE(z)->sub.method >> 4) + 8 > STATE(z)->wbits) {
            STATE(z)->mode = WRONG;
            z->mMessage = "invalid window size";
            STATE(z)->sub.marker = 5;       /* can't try inflateSync */
            break;
        }
        STATE(z)->mode = FLAG;
    case FLAG:
        NEEDBYTE
        b = NEXTBYTE;
        if (((STATE(z)->sub.method << 8) + b) % 31) {
            STATE(z)->mode = WRONG;
            z->mMessage = "incorrect header check";
            STATE(z)->sub.marker = 5;       /* can't try inflateSync */
            break;
        }
        if (!(b & PRESET_DICT)) {
            STATE(z)->mode = BLOCKS;
            break;
        }
        STATE(z)->mode = DICT4;
    case DICT4:
        NEEDBYTE
        STATE(z)->sub.check.need = (u32)NEXTBYTE << 24;
        STATE(z)->mode = DICT3;
    case DICT3:
        NEEDBYTE
        STATE(z)->sub.check.need += (u32)NEXTBYTE << 16;
        STATE(z)->mode = DICT2;
    case DICT2:
        NEEDBYTE
        STATE(z)->sub.check.need += (u32)NEXTBYTE << 8;
        STATE(z)->mode = DICT1;
    case DICT1:
        NEEDBYTE
        STATE(z)->sub.check.need += (u32)NEXTBYTE;
        z->mCheck = STATE(z)->sub.check.need;
        STATE(z)->mode = DICT0;
        return Z_NEED_DICT;
    case DICT0:
        STATE(z)->mode = WRONG;
        z->mMessage = "need dictionary";
        STATE(z)->sub.marker = 0;           /* can try inflateSync */
        return Z_STREAM_ERROR;
    case BLOCKS:
        r = inflate_blocks(STATE(z)->blocks, z, r);
        if (r == Z_DATA_ERROR) {
            STATE(z)->mode = WRONG;
            STATE(z)->sub.marker = 0;       /* can try inflateSync */
            break;
        }
        if (r == Z_OK) {
            r = f;
        }
        if (r != Z_STREAM_END) {
            return r;
        }
        r = f;
        inflate_blocks_reset(STATE(z)->blocks, z, &STATE(z)->sub.check.was);
        if (STATE(z)->nowrap) {
            STATE(z)->mode = ALLDONE;
            break;
        }
        STATE(z)->mode = CHECK4;
    case CHECK4:
        NEEDBYTE
        STATE(z)->sub.check.need = (u32)NEXTBYTE << 24;
        STATE(z)->mode = CHECK3;
    case CHECK3:
        NEEDBYTE
        STATE(z)->sub.check.need += (u32)NEXTBYTE << 16;
        STATE(z)->mode = CHECK2;
    case CHECK2:
        NEEDBYTE
        STATE(z)->sub.check.need += (u32)NEXTBYTE << 8;
        STATE(z)->mode = CHECK1;
    case CHECK1:
        NEEDBYTE
        STATE(z)->sub.check.need += (u32)NEXTBYTE;
        if (STATE(z)->sub.check.was != STATE(z)->sub.check.need) {
            STATE(z)->mode = WRONG;
            z->mMessage = "incorrect data check";
            STATE(z)->sub.marker = 5;       /* can't try inflateSync */
            break;
        }
        STATE(z)->mode = ALLDONE;
    case ALLDONE:
        return Z_STREAM_END;
    case WRONG:
        return Z_DATA_ERROR;
    default:
        return Z_STREAM_ERROR;
    }
}
