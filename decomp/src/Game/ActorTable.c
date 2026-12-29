#include "Engine/Script.h"
#include "Game/ActorTable.h"

/* Engine/ScriptRun.c has it: the entry of a name in a sorted table. */

static ActorTableEntry sNoActors[1] = {{0, NULL}};

void ActorTableClear(void) {
    gActorTable = sNoActors;
    gActorTableCount = 0;
}

void ActorTableClearAgain(void) {
    gActorTable = sNoActors;
    gActorTableCount = 0;
}

static s32 ActorTableLength(void) {
    const ActorTableEntry* entry = gActorTable;
    s32 count = 0;

    while (entry->mNew != NULL) {
        count++;
        entry++;
    }
    return count;
}

void ActorTableInit(void) {
    gActorTable = gAllActors;
    gActorTableCount = ActorTableLength();
}

ActorNewFunc ActorTableFind(s32 name) {
    const ActorTableEntry* entry = (const ActorTableEntry*)ScriptFindFunction((ScriptFunction*)gActorTable, name, gActorTableCount);

    return entry != NULL ? entry->mNew : NULL;
}
