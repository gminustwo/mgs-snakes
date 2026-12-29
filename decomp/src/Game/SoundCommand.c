#include "Engine/Script.h"
#include "Game/SoundPlace.h"

/* The script's commands for sounds. */

/* se: "s" sound, "v" volume (up to 63), "p" where it comes from */
s32 SoundPlayCommand(char* at) {
    s32 sound, volume, pan;

    if (ScriptFind('s') == NULL) {
        return -1;
    }
    sound = ScriptNextNumber();
    volume = ScriptNumber('v', 63);
    pan = ScriptNumber('p', 32);
    SoundPlay(pan, volume, sound);
    return 1;
}

s32 SoundCodeCommand(char* at) {
    if (ScriptFind('c') == NULL) {
        return -1;
    }
    SoundCommandNow(ScriptNextNumber());
    return 1;
}

/* the same with a volume in percent */
s32 SoundGroupCommand(char* at) {
    s32 sound = ScriptNumber('g', 0);

    if (sound > 0) {
        SoundPlay(20, ScriptNumber('v', 100) * 63 / 100, sound);
    }
    return 1;
}

/* A volume of 0 to 63 in percent, turned down to a share of itself. */
u8 SoundVolumePercent(u8 volume, u8 share) {
    volume = volume * 100 / 63;
    if (share != 100) {
        volume = volume * share / 100;
    }
    if (volume > 100) {
        volume = 100;
    }
    return volume;
}
