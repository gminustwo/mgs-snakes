#include "Sdk/AX.h"

/* The function that turns this on isn't in the game: nobody sets sOn. */
static AXProfile* sProfiles;
static u32 sProfileCount;
static u32 sIndex;
static u32 sOn;

AXProfile* AXGetProfile(void) {
    if (sOn != 0) {
        AXProfile* profile = &sProfiles[sIndex];
        sIndex++;
        sIndex %= sProfileCount;
        return profile;
    }
    return NULL;
}
