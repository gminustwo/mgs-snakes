#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Script.h"
#include "Game/SmokePlume.h"

/* A script's command: smoke that rises from a place for good, each time a little lighter or darker. */
void* NewScriptPlume(s32 name, s32 map) {
    Matrix at;
    Vec4 place;                     /* not set without the option "p" */
    s32 values[4];
    SmokePlume* plume;
    u8 blue = 30.0f * Random01() + 140.0f;
    s8 alpha = 4.0f * Random01() + 6.0f;
    u32 color = alpha << 24 | blue << 16 | 0xAAAA;

    if (ScriptFind('p') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &place);
    }
    PSMTX44Identity(&at);
    at.mRow[3].x = place.x;
    at.mRow[3].y = place.y;
    at.mRow[3].z = place.z;
    plume = NewSmokePlumeSized(&at, -1, color, 320, 320, 1, map);
    ActorSend(plume, 0, 0);
    return plume;
}
