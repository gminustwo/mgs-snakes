#include "Game/SquadMembers.h"

#include "Engine/Actor.h"
#include "Engine/Script.h"

/* A team of usual guards with its groups. The guards join a group when they are made; the actor only holds the lists. */

typedef struct TeamActor {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    WatcherTeam mTeam;              /* 0x020 */
    WatcherGroup mGroups[kWatcherGroups];           /* 0x038 */
    WatcherSquad* mSquad;           /* 0x4E8 */
    s32 x4ec_;                      /* 0x4EC */
} TeamActor;
CHECK_SIZEOF(TeamActor, 0x4F0);

static TeamActor* gTeamActor;       /* 805710F0  the one that is being made */

static void TeamUpdate(TeamActor* self) {
}

static void TeamEnd(TeamActor* self) {
}

/* Option 'e': adds a group for each script function that it names, and calls the function, which makes the guards (a guess).
 * How many, -1: there is no room. */
static s32 TeamAddGroups(void) {
    s32 count = 0;
    char* at;

    while ((at = ScriptMore()) != NULL) {
        s32 name;

        if (count >= kWatcherGroups) {
            return -1;
        }
        if (fn_7F170284(&gTeamActor->mTeam, &gTeamActor->mGroups[count]) < 0) {
            return -1;
        }
        name = ScriptValue(at);
        at = ScriptMore();
        ScriptCall(name, NULL);
        ScriptGoOnAt(at);
        count++;
    }
    return count;
}

static s32 TeamInit(TeamActor* self, s32 map) {
    gTeamActor = self;
    gTeamActor->mSquad = fn_7F1701F4();
    gTeamActor->x4ec_ = 0;
    if (fn_7F170224(gTeamActor->mSquad, &gTeamActor->mTeam) < 0) {
        return -1;
    }
    if (ScriptFind('e') != NULL) {
        if (TeamAddGroups() < 0) {
            return -1;
        }
    }
    return 0;
}

/* A command of the stage's script. */
void* fn_7F158860(s32 name, s32 map) {
    TeamActor* self = ActorNew(6, 0x4000, sizeof(TeamActor), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TeamUpdate, (ActorFunc)TeamEnd);
        if (TeamInit(self, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
