#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Game/Stage.h"
#include "Runtime/String.h"


#define ARGUMENT(which) ((char*)gState->mArguments + (which) * 16)

extern s32 gStageReturns;         /* 805560E8 */

/* A name there already stays in use until the next one is loaded. */
void StageReturnSet(const char* name) {
    if (strcmp(gState->mPlaceName, name) != 0) {
        gStageReturns = 1;
    }
    strcpy(gState->mPlaceName, name);
}

void StageNameSet(s32 unused, const char* name) {
    gState->mStage = NameHash(name);
    strcpy(gState->mAreaName, name);
}

char* StageNameGet(void) {
    if (gStageReturns == 0) {
        return gState->mAreaName;
    }
    return gState->mPlaceName;
}

void StageArgumentSet(s32 which, const char* text) {
    strcpy(ARGUMENT(which), text);
}

char* StageArgumentGet(s32 which) {
    return ARGUMENT(which);
}

void StageArgumentsClear(void) {
    memset(gState->mArguments, 0, sizeof(gState->mArguments));
}
