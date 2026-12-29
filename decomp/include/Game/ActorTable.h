#ifndef GAME_ACTORTABLE_H
#define GAME_ACTORTABLE_H

#include "types.h"

/* The actors that a script can make by the hash of their names. */
typedef void* (*ActorNewFunc)(s32 name, s32 where);

typedef struct ActorTableEntry {
    s32 mName;                      /* 0x0 */
    ActorNewFunc mNew;              /* 0x4  NULL: the table's end */
} ActorTableEntry;

extern const ActorTableEntry gAllActors[];          /* 7F46E640  sorted by name */
extern const ActorTableEntry* gActorTable;          /* 805575FC */
extern s32 gActorTableCount;                        /* 805575F8 */

void ActorTableClear(void);                         /* 7F0243B8 */
void ActorTableClearAgain(void);                    /* 7F0243D8  the same */
void ActorTableInit(void);                          /* 7F024424 */
ActorNewFunc ActorTableFind(s32 name);              /* 7F02445C  NULL: there is none */

#endif
