#ifndef GAME_LOOSETHING_H
#define GAME_LOOSETHING_H

#include "Engine/Math.h"

/* A thing that lies or flies around, on a list of all of them. (Game/Containers.c has another struct of this name.) */
typedef struct LooseThing {
    struct LooseThing* mNext;       /* 0x0 */
    s32 mKind;                      /* 0x4 */
    s32 mFlags;                     /* 0x8  1: it goes */
    Vec4* mPosition;                /* 0xC */
    Vec4* mStep;                    /* 0x10  how it moves in a frame */
} LooseThing;

extern LooseThing* lbl_805809C0;
extern u8 lbl_80580949;             /* the list is in use */

void LooseThingInit(LooseThing* thing, s32 kind, Vec4* position, Vec4* step);   /* 7F23A19C */
void LooseThingAdd(LooseThing* thing);                      /* 7F23A1B4 */
s32 LooseThingRemove(LooseThing* thing);                    /* 7F23A1C8  1: it was on the list */
void* NewLooseThings(void);                                 /* 7F23A4C8  the actor that reads messages for all of them */

#endif
