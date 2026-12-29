#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/Control.h"
#include "Game/SoundPlace.h"
#include "Game/StageSound.h"
#include "Game/Status.h"

/* A stage's music: a script begins it, messages change it, and it sounds different in the first view and while Snake hides (that the
   music is what these commands change is a guess). */

typedef struct StageSound {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    s32 mName;                      /* 0x20 */
    s32 mCode;                      /* 0x24  option 's'; nobody reads it */
    s32 mFlags;                     /* 0x28 */
} StageSound;
CHECK_SIZEOF(StageSound, 0x2C);

enum { kStageSoundFirstView = 2, kStageSoundHiding = 8 };       /* the sound for it is on */

enum {                              /* codes for SoundCommandNow */
    kSoundFirstViewOn = 0x1FFFF20,
    kSoundFirstViewOff = 0x1FFFF21,
    kSoundHidingOn = 0x1FFFF22,
    kSoundHidingOff = 0x1FFFF23,
    kSoundPrepare = 0x1FFFFFD,      /* a guess */
    kSoundBegin = (s32)0xFF000000,  /* a guess */
    kSoundEnd = (s32)0xFF0000FD     /* a guess */
};

static s32 sLevel;                  /* 80570A58  3 or 4, */
static s32 sMode;                   /* 80570A5C  and 1 or 2, as the last messages said */

static void StageSoundReset(void) {
    sMode = 1;
    sLevel = 4;
}

s32 StageSoundVolume(void) {
    if (sLevel == 4 || sMode == 2) {
        return 100;
    }
    return 40;
}

static void StageSoundReadMessages(StageSound* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            SoundCommandNow(message->mWords[1]);
            break;
        case 1:
            sMode = 1;
            break;
        case 2:
            sMode = 2;
            break;
        case 3:
            sLevel = 3;
            break;
        case 4:
            sLevel = 4;
            break;
        }
        message--;
    }
}

static void StageSoundFollowSnake(StageSound* self) {
    if ((gState->x13e_ == 0 || gState->x13e_ == 3) && !(gGameStatus & 1)) {
        if (SnakeStance() == 12) {
            if (!(self->mFlags & kStageSoundHiding)) {
                SoundCommandNow(kSoundHidingOn);
                self->mFlags |= kStageSoundHiding;
            }
        } else if (self->mFlags & kStageSoundHiding) {
            SoundCommandNow(kSoundHidingOff);
            self->mFlags &= ~kStageSoundHiding;
        }
    } else if (self->mFlags & kStageSoundHiding) {
        SoundCommandNow(kSoundHidingOff);
        self->mFlags &= ~kStageSoundHiding;
    }
    if (gSnakeStatus & 1) {
        if (!(self->mFlags & kStageSoundFirstView)) {
            SoundCommandNow(kSoundFirstViewOn);
            self->mFlags |= kStageSoundFirstView;
        }
    } else if (self->mFlags & kStageSoundFirstView) {
        SoundCommandNow(kSoundFirstViewOff);
        self->mFlags &= ~kStageSoundFirstView;
    }
}

static void StageSoundUpdate(StageSound* self) {
    StageSoundReadMessages(self);
    StageSoundFollowSnake(self);
}

static void StageSoundEnd(StageSound* self) {
    SoundCommandNow(kSoundEnd);
    SoundCommandNow(kSoundHidingOff);
    SoundCommandNow(kSoundFirstViewOff);
    fn_7F16E250(5, 5);
    fn_7F20F008(100);
}

static s32 StageSoundInit(StageSound* self, s32 name, s32 map) {
    if (ScriptFind('d') == NULL) {
        SoundCommandNow(kSoundPrepare);
    }
    StageSoundReset();
    ScriptNumber('p', -1);
    self->mCode = ScriptNumber('s', 0);
    self->mName = name;
    self->mFlags = 0;
    SoundCommandNow(kSoundBegin);
    return 0;
}

void* NewStageSound(s32 name, s32 map) {
    StageSound* self = ActorNew(10, 0x2000, sizeof(StageSound), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StageSoundUpdate, (ActorFunc)StageSoundEnd);
        if (StageSoundInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
