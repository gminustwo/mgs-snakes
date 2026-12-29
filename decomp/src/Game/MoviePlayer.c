#include "Game/MoviePlayer.h"
#include "Engine/Actor.h"
#include "Game/Stage.h"
#include "Game/StageLoad.h"
#include "Runtime/String.h"

/* Plays the movies whose names came with the change of the stage, the last one first (that they are movies is a guess). */

typedef struct MoviePlayer {
    ActorListEnd mActor;            /* 0x00 */
    void* mMovie;                   /* 0x20 */
    s32 x24_;
    s32 mPlays;                     /* 0x28 */
    s32 mTime;                      /* 0x2C */
    s32 mCount;                     /* 0x30 */
    s32 mNumber;                    /* 0x34  the one that plays */
    char mNames[3][8];              /* 0x38 */
} MoviePlayer;
CHECK_SIZEOF(MoviePlayer, 0x50);


static void MovieEnd(void** movie) {
    if (*movie != NULL) {
        StageLoadEnd(*movie);
        *movie = NULL;
    }
}

static void MoviePlayerBegin(MoviePlayer* self) {
    self->mMovie = StageLoadBegin(self->mNames[self->mNumber]);
}

static void MoviePlayerUpdate(MoviePlayer* self) {
    self->mTime++;
    if (self->mPlays) {
        if (StageLoadUpdate(self->mMovie) == 0) {
            if (self->mNumber > 0) {
                MovieEnd(&self->mMovie);
                self->mNumber--;
                MoviePlayerBegin(self);
            } else {
                self->mPlays = 0;
            }
        }
    } else {
        ActorEnd(self);
    }
}

static void MoviePlayerEnd(MoviePlayer* self) {
    MovieEnd(&self->mMovie);
    gMovieState = -1;
}

static void MoviePlayerRead(MoviePlayer* self, const char* name) {
    char* argument;
    s32 i;

    memset(self->mNames, 0, sizeof(self->mNames));
    strcpy(self->mNames[self->mCount], name);
    self->mCount++;
    if (gStageReturns == 0) {
        for (i = 0; i < 2; i++) {
            argument = StageArgumentGet(i);
            if (*argument != 0) {
                strcpy(self->mNames[self->mCount], argument);
                self->mCount++;
            }
        }
    }
    self->mNumber = self->mCount - 1;
}

void* NewMoviePlayer(const char* name) {
    MoviePlayer* self = ActorNew(2, 0x2000, sizeof(MoviePlayer), 0);

    ActorSetFuncs(self, (ActorFunc)MoviePlayerUpdate, (ActorFunc)MoviePlayerEnd);
    self->x24_ = 0;
    self->mPlays = 1;
    gMovieState = 0;
    MoviePlayerRead(self, name);
    MoviePlayerBegin(self);
    return self;
}
