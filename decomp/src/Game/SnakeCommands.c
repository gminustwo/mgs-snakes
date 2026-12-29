#include "Engine/GameState.h"
#include "Engine/Object.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Game/EventTrap.h"
#include "Game/MerylAlly.h"
#include "Game/Situation.h"
#include "Game/SnakeOrder.h"
#include "Game/Stage.h"
#include "Game/Status.h"

/* What others ask about Snake, how he is hidden from a view, and small script commands that have to do with him. */

s32 fn_7F2BBB3C(void) {
    if (lbl_80580B64 == NULL) {
        return 0;
    }
    if (SnakeStatus(0x20000000000LL, 0) != 0 || (gPads[lbl_80580B64->mView].mFlags & (kPadOff | kPadOffByScript | kPadOffInPause))) {
        if (GameStatus(0x40000000) == 0) {
            return 0;
        }
    }
    return 1;
}

s32 fn_7F2BBBE0(void) {
    if (lbl_80580B64 == NULL) {
        return 0;
    }
    if (gStageLoad != 0) {
        return 1;
    }
    if (GameStatus(0x40000000) != 0) {
        return 0;
    }
    if (GameStatus(0x2000000) != 0) {
        return 0;
    }
    if (PlayHasStopped() != 0 || GameStatus(0xF8000000) != 0) {
        return 1;
    }
    return 0;
}

/* Shows all parts of an object in a view or hides them. */
static void ObjectPartsShow(Object* object, s32 view, s32 shows) {
    s32 hidden;
    s32 count;
    s32 mask;
    ObjectPart* part;

    hidden = 0x1000 << view;
    count = object->mPartCount;
    part = object->mParts;
    mask = ~hidden;
    if (!shows) {
        while (--count >= 0) {
            part->mFlags |= hidden;
            part++;
        }
    } else {
        while (--count >= 0) {
            part->mFlags &= mask;
            part++;
        }
    }
}

void ObjectShowInView(Object* object, s32 view) {
    ObjectPartsShow(object, view, 1);
}

void ObjectHideInView(Object* object, s32 view) {
    ObjectPartsShow(object, view, 0);
}

/* The script's command 0x27F654: sets bits of his status. "s": the low half of the first word, its high half, the same of the second. */
void SnakeStatusSetCommand(void) {
    u64 low, high, low2, high2;

    ScriptFind('s');
    low = ScriptNextNumber();
    high = ScriptNextNumber();
    low2 = ScriptNextNumber();
    high2 = ScriptNextNumber();
    fn_7F07AA5C(high << 32 | low, high2 << 32 | low2);
}

/* 0x188338: and clears them. */
void SnakeStatusClearCommand(void) {
    u64 low, high, low2, high2;

    ScriptFind('s');
    low = ScriptNextNumber();
    high = ScriptNextNumber();
    low2 = ScriptNextNumber();
    high2 = ScriptNextNumber();
    SnakeStatusClear(high << 32 | low, high2 << 32 | low2);
}

/* 0x6CC046: 1: he is in one of the stances "f". */
s32 SnakeStanceCommand(void) {
    u64 bits = SnakeStatus(ALL_STANCES, 0);
    u64 wanted;

    if (bits == 0) {
        bits |= 0x80000000;
    }
    wanted = 0;
    if (ScriptFind('f') != NULL) {
        while (ScriptMore() != NULL) {
            wanted |= gStanceBits[ScriptNextNumber()];
        }
    }
    return (wanted & bits) != 0 ? 1 : 0;
}

/* 0xB5C64: sets his limits. */
s32 SnakeLimitsCommand(void) {
    SnakeLimits* limits = lbl_805808D4;

    limits->x12_ &= ~0x300;
    ScriptFind('v');
    limits->x00_[0] = ScriptNextNumber();
    limits->x00_[1] = ScriptNextNumber();
    limits->x00_[2] = ScriptNextNumber();
    limits->x00_[3] = ScriptNextNumber();
    limits->x10_ = ScriptNextNumber();
    limits->x14_ = ScriptNextNumber();
    limits->x16_ = ScriptNextNumber();
    limits->x12_ = ScriptNextNumber();
    limits->x04_ = ScriptNextNumber();
    limits->x11_ = ScriptNextNumber();
    limits->x05_[0] = ScriptNextNumber();
    limits->x05_[1] = ScriptNextNumber();
    limits->x05_[2] = ScriptNextNumber();
    limits->x05_[3] = ScriptNextNumber();
    limits->x05_[4] = ScriptNextNumber();
    limits->x05_[5] = ScriptNextNumber();
    limits->x05_[6] = ScriptNextNumber();
    if (ScriptMore() != NULL) {
        limits->x0c_[0] = ScriptNextNumber();
    } else {
        limits->x0c_[0] = 255;
    }
    if (ScriptMore() != NULL) {
        limits->x0c_[1] = ScriptNextNumber();
    } else {
        limits->x0c_[1] = 255;
    }
    if (ScriptMore() != NULL) {
        limits->x0c_[2] = ScriptNextNumber();
    } else {
        limits->x0c_[2] = 255;
    }
    return 1;
}

/* 0x2B4D1C: and two pairs more. */
s32 SnakeLimitsMoreCommand(void) {
    SnakeLimits* limits = lbl_805808D4;

    if (ScriptFind('x') != NULL) {
        limits->x12_ |= 0x100;
        limits->x18_ = ScriptNextNumber();
        limits->x1c_ = ScriptNextNumber();
    }
    if (ScriptFind('z') != NULL) {
        limits->x12_ |= 0x200;
        limits->x20_ = ScriptNextNumber();
        limits->x24_ = ScriptNextNumber();
    }
    return 1;
}

/* 0x6795F5, 0x8B971F; Game/PadSwitch.c calls them too. */
s32 fn_7F2BC084(void) {
    fn_7F07AA5C(0x1000000000000LL, 0);
    return 1;
}

s32 fn_7F2BC0B8(void) {
    SnakeStatusClear(0x1000000000000LL, 0);
    return 1;
}

/* 0xDD0B80 */
s32 fn_7F2BC0EC(void) {
    fn_7F07AA5C(0, 0x8000000000200000LL);
    return 1;
}

/* 0xDC96A3: what is called when he has done what the script told him: "p" the function, "m" only for this act, "a" its arguments. */
s32 SnakeDoneCommand(void) {
    s32 i;

    ScriptFind('p');
    lbl_805808D8->mDoneScript = ScriptNextNumber();
    lbl_805808D8->x20_ = ScriptNumber('m', -1);
    if (ScriptFind('a') != NULL) {
        i = 0;
        while (ScriptMore() != NULL) {
            lbl_805808D8->mArgs[i++] = ScriptNextNumber();
        }
    }
    return 1;
}

/* 0x3C2F0A: ends what the script makes him do (a guess). 0: he does nothing like that */
s32 SnakeForceActEndCommand(void) {
    if (SnakeActIsNamed(lbl_80580B64, "ForceAct") == 0) {
        return 0;
    }
    lbl_805808D8->x14_ |= 0x80000000;
    return 1;
}

/* 0xE3BEE9 */
s32 fn_7F2BC220(void) {
    fn_7F07AA5C(0x400000000000LL, 0);
    return 1;
}

/* 0x525828: his motions don't shake the pad any more. */
s32 SnakeVibrationOffCommand(void) {
    if (lbl_80580B64 != NULL) {
        SnakeOwnSet(0x800000000000LL);
        VibrationControlStop(&lbl_80580B64->mVibration);
    }
    return 1;
}

/* 0xFBEB24: "s", a word: on, else off. */
s32 SituationFlagCommand(void) {
    if (ScriptNumber('s', 0) == 0x1C926) {
        SituationFlagsSet(0x8000);
    } else {
        SituationFlagsClear(0x8000);
    }
    return 0;
}
