#include "Engine/Actor.h"
#include "Engine/Script.h"
#include "Game/GameTask.h"
#include "Game/StreamPlayer.h"
#include "Sound/Voice.h"

/* A voice that is heard before the game is over. */

enum { kStarted = 1, kDone = 2 };

typedef struct LastVoice {
    ActorListEnd mActor;            /* 0x00  an actor that has no owner and no children */
    s32 mVoice;                     /* 0x20 */
    s32 mText;                      /* 0x24  its subtitle, the script's option v; -1: none */
    s32 mSound;                     /* 0x28  the option s; -1: none */
    u8 mState;                      /* 0x2C */
} LastVoice;
CHECK_SIZEOF(LastVoice, 0x30);



static void LastVoiceEnd(LastVoice* self) {
}

static void LastVoiceUpdate(LastVoice* self) {
    if (fn_80051BB0(self->mVoice, 0, 0)) {
        return;
    }
    if (self->mState & kDone) {
        return;
    }
    if (!(self->mState & kStarted)) {
        gPlayStopWait = 600;
        if (self->mText != -1) {
            StreamPlayVoice(self->mText, 0, 0x10);
        }
        if (self->mSound != -1) {
            self->mVoice = fn_800501FC((u16)self->mSound, 100, NULL, 0, 0, 0, 0x22, 0, 0, 0);
        }
        self->mState |= kStarted;
    } else {
        gPlayStopWait = 30;
        self->mState |= kDone;
    }
}

/* 1: the voice or its text is missing. */
static s32 LastVoiceInit(LastVoice* self) {
    s32 failed = 0;

    self->mVoice = 0;
    if ((self->mText = ScriptNumber('v', -1)) < 0) {
        failed = 1;
    }
    if ((self->mSound = ScriptNumber('s', -1)) < 0) {
        failed = 1;
    }
    self->mState = 0;
    return failed;
}

void* NewLastVoice(void) {
    LastVoice* self = ActorNew(6, 0x2000, sizeof(LastVoice), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LastVoiceUpdate, (ActorFunc)LastVoiceEnd);
        if (LastVoiceInit(self)) {
            ActorEnd(self);
            self = NULL;
        }
    }
    PlayEndAfter(240);
    return self;
}
