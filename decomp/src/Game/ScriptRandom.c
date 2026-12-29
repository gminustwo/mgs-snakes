#include "Engine/Script.h"
#include "Runtime/String.h"

/* A function of the scripts (the table at 7F46E994): a random number below the one given. */
s32 ScriptRandom(void) {
    s32 range = ScriptNextNumber();

    return (rand() >> 8) % range;
}
