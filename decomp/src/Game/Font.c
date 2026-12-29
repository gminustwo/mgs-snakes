#include "Engine/ByteOrder.h"
#include "Game/Font.h"
#include "Runtime/String.h"

enum { kGlyphs = 0xE0, kGlyphRows = 24, kWideSize = 24, kWideBytes = 0x90, kLanguageSpanish = 5 };

extern s32 gTextNumber;             /* 80556D18 */
extern u32* FontGlyphTable;         /* 80556D20  y << 26 | (width - 1) << 20 | where its picture is */
extern u8* FontBitmaps;             /* 80556D24 */
extern u8* gFontWide;               /* 80556D28 */

static u8* sWideFonts[5] = {NULL, NULL, NULL, NULL, NULL};
static s32 sDashWidth = 0x24;

/* Pictures of characters that take the place of the font's own: a comma, V, W and letters with accents. Not copied here. */
extern u8 lbl_7F470268[0x30];
extern u8 lbl_7F470298[0x60];
extern u8 lbl_7F4702F8[0x7E];
extern u8 lbl_7F470378[0x24];
extern u8 lbl_7F47039C[0x24];
extern u8 lbl_7F4703C0[0x14];

static u8* FontWideGlyph(s32 code);
static void FontCorrect(void);

/* 0x1F goes before the ones above 0x7F. */
u8* TextRead(s32* code, u8* at) {
    u8 first = *at;
    s32 c;

    if (first == 0x1F) {
        c = (at[1] + 0x7F) | 0x8000;
        at += 2;
    } else if (first < 0x80) {
        c = first | 0x8000;
        at++;
    } else {
        c = first << 8 | at[1];
        at += 2;
    }
    *code = c;
    return at;
}

void FontSet(s32 which, void* font) {
    sWideFonts[which] = font;
    if (which == 2) {
        sWideFonts[4] = (u8*)font + 1020 * kWideBytes;
    }
}

/* Without the bits that forbid a line's end there. */
static s32 TextPlain(s32 code) {
    return code & ~0x6000;
}

static u8* FontWideGlyph(s32 code) {
    s32 c = TextPlain(code);
    u8* font = gFontWide;
    u8* glyph;
    s32 which;

    switch (c >> 8) {
    case 0x81:
        c -= 0x8101;
        break;
    case 0x82:
        c -= 0x81B0;
        break;
    case 0x83:
        c -= 0x825C;
        break;
    default:
        which = (c - 0x8400) / 1024;
        c -= which * 1024 + 0x8401;
        font = sWideFonts[which];
        c -= c / 256;
        break;
    }
    glyph = font + c * kWideBytes;
    if (glyph < font) {
        glyph = font;
    }
    return glyph;
}

void FontInit(u32* font) {
    s32 i;

    ByteOrderFixS32(&font[0]);
    ByteOrderFixS32(&font[1]);
    FontGlyphTable = &font[2];
    FontBitmaps = (u8*)font + (font[0] & 0x3FFFFFF);
    gFontWide = (u8*)font + font[1];
    for (i = 0; i < kGlyphs; i++) {
        ByteOrderFixS32(&FontGlyphTable[i]);
    }
    sWideFonts[0] = gFontWide + 0x152;
    gFontMargin = font[0] >> 26;
    memset(FontWideGlyph(0x8301), 0, kWideBytes);
    FontCorrect();
}

static u32 FontGlyph(s32 c) {
    if (c > 0) {
        c -= ' ';
    }
    return FontGlyphTable[c];
}

static u8* FontGlyphBits(u32 glyph) {
    return FontBitmaps + (glyph & 0xFFFFF);
}

static void FontCorrect(void) {
    memcpy(FontGlyphBits(FontGlyph('V')), lbl_7F470298, sizeof(lbl_7F470298));
    memcpy(FontGlyphBits(FontGlyph('W')), lbl_7F4702F8, sizeof(lbl_7F4702F8));
    memcpy(FontGlyphBits(FontGlyph(',')), lbl_7F470268, sizeof(lbl_7F470268));
    memcpy(FontGlyphBits(FontGlyph(0x83)), lbl_7F470378, sizeof(lbl_7F470378));
    memcpy(FontGlyphBits(FontGlyph(0xE9)), lbl_7F47039C, sizeof(lbl_7F47039C));
    memcpy(FontGlyphBits(FontGlyph(0xF8)), lbl_7F4703C0, sizeof(lbl_7F4703C0));
}

/* Two pixels of the font (two bits each) as the picture has them, four bits with the color 3 where there is anything. */
static u8 FontTwoPixels(u8 bits) {
    u8 first = (bits >> 2) & 3;
    u8 second = bits & 3;

    if (first) {
        first = (first * 4 + 3) << 4;
    }
    if (second) {
        second = second * 4 + 3;
    }
    return first | second;
}

/* A dot under a character: 4 x 4. */
static void TextDrawDot(u8* pixels, s32 x, s32 y, s32 pitch, s32 color) {
    u8 both = color | 0xFF;
    s32 i, k;

    for (i = 0; i < 4; i++) {
        for (k = 0; k < 4; k += 2) {
            pixels[(y + i) * pitch + (x + k) / 2] |= both;
        }
    }
}

static s32 TextDrawWide(TextPicture* picture, s32 x, s32 y, s32 code, s32 underlined) {
    u8* pixels;
    u8 one, pixel;
    s32 k, i, start, row, left;
    u8* to;
    s32 shift;
    u8 old;
    s32 pitch;
    u8 bits, color;
    u8* at;
    u8* from;
    s32 n;

    pixels = picture->mPixels;
    color = picture->mColor << 6 | picture->mColor << 2;
    pitch = picture->mPitch;
    if (underlined) {
        s32 up = ((u32)picture->mSpaceY >> 1) + 2;

        if (up > 4) {
            TextDrawDot(pixels, x + 10, y - up, pitch, color);
        }
    }
    to = pixels + x / 2 + y * pitch;
    from = FontWideGlyph(code);
    if (x % 2 == 0) {
        for (i = kWideSize; i > 0; i--) {
            for (k = 6; k > 0; k--) {
                s32 left = FontTwoPixels(*from >> 4);
                s32 right;

                left |= color;
                right = FontTwoPixels(*from);
                right |= color;
                to[0] = left;
                to[1] = right;
                to += 2;
                from++;
            }
            to += pitch - 12;
        }
    } else {
        left = 4;
        start = (1 - x % 2) * 4;
        bits = *from;
        one = picture->mColor << 2;
        for (row = 0; row < kWideSize; row++) {
            at = to;
            shift = start;
            for (n = 0; n < kWideSize; n++) {
                old = bits;
                pixel = one | bits >> 6;
                if (pixel) {
                    pixel = (pixel << 2) + 3;
                }
                if (--left == 0) {
                    bits = *++from;
                    left = 4;
                } else {
                    bits = old << 2;
                }
                *at |= pixel << (4 - shift);
                if (shift == 0) {
                    shift = 4;
                    at++;
                } else {
                    shift = 0;
                }
            }
            to += pitch;
        }
    }
    return kWideSize;
}

static s32 FontGlyphTop(u32 glyph) {
    return glyph >> 26;
}

static s32 FontGlyphWidth(u32 glyph) {
    return (glyph >> 20) & 0x3F;
}

/* 0 is a dash as long as sDashWidth says. */
static s32 TextDrawNarrow(TextPicture* picture, s32 x, s32 y, s32 code, s32 underlined) {
    s32 i;
    u8* pixels;
    u8* to;
    u8 color;
    u8* from;
    s32 line, c, width, pitch;
    u8* next;

    line = y;
    if (y > 0) {
        line = line - 1;
    }
    c = (u8)code;
    pitch = picture->mPitch;
    pixels = picture->mPixels;
    to = pixels + x / 2 + line * pitch;
    if (c > 0 && c < 0xFE) {
        s32 glyph;
        u8* at;
        u8 bits;
        s32 start, left, shift, k;

        glyph = FontGlyph(c);
        from = FontGlyphBits(glyph);
        width = FontGlyphWidth(glyph) + 1;
        color = picture->mColor << 2 | picture->mColor << 6;
        if (underlined) {
            s32 middle = (width + 1) / 2 - 2;
            s32 up = ((u32)picture->mSpaceY >> 1) + 2;

            if (up > 4) {
                TextDrawDot(pixels, x + middle, line - up, pitch, color);
            }
        }
        to += pitch * FontGlyphTop(glyph);
        start = (1 - x % 2) * 4;
        bits = *from;
        at = to;
        left = 4;
        next = from + 1;
        for (i = 0; i < kGlyphRows; i++) {
            shift = start;
            for (k = 0; k < width; k++) {
                u8 pixel = bits >> 6;
                u8 old = bits;

                if (--left == 0) {
                    bits = *next;
                    next++;
                    left = 4;
                } else {
                    bits = old << 2;
                }
                *at &= 0xF0 >> (4 - shift);
                if (pixel) {
                    pixel = pixel * 4 + 3;
                }
                *at |= (color | pixel) << (4 - shift);
                if (shift == 0) {
                    shift = 4;
                    at++;
                } else {
                    shift = 0;
                }
            }
            to += pitch;
            at = to;
        }
    } else if (c == 0) {
        u8* at;
        s32 n, shift, left;
        u8 ink;

        ink = picture->mColor << 6 | 0xFF | picture->mColor << 2;
        shift = x % 2;
        for (n = 0; n < 2; n++) {
            left = sDashWidth;
            at = to + pitch * (n + 10);

            if (shift > 0) {
                *at |= ink >> shift * 4;
                left -= 2 - shift;
                at++;
            }
            while (left > 1) {
                *at |= ink;
                left -= 2;
                at++;
            }
            if (left > 0) {
                shift = (2 - left) * 4;
                *at |= ink << (4 - shift);
            }
        }
        width = sDashWidth;
    } else {
        return 0;
    }
    return width;
}

static void TextRubyStart(Text* text, s32 end, s32 x, s32 y) {
    text->mRubyX = x;
    text->mRubyY = y;
    text->mRubyEnd = end;
}

static void TextRubySetEnd(Text* text, s32 end) {
    text->mRubyEnd = end;
}

static u8 TextHalfPixel(u8* from, s32 width, s32 x, s32 y);

/* A character at half its size. */
static s32 TextDrawHalf(TextPicture* picture, s32 x, s32 y, s32 code) {
    u8* to;
    u8* at;
    u8* from;
    s32 width, height;
    s32 pitch;
    s32 start;
    s32 i;
    u8 color;
    s32 k;

    pitch = picture->mPitch;
    to = picture->mPixels + x / 2 + y * pitch;
    if ((code & 0xFF00) == 0x8000) {
        s32 glyph = FontGlyph(code & 0xFF);

        from = FontGlyphBits(glyph);
        width = FontGlyphWidth(glyph) + 1;
        height = kGlyphRows;
        to += pitch * FontGlyphTop(glyph);
    } else {
        from = FontWideGlyph(code);
        width = kWideSize;
        height = kWideSize;
    }
    at = to;
    if (x >= 0 && y >= 0 && x + width < picture->mWidth && y + height < picture->mHeight) {
        start = (1 - x % 2) * 4;
        color = picture->mColor << 2;

        for (i = 0; i < height; i += 2) {
            s32 shift = start;

            for (k = 0; k < width; k += 2) {
                u8 pixel = TextHalfPixel(from, width, k, i);

                *at |= (color | pixel) << (4 - shift);
                if (shift == 0) {
                    shift = 4;
                    at++;
                } else {
                    shift = 0;
                }
            }
            to += pitch;
            at = to;
        }
    }
    return (width + 1) / 2;
}

static s32 FontHasPixel(u8* from, s32 number);

static u8 sHalfTones[5] = {0, 8, 12, 15, 15};

/* How many of four pixels there are. */
static u8 TextHalfPixel(u8* from, s32 width, s32 x, s32 y) {
    s32 one;
    s32 lower;
    s32 count;
    s32 upper;
    s32 other;

    upper = x + y * width;
    lower = upper + width;
    one = FontHasPixel(from, lower);
    count = FontHasPixel(from, upper);
    count += one;
    if (x < width) {
        one = FontHasPixel(from, lower + 1);
        other = FontHasPixel(from, upper + 1);
        count = other + one + count;
    }
    return sHalfTones[count];
}

static s32 FontHasPixel(u8* from, s32 number) {
    return ((s8)from[number / 4] & 3 << (3 - number % 4) * 2) != 0;
}

static s32 TextCodeWidth(s32 code);

/* The width of the small characters up to "}", and how many there are. */
static s32 TextRubyWidth(s32* count, u8* at) {
    s32 code;
    u8* next = at;
    s32 n;
    s32 width;

    width = 0;
    n = 0;
    for (;;) {
        next = TextRead(&code, next);
        code = TextPlain(code);
        if (code == 0x807D) {
            break;
        }
        width += (TextCodeWidth(code) + 1) / 2;
        n++;
    }
    *count = n;
    return width;
}

static s32 TextCodeWidth(s32 code) {
    s32 width = kWideSize;

    if (code < 0x8100) {
        width = FontGlyphWidth(FontGlyph(code & 0xFF));
    }
    return width;
}

/* Small characters above a part of a line, spread over it. */
static s32 TextDrawRuby(Text* text, s32 x, s32 y, u8* at) {
    s32 width;
    s32 top, space, count, code, room, start;

    width = TextRubyWidth(&count, at);
    if (y > text->mRubyY) {             /* the line was broken in it: above the longer half */
        s32 half = text->mRubyEnd - text->mRubyX;
        if (half <= x / 2) {
            text->mRubyX = 0;
            top = y;
            room = x;
        } else {
            room = half;
            top = text->mRubyY;
        }
    } else {
        top = y;
        room = x - text->mRubyX;
    }
    space = 1;
    count--;
    if (count > 0 && width - room < 0) {
        space = (room - width) / count;
        if (space > 4) {
            space = 4;
        }
        if (space < 1) {
            space = 1;
        }
    }
    width += space * count;
    start = text->mRubyX + (room - width) / 2;
    if (start + width > text->mRubyEnd) {
        start = text->mRubyEnd - width;
    }
    if (start < 0) {
        start = 0;
    }
    x = start;
    for (;;) {
        at = TextRead(&code, at);
        code = TextPlain(code);
        if (code == 0x807D) {
            break;
        }
        x += TextDrawHalf(text->mPicture, x, top - 12, code) + space;
    }
    return 0;
}

void TextPictureSetNew(TextPicture* picture, s32 on) {
    picture->mIsNew = on;
}

void TextPictureInit(TextPicture* picture, u8* pixels, s32 width, s32 height, s32 spaceX, s32 spaceY, s32 flags) {
    picture->mPixels = pixels;
    picture->mPitch = width * 4 / 8;
    picture->mHeight = height;
    picture->mSpaceX = spaceX;
    picture->mSpaceY = spaceY;
    picture->mFlags = flags;
    TextPictureSetNew(picture, 1);
    picture->mWidth = width;
    picture->mHeight = height;
    if (!(picture->mFlags & 2)) {
        picture->mWidth = width - (spaceX + kWideSize);
    }
    if (spaceY >= 12) {
        picture->mHasRuby = 1;
    } else {
        picture->mHasRuby = 0;
    }
    picture->mColor = 0;
    picture->mUsedWidth = 0;
    picture->mLineHeight = spaceY + kWideSize;
    picture->mDraw = TextDrawNarrow;
    picture->mDrawWide = TextDrawWide;
    picture->mDrawRuby = TextDrawRuby;
    GXInitTexObj(&picture->mTexture, picture->mPixels, width, height, 0, 0, 0, 0);
    GXInitTexObjLOD(&picture->mTexture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 1, 0);
}

/* Four colors from one to the other. They are words here, red in the highest byte. */
void TextPaletteSet(u32 (*palettes)[4], s32 which, u32 color, u32 back) {
    u32* to = palettes[which];
    u8* a = (u8*)&color;
    u8* b = (u8*)&back;

    to[0] = back;
    to[1] = (a[0] + b[0] * 2) / 3 | (a[1] + b[1] * 2) / 3 << 8 | (a[2] + b[2] * 2) / 3 << 16 | 0x80000000;
    to[2] = (a[0] * 5 + b[0] * 3) / 8 | (a[1] * 5 + b[1] * 3) / 8 << 8 | (a[2] * 5 + b[2] * 3) / 8 << 16 | 0x80000000;
    to[3] = color;
}

static s32 TextDrawCode(Text* text, s32 x, s32 y, s32 code) {
    TextPicture* picture = text->mPicture;
    s32 underlined = text->mIsUnderlined;
    s32 width;

    if (code < 0x8100) {
        width = picture->mDraw(picture, x, y, code, underlined);
    } else {
        width = picture->mDrawWide(picture, x, y, code, underlined);
    }
    return width + picture->mSpaceX;
}

static s32 TextRuby(Text* text, s32 x, s32 y, u8* at) {
    TextPicture* picture = text->mPicture;

    return picture->mHasRuby == 0 ? 0 : picture->mDrawRuby(text, x, y, at);
}

/* Codes in a text: "|" and "#N" a new line; "#{" and "#R" begin what gets small characters above it, which follow a comma or "/" (0x8308) and end at
 * "}"; "#T" the same with dots; "#-" a dash; "#_" a shorter one; "#1" the number set by TextSetNumber; "#C" a command of the caller's;
 * "#W" the end of what is shown at a time. */
s32 TextLayout(Text* text, u8* string) {
    s32 code, raw, number, rawNext, rawAfter;
    u8* at;
    s32 shift, most, isWide, language, beforeThat, shifted, result, before;
    TextPicture* picture;
    s32 hasText, plain, width, limit;
    u8* next;
    s32 x, y;
    u8* after;
    s32 skip, bottom;

    at = string;
    picture = text->mPicture;
    x = text->mX;
    result = 0;
    hasText = 0;
    shift = 0;
    language = GameLanguage;
    picture->mUsedWidth = code = before = 0;
    shifted = 0;
    width = 0;
    y = text->mY + picture->mSpaceY;
    for (;;) {
        if (*at == 0) {
            break;
        }
        next = TextRead(&raw, at);
        beforeThat = before;
        before = code;
        code = TextPlain(raw);
        if (raw < 0x8020) {
            at = next;
        } else if (code == 0x8023) {
            at = TextRead(&number, next);
            number = TextPlain(number);
            switch (number) {
            case 0x8052:
                at = TextRead(&number, at);
            case 0x807B:
                text->mIsRuby = 1;
                if (picture->mHasRuby) {
                    text->mDrawsRuby = 1;
                    TextRubyStart(text, picture->mWidth, x, y);
                }
                break;
            case 0x8054:
                at = TextRead(&number, at);
                text->mIsRuby = 1;
                text->mIsUnderlined = 1;
                break;
            case 0x802D:
            case 0x8312:
            case 0x8313:
                sDashWidth = 0x24;
                code = 0;
                goto draw;
            case 0x805F:
                sDashWidth = 0x18;
                code = 0;
                goto draw;
            case 0x804E:
                raw = code = 0x800A;
                break;
            case 0x8031:
                if (gTextNumber < 10) {
                    raw = code = (gTextNumber + '0') | 0x8000;
                } else {
                    raw = code = 0x802A;
                }
                goto draw;
            case 0x8043:
                at = TextRead(&number, at);
                if (TextPlain(number) == 0x8028) {
                    s32 value = 0;

                    for (;;) {
                        at = TextRead(&number, at);
                        code = TextPlain(number);
                        if (TextPlain(number) == 0x8029) {
                            break;
                        }
                        if (code >= 0x8030 && code <= 0x8039) {
                            value = code - 0x8030 + value * 10;
                        }
                    }
                    number = value;
                } else {
                    number = TextPlain(number) - 0x8030;
                }
                if (text->mCommand != NULL) {
                    u8* on;

                    text->mCommandX = x;
                    text->mCommandY = y;
                    on = text->mCommand(text, at, number);
                    if (on != NULL) {
                        at = on;
                    }
                    x = text->mCommandX;
                    y = text->mCommandY;
                }
                continue;
            case 0x8057:
                goto left;
            }
        } else if (text->mIsRuby) {
            if (code == 0x8308 || code == 0x8309 || code == 0x807D || code == 0x802C) {
                if (text->mDrawsRuby && code != 0x807D) {
                    TextRuby(text, x, y, next);
                }
                text->mDrawsRuby = 0;
                do {
                    at = TextRead(&code, at);
                    code = TextPlain(code);
                } while (code != 0x807D);
                next = TextRead(&code, at);
                if (code == 0x8023) {
                    at = next;
                }
                width = 0;
                text->mIsUnderlined = 0;
                text->mIsRuby = 0;
                goto drawn;
            }
        } else if (code == 0x807C) {
            at = next;
            raw = code = 0x800A;
        }
        if (raw < 0x8020) {
            switch (raw) {
            case 0x800A:
                break;
            default:
                continue;
            }
            if (text->mIsLineEmpty) {
                text->mIsLineEmpty = 0;
                hasText = 0;
                continue;
            }
            goto newLine;
        }
        text->mRest = at;
        at = TextRead(&raw, at);
        code = TextPlain(raw);
        /* "1.er" in Spanish: the "er" is raised */
        if (language == kLanguageSpanish && code == 0x8065 && shifted == 0 && beforeThat == 0x8031 && before == 0x802E) {
            shifted = 2;
            shift = -6;
        }
    draw:
        width = TextDrawCode(text, x, y + shift, code);
        if (shifted > 0 && --shifted == 0) {
            shift = 0;
        }
    drawn:
        after = TextRead(&rawNext, at);
        plain = TextPlain(rawNext);
        most = TextCodeWidth(plain);
        isWide = picture->mFlags & 2;
        limit = isWide ? picture->mWidth : picture->mWidth - kWideSize;
        if (most > 0 && x + width + picture->mSpaceX - 1 + most >= limit) {
            skip = 0;
            if (!isWide) {
                if (raw & 0x2000) {             /* it must not end a line */
                    TextDrawCode(text, x, y, 0x8301);
                    width = 0;
                    at = text->mRest;
                } else if (rawNext & 0x4000) {  /* it must not begin one */
                    if (text->mIsRuby && (plain == 0x8308 || plain == 0x8309 || plain == 0x807D || plain == 0x802C)) {
                        goto fits;
                    }
                    TextRead(&rawAfter, after);
                    if (code == 0x8309 || !(rawAfter & 0x4000)) {
                        width += TextDrawCode(text, x + width, y, plain);
                        at = after;
                        skip = 1;
                    }
                }
            }
            if (!skip) {
                hasText = 1;
            }
            if (text->mDrawsRuby) {
                TextRubySetEnd(text, x + width);
            }
        newLine:
            x += width;
            if (picture->mUsedWidth < x) {
                picture->mUsedWidth = x;
            }
            y += picture->mLineHeight;
            x = text->mX;
            text->mLines++;
            text->mIsLineEmpty = 1;
            bottom = gFontMargin;
            bottom += y;
            if (bottom + 25 > picture->mHeight) {
                if (*at == 0 || *at == '\n' && at[1] == 0) {
                    goto end;
                }
                goto left;
            }
        } else {
        fits:
            text->mIsLineEmpty = 0;
            x += width;
            if (hasText) {
                result |= kTextWasBroken;
            }
        }
    }
    if (picture->mUsedWidth < x) {
        picture->mUsedWidth = x;
    }
end:
    text->mRest = NULL;
    TextPictureTile(picture);
    return result;
left:
    text->mRest = at;
    TextPictureTile(picture);
    return result | kTextIsLeft;
}

void TextInit(Text* text, TextPicture* picture) {
    memset(text, 0, sizeof(Text));
    text->mPicture = picture;
}

void TextSetPlace(Text* text, s32 x, s32 y) {
    text->mX = x;
    text->mY = y;
}

void TextSetColor(Text* text, s32 color) {
    text->mColor = color;
    text->mPicture->mColor = color;
}

void TextSetNumber(s32 number) {
    gTextNumber = number;
}
