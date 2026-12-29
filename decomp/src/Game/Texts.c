#include "Game/Texts.h"

/* The game's texts by kind and number, as opposed to those a script brings along. */

typedef struct TextKind {
    s32 mKind;                      /* 0x0 */
    s32 mFirst;                     /* 0x4  its text 0 is this one of the file */
} TextKind;

extern s32 gTextKindCount;          /* 805567D8 */
extern ScriptTexts* gTexts;         /* 805567DC */
extern TextKind gTextKinds[];       /* 805567E0 */

void TextKindsClear(void) {
    gTextKindCount = 0;
}

void TextsSet(ScriptTexts* texts) {
    gTexts = texts;
}

void TextKindAdd(s32 kind, s32 first) {
    gTextKinds[gTextKindCount].mKind = kind;
    gTextKinds[gTextKindCount].mFirst = first;
    gTextKindCount++;
}

char* TextGet(s32 kind, s32 number) {
    s32 i;

    for (i = 0; i < gTextKindCount; i++) {
        if (kind == gTextKinds[i].mKind) {
            u32 at = ReadLittle32(gTexts->mOffsets + (number + gTextKinds[i].mFirst) * 4);
            return gTexts->mStrings + (at & 0x7FFFFFFF);
        }
    }
    return NULL;
}

/* the lowest byte first */
u32 ReadLittle32(const void* p) {
    const u8* at = p;

    return at[3] << 24 | at[2] << 16 | at[1] << 8 | at[0];
}
