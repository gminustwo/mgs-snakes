#include "Engine/Script.h"
#include "Game/Control.h"
#include "Game/Nikita.h"
#include "Game/SnakeActor.h"
#include "Game/Status.h"

/* What a script asks about Snake, and how it changes his life. */

/* The script's command 0x7ACFEA: his states as the scripts number them, 0: he isn't there. The bits 12 and 20 only with "d". */
s32 SnakeQueryCommand(void) {
    SnakeActor* snake = lbl_80580B64;
    s32 bits;

    if (snake == NULL) {
        return 0;
    }
    bits = 0;
    if (SnakeStatus(2, 0)) {
        bits |= 8;
    }
    if (SnakeStatus(1, 0)) {
        bits |= 0x10;
    }
    if (SnakeStatus(0x40, 0)) {
        bits |= 0x20;
    }
    if (SnakeStatus(0x1000, 0)) {
        bits |= 0x40;
    }
    if (SnakeStatus(0x80, 0)) {
        bits |= 0x80;
    }
    if (SnakeStatus(0x10000, 0)) {
        bits |= 0x100;
    }
    if (SnakeStatus(0x200000000000LL, 0)) {
        bits |= 0x400;
    }
    if (SnakeStatus(0x40000000000LL, 0)) {
        bits |= 0x800;
    }
    if (SnakeStatus(0x1000000, 0)) {
        bits |= 0x8000;
    }
    if (lbl_8058094C > 0) {
        bits |= 0x1000;
    }
    if (SnakeOwnHas(0x400000000LL)) {
        bits |= 0x2000;
    }
    if (SnakeOwnHas(0x800000000LL)) {
        bits |= 0x4000;
    }
    if (SnakeStatus(0x100000000000000LL, 0)) {
        bits |= 0x10000;
    }
    if (SnakeStatus(0x200000000000000LL, 0)) {
        bits |= 0x20000;
    }
    if (SnakeStatus(0x4000, 0)) {
        bits |= 0x40000;
    }
    if (SnakeStatus(0x1000000000000000LL, 0)) {
        bits |= 0x80000;
    }
    if (SnakeStatus(0x2000000000000000LL, 0)) {
        bits |= 0x100000;
    }
    if (SnakeStatus(0x2000000000LL, 0)) {
        bits |= 0x200000;
    }
    if (SnakeStatus(0x10000000000000LL, 0)) {
        bits |= 0x400000;
    }
    if (SnakeStatus(0x600, 0)) {
        bits |= 0x800000;
    }
    if (lbl_80580B64->mActName == 0x7B73C4) {
        bits |= 0x1000000;
    }
    if (SnakeStatus(0x10, 0)) {
        bits |= 0x2000000;
    }
    if (SnakeStatus(0x20, 0)) {
        bits |= 0x4000000;
    }
    if (SnakeStatus(0x20000, 0)) {
        bits |= 0x200;
    }
    if (SnakeStatus(0x800000000LL, 0) || snake->mActName == 0x856142) {
        bits |= 0x8000000;
    }
    if (gMissilesFly & 4) {
        bits |= 0x10000000;
    }
    if (SnakeStatus(0, 0x8000000000000001LL)) {
        bits |= 0x20000000;
    }
    if (SnakeStatus(0x80000000000LL, 0)) {
        bits |= 0x40000000;
    }
    if (ScriptFind('d')) {
        return bits;
    }
    return bits & ~0x1020F000;
}

/* The script's command 0x86E21F: "v" more life, at once ("m") or bit by bit; "t": of the other kind, or not less than 1. */
s32 SnakeLifeCommand(void) {
    s32 atOnce = ScriptNumber('m', 0);
    s32 kind = ScriptNumber('t', 0);

    if (atOnce == 0) {
        if (kind == 0) {
            lbl_8058093C += ScriptNumber('v', 0);
        } else {
            lbl_80580940 += ScriptNumber('v', 0);
        }
    } else {
        lbl_80580B64->mDamage.mLife += ScriptNumber('v', 0);
        if (kind != 0 && lbl_80580B64->mDamage.mLife <= 0) {
            lbl_80580B64->mDamage.mLife = 1;
        }
    }
    return 0;
}

/* The script's command 0x1842B3. */
s32 SnakeStatus2Command(void) {
    SnakeOwnSet2(0x10000);
    return 0;
}
