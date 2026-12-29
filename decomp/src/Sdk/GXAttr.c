#include "Sdk/GXCommand.h"

/* What the vertices consist of, and where the chip finds their parts. */

/* the parts of a vertex, in the order in which they are sent */
enum {
    kMatrixPosition = 0,
    kMatrixTex0 = 1,                    /* to 8 */
    kPosition = 9,
    kNormal = 10,
    kColor0 = 11,
    kColor1 = 12,
    kTex0 = 13,                         /* to 20 */
    kNormals = 25,                      /* the normal and two more across it */
    kListEnd = 0xFF
};

typedef struct VertexPart {
    s32 mAttribute, mType;
} VertexPart;

/* How a part is sent: 0 not at all, 1 itself, 2 and 3 as an index of one or two bytes. */
#define SET_PART(attribute, type)                                                   \
    switch (attribute) {                                                            \
    case kMatrixPosition: SetBits(gGx->mVertexLow, 1, 0, type); break;              \
    case kMatrixTex0: SetBits(gGx->mVertexLow, 1, 1, type); break;                  \
    case kMatrixTex0 + 1: SetBits(gGx->mVertexLow, 1, 2, type); break;              \
    case kMatrixTex0 + 2: SetBits(gGx->mVertexLow, 1, 3, type); break;              \
    case kMatrixTex0 + 3: SetBits(gGx->mVertexLow, 1, 4, type); break;              \
    case kMatrixTex0 + 4: SetBits(gGx->mVertexLow, 1, 5, type); break;              \
    case kMatrixTex0 + 5: SetBits(gGx->mVertexLow, 1, 6, type); break;              \
    case kMatrixTex0 + 6: SetBits(gGx->mVertexLow, 1, 7, type); break;              \
    case kMatrixTex0 + 7: SetBits(gGx->mVertexLow, 1, 8, type); break;              \
    case kPosition: SetBits(gGx->mVertexLow, 2, 9, type); break;                    \
    case kNormal:                                                                   \
        if ((type) != 0) {                                                          \
            gGx->mHasNormal = 1;                                                    \
            gGx->mHasNormals = 0;                                                   \
            gGx->mNormalType = (type);                                              \
        } else {                                                                    \
            gGx->mHasNormal = 0;                                                    \
        }                                                                           \
        break;                                                                      \
    case kNormals:                                                                  \
        if ((type) != 0) {                                                          \
            gGx->mHasNormals = 1;                                                   \
            gGx->mHasNormal = 0;                                                    \
            gGx->mNormalType = (type);                                              \
        } else {                                                                    \
            gGx->mHasNormals = 0;                                                   \
        }                                                                           \
        break;                                                                      \
    case kColor0: SetBits(gGx->mVertexLow, 2, 13, type); break;                     \
    case kColor1: SetBits(gGx->mVertexLow, 2, 15, type); break;                     \
    case kTex0: SetBits(gGx->mVertexHigh, 2, 0, type); break;                       \
    case kTex0 + 1: SetBits(gGx->mVertexHigh, 2, 2, type); break;                   \
    case kTex0 + 2: SetBits(gGx->mVertexHigh, 2, 4, type); break;                   \
    case kTex0 + 3: SetBits(gGx->mVertexHigh, 2, 6, type); break;                   \
    case kTex0 + 4: SetBits(gGx->mVertexHigh, 2, 8, type); break;                   \
    case kTex0 + 5: SetBits(gGx->mVertexHigh, 2, 10, type); break;                  \
    case kTex0 + 6: SetBits(gGx->mVertexHigh, 2, 12, type); break;                  \
    case kTex0 + 7: SetBits(gGx->mVertexHigh, 2, 14, type); break;                  \
    }

#define SET_NORMAL_TYPE()                                                           \
    if (gGx->mHasNormal || gGx->mHasNormals) {                                      \
        SetBits(gGx->mVertexLow, 2, 11, gGx->mNormalType);                          \
    } else {                                                                        \
        SetBits(gGx->mVertexLow, 2, 11, 0);                                         \
    }

void GXSetVtxDesc(s32 attribute, s32 type) {
    SET_PART(attribute, type);
    SET_NORMAL_TYPE();
    gGx->mDirty |= 8;
}

void GXSetVtxDescv(const s32* pairs) {
    const volatile VertexPart* part = (const VertexPart*)pairs;
    while (part->mAttribute != kListEnd) {
        s32 attribute = part->mAttribute;
        s32 type = part->mType;
        SET_PART(attribute, type);
        part++;
    }
    SET_NORMAL_TYPE();
    gGx->mDirty |= 8;
}

#ifdef __MWERKS__
#define LEADING_ZEROS(x) __cntlzw(x)
#else
#define LEADING_ZEROS(x) ((x) ? __builtin_clz(x) : 32)
#endif

/* Tells the transform unit how many colors, normals and texture coordinates come in. They have no gaps: each takes two bits, so the
   highest bit that is set gives their number. */
static inline void SendVertexSpecs(void) {
    u32 normals = gGx->mHasNormals ? 2 : gGx->mHasNormal ? 1 : 0;
    u32 colors = (33 - (u32)LEADING_ZEROS(gGx->mVertexLow >> 13 & 0xF)) / 2;
    u32 texCoords = (33 - (u32)LEADING_ZEROS(gGx->mVertexHigh & 0xFFFF)) / 2;
    SendXf(0x1008, colors | normals << 2 | texCoords << 4);
    gGx->mXfLast = 1;
}

void GXSendVertexParts(void) {
    SendCp(0x50, gGx->mVertexLow);
    SendCp(0x60, gGx->mVertexHigh);
    SendVertexSpecs();
}

void GXUpdateVertexSize(void) {
    static u8 sColorSizes[4] = {0, 4, 1, 2};
    static u8 sTexCoordSizes[4] = {0, 8, 1, 2};
    static u8 sPositionSizes[4] = {0, 12, 1, 2};
    u32 size;
    u32 low, high;
    s32 normals;
    if (gGx->mFlushVertices == 0) return;
    low = gGx->mVertexLow;
    high = gGx->mVertexHigh;
    normals = gGx->mVatA[0];
    size = low & 1;                                                     /* the matrices */
    size += low >> 1 & 1;
    size += low >> 2 & 1;
    size += low >> 3 & 1;
    size += low >> 4 & 1;
    size += low >> 5 & 1;
    size += low >> 6 & 1;
    size += low >> 7 & 1;
    size += low >> 8 & 1;
    size += sPositionSizes[low >> 9 & 3];
    normals = (u32)normals >> 9 & 1;
    size += sPositionSizes[low >> 11 & 3] * (normals == 1 ? 3 : 1);        /* only the first format's */
    size += sColorSizes[low >> 13 & 3];
    size += sColorSizes[low >> 15 & 3];
    size += sTexCoordSizes[high & 3];
    size += sTexCoordSizes[high >> 2 & 3];
    size += sTexCoordSizes[high >> 4 & 3];
    size += sTexCoordSizes[high >> 6 & 3];
    size += sTexCoordSizes[high >> 8 & 3];
    size += sTexCoordSizes[high >> 10 & 3];
    size += sTexCoordSizes[high >> 12 & 3];
    size += sTexCoordSizes[high >> 14 & 3];
    gGx->mVertexSize = size;
}

void GXClearVtxDesc(void) {
    gGx->mVertexLow = 0;
    SetBits(gGx->mVertexLow, 2, 9, 1);
    gGx->mVertexHigh = 0;
    gGx->mHasNormal = 0;
    gGx->mHasNormals = 0;
    gGx->mDirty |= 8;
}

/* The numbers of one part: how many, their type, and how many bits of them are behind the point. */
static inline void SetFormat(u32* a, u32* b, u32* c, s32 attribute, s32 count, s32 type, u8 fraction) {
    switch (attribute) {
    case kPosition:
        SetBits(*a, 1, 0, count);
        SetBits(*a, 3, 1, type);
        SetBits(*a, 5, 4, fraction);
        break;
    case kNormal:
    case kNormals:
        SetBits(*a, 3, 10, type);
        if (count == 2) {               /* three normals with an index each */
            SetBits(*a, 1, 9, 1);
            SetBits(*a, 1, 31, 1);
        } else {
            SetBits(*a, 1, 9, count);
            SetBits(*a, 1, 31, 0);
        }
        break;
    case kColor0:
        SetBits(*a, 1, 13, count);
        SetBits(*a, 3, 14, type);
        break;
    case kColor1:
        SetBits(*a, 1, 17, count);
        SetBits(*a, 3, 18, type);
        break;
    case kTex0:
        SetBits(*a, 1, 21, count);
        SetBits(*a, 3, 22, type);
        SetBits(*a, 5, 25, fraction);
        break;
    case kTex0 + 1:
        SetBits(*b, 1, 0, count);
        SetBits(*b, 3, 1, type);
        SetBits(*b, 5, 4, fraction);
        break;
    case kTex0 + 2:
        SetBits(*b, 1, 9, count);
        SetBits(*b, 3, 10, type);
        SetBits(*b, 5, 13, fraction);
        break;
    case kTex0 + 3:
        SetBits(*b, 1, 18, count);
        SetBits(*b, 3, 19, type);
        SetBits(*b, 5, 22, fraction);
        break;
    case kTex0 + 4:
        SetBits(*b, 1, 27, count);
        SetBits(*b, 3, 28, type);
        SetBits(*c, 5, 0, fraction);
        break;
    case kTex0 + 5:
        SetBits(*c, 1, 5, count);
        SetBits(*c, 3, 6, type);
        SetBits(*c, 5, 9, fraction);
        break;
    case kTex0 + 6:
        SetBits(*c, 1, 14, count);
        SetBits(*c, 3, 15, type);
        SetBits(*c, 5, 18, fraction);
        break;
    case kTex0 + 7:
        SetBits(*c, 1, 23, count);
        SetBits(*c, 3, 24, type);
        SetBits(*c, 5, 27, fraction);
        break;
    }
}

void GXSetVtxAttrFmt(s32 format, s32 attribute, s32 count, s32 type, u8 fraction) {
    u32* a = &gGx->mVatA[format];
    u32* b = &gGx->mVatB[format];
    u32* c = &gGx->mVatC[format];
    SetFormat(a, b, c, attribute, count, type, fraction);
    gGx->mDirty |= 0x10;
    gGx->mVatDirty |= (u8)(1 << (u8)format);
}

void GXSetVtxAttrFmtv(s32 format, const GXVertexFormat* list) {
    u32* a = &gGx->mVatA[format];
    u32* b = &gGx->mVatB[format];
    u32* c = &gGx->mVatC[format];
    while (*(const volatile s32*)&list->mAttribute != kListEnd) {
        SetFormat(a, b, c, list->mAttribute, list->mCount, list->mType, list->mFraction);
        list++;
    }
    gGx->mDirty |= 0x10;
    gGx->mVatDirty |= (u8)(1 << (u8)format);
}

void GXSendVertexFormats(void) {
    u8 i;
    for (i = 0; i < 8; i++) {
        if (gGx->mVatDirty & (1 << (u8)i)) {
            SendCp(i | 0x70, gGx->mVatA[i]);
            SendCp(i | 0x80, gGx->mVatB[i]);
            SendCp(i | 0x90, gGx->mVatC[i]);
        }
    }
    gGx->mVatDirty = 0;
}

void GXSetArray(s32 attribute, const void* from, u8 stride) {
    s32 which, indexed;
    u32 at, step;
    if (attribute == kNormals) attribute = kNormal;
    which = attribute - kPosition;
    at = (u32)from & 0x3FFFFFFF;
    SendCp(which | 0xA0, at);
    if ((indexed = which - 12) >= 0 && indexed < 4) gGx->mArrays[indexed] = at;
    step = stride;
    SendCp(which | 0xB0, step);
    if ((indexed = which - 12) >= 0 && indexed < 4) gGx->mStrides[indexed] = step;
}

void GXInvalidateVtxCache(void) {
    gGxFifo.mU8 = 0x48;
}

void GXSetTexCoordGen2(s32 to, s32 function, s32 from, u32 matrix, u8 normalize, u32 after) {
    u32 how, row, threeParts;
    how = 0;
    threeParts = 0;
    row = 5;
    switch (from) {
    case 0: row = 0; threeParts = 1; break;             /* position */
    case 1: row = 1; threeParts = 1; break;             /* normal */
    case 2: row = 3; threeParts = 1; break;             /* the two others */
    case 3: row = 4; threeParts = 1; break;
    case 19: row = 2; break;                            /* color */
    case 20: row = 2; break;
    case 4: row = 5; break;                             /* texture coordinates */
    case 5: row = 6; break;
    case 6: row = 7; break;
    case 7: row = 8; break;
    case 8: row = 9; break;
    case 9: row = 10; break;
    case 10: row = 11; break;
    case 11: row = 12; break;
    }
    switch (function) {
    case 1:                                             /* two results */
        SetBits(how, 1, 1, 0);
        SetBits(how, 1, 2, threeParts);
        SetBits(how, 3, 4, 0);
        SetBits(how, 5, 7, row);
        break;
    case 0:                                             /* three */
        SetBits(how, 1, 1, 1);
        SetBits(how, 1, 2, threeParts);
        SetBits(how, 3, 4, 0);
        SetBits(how, 5, 7, row);
        break;
    case 2:                                             /* bumps by a light */
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
        SetBits(how, 1, 1, 0);
        SetBits(how, 1, 2, threeParts);
        SetBits(how, 3, 4, 1);
        SetBits(how, 5, 7, row);
        SetBits(how, 3, 12, from - 12);
        SetBits(how, 3, 15, function - 2);
        break;
    case 10:                                            /* from a lit color */
        SetBits(how, 1, 1, 0);
        SetBits(how, 1, 2, threeParts);
        if (from == 19) {
            SetBits(how, 3, 4, 2);
        } else {
            SetBits(how, 3, 4, 3);
        }
        SetBits(how, 5, 7, 2);
        break;
    }
    SendXf(to + 0x1040, how);
    how = 0;
    SetBits(how, 6, 0, after - 64);
    SetBits(how, 1, 8, normalize);
    SendXf(to + 0x1050, how);
    switch (to) {
    case 0: SetBits(gGx->mMatrixLow, 6, 6, matrix); break;
    case 1: SetBits(gGx->mMatrixLow, 6, 12, matrix); break;
    case 2: SetBits(gGx->mMatrixLow, 6, 18, matrix); break;
    case 3: SetBits(gGx->mMatrixLow, 6, 24, matrix); break;
    case 4: SetBits(gGx->mMatrixHigh, 6, 0, matrix); break;
    case 5: SetBits(gGx->mMatrixHigh, 6, 6, matrix); break;
    case 6: SetBits(gGx->mMatrixHigh, 6, 12, matrix); break;
    default: SetBits(gGx->mMatrixHigh, 6, 18, matrix); break;
    }
    GXSendMatrixNumbers(to + 1);
}

void GXSetNumTexGens(u8 count) {
    SetBits(gGx->mGenMode, 4, 0, count);
    SendXf(0x103F, count);
    gGx->mDirty |= 4;
}
