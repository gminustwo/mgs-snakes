#include "Game/GuardTools.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/SecondView.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Game/Watcher.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Small functions that the guards' files share: places, angles, options of the script. */


#define kPi 3.1415927f
#define RADIANS(angle) (kPi * (angle) / 2048.0f)
#define ANGLE(radians) (s32)(2048.0f * (radians) / kPi)
#define HALF_TURN(angle) ((angle) & 0x800 ? (s32)((u32)(angle) | ~0xFFFLL) : (angle) & 0xFFF)     /* -2048 up to 2047 */

enum { kCountMost = 30000 };

extern s32 lbl_80556DB8;            /* counts the same for this stage (a guess) */


void fn_7F173514(void) {
    if (GameStatus(0x80000000) == 0) {
        gState->x16a_++;
        if (gState->x16a_ > kCountMost) {
            gState->x16a_ = kCountMost;
        }
    }
}

void fn_7F173570(void) {
    gState->x16c_++;
    lbl_80556DB8++;
    lbl_80556CAC |= 4;
    if (gState->x16c_ > kCountMost) {
        gState->x16c_ = kCountMost;
    }
}

void fn_7F1735CC(void) {
    gState->x15b8_[1]++;
    if (gState->x15b8_[1] > kCountMost) {
        gState->x15b8_[1] = kCountMost;
    }
}

s32 fn_7F173600(const Vec4* at, const Angles* angles, s32 grounds, s32 r6, s32 r7, f32 length) {
    ControlWall floors[2];
    Vec4 to;
    Vec4 way;
    f32 heights[2];
    f32 height;
    s32 slope;
    s32 found = fn_7F106A30(grounds, (Vec4*)at, r6, r7);

    if (found) {
        fn_7F106FC0(heights);
        fn_7F106DDC(floors, NULL);
    }
    if (!(found & 1)) {
        return 0;
    }
    TransformMake((Vec4*)at, angles);
    to.x = to.y = 0.0f;
    to.z = length;
    TransformPoints(&to, &to, 1);
    fn_7F1070C0(&height, &to, floors);
    way.x = height - heights[0];
    way.z = length;
    slope = -VecYaw(&way);
    if (slope < -0x800) {
        slope += 0x1000;
    }
    return slope;
}

f32 fn_7F1736F0(Vec4* at, s32 map, s32 r5, s32 r6) {
    f32 heights[2];
    s32 found = fn_7F106A30(map, at, r5, r6);

    if (found) {
        fn_7F106FC0(heights);
    }
    if (!(found & 1)) {
        heights[0] = -1000000.0f;
    }
    if (!(found & 2)) {
        heights[1] = 1000000.0f;
    }
    return heights[0];
}

s32 fn_7F173760(Vec4* at) {
    Vec4 way;
    Camera* camera = ViewGet(0);
    f32 length;

    PSVEC4Subtract(at, camera, &way);
    length = VecLength(&way);
    if (camera->mZoom == 0.0f) {
        camera->mZoom = 0.00001f;
    }
    return length / (camera->mZoom / 2.0f);
}

void fn_7F1737F0(void* object, s32 flags) {
    if (object != NULL) {
        ((Object*)object)->mFlags &= ~flags;
    }
}

void fn_7F173808(void* object, s32 flags) {
    if (object != NULL) {
        ((Object*)object)->mFlags |= flags;
    }
}

void fn_7F173820(Object* object, s32 flags) {
    s32 kept = ~flags;
    s32 i;

    object->mFlags &= kept;
    for (i = 0; i < object->mPartCount; i++) {
        object->mParts[i].mFlags &= kept;
    }
}

void fn_7F173864(Object* object, s32 flags) {
    s32 i;

    object->mFlags |= flags;
    for (i = 0; i < object->mPartCount; i++) {
        object->mParts[i].mFlags |= flags;
    }
}

f32 fn_7F1738A4(Motion* motion) {
    return fn_7F174108(&motion->mStep);
}

s32 fn_7F1738C8(MotionLayer* layer) {
    return layer->mTime / layer->mUnit;
}

s32 fn_7F1738EC(MotionLayer* layer) {
    return (layer->mLength - layer->mTime) / layer->mUnit;
}

s32 fn_7F173918(s32 maps1, s32 maps2) {
    s32 shown;

    if (maps1 & maps2) {
        return 1;
    }
    shown = ChannelMaps(0);
    if ((shown & maps1) && (shown & maps2)) {
        return 1;
    }
    return 0;
}

Vec4 gFromHead = {0.0f, 600.0f, 200.0f, 0.0f};

void fn_7F173978(Body* body, const Vec4* to, s32 map) {
    Matrix matrix;
    Vec4 from;

    TransformSet(&body->mObject->mParts[12].mMatrix);
    TransformMove(&gFromHead);
    TransformGet2(&matrix);
    MatrixReadPlace(&matrix, &from);
    fn_7F22EEB8(&from, (Vec4*)to, 180, 60, 2.0f, 8.0f, 0.4f, map);
}

/* That box's whole name, 0: it isn't in it. */
s32 fn_7F173A00(Control* control, s32 name) {
    ControlZones* zones = (ControlZones*)control;
    u32* names = zones->mNames;
    s32 count = zones->mCount;

    name &= 0xFFFFFF;
    while (--count >= 0) {
        if ((*names & 0xFFFFFF) == name) {
            return *names;
        }
        names++;
    }
    return 0;
}

/* The same as fn_7F12A86C in Game/WatcherHelp.c. */
s32 fn_7F173A34(Control* control, f32 length) {
    Vec4 at;
    Vec4 way;
    f32 height;
    s32 slope;

    if (control->mFloor == NULL) {
        return 0;
    }
    TransformMake(&control->mPosition, &control->mRotation);
    at.x = at.y = 0.0f;
    at.z = length;
    TransformPoints(&at, &at, 1);
    fn_7F1070C0(&height, &at, control->mFloor);
    way.x = height - control->mGround;
    way.z = length;
    slope = -VecYaw(&way);
    if (slope < -0x800) {
        slope += 0x1000;
    }
    return slope;
}

void fn_7F173AF0(void** actor) {
    if (*actor != NULL) {
        ActorEnd(*actor);
        *actor = NULL;
    }
}

s32 fn_7F173B30(s32 count) {
    return (u32)Random() % count;
}

s32 fn_7F173B8C(s32 range) {
    return range - (u32)Random() % (range * 2);
}

s32 fn_7F173BCC(Control* control, s32 yaw) {
    s32 wall;
    s32 left, right;
    s32 way;

    if (control->mWallCount > 0) {
        return -1;
    }
    wall = VecYaw(&control->mToWalls[0]);
    if (fn_7F1743E8(yaw, wall) > 0x2A8) {
        return -1;
    }
    left = (wall + 0x2A8) & 0xFFF;
    right = (wall - 0x2A8) & 0xFFF;
    way = fn_7F1743E8(yaw, left);
    return way < fn_7F1743E8(yaw, right) ? left : right;
}

void fn_7F173C6C(Body* body, s32 map) {
    gCurrentMap = map;
    body->mTextureSet = map;
    ObjectUseTextures(body->mObject, map);
}

void fn_7F173CD0(Object* from, Object* to) {
    s32 i, count;

    PSMTX44Copy(&from->mMatrix, &to->mMatrix);
    count = from->mPartCount < to->mPartCount ? from->mPartCount : to->mPartCount;
    for (i = 0; i < count; i++) {
        Matrix* matrix = &from->mParts[i].mMatrix;

        to->mParts[i].mMatrix = *matrix;
    }
}

s32 fn_7F173D6C(Matrix* matrix) {
    Vec4 angles;
    Vec4 cosines;
    Vec4 sines;

    if (AbsF(matrix->mRow[0].y) > AbsF(matrix->mRow[2].y)) {
        sines.x = matrix->mRow[2].x;
        cosines.x = matrix->mRow[2].z;
    } else {
        cosines.x = matrix->mRow[0].x;
        sines.x = -matrix->mRow[0].z;
    }
    fn_7F10F6E8(&angles, &sines, &cosines);
    return ANGLE(angles.x);
}

s32 fn_7F173E40(Matrix* matrix) {
    Vec4 angles;
    Vec4 cosines;
    Vec4 sines;

    cosines.x = matrix->mRow[1].y;
    sines.x = -matrix->mRow[2].y;
    fn_7F10F6E8(&angles, &sines, &cosines);
    return ANGLE(angles.x);
}

void MatrixReadPlace(const Matrix* from, Vec4* place) {
    place->x = from->mRow[3].x;
    place->y = from->mRow[3].y;
    place->z = from->mRow[3].z;
}

void fn_7F173EC4(const Vec4* place, Matrix* to) {
    to->mRow[3].x = place->x;
    to->mRow[3].y = place->y;
    to->mRow[3].z = place->z;
}

void fn_7F173EE0(Matrix* matrix, const Vec4* scale) {
    matrix->mRow[0].x *= scale->x;
    matrix->mRow[1].x *= scale->x;
    matrix->mRow[2].x *= scale->x;
    matrix->mRow[0].y *= scale->y;
    matrix->mRow[1].y *= scale->y;
    matrix->mRow[2].y *= scale->y;
    matrix->mRow[0].z *= scale->z;
    matrix->mRow[1].z *= scale->z;
    matrix->mRow[2].z *= scale->z;
}

void fn_7F173F74(Matrix* to, const Angles* angles) {
    f32 x, z;
    s32 y;

    z = RADIANS(HALF_TURN(angles->z));
    x = RADIANS(HALF_TURN(angles->x));
    y = HALF_TURN(angles->y);

    PSMTX44Identity(to);
    MatrixTurnZ(to, to, z);
    MatrixTurnX(to, to, x);
    MatrixTurnY(to, to, RADIANS(y));
    to->mRow[3].x = 0.0f;
    to->mRow[3].y = 0.0f;
    to->mRow[3].z = 0.0f;
}

f32 fn_7F174108(const Vec4* way) {
    f32 x = way->x * way->x;
    f32 z = way->z * way->z;

    return sqrtf(x + z);
}

s32 fn_7F17413C(const Vec4* way) {
    f32 x, y, z;

    x = way->x * way->x;
    y = way->y * way->y;
    z = way->z * way->z;
    return sqrtf(x + y + z);
}

s32 fn_7F174188(const Vec4* way) {
    return ANGLE(Atan2F(way->x, way->z)) & 0xFFF;
}

s32 fn_7F1741D8(const Vec4* way) {
    return ANGLE(Atan2F(fn_7F174108(way), way->y)) & 0xFFF;
}

void fn_7F174234(const Vec4* way, Angles* angles) {
    angles->x = fn_7F1741D8(way);
    angles->y = fn_7F174188(way);
    angles->z = 0;
}

s32 fn_7F17427C(const Vec4* from, const Vec4* to) {
    Vec4 way;

    PSVEC4Subtract(to, from, &way);
    return fn_7F174188(&way);
}

s32 fn_7F1742B4(const Vec4* from, const Vec4* to) {
    Vec4 way;
    s32 length;

    PSVEC4Subtract(to, from, &way);
    length = fn_7F174108(&way);
    return length;
}

s32 fn_7F1742F8(const Vec4* from, const Vec4* to) {
    Vec4 way;

    PSVEC4Subtract(to, from, &way);
    return fn_7F17413C(&way);
}

f32 fn_7F174330(s32 angle) {
    return sinf(RADIANS(angle));
}

f32 fn_7F17438C(s32 angle) {
    return cosf(RADIANS(angle));
}

s32 fn_7F1743E8(s32 a, s32 b) {
    s32 way = (b - a) & 0xFFF;

    return way <= 0x800 ? way : 0x1000 - way;
}

s32 fn_7F174404(const Vec4* a, const Vec4* b) {
    Vec4 way;
    s32 length;

    PSVEC4Subtract(a, b, &way);
    length = fn_7F17413C(&way);
    return length > 0 ? length : -length;
}

s32 fn_7F17443C(const Vec4* a, const Vec4* b, s32 range) {
    f32 x = a->x - b->x;
    f32 z = a->z - b->z;

    if ((s32)x > -range && (s32)x < range && (s32)z > -range && (s32)z < range) {
        return 1;
    }
    return 0;
}

/* The shortest way round through up to 8 places, by trying all orders. */
enum { kStops = 8, kNoLength = 0xFF, kLongest = 1786 };

extern s32 lbl_80572F10;            /* the shortest length so far, */
extern s32 lbl_80572F14;            /* how many places the way has that is tried now */
extern s32 lbl_80572F18[kStops];    /* the best order */
extern s32 lbl_80572F38[kStops];    /* and the one that is tried */

/* Goes on from "from" to the "count" places that are left. */
void fn_7F1744A8(s32 last, s32 from, s32* left, s32 count, s32 length) {
    s32 rest[7][6];
    s32 i, k;
    s32 now;

    if (count == 1) {
        now = length + gZoneLengths[from][left[0]];
        if (gZoneLengths[from][left[0]] == 0) {
            now += kNoLength;
        }
        if (now < lbl_80572F10) {
            lbl_80572F10 = now;
            lbl_80572F38[lbl_80572F14] = left[0];
            memcpy(lbl_80572F18, lbl_80572F38, (last + 1) * sizeof(s32));
        }
        return;
    }
    for (i = 0; i < count; i++) {
        now = length + gZoneLengths[from][left[i]];
        if (gZoneLengths[from][left[i]] == 0) {
            now += kNoLength;
        }
        if (now < lbl_80572F10) {
            for (k = 0; k < count; k++) {
                if (i > k) {
                    rest[i][k] = left[k];
                } else if (i < k) {
                    rest[i][k - 1] = left[k];
                }
            }
            lbl_80572F38[lbl_80572F14] = left[i];
            lbl_80572F14++;
            fn_7F1744A8(last, left[i], rest[i], count - 1, now);
            lbl_80572F14--;
        }
    }
}

s32 fn_7F17465C(s32 count, s32* order) {
    s32 left[kStops];
    s32 i, k;

    for (i = 0; i < kStops; i++) {
        lbl_80572F38[i] = 9999;
        lbl_80572F18[i] = 9999;
    }
    lbl_80572F38[0] = 0;
    lbl_80572F14 = 1;
    lbl_80572F10 = kLongest;
    for (i = 1; i < count; i++) {
        left[i - 1] = i;
    }
    fn_7F1744A8(count, 0, left, count - 1, 0);
    lbl_80572F18[count] = 0;
    memcpy(order, lbl_80572F18, (count + 1) * sizeof(s32));
    /* a guess: these printed something */
    for (i = 0; i < count; i++) {
        for (k = 0; k < count; k++) {
        }
    }
    for (i = 0; i < count; i++) {
    }
    return lbl_80572F10;
}

void fn_7F174790(s32 name, ScriptArgs* args) {
    if (name != 0) {
        ScriptCall(name, args);
    }
}

s32 ScriptVector(char* at, Vec4* out) {
    s32 values[4];

    if (ScriptMore() != NULL) {
        ScriptNextVector(values);
        out->x = values[0];
        out->y = values[1];
        out->z = values[2];
        return 0;
    }
    return -1;
}

s32 fn_7F174860(Vec4* to) {
    s32 values[4];
    s32 count = 0;

    while (ScriptMore() != NULL) {
        ScriptNextVector(values);
        count++;
        to->x = values[0];
        to->y = values[1];
        to->z = values[2];
        to++;
    }
    return count;
}

/* Each point is followed by the name of its map, only the last one may do without. */
s32 fn_7F174920(Vec4* to, s32* maps) {
    s32 values[4];
    s32 map, zone;
    s32 count = 0;

    while (ScriptMore() != NULL) {
        ScriptNextVector(values);
        to->x = values[0];
        to->y = values[1];
        to->z = values[2];
        if (ScriptMore() == NULL) {
            fn_7F103FE4(to, &map, &zone);
            *maps = MapBitAgain(map);
        } else {
            *maps = MapsGrounds(MapBitOfName(ScriptNextNumber()));
        }
        to++;
        maps++;
        count++;
    }
    return count;
}

s32 fn_7F174A24(void) {
    s32 count = 0;

    while (ScriptMore() != NULL) {
        s32 name = ScriptNextNumber();
        char* next = ScriptMore();

        ScriptCall(name, NULL);
        ScriptGoOnAt(next);
        count++;
    }
    return count;
}
