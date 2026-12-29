#include "Engine/ObjectDraw.h"
#include "Game/Scene.h"

/* What a cutscene sets: lights. And its places as matrices. */

#define PI 3.1415927f

s32 fn_7F198404(void) {
    return 0;
}

s32 fn_7F19840C(const s32* values) {
    LightSetShade(values[0], values[1], values[2]);
    return 0;
}

s32 fn_7F198440(const s32* color, const Vec4* direction) {
    Vec4 way;

    VecNormalize(direction, &way);
    PSVEC4Scale(&way, &way, 4096.0f);
    LightSetBallDirection((s32)way.x, (s32)way.y, (s32)way.z);
    LightSetBall(color[0], color[1], color[2]);
    return 0;
}

s32 fn_7F198524(void) {
    return gCurrentMap;
}

void fn_7F198534(const ScenePlace* from, Matrix* to) {
    f32 y = PI * from->mTurn.y / 2048.0f;
    f32 z = PI * from->mTurn.z / 2048.0f;

    MatrixTurnX(&kIdentity, to, PI * from->mTurn.x / 2048.0f);
    MatrixTurnY(to, to, y);
    MatrixTurnZ(to, to, z);
    *(Vec*)&to->mRow[3] = from->mPosition;
}
