#include "Game/DemoEffects.h"
#include "Game/ScenePanel.h"
#include "Game/SceneThings.h"

/* Three more functions of the cutscenes' table, see Game/SceneEffects.c. */


void* fn_7F1B0FCC(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewPanelSource(&at);
}

void* fn_7F1B1034(s32 r3, const SceneValue* values) {
    Matrix at;
    Vec4 color;

    SCENE_TURN(at, values);
    Vec4FromInts(&color, values[3].i);
    return NewDemoSparks(&at, &color);
}

void* fn_7F1B1148(s32 r3, const SceneValue* values) {
    return NewCamcorder();
}
