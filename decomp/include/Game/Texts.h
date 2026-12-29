#ifndef GAME_TEXTS_H
#define GAME_TEXTS_H

#include "Engine/Script.h"

void TextKindsClear(void);                      /* 7F019AF0 */
void TextsSet(ScriptTexts* texts);              /* 7F019B00 */
void TextKindAdd(s32 kind, s32 first);          /* 7F019B0C  texts of this kind begin at this one of the file */
char* TextGet(s32 kind, s32 number);            /* 7F019B3C  NULL: no such kind */
u32 ReadLittle32(const void* p);                /* 7F019BD8 */

#endif
