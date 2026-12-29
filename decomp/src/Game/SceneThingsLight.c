#include "Game/GasMaskDisplay.h"
#include "Game/SceneFx.h"
#include "Game/SceneThings.h"
#include "Game/Waterfall.h"

/* Functions of the cutscenes' table (Game/SceneThings.h): effects whose files aren't written yet. */

void* fn_7F1B26D8(s32 r3, const SceneValue* values) {
    return NewGasMaskDisplay();
}

void* fn_7F1B26F8(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 ab, abg;

    SCENE_TURN(at, values);
    fn_7F114B40(&at, &at, (Vec4*)&values[1]);
    ab = values[6].i[3] << 1 | values[6].i[2] << 8;     /* the other way round here: red is the highest byte */
    abg = ab | values[6].i[1] << 16;
    return NewSceneWaterfall(&at, values[3].i[0], (Vec4*)&values[4], abg | values[6].i[0] << 24,
                             values[5].f[0], values[5].f[1], values[5].f[2], values[5].f[3], values[7].f[0]);
}

void* fn_7F1B27B8(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneStarterB(&at);
}
