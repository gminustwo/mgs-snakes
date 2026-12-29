#include "Engine/Prim.h"
#include "Game/Map.h"
#include "Game/WallSmoke.h"
#include "Game/Walls.h"

#define PI 3.1415937f

/* Smoke from a thing that breaks: away from the walls beside it, and up if it stands on the ground. */
s32 WallSmokeAt(Vec4* at) {
    ControlWall walls[2];
    Vec4 way;
    f32 heights[2];
    s32 flags[2];
    Angles turn;
    f32 pitch, height, yaw;
    s32 grounds, found;

    found = fn_7F1081A8(grounds = MapsGrounds(gTextureSet), at, 2000, 15, 0, 2000);

    turn.y = 0;
    turn.z = 0;
    pitch = 0.0f;
    if (found) {
        fn_7F108634(walls, flags);
        fn_7F108740(&way);
        yaw = Atan2F(way.x, way.z);
        turn.y = (s32)(0.5f + 2048.0f * yaw / PI) & 0xFFF;
        pitch = PI / 2.0f;
        if (fn_7F106A30(grounds, at, 15, 0) & 1) {
            fn_7F106FC0(heights);
            height = at->y - heights[0];
            if (height > 0.0f) {
                pitch += asinf(height / 64000.0f);
            }
        }
    }
    turn.x = (s32)(0.5f + 1024.0f * pitch / PI) & 0xFFF;
    NewWallSmoke(at, &turn);
    return 0;
}
