#include "Game/HindBoss.h"
#include "Game/StreamPlayer.h"
#include "Sound/Voice.h"

/* The first function of the file that shoots the Hind's gun (7F08E3B4 to 7F08F990): HindBossSpeak again, for that file. */

void HindBossSpeakToo(HindBoss* self, s32 text) {
    if (self->mPlayIsOver == 1) {
        return;
    }
    if (self->mIsSilent != 0) {
        return;
    }
    if (self->mPlayIsOver == 1) {
        return;
    }
    if (text < 0 || (u32)text > 20) {
        return;
    }
    if (fn_80051BB0(self->mVoice, 0, 0) == 0 && StreamState(self->mStream) == 3) {
        self->mVoice = fn_800501FC((u16)gHindSounds[text], 0x50, NULL, 0, 0, 0, 11, 0, 0, 0);
        if (self->mTexts[text] != 0) {
            self->mStream = StreamPlayVoice(self->mTexts[text], 0, kStreamFirst);
            if (self->mStream == -1) {
                self->mStream = StreamPlayVoice(self->mTexts[text], 0, kStreamSecond);
            }
        }
    }
}
