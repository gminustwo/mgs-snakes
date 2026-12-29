#include "Sdk/Hardware.h"
#include "Sdk/OS.h"
#include "Sdk/OSFontCodes.h"

/* The font in the console's own memory. */

enum { kFontAnsi, kFontJapanese, kFontUnknown = 0xFFFF };

/* The font's place on the chip, and how many packed bytes to read. */
enum { kJapaneseSize = 0x4D000, kJapaneseAt = 0x1AFF00, kAnsiSize = 0x3000, kAnsiAt = 0x1FCF00 };


static OSFontHeader* sFont;
static s32 sUnused;
static u8* sWidths;
static s32 sPerSheet;
static u16 sEncode = kFontUnknown;

static inline s32 IsSecondHalf(u8 c) {
    return 0x40 <= c && c <= 0xFC && c != 0x7F;
}

/* Which letter of the font it is */
static s32 LetterOf(u16 code) {
    s32 first, second;
    if (OSGetFontEncode() == kFontJapanese) {
        if (code >= 0x20 && code <= 0xDF) return sOneByte[code - 0x20];
        if (code > 0x889E && code <= 0x9872) {          /* the characters from China, in the code's own order */
            first = ((code >> 8) - 0x88) * 188;
            second = code & 0xFF;
            if (!IsSecondHalf(second)) return 0;
            second -= 0x40;
            if (second >= 0x40) second--;
            return first + second + 0x2BE;
        }
        if (code >= 0x8140 && code < 0x879E) {
            first = ((code >> 8) - 0x81) * 188;
            second = code & 0xFF;
            if (!IsSecondHalf(second)) return 0;
            second -= 0x40;
            if (second >= 0x40) second--;
            return sTwoBytes[first + second];
        }
    } else if (code > 0x20 && code <= 0xFF) {
        return code - 0x20;
    }
    return 0;
}

/* Unpacks "Yay0": bits that say what comes next, copies of what is there already (two bytes each), and single bytes. */
static void Unpack(const u8* from, u8* out) {
    s32 i;
    s32 source;
    s32 count;
    s32 code;
    s32 at;
    s32 copy;
    s32 single;
    s32 size;
    u32 left;
    u32 bits;
    s32 bitsAt;

    at = 0;
    left = 0;
    bitsAt = 16;
    size = *(s32*)(from + 4);
    copy = *(s32*)(from + 8);
    single = *(s32*)(from + 12);
    do {
        if (left == 0) {
            bits = *(u32*)(from + bitsAt);
            left = 32;
            bitsAt += 4;
        }
        if (bits & 0x80000000) {
            out[at++] = from[single++];
        } else {
            code = from[copy] << 8 | from[copy + 1];
            copy += 2;
            source = at - (code & 0xFFF);
            count = code >> 12;
            count = count == 0 ? from[single++] + 18 : count + 2;
            for (i = 0; i < count; i++, at++, source++) out[at] = out[source - 1];
        }
        bits <<= 1;
        left--;
    } while (at < size);
}

u16 OSGetFontEncode(void) {
    if (sEncode <= kFontJapanese) return sEncode;
    switch (*(s32*)0x800000CC) {                    /* the television's format */
    case 0:
        sEncode = gViRegs[55] & 2 ? kFontJapanese : kFontAnsi;
        break;
    case 1:
    case 2:
    default:
        sEncode = kFontAnsi;
    }
    return sEncode;
}

static void ReadFromRom(void* to, s32 size, s32 from) {
    s32 part;
    while (size > 0) {
        part = size <= 256 ? size : 256;
        size -= part;
        while (!OSReadRom(to, part, from)) {}
        from += part;
        to = (u8*)to + part;
    }
}

static inline void ReadPacked(void* to) {
    if (OSGetFontEncode() == kFontJapanese) {
        ReadFromRom(to, kJapaneseSize, kJapaneseAt);
    } else {
        ReadFromRom(to, kAnsiSize, kAnsiAt);
    }
}

static inline u32 UnpackedSize(const u8* data) {
    if (data[0] == 'Y' && data[1] == 'a' && data[2] == 'y') return *(u32*)(data + 4);
    return 0;
}

/* Reads a letter's place in the pictures. */
#define FIND_LETTER(code)                                                                   \
    letter = LetterOf(code);                                                             \
    sheet = letter / sPerSheet;                                                             \
    left = letter - sheet * sPerSheet;                                                      \
    row = left / sFont->mColumns;                                                           \
    column = left - row * sFont->mColumns;                                                  \
    row *= sFont->mCellHeight;                                                              \
    column *= sFont->mCellWidth;                                                            \
    pixels = (u8*)sFont + sFont->mSheets;                                                   \
    pixels += sheet * sFont->mSheetSize / 2

/* The Japanese font's T gets another picture. */
u32 OSLoadFont(OSFontHeader* font, void* work) {
    u32 size;
    u16 encode;

    sUnused = 0;
    ReadPacked(work);
    size = UnpackedSize(work);
    if (size != 0) {
        Unpack(work, (u8*)font);
        sFont = font;
        sWidths = (u8*)font + font->mWidths;
        sPerSheet = font->mColumns * font->mRows;
        encode = OSGetFontEncode();
        if (encode == kFontJapanese) {
            u16 lines[4] = {0x2ABE, 0x003D, 0x003D, 0x003D};
            u8* pixels;
            s32 letter, sheet, left, row, column, i;

            FIND_LETTER('T');
            for (i = 4; i < 8; i++) {
                u8* at = pixels + (sFont->mSheetWidth / 8 * 32) / 2 * ((row + i) / 8);

                at += column / 8 * 16;
                at += (row + i) % 8 * 2;
                at += column % 8 / 4;
                *(u16*)at = lines[i - 4];
            }
        }
    }
    return size;
}

/* The first of a letter's two bytes in Shift-JIS */
static inline s32 IsFirstHalf(u8 c) {
    return (c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC);
}

/* The game has a copy of OSGetFontEncode in the next function; clang has to be told. */
#ifdef __MWERKS__
#define COPIED
#else
#define COPIED [[clang::always_inline]]
#endif

const char* OSGetFontTexel(const char* text, void* image, s32 x, s32 lineWidth, s32* width) {
    u16 code = *(const u8*)text;
    s32 letter, sheet, left, row, column, j, i;
    u8* pixels;
    u8* shades;

    if (code == 0) return text;
    text++;
    COPIED if (OSGetFontEncode() == kFontJapanese && IsFirstHalf(code) && *text != 0) {
        code = code << 8 | *(const u8*)text++;
    }
    shades = sFont->mShades;
    FIND_LETTER(code);
    for (i = 0; i < sFont->mCellHeight; i++) {
        for (j = 0; j < sFont->mCellWidth; j++) {
            u8* from;
            u8* to;
            s32 part, mask;

            from = pixels + (sFont->mSheetWidth / 8 * 32) / 2 * ((row + i) / 8);
            from += (column + j) / 8 * 16;
            from += (row + i) % 8 * 2;
            from += (column + j) % 8 / 4;
            to = (u8*)image + i / 8 * (lineWidth * 4 / 8 * 32);
            to += (x + j) / 8 * 32;
            to += i % 8 * 4;
            to += (x + j) % 8 / 2;
            part = (column + j) % 4;
            mask = (x + j) % 2 ? 0x0F : 0xF0;
            *to |= shades[*from >> (6 - part * 2) & 3] & mask;
        }
    }
    if (width != NULL) *width = sWidths[letter];
    return text;
}
