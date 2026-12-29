#include "Engine/Resident.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/Font.h"
#include "Game/MenuFont.h"
#include "Game/TextFile.h"
#include "Game/Texts.h"
#include "Runtime/String.h"

/* The files that all stages share: the font and the texts of the menus. */


void* NewFontFile(s32 name, s32 script) {
    u32* font = ResourceGet(ResourceId(0x383C45, 'r'));

    if (font != NULL) {
        FontInit(font);
    }
    return font;
}

void* NewMenuFont(s32 name, s32 script) {
    MenuFontStart();
    NewFontFile(name, script);
    return (void*)1;
}

/* The wide characters of the stage's font (a guess) become those of the shared one: the third 1024 the second. */
static void TextMovePage(u8* at) {
    while (*at != 0) {
        if (*at & 0x80) {
            s32 code = *at << 8 | at[1];

            if (((code & ~0x6000) - 0x8400) / 1024 == 2) {
                code -= 1024;
            }
            at[0] = code >> 8;
            at[1] = code;
            at += 2;
        } else {
            at++;
        }
    }
}

static void TextKindsRead(void) {
    while (ScriptMore() != NULL) {
        s32 first = ScriptNextShort();

        TextKindAdd(ScriptNextNumber(), first);
    }
}

/* A script that has nothing but texts: they stay in memory when it goes. "s", "b": pairs of a kind's first text and the kind */
static s32 TextFileCommand(char* at) {
    ScriptFile file;
    ScriptTexts* texts;
    s32 size;
    char* offset;
    s32 i, count;

    ScriptGetFile(&file);
    size = ReadLittle32(file.mTexts.mStart);
    texts = ResidentAlloc(size, 0);
    memcpy(texts, file.mTexts.mStart, size);
    texts->mStart = (char*)texts;
    texts->mOffsets = (char*)texts + ReadLittle32(&texts->mOffsets);
    texts->mStrings = (char*)texts + ReadLittle32(&texts->mStrings);
    texts->mFont = (char*)texts + ReadLittle32(&texts->mFont);
    offset = texts->mOffsets;
    count = (u32)(texts->mStrings - texts->mOffsets) / 4;
    for (i = 0; i < count; i++) {
        u32 value = ReadLittle32(offset);

        if (value & 0x80000000) {
            TextMovePage((u8*)texts->mStrings + (value & 0x7FFFFFFF));
        }
        offset += 4;
    }
    FontSet(1, texts->mFont + 4);
    TextsSet(texts);
    if (ScriptFind('s') != NULL) {
        TextKindsRead();
    }
    if (ScriptFind('b') != NULL) {
        TextKindsRead();
    }
    return 0;
}
