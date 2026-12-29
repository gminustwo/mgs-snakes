#include "Engine/Script.h"
#include "Game/Caption.h"
#include "Game/Codec.h"
#include "Game/GameTask.h"
#include "Game/StreamPlayer.h"
#include "Game/VoiceCommands.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* The script's commands for speech from the disk and its subtitles. */

/* Plays a line; returns the stream's number. The options: w it waits for VoiceGoCommand, p a function that is told when it is over, c which of
 * the two streams, m it stops with the game, i it is a movie of the codec, a a function. */
s32 VoiceCommand(char* at) {
    s32 flags = 0;
    s32 text = ScriptNextNumber();
    s32 stream;
    s32 result;
    s32 function;

    if (ScriptFind('w') != NULL) {
        flags |= kStreamHolds;
    }
    if (ScriptFind('p') != NULL) {
        flags |= ScriptNextNumber() << 8 | kStreamCalls;
    }
    if (ScriptFind('c') != NULL) {
        flags |= kStreamFirst << ScriptNextNumber();
    }
    if (ScriptFind('m') != NULL) {
        flags |= kStreamPauses;
    }
    if (ScriptFind('i') != NULL) {
        stream = fn_7F1905F8(text, flags);
    } else {
        stream = StreamPlayVoice(text, 0, flags);
    }
    result = stream;
    if (ScriptFind('a') != NULL) {
        function = ScriptNextNumber();
        StreamSetCallback(stream, function);
    }
    return result;
}

s32 fn_7F2DAB9C(s32 text, s32 which) {
    return StreamPlayVoice(text, 0, kStreamFirst << which | kStreamPauses);
}

s32 VoiceGoCommand(char* at) {
    StreamGo(ScriptNextNumber());
    return 0;
}

/* The options: e a sound that is let go on, b the music stops as well (both guesses) */
s32 VoicesStopCommand(char* at) {
    s32 sound;

    if (gPlayStop & kPlayOverShown) {
        return 0;
    }
    sound = ScriptNumber('e', 0);
    if (sound != 0) {
        fn_800518D4(sound, -1, 4, 1);
    }
    StreamsStop();
    if (ScriptFind('b') != NULL) {
        SoundCommand(0x1FFFF0B, NULL);
        fn_80050B98(5);
    }
    if (sound != 0) {
        fn_800518D4(sound, -1, 4, 2);
    }
    return 0;
}

/* The subtitles. h: hides them, y: where they are, d: no more of them */
s32 CaptionCommand(char* at) {
    if (ScriptFind('h') != NULL) {
        CaptionHide();
    }
    if (ScriptFind('y') != NULL) {
        CaptionSetY(ScriptNextNumber());
    }
    if (ScriptFind('d') != NULL) {
        CaptionOff();
    }
    return 0;
}
