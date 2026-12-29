#include "Game/SpeechQueue.h"
#include "Game/StreamPlayer.h"
#include "Sound/Voice.h"

s32 fn_7F2DAB9C(s32 text, s32 r4);          /* shows a line of text; the number of its stream (a guess) */

enum {
    kLines = 6,
    kLongest = 10800                /* frames after which a line is cut off */
};

static u8 sVoiceCount;
static u8 sTextCount;
static s32 sPlaying;
static s32 sNow = -1;               /* the voice that plays, */
static s32 sLast = -1;              /* and the one before, until somebody has asked */
static u8 sHasEnded;
static u8 sHasBegun;
static s32 sFrames;                 /* since the line began, -1: there is none */
static s32 sTime;                   /* the same */
static s32 sLater;
static s32 sLaterFrames;
static s32 sLaterText = -1;
static s32 sStream;                 /* the subtitle's */
static s32 sVoice;                  /* the sound driver's number */
static s32 sTexts[kLines];
static s32 sVoices[kLines];

static s32 SpeechTextIsOn(void) {
    if (sStream != -1 && StreamState(sStream) != 3) {
        return 1;
    }
    return 0;
}

void SpeechClear(void) {
    sVoiceCount = 0;
    sTextCount = 0;
    sPlaying = 0;
    sNow = -1;
    sLast = -1;
    sHasEnded = 0;
    sHasBegun = 0;
    sFrames = -1;
    sTime = -1;
    sLaterFrames = 0;
    sLater = 0;
    sLaterText = -1;
    if (fn_80051BB0(sVoice, 0, 0)) {
        fn_80050B54(sVoice, 3);
        sVoice = 0;
    }
}

s32 SpeechAddVoice(s32 voice) {
    if (sVoiceCount == kLines) {
        return -1;
    }
    sVoices[sVoiceCount] = voice;
    sVoiceCount++;
    return 0;
}

s32 SpeechAddText(s32 text) {
    if (sTextCount == kLines) {
        return -1;
    }
    sTexts[sTextCount] = text;
    sTextCount++;
    return 0;
}

void SpeechAddLater(s32 voice, s32 frames) {
    sLater = voice;
    sLaterFrames = frames;
    sLaterText = -1;
}

void SpeechSetLaterText(s32 text) {
    sLaterText = text;
}

void SpeechUpdate(void) {
    s32 isPlaying;
    s32 before;
    s32 i;

    if (sLaterFrames != 0 && --sLaterFrames <= 0) {
        SpeechAddVoice(sLater);
        if (sLaterText >= 0) {
            SpeechAddText(sLaterText);
        }
        sLaterFrames = 0;
    }
    before = sPlaying;
    isPlaying = 0;
    if (fn_80051BB0(sVoice, 0, 0) || SpeechTextIsOn()) {
        isPlaying = 1;
    }
    sPlaying = isPlaying;
    sHasEnded = 0;
    sHasBegun = 0;
    if (sFrames >= 0 && sVoiceCount != 0 && before) {
        s32 isTooLong;

        sFrames++;
        if (++sTime > kLongest) {
            isTooLong = 1;
            fn_80050B54(sVoice, 3);
            sVoice = 0;
            StreamStop(sStream);
            sStream = -1;
        } else {
            isTooLong = 0;
        }
        if (!isPlaying || isTooLong == 1) {
            sLast = sVoices[0];
            sNow = -1;
            sHasEnded = 1;
            for (i = 0; i < kLines - 1; i++) {
                sVoices[i] = sVoices[i + 1];
                if (sTextCount) {
                    sTexts[i] = sTexts[i + 1];
                }
            }
            sVoiceCount--;
            if (sTextCount) {
                sTextCount--;
            }
            sTime = -1;
            sFrames = -1;
        }
    }
    if (!isPlaying && sVoiceCount != 0) {
        s32 voice = sVoices[0];
        s32 text;

        sTime = 0;
        sFrames = 0;
        text = sTexts[0];
        sNow = voice;
        sHasBegun = 1;
        sVoice = fn_800501FC(voice, 100, NULL, 0, 0, 0, 0x1D, 0, 0, 0);
        if (sTextCount != 0) {
            sStream = fn_7F2DAB9C(text, 0);
        }
    }
}

s32 SpeechHasEnded(void) {
    return sHasEnded;
}

s32 SpeechHasBegun(void) {
    return sHasBegun;
}

s32 SpeechIsOn(void) {
    return sFrames > 0;
}

s32 SpeechWasSaid(s32 voice) {
    if (!SpeechPlays() && sLast == voice) {
        sLast = -1;
        return 1;
    }
    return 0;
}

s32 SpeechWasPlaying(void) {
    return sPlaying;
}

s32 SpeechPlays(void) {
    s32 isPlaying = 0;

    if (fn_80051BB0(sVoice, 0, 0) || SpeechTextIsOn()) {
        isPlaying = 1;
    }
    return isPlaying;
}

void SpeechStop(u8 frames) {
    if (fn_80051BB0(sVoice, 0, 0)) {
        fn_80050B54(sVoice, frames);
        sVoice = 0;
        StreamStop(sStream);
        sStream = -1;
    }
}
