#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Ground.h"
#include "Game/WallBounce.h"
#include "Game/Walls.h"

/* The game's mistake: the new place goes over the parameter and what lies behind it on the stack, not to where it points. Nothing there is used any more,
   but another compiler may keep something else there. */
#ifdef __MWERKS__
#define LOST (Vec4*)&to
#else
#define LOST &met
#endif

/* One frame of something small that flies and bounces off walls and the ground. Where it is goes to to, the velocity changes when it hits something: it
   is mirrored and multiplied by one of the two factors, and to stays as it is. 0: it flew on, 1: a wall, 2: the ground. */
s32 WallBounce(Vec4* to, Vec4* at, Vec4* velocity, u32 grounds, f32 f1, f32 radius, const Vec4* groundFactor, const Vec4* wallFactor) {
    s32 kinds[2];
    ControlWall wall[2];            /* only the first one is looked at */
    Vec4 step;
    Vec4 normal;
    Vec4 met;
    Vec4 next;
    s32 what;
    f32 length;

    length = VecLength(velocity);
    if (length == 0.0f) {
        length = 1e-6f;
    }
    length = 1.0f + 1.41421f * radius / length;
    step.x = velocity->x * length;
    step.y = velocity->y * length;
    step.z = velocity->z * length;
    ViewCamera(0);
    PSVEC4Add(at, &step, &next);
    what = fn_7F10B744(grounds, at, &next, 0xF, 0x2004, 0);
    if (what == 1) {
        fn_7F10B7C4(&met);
        fn_7F10B784(wall, kinds);
        normal.x = wall->z1 - wall->z0;
        normal.y = 0.0f;
        normal.z = wall->x0 - wall->x1;
        MirrorDirection(&normal, velocity, velocity);
        fn_7F115684(velocity, velocity, wallFactor);
        PSVEC4Add(&next, &normal, LOST);
        return 1;
    }
    if (what == 2) {
        fn_7F10B7C4(&met);
        fn_7F115684(velocity, velocity, groundFactor);
        PSVEC4Add(&next, &normal, LOST);
        return 2;
    }
    *to = next;
    return 0;
}
