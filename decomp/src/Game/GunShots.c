#include "Engine/Light.h"
#include "Engine/Math.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GunFlash.h"
#include "Game/GunShots.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* What is seen when a gun fires, one function for each kind: the flash in front of the muzzle, a jet of drops of light, sparks, a point
 * light, for some the sound as well. All places are in the gun's own directions: the barrel points to -y.
 * The tables' names end in the last digits of their function's address. */

/* The size of one picture of a flash: up to 40 more than the least. */
#define RANDOM_SIZE(least) ((f32)((u32)Random() % 40 + (least)))

#define RANDOM_SIZES(sizes)         \
    sizes[0] = RANDOM_SIZE(60); \
    sizes[1] = RANDOM_SIZE(60); \
    sizes[2] = RANDOM_SIZE(60); \
    sizes[3] = RANDOM_SIZE(60); \
    sizes[4] = RANDOM_SIZE(55); \
    sizes[5] = RANDOM_SIZE(55); \
    sizes[6] = RANDOM_SIZE(50); \
    sizes[7] = RANDOM_SIZE(50)

static void fn_7F260174(Matrix* gun, s32 flags, s32 effects) {
}

static Vec4 sPoints0178[4] = {
    {18.0f, -303.0f, 60.0f, 1.0f}, {18.0f, -403.0f, 60.0f, 1.0f}, {18.0f, -458.0f, 60.0f, 1.0f}, {18.0f, -488.0f, 60.0f, 1.0f}
};
static Vec4 sSpread0178 = {50.0f, 50.0f, 50.0f, 0.0f};
static f32 sSizes0178[4] = {150.0f, 100.0f, 75.0f, 50.0f};
static u8 sGrays0178[4] = {55, 30, 20, 10};

void fn_7F260178(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    Vec4 color, at, unused, speed, lamp;
    Angles from, range;

    NewGunFlash(4, gun, sPoints0178, sSizes0178, sGrays0178);
    TransformSet(gun);
    TransformMove(&sPoints0178[0]);
    TransformGet2(&matrix);
    if (effects & kShotSparks) {
        from.x = 0x100;
        from.y = 0;
        from.z = 0;
        range.x = 0x600;
        range.y = 0x1000;
        range.z = 0;
        color.x = 50.0f;
        color.y = 25.0f;
        color.z = 25.0f;
        color.w = 100.0f;
        fn_7F1D4B50(4, &matrix, &from, &range, 36.0f, 16.0f, 0.5f, 1.0f, &color, 6);
    }
    at.x = 18.0f;
    at.y = -303.0f;
    at.z = 60.0f;
    at.w = 1.0f;
    TransformSet(gun);
    TransformPoints(&at, &unused, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    at.x = 0.0f;
    at.y = Random01();
    at.z = 5.0f * Random01() + -30.0f;
    at.w = 1.0f;
    TransformDirections(&at, &speed, 1);
    at.x = 18.0f;
    at.y = -303.0f;
    at.z = 60.0f;
    at.w = 1.0f;
    fn_7F2600FC(20, gun, &at, &speed, 10, 200.0f, &sSpread0178, 4.0f);
    SoundPlayAt(0x75, &matrix.mRow[3], 0);
    if (effects & kShotLight) {
        lamp.x = 18.0f;
        lamp.y = -500.0f;
        lamp.z = 60.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
    }
}

static Vec4 sSpread0494 = {50.0f, 50.0f, 50.0f, 0.0f};
static Vec4 sPoints0494[4] = {
    {17.5f, -275.0f, 60.0f, 1.0f}, {17.5f, -375.0f, 60.0f, 1.0f}, {17.5f, -430.0f, 60.0f, 1.0f}, {17.5f, -460.0f, 60.0f, 1.0f}
};
static f32 sSizes0494[4] = {150.0f, 100.0f, 75.0f, 50.0f};
static u8 sGrays0494[4] = {56, 20, 10, 6};

void fn_7F260494(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    Vec4 at, color, place, speed, lamp;
    Angles from, range;
    s32 isQuiet = flags & kShotQuiet;
    s32 step;

    if (isQuiet) {
        at.x = 17.5f;
        at.y = -466.5f;
        at.z = 70.5f;
        at.w = 1.0f;
    } else {
        at.x = 17.5f;
        at.y = -275.0f;
        at.z = 60.0f;
        at.w = 1.0f;
        step = -((u32)Random() % 20) - 60;
        NewGunFlash(4, gun, sPoints0494, sSizes0494, sGrays0494);
        NewGunFlashSlow(4, gun, &at, sSizes0494, sGrays0494, step);
    }
    TransformSet(gun);
    TransformMove(&sPoints0494[0]);
    TransformGet2(&matrix);
    if (!isQuiet) {
        from.x = 0x100;
        from.y = 0;
        from.z = 0;
        range.x = 0x600;
        range.y = 0x1000;
        range.z = 0;
        color.x = 50.0f;
        color.y = 25.0f;
        color.z = 25.0f;
        color.w = 100.0f;
        fn_7F1D4B50(4, &matrix, &from, &range, 36.0f, 16.0f, 0.5f, 1.0f, &color, 6);
    }
    place.x = 17.5f;
    place.y = -360.0f;
    place.z = 20.0f;
    place.w = 1.0f;
    speed.x = 0.0f;
    speed.y = 0.0f;
    speed.z = -(5.0f * Random01() + 40.0f);
    speed.w = 1.0f;
    if (flags & kShotNear) {
        fn_7F2600FC(40, gun, &place, &speed, 10, 160.0f, &sSpread0494, 4.0f);
        speed.z = 60.0f * Random01() + 110.0f;
        fn_7F2600FC(10, gun, &place, &speed, 10, 320.0f, &sSpread0494, 4.0f);
    } else {
        fn_7F2600FC(40, gun, &place, &speed, 10, 160.0f, &sSpread0494, 4.0f);
    }
    if (effects & kShotLight) {
        lamp.x = 17.5f;
        lamp.y = -560.0f;
        lamp.z = 60.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

void fn_7F260828(Matrix* gun, s32 flags) {
    fn_7F260494(gun, 0, 0);
}

static Vec4 sSpread0850 = {50.0f, 50.0f, 50.0f, 0.0f};
static f32 sSizes0850[4] = {170.0f, 120.0f, 95.0f, 70.0f};
static u8 sGrays0850[4] = {62, 26, 16, 12};

void fn_7F260850(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    Vec4 speed, offset, at, lamp;

    speed.x = 0.0f;
    speed.y = 2.0f * Random01();
    speed.z = -(20.0f * Random01() + 30.0f);
    speed.w = 0.0f;
    if (flags & kShotQuiet) {
        at.x = 17.5f;
        at.y = -501.0f;
        at.z = 78.7f;
        at.w = 1.0f;
    } else {
        at.x = 7.5f;
        at.y = -314.0f;
        at.z = 78.7f;
        at.w = 1.0f;
        NewGunFlashSlow(4, gun, &at, sSizes0850, sGrays0850, -(rand() % 20) - 60);
    }
    if (flags & kShotNear) {
        fn_7F26014C(40, gun, &at, &speed, 10, 160.0f, &sSpread0850, 4.0f);
        speed.z = 60.0f * Random01() + 110.0f;
        fn_7F26014C(20, gun, &at, &speed, 10, 320.0f, &sSpread0850, 4.0f);
    } else {
        fn_7F26014C(40, gun, &at, &speed, 10, 160.0f, &sSpread0850, 4.0f);
    }
    offset = lbl_7F493220;
    offset.y = 10.0f;
    PSVEC4Add(&offset, &at, &offset);
    TransformSet(gun);
    TransformMove(&offset);
    TransformGet2(&matrix);
    if (effects & kShotLight) {
        lamp.x = 17.5f;
        lamp.y = -560.0f;
        lamp.z = 60.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sMuzzle0B40 = {0.0f, -790.0f, 105.0f, 1.0f};
static f32 sSizes0B40[6] = {80.0f, 78.0f, 76.0f, 71.0f, 67.0f, 62.0f};
static u8 sGrays0B40[6] = {38, 38, 34, 30, 27, 24};

void fn_7F260B40(Matrix* gun) {
    Vec4 points[6];
    Matrix matrix;
    s32 i;

    for (i = 0; i < 6; i++) {
        points[i].x = 0.0f;
        points[i].y = i == 0 ? -900.0f : points[i - 1].y + -60.0f;
        points[i].z = 105.0f;
        points[i].w = 1.0f;
    }
    NewGunFlash(6, gun, points, sSizes0B40, sGrays0B40);
    TransformSet(gun);
    TransformMove(&sMuzzle0B40);
    TransformGet2(&matrix);
    NewGunFlashPuffs(&matrix);
}

static u8 sFamasGrays[5] = {36, 36, 36, 30, 24};

static Vec4 sPoints0C24[5] = {
    {0.0f, -237.0f, 0.0f, 1.0f}, {0.0f, -287.0f, 0.0f, 1.0f}, {0.0f, -337.0f, 0.0f, 1.0f}, {0.0f, -387.0f, 0.0f, 1.0f},
    {0.0f, -437.0f, 0.0f, 1.0f}
};
static f32 sSizes0C24[5] = {40.0f, 37.0f, 37.0f, 33.0f, 30.0f};

void fn_7F260C24(Matrix* gun) {

    NewGunFlash(5, gun, sPoints0C24, sSizes0C24, sFamasGrays);
    NewGunFlashPuffs(gun);
}

static Vec4 sPoints0C78[5] = {
    {19.5f, -537.0f, 72.0f, 1.0f}, {19.5f, -587.0f, 72.0f, 1.0f}, {19.5f, -637.0f, 72.0f, 1.0f}, {19.5f, -687.0f, 72.0f, 1.0f},
    {19.5f, -737.0f, 72.0f, 1.0f}
};
static f32 sSizes0C78[5] = {80.0f, 75.0f, 75.0f, 70.0f, 70.0f};

void fn_7F260C78(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    Matrix lit;
    Vec4 muzzle, lamp;

    NewGunFlash(5, gun, sPoints0C78, sSizes0C78, sFamasGrays);
    muzzle.x = 19.5f;
    muzzle.y = -515.7f;
    muzzle.z = 72.0f;
    TransformSet(gun);
    TransformMove(&muzzle);
    TransformGet2(&matrix);
    NewGunFlashPuffs(&matrix);
    if (effects & kShotLight) {
        lamp.x = 19.5f;
        lamp.y = -715.0f;
        lamp.z = 72.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&lit);
        LightAddPoint(&lit.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sSpread0D98 = {50.0f, 50.0f, 50.0f, 0.0f};
static Vec4 sPoints0D98[4] = {
    {20.0f, -232.0f, 54.5f, 1.0f}, {20.0f, -310.0f, 54.5f, 1.0f}, {20.0f, -390.0f, 54.5f, 1.0f}, {20.0f, -410.0f, 54.5f, 1.0f}
};
static f32 sSizes0D98[4] = {125.0f, 75.0f, 50.0f, 25.0f};
static u8 sGrays0D98[4] = {48, 20, 12, 4};

void fn_7F260D98(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix, lit;
    Vec4 color, lamp, place, speed;
    Angles from, range;

    NewGunFlash(4, gun, sPoints0D98, sSizes0D98, sGrays0D98);
    TransformSet(gun);
    TransformMove(&sPoints0D98[0]);
    TransformGet2(&matrix);
    from.x = 0x100;
    from.y = 0;
    from.z = 0;
    range.x = 0x600;
    range.y = 0x1000;
    range.z = 0;
    color.x = 50.0f;
    color.y = 25.0f;
    color.z = 25.0f;
    color.w = 100.0f;
    fn_7F1D4B50(4, &matrix, &from, &range, 24.0f, 12.0f, 0.5f, 1.0f, &color, 6);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -432.0f;
        lamp.z = 54.5f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&lit);
        LightAddPoint(&lit.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
    place.x = 20.0f;
    place.y = -310.0f;
    place.z = 54.5f;
    place.w = 1.0f;
    speed.x = 0.0f;
    speed.y = 0.0f;
    speed.z = -(5.0f * Random01() + 40.0f);
    speed.w = 1.0f;
    fn_7F2600FC(40, gun, &place, &speed, 10, 140.0f, &sSpread0D98, 4.0f);
}

void fn_7F260FCC(Matrix* gun, s32 flags, s32 effects) {
    fn_7F260D98(gun, flags, effects);
}

static Vec4 sSpread0FEC = {40.0f, 40.0f, 60.0f, 0.0f};

void fn_7F260FEC(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[8];
    Vec4 speed, offset, at, lamp;
    u8 grays[8] = {20, 20, 20, 20, 15, 15, 15, 10};
    s32 drops, count;
    s32 i;
    f32 step;

    speed.x = 0.0f;
    speed.y = -Random01();
    speed.z = -(40.0f * Random01() + 10.0f);
    speed.w = 0.0f;
    RANDOM_SIZES(sizes);
    if (flags & kShotNear) {
        count = 4;
        drops = 4;
        for (i = 0; i < 4; i++) {
            grays[i] /= 2;
            sizes[i] *= 0.5f;
        }
        step = 20.0f * -Random01();
    } else {
        count = 8;
        drops = 10;
        step = 40.0f * -Random01() - 15.0f;
    }
    offset = lbl_7F493220;
    offset.x = 5.0f * RandomBothWays();
    offset.y -= 40.0f;
    if (flags) {
        at.x = 19.5f;
        at.y = -730.0f;
        at.z = 74.0f;
        at.w = 1.0f;
        fn_7F2600FC(drops, gun, &at, &speed, 10, 200.0f, &sSpread0FEC, 6.0f);
        offset = lbl_7F493220;
        offset.y += 10.0f;
        TransformSet(gun);
        TransformMove(&offset);
        TransformGet2(&matrix);
    } else {
        at.x = 19.5f;
        at.y = -560.0f;
        at.z = 72.0f;
        at.w = 1.0f;
        PSVEC4Add(&offset, &at, &offset);
        fn_7F2600FC(drops, gun, &at, &speed, 10, 200.0f, &sSpread0FEC, 6.0f);
        NewGunFlashSlow(count, gun, &offset, sizes, grays, step);
        offset = lbl_7F493220;
        offset.y += 10.0f;
        PSVEC4Add(&offset, &at, &offset);
        TransformSet(gun);
        TransformMove(&offset);
        TransformGet2(&matrix);
        NewMuzzleFlash(&matrix);
    }
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -930.0f;
        lamp.z = 89.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 1250.0f, 2500.0f, 0x283750, 0x300);
    }
}

void fn_7F2615E8(Matrix* gun, s32 flags, s32 effects) {
    fn_7F260FEC(gun, flags, effects);
}

static Vec4 sSpread1608 = {100.0f, 50.0f, 100.0f, 0.0f};
static Vec4 sMuzzle1608 = {17.5f, -395.0f, 57.5f, 0.0f};
static u8 sGrays1608[5] = {60, 25, 15, 8, 5};

void fn_7F261608(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[5];
    Vec4 speed, lamp;
    s32 step;

    speed.x = 0.0f;
    speed.y = -(rand() % 5 + 2);
    speed.z = -(rand() % 30 + 10);
    speed.w = 0.0f;
    sizes[0] = rand() % 20 + 160;
    sizes[1] = rand() % 20 + 135;
    sizes[2] = rand() % 20 + 110;
    sizes[3] = rand() % 20 + 85;
    sizes[4] = rand() % 20 + 65;
    step = -(rand() % 20) - 100;
    fn_7F2600FC(30, gun, &sMuzzle1608, &speed, 4, 250.0f, &sSpread1608, 4.0f);
    NewGunFlashSlow(5, gun, &sMuzzle1608, sizes, sGrays1608, step);
    TransformSet(gun);
    TransformMove(&sMuzzle1608);
    TransformGet2(&matrix);
    if (effects & kShotLight) {
        lamp.x = 17.5f;
        lamp.y = -595.0f;
        lamp.z = 57.5f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

void fn_7F261930(Matrix* gun, s32 flags, s32 effects) {
    fn_7F261608(gun, flags, effects);
}

static Vec4 sSpread1950 = {100.0f, 50.0f, 100.0f, 0.0f};
static Vec4 sMuzzle1950 = {17.0f, -321.0f, 60.0f, 0.0f};
static u8 sGrays1950[5] = {60, 25, 15, 8, 5};

void fn_7F261950(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[5];
    Vec4 speed, lamp;
    s32 step;

    speed.x = 0.0f;
    speed.y = -(rand() % 5 + 2);
    speed.z = -(rand() % 30 + 10);
    speed.w = 0.0f;
    sizes[0] = rand() % 20 + 160;
    sizes[1] = rand() % 20 + 135;
    sizes[2] = rand() % 20 + 110;
    sizes[3] = rand() % 20 + 85;
    sizes[4] = rand() % 20 + 65;
    step = -(rand() % 20) - 100;
    fn_7F2600FC(30, gun, &sMuzzle1950, &speed, 4, 250.0f, &sSpread1950, 4.0f);
    NewGunFlashSlow(5, gun, &sMuzzle1950, sizes, sGrays1950, step);
    TransformSet(gun);
    TransformMove(&sMuzzle1950);
    TransformGet2(&matrix);
    if (effects & kShotLight) {
        lamp.x = 17.5f;
        lamp.y = -605.0f;
        lamp.z = 57.5f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sMuzzle1C78 = {9.0f, -320.0f, 71.0f, 0.0f};
static Vec4 sSpread1C78 = {100.0f, 50.0f, 100.0f, 0.0f};
static u8 sGrays1C78[5] = {50, 30, 10, 5, 5};

void fn_7F261C78(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[5];
    Vec4 speed, lamp;
    s32 step;

    speed.x = 0.0f;
    speed.y = -(rand() % 25 + 2);
    speed.z = -(rand() % 10 + 10);
    speed.w = 0.0f;
    sizes[0] = rand() % 20 + 120;
    sizes[1] = rand() % 20 + 95;
    sizes[2] = rand() % 20 + 80;
    sizes[3] = rand() % 20 + 55;
    sizes[4] = rand() % 20 + 25;
    step = -(rand() % 20) - 60;
    fn_7F2600FC(30, gun, &sMuzzle1C78, &speed, 4, 200.0f, &sSpread1C78, 4.0f);
    NewGunFlashSlow(5, gun, &sMuzzle1C78, sizes, sGrays1C78, step);
    TransformSet(gun);
    TransformMove(&sMuzzle1C78);
    TransformGet2(&matrix);
    SoundPlayAt(0x3A2, &matrix.mRow[3], 1);
    if (effects & kShotLight) {
        lamp.x = 9.0f;
        lamp.y = -520.0f;
        lamp.z = 71.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sMuzzle1FB4 = {20.0f, -660.0f, 92.0f, 0.0f};
static Vec4 sSpread1FB4 = {50.0f, 50.0f, 50.0f, 0.0f};

void fn_7F261FB4(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[8];
    Vec4 speed, offset, lamp;
    u8 grays[8] = {25, 25, 25, 25, 20, 20, 20, 15};
    s32 drops;
    f32 step;

    speed.x = 0.0f;
    speed.y = -Random01();
    speed.z = -(40.0f * Random01() + 10.0f);
    speed.w = 0.0f;
    RANDOM_SIZES(sizes);
    if (flags & kShotNear) {
        drops = 8;
        step = 20.0f * -Random01();
        offset = lbl_7F493220;
        offset.x = 5.0f * RandomBothWays();
        offset.y -= 40.0f;
        PSVEC4Add(&offset, &sMuzzle1FB4, &offset);
        NewGunFlashSlow(4, gun, &offset, sizes, grays, step);
    } else {
        drops = 12;
        step = 40.0f * -Random01() - 15.0f;
        offset = lbl_7F493220;
        offset.x = 5.0f * RandomBothWays();
        offset.y -= 40.0f;
        PSVEC4Add(&offset, &sMuzzle1FB4, &offset);
        NewGunFlashSlow(8, gun, &offset, sizes, grays, step);
    }
    offset = lbl_7F493220;
    offset.y += 10.0f;
    PSVEC4Add(&offset, &sMuzzle1FB4, &offset);
    TransformSet(gun);
    TransformMove(&offset);
    TransformGet2(&matrix);
    NewMuzzleFlash(&matrix);
    NewMuzzleFlash(&matrix);
    speed.x = 0.0f;
    speed.y = -Random01();
    speed.z = -(40.0f * Random01() + 10.0f);
    speed.w = 0.0f;
    fn_7F2600FC(drops, gun, &sMuzzle1FB4, &speed, 10, 240.0f, &sSpread1FB4, 5.0f);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -860.0f;
        lamp.z = 92.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sMuzzle24EC = {20.0f, -670.0f, 82.0f, 0.0f};
static Vec4 sSpread24EC = {50.0f, 50.0f, 50.0f, 0.0f};

void fn_7F2624EC(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[8];
    Vec4 speed, offset, lamp;
    u8 grays[8] = {25, 25, 25, 25, 20, 20, 20, 15};
    s32 drops, count;
    s32 i;
    f32 step;

    speed.x = 0.0f;
    speed.y = -Random01();
    speed.z = -(40.0f * Random01() + 10.0f);
    speed.w = 0.0f;
    RANDOM_SIZES(sizes);
    if (flags & kShotNear) {
        count = 4;
        drops = 4;
        for (i = 0; i < 4; i++) {
            grays[i] /= 2;
            sizes[i] *= 0.5f;
        }
        step = 20.0f * -Random01();
    } else {
        count = 8;
        drops = 12;
        step = 40.0f * -Random01() - 15.0f;
    }
    offset = lbl_7F493220;
    offset.x = 5.0f * RandomBothWays();
    offset.y -= 40.0f;
    PSVEC4Add(&offset, &sMuzzle24EC, &offset);
    NewGunFlashSlow(count, gun, &offset, sizes, grays, step);
    fn_7F2600FC(drops, gun, &sMuzzle24EC, &speed, 10, 240.0f, &sSpread24EC, 5.0f);
    offset = lbl_7F493220;
    offset.y += 10.0f;
    PSVEC4Add(&offset, &sMuzzle24EC, &offset);
    TransformSet(gun);
    TransformMove(&offset);
    TransformGet2(&matrix);
    NewMuzzleFlash(&matrix);
    NewMuzzleFlash(&matrix);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -860.0f;
        lamp.z = 92.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sMuzzle299C = {20.0f, -540.0f, 70.0f, 0.0f};
static Vec4 sSpread299C = {50.0f, 50.0f, 50.0f, 0.0f};

void fn_7F26299C(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[8];
    Vec4 speed, offset, lamp;
    u8 grays[8] = {25, 25, 25, 25, 20, 20, 20, 15};
    f32 step;

    speed.x = 0.0f;
    speed.y = -Random01();
    speed.z = -(40.0f * Random01() + 10.0f);
    speed.w = 0.0f;
    RANDOM_SIZES(sizes);
    step = 40.0f * -Random01() - 15.0f;
    offset = lbl_7F493220;
    offset.x = 5.0f * RandomBothWays();
    offset.y -= 40.0f;
    PSVEC4Add(&offset, &sMuzzle299C, &offset);
    NewGunFlashSlow(8, gun, &offset, sizes, grays, step);
    offset = lbl_7F493220;
    offset.y += 10.0f;
    PSVEC4Add(&offset, &sMuzzle299C, &offset);
    TransformSet(gun);
    TransformMove(&offset);
    TransformGet2(&matrix);
    NewMuzzleFlash(&matrix);
    NewMuzzleFlash(&matrix);
    speed.x = 0.0f;
    speed.y = -Random01();
    speed.z = -(40.0f * Random01() + 10.0f);
    speed.w = 0.0f;
    fn_7F26014C(4, gun, &sMuzzle299C, &speed, 10, 240.0f, &sSpread299C, 5.0f);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -860.0f;
        lamp.z = 92.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 1250.0f, 2500.0f, 0x283750, 0x300);
    }
}

static Vec4 sSpread2E20 = {50.0f, 50.0f, 50.0f, 0.0f};
static Vec4 sMuzzle2E20 = {19.5f, -730.0f, 77.0f, 0.0f};
static u8 sGrays2E20[5] = {40, 40, 30, 25, 20};

void fn_7F262E20(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[5];
    Vec4 speed, lamp;
    s32 step;

    speed.x = 0.0f;
    speed.y = -Random01();
    speed.z = -(30.0f * Random01() + 10.0f);
    speed.w = 0.0f;
    sizes[0] = rand() % 20 + 110;
    sizes[1] = rand() % 20 + 95;
    sizes[2] = rand() % 20 + 70;
    sizes[3] = rand() % 20 + 55;
    sizes[4] = rand() % 20 + 50;
    step = -(rand() % 20) - 40;
    fn_7F2600FC(60, gun, &sMuzzle2E20, &speed, 4, 180.0f, &sSpread2E20, 9.0f);
    NewGunFlashSlow(5, gun, &sMuzzle2E20, sizes, sGrays2E20, step);
    TransformSet(gun);
    TransformMove(&sMuzzle2E20);
    TransformGet2(&matrix);
    if (effects & kShotLight) {
        lamp.x = 19.5f;
        lamp.y = -1000.0f;
        lamp.z = 77.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 1250.0f, 2500.0f, 0x283750, 0x300);
    }
}

void fn_7F2630F4(Matrix* gun, s32 flags, s32 effects) {
    fn_7F262E20(gun, flags, effects);
}

static Vec4 sSpread3114 = {25.0f, 25.0f, 35.0f, 0.0f};
static u8 sGrays3114[5] = {30, 30, 20, 15, 10};

void fn_7F263114(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[5];
    Vec4 speed, color, at, lamp;
    Angles from, range;
    s32 isLeft = flags & kShotLeft;
    s32 step;

    if (isLeft) {
        at.x = -22.5f;
        at.y = -322.0f;
        at.z = 68.0f;
        at.w = 1.0f;
    } else {
        at.x = 17.5f;
        at.y = -342.0f;
        at.z = 67.7f;
        at.w = 1.0f;
    }
    TransformSet(gun);
    TransformMove(&at);
    TransformGet2(&matrix);
    VecToAngles(&matrix.mRow[1], &from);
    from.x -= 0x840;
    range.x = 0x196;
    range.y = 0x178;
    range.z = 0;
    speed.x = 0.0f;
    speed.y = -(rand() % 4 + 1);
    speed.z = -(rand() % 55 + 15);
    speed.w = 0.0f;
    sizes[0] = rand() % 20 + 200;
    sizes[1] = rand() % 20 + 185;
    sizes[2] = rand() % 20 + 160;
    sizes[3] = rand() % 20 + 145;
    sizes[4] = rand() % 20 + 140;
    color.x = 255.0f;
    color.y = 64.0f;
    color.z = 64.0f;
    color.w = 50.0f;
    step = -(rand() % 20) - 60;
    fn_7F260124(30, gun, &at, &speed, 8, 200.0f, &sSpread3114, 4.0f);
    NewGunFlashSlow(5, gun, &at, sizes, sGrays3114, step);
    if (effects & kShotLight) {
        if (isLeft) {
            lamp.x = -22.5f;
            lamp.y = -522.0f;
            lamp.z = 68.0f;
            lamp.w = 1.0f;
        } else {
            lamp.x = 17.5f;
            lamp.y = -542.0f;
            lamp.z = 67.7f;
            lamp.w = 1.0f;
        }
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
    if (effects & kShotSparks) {
        fn_7F1D49C8(4, &matrix.mRow[3], &from, &range, 54.0f, 20.0f, 0.0f, 0.9f, &color, 6);
    }
    SoundPlayAt(0x75, &matrix.mRow[3], 0);
}

static Vec4 sSpread3584 = {40.0f, 40.0f, 60.0f, 0.0f};

void fn_7F263584(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[8];
    Vec4 speed, offset, at, lamp;
    u8 grays[8] = {20, 20, 20, 20, 15, 15, 15, 10};
    s32 drops, count;
    s32 i;
    f32 step;

    speed.x = 0.0f;
    speed.y = -Random01();
    speed.z = -(40.0f * Random01() + 10.0f);
    speed.w = 0.0f;
    RANDOM_SIZES(sizes);
    if (flags & kShotNear) {
        count = 6;
        drops = 4;
        for (i = 0; i < 6; i++) {
            grays[i] -= 4;
            sizes[i] -= 4.0f;
        }
        step = 20.0f * -Random01();
    } else {
        count = 8;
        drops = 10;
        step = 40.0f * -Random01() - 15.0f;
    }
    offset = lbl_7F493220;
    offset.x = 5.0f * RandomBothWays();
    offset.y -= 40.0f;
    if (flags & kShotQuiet) {
        at.x = 20.0f;
        at.y = -730.0f;
        at.z = 89.0f;
        at.w = 1.0f;
        fn_7F2600FC(drops, gun, &at, &speed, 10, 200.0f, &sSpread3584, 6.0f);
        offset = lbl_7F493220;
        offset.y += 10.0f;
        TransformSet(gun);
        TransformMove(&offset);
        TransformGet2(&matrix);
    } else {
        at.x = 20.0f;
        at.y = -560.0f;
        at.z = 89.0f;
        at.w = 1.0f;
        PSVEC4Add(&offset, &at, &offset);
        fn_7F2600FC(drops, gun, &at, &speed, 10, 200.0f, &sSpread3584, 6.0f);
        NewGunFlashSlow(count, gun, &offset, sizes, grays, step);
        offset = lbl_7F493220;
        offset.y += 10.0f;
        PSVEC4Add(&offset, &at, &offset);
        TransformSet(gun);
        TransformMove(&offset);
        TransformGet2(&matrix);
        NewMuzzleFlash(&matrix);
    }
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -930.0f;
        lamp.z = 89.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sMuzzle3B24 = {20.0f, -654.0f, 92.0f, 0.0f};
static Vec4 sSpread3B24 = {50.0f, 50.0f, 50.0f, 0.0f};

void fn_7F263B24(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[8];
    Vec4 speed, offset, lamp;
    u8 grays[8] = {25, 25, 25, 25, 20, 20, 20, 15};
    s32 drops, count;
    s32 i;
    f32 step;

    speed.x = 0.0f;
    speed.y = -(5.0f * Random01() + 3.0f);
    speed.z = -(45.0f * Random01() + 15.0f);
    speed.w = 0.0f;
    RANDOM_SIZES(sizes);
    if (flags & kShotNear) {
        count = 4;
        drops = 4;
        for (i = 0; i < 4; i++) {
            grays[i] /= 2;
            sizes[i] *= 0.5f;
        }
        step = 20.0f * -Random01();
    } else {
        count = 8;
        drops = 26;
        step = 40.0f * -Random01() - 15.0f;
    }
    offset = lbl_7F493220;
    offset.x = 5.0f * RandomBothWays();
    offset.y -= 40.0f;
    PSVEC4Add(&offset, &sMuzzle3B24, &offset);
    NewGunFlashSlow(count, gun, &offset, sizes, grays, step);
    fn_7F2600FC(drops, gun, &sMuzzle3B24, &speed, 10, 240.0f, &sSpread3B24, 3.0f);
    offset = lbl_7F493220;
    offset.y += 10.0f;
    PSVEC4Add(&offset, &sMuzzle3B24, &offset);
    TransformSet(gun);
    TransformMove(&offset);
    TransformGet2(&matrix);
    NewMuzzleFlash(&matrix);
    NewMuzzleFlash(&matrix);
    SoundPlayAt(0x75, &matrix.mRow[3], 0);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -654.0f;
        lamp.z = 92.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 1080.0f, 2200.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sMuzzle3FF8 = {20.0f, -557.0f, 99.0f, 0.0f};
static Vec4 sSpread3FF8 = {50.0f, 50.0f, 50.0f, 0.0f};

void fn_7F263FF8(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[8];
    Vec4 speed, offset, lamp;
    u8 grays[8] = {25, 25, 25, 25, 20, 20, 20, 15};
    s32 drops, count;
    s32 i;
    f32 step;

    speed.x = 0.0f;
    speed.y = -(5.0f * Random01() + 3.0f);
    speed.z = -(45.0f * Random01() + 15.0f);
    speed.w = 0.0f;
    RANDOM_SIZES(sizes);
    if (flags & kShotNear) {
        count = 4;
        drops = 4;
        for (i = 0; i < 4; i++) {
            grays[i] /= 2;
            sizes[i] *= 0.5f;
        }
        step = 20.0f * -Random01();
    } else {
        count = 8;
        drops = 26;
        step = 40.0f * -Random01() - 15.0f;
    }
    offset = lbl_7F493220;
    offset.x = 5.0f * RandomBothWays();
    offset.y -= 40.0f;
    PSVEC4Add(&offset, &sMuzzle3FF8, &offset);
    NewGunFlashSlow(count, gun, &offset, sizes, grays, step);
    fn_7F2600FC(drops, gun, &sMuzzle3FF8, &speed, 10, 240.0f, &sSpread3FF8, 3.0f);
    offset = lbl_7F493220;
    offset.y += 10.0f;
    PSVEC4Add(&offset, &sMuzzle3FF8, &offset);
    TransformSet(gun);
    TransformMove(&offset);
    TransformGet2(&matrix);
    NewMuzzleFlash(&matrix);
    NewMuzzleFlash(&matrix);
    SoundPlayAt(0x75, &matrix.mRow[3], 0);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -527.0f;
        lamp.z = 99.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 1080.0f, 2200.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sMuzzle44CC = {5.0f, -690.0f, 79.0f, 0.0f};
static Vec4 sSpread44CC = {50.0f, 50.0f, 50.0f, 0.0f};

void fn_7F2644CC(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[8];
    Vec4 speed, offset, lamp;
    u8 grays[8] = {25, 25, 25, 25, 20, 20, 20, 15};
    s32 drops, count;
    s32 i;
    f32 step;

    speed.x = 0.0f;
    speed.y = -(5.0f * Random01() + 3.0f);
    speed.z = -(45.0f * Random01() + 15.0f);
    speed.w = 0.0f;
    RANDOM_SIZES(sizes);
    if (flags & kShotNear) {
        count = 4;
        drops = 4;
        for (i = 0; i < 4; i++) {
            grays[i] /= 2;
            sizes[i] *= 0.5f;
        }
        step = 20.0f * -Random01();
    } else {
        count = 8;
        drops = 26;
        step = 40.0f * -Random01() - 15.0f;
    }
    offset = lbl_7F493220;
    offset.x = 5.0f * RandomBothWays();
    offset.y -= 40.0f;
    PSVEC4Add(&offset, &sMuzzle44CC, &offset);
    NewGunFlashSlow(count, gun, &offset, sizes, grays, step);
    fn_7F2600FC(drops, gun, &sMuzzle44CC, &speed, 10, 240.0f, &sSpread44CC, 3.0f);
    offset = lbl_7F493220;
    offset.y += 10.0f;
    PSVEC4Add(&offset, &sMuzzle44CC, &offset);
    TransformSet(gun);
    TransformMove(&offset);
    TransformGet2(&matrix);
    NewMuzzleFlash(&matrix);
    NewMuzzleFlash(&matrix);
    SoundPlayAt(0x75, &matrix.mRow[3], 0);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -527.0f;
        lamp.z = 99.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 1080.0f, 2200.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sSpread49A0 = {100.0f, 50.0f, 100.0f, 0.0f};

void fn_7F2649A0(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    Vec4 speed;
    Vec4 at = {20.0f, -530.0f, 44.0f, 1.0f};
    Vec4 back, color, lamp;
    Angles range, from;
    s32 i;

    back.x = back.y = back.z = back.w = 1.0f;
    TransformSet(gun);
    TransformMove(&at);
    TransformGet2(&matrix);
    TransformDirections(&back, &back, 1);
    VecToAngles(&back, &from);
    from.x -= 0x76C;
    range.x = 0x178;
    range.y = 0x178;
    range.z = 0;
    color.x = 255.0f;
    color.y = 64.0f;
    color.z = 64.0f;
    color.w = 50.0f;
    for (i = 0; i < 3; i++) {
        speed.x = 0.0f;
        speed.y = -(rand() % 5 + 2);
        speed.z = -(rand() % 10 + 20);
        speed.w = 0.0f;
        fn_7F2600FC(80, gun, &at, &speed, 6, 300.0f, &sSpread49A0, 4.0f);
    }
    fn_7F1D49C8(4, &matrix.mRow[3], &from, &range, 54.0f, 20.0f, 0.0f, 0.8f, &color, 4);
    SoundPlayAt(0x75, &matrix.mRow[3], 0);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -730.0f;
        lamp.z = 44.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sSpread4C60 = {100.0f, 50.0f, 100.0f, 0.0f};

void fn_7F264C60(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    Vec4 speed;
    Vec4 at = {20.0f, -653.0f, 24.0f, 1.0f};
    Vec4 back, color, lamp;
    Angles range, from;
    s32 i;

    back.x = back.y = back.z = back.w = 1.0f;
    TransformSet(gun);
    TransformMove(&at);
    TransformGet2(&matrix);
    TransformDirections(&back, &back, 1);
    VecToAngles(&back, &from);
    from.x -= 0x76C;
    range.x = 0x178;
    range.y = 0x178;
    range.z = 0;
    color.x = 255.0f;
    color.y = 64.0f;
    color.z = 64.0f;
    color.w = 50.0f;
    for (i = 0; i < 3; i++) {
        speed.x = 0.0f;
        speed.y = -(rand() % 5 + 2);
        speed.z = -(rand() % 10 + 20);
        speed.w = 0.0f;
        fn_7F2600FC(80, gun, &at, &speed, 6, 300.0f, &sSpread4C60, 4.0f);
    }
    fn_7F1D49C8(4, &matrix.mRow[3], &from, &range, 54.0f, 20.0f, 0.0f, 0.8f, &color, 4);
    SoundPlayAt(0x75, &matrix.mRow[3], 0);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -730.0f;
        lamp.z = 44.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

void fn_7F264F20(Matrix* gun, s32 flags, s32 effects) {
    fn_7F264C60(gun, flags, effects);
}

static Vec4 sSpread4F40 = {100.0f, 50.0f, 100.0f, 0.0f};

void fn_7F264F40(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    Vec4 speed;
    Vec4 at = {5.0f, -670.0f, 24.0f, 1.0f};
    Vec4 back, color, lamp;
    Angles range, from;
    s32 i;

    back.x = back.y = back.z = back.w = 1.0f;
    TransformSet(gun);
    TransformMove(&at);
    TransformGet2(&matrix);
    TransformDirections(&back, &back, 1);
    VecToAngles(&back, &from);
    from.x -= 0x76C;
    range.x = 0x178;
    range.y = 0x178;
    range.z = 0;
    color.x = 255.0f;
    color.y = 64.0f;
    color.z = 64.0f;
    color.w = 50.0f;
    for (i = 0; i < 3; i++) {
        speed.x = 0.0f;
        speed.y = -(rand() % 5 + 2);
        speed.z = -(rand() % 10 + 20);
        speed.w = 0.0f;
        fn_7F2600FC(80, gun, &at, &speed, 6, 300.0f, &sSpread4F40, 4.0f);
    }
    fn_7F1D49C8(4, &matrix.mRow[3], &from, &range, 54.0f, 20.0f, 0.0f, 0.8f, &color, 4);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -730.0f;
        lamp.z = 44.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sSpread51F0 = {100.0f, 50.0f, 100.0f, 0.0f};

void fn_7F2651F0(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    Vec4 speed;
    Vec4 at = {20.0f, -653.0f, 27.0f, 1.0f};
    Vec4 back, color, lamp;
    Angles range, from;
    s32 i;

    back.x = back.y = back.z = back.w = 1.0f;
    TransformSet(gun);
    TransformMove(&at);
    TransformGet2(&matrix);
    TransformDirections(&back, &back, 1);
    VecToAngles(&back, &from);
    from.x -= 0x76C;
    range.x = 0x178;
    range.y = 0x178;
    range.z = 0;
    color.x = 255.0f;
    color.y = 64.0f;
    color.z = 64.0f;
    color.w = 50.0f;
    for (i = 0; i < 3; i++) {
        speed.x = 0.0f;
        speed.y = -(rand() % 5 + 2);
        speed.z = -(rand() % 10 + 20);
        speed.w = 0.0f;
        fn_7F2600FC(80, gun, &at, &speed, 6, 300.0f, &sSpread51F0, 4.0f);
    }
    fn_7F1D49C8(4, &matrix.mRow[3], &from, &range, 54.0f, 20.0f, 0.0f, 0.8f, &color, 4);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -730.0f;
        lamp.z = 44.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sSpread54A0 = {100.0f, 50.0f, 150.0f, 0.0f};
static Vec4 sBackwards54A0 = {0.0f, 0.0f, -100.0f, 0.0f};

void fn_7F2654A0(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    Vec4 speed;
    Vec4 at = {20.0f, -880.0f, 89.7f, 1.0f};
    Vec4 back, lamp;
    Angles from;

    back.x = back.y = back.z = back.w = 1.0f;
    TransformSet(gun);
    TransformMove(&at);
    TransformGet2(&matrix);
    TransformDirections(&back, &back, 1);
    VecToAngles(&back, &from);
    from.x -= 0x76C;
    TransformSet(&matrix);
    PSVEC4Scale(&sBackwards54A0, &speed, 2.0f * Random01() + 1.5f);
    TransformDirections(&speed, &speed, 1);
    fn_7F26DDD4(6, &matrix, &lbl_7F493220, &speed, 10, 220.0f, &sSpread54A0, 16.0f, 4);
    fn_7F26DE40(4, &matrix, &lbl_7F493220, &speed, 10, 540.0f, &sSpread54A0, 16.0f, 8);
    PSVEC4Scale(&speed, &speed, 1.2f);
    fn_7F26DDF8(5, &matrix, &lbl_7F493220, &speed, 20, 100.0f, &sSpread54A0, 128.0f, 4);
    fn_7F26DE1C(4, &matrix, &lbl_7F493220, &speed, 20, 82.0f, &sSpread54A0, 84.0f, 4);
    SoundPlayAt(0x75, &matrix.mRow[3], 1);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -730.0f;
        lamp.z = 44.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
    }
}

void fn_7F265700(Matrix* gun, s32 flags, s32 effects) {
    fn_7F2654A0(gun, flags, effects);
}

static Vec4 sSpread5720 = {100.0f, 50.0f, 150.0f, 0.0f};
static Vec4 sBackwards5720 = {0.0f, 0.0f, -100.0f, 0.0f};

void fn_7F265720(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    Vec4 speed;
    Vec4 at = {0.0f, -530.0f, 0.0f, 1.0f};
    Vec4 back, lamp;
    Angles from;

    back.x = back.y = back.z = back.w = 1.0f;
    TransformSet(gun);
    TransformMove(&at);
    TransformGet2(&matrix);
    TransformDirections(&back, &back, 1);
    VecToAngles(&back, &from);
    from.x -= 0x76C;
    TransformSet(&matrix);
    PSVEC4Scale(&sBackwards5720, &speed, 2.0f * Random01() + 1.5f);
    TransformDirections(&speed, &speed, 1);
    fn_7F26DDD4(6, &matrix, &lbl_7F493220, &speed, 10, 220.0f, &sSpread5720, 16.0f, 4);
    fn_7F26DDD4(4, &matrix, &lbl_7F493220, &speed, 10, 540.0f, &sSpread5720, 16.0f, 8);
    PSVEC4Scale(&speed, &speed, 1.2f);
    fn_7F2600FC(20, &matrix, &lbl_7F493220, &speed, 10, 500.0f, &sSpread5720, 4.0f);
    SoundPlayAt(0x75, &matrix.mRow[3], 1);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -730.0f;
        lamp.z = 44.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
    }
}

void fn_7F265940(Matrix* gun, s32 flags, s32 effects) {
    fn_7F265720(gun, flags, effects);
}

static Vec4 sMuzzle5960 = {17.5f, -954.0f, 89.7f, 0.0f};
static Vec4 sSpread5960 = {50.0f, 50.0f, 50.0f, 0.0f};

void fn_7F265960(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    f32 sizes[8];
    Vec4 speed, offset, lamp;
    u8 grays[8] = {25, 25, 25, 25, 20, 20, 20, 15};
    f32 step;

    speed.x = 0.0f;
    speed.y = -Random01();
    speed.z = -(40.0f * Random01() + 10.0f);
    speed.w = 0.0f;
    RANDOM_SIZES(sizes);
    step = 40.0f * -Random01() - 15.0f;
    offset = lbl_7F493220;
    offset.x = 5.0f * RandomBothWays();
    offset.y -= 40.0f;
    PSVEC4Add(&offset, &sMuzzle5960, &offset);
    NewGunFlashSlow(8, gun, &offset, sizes, grays, step);
    offset = lbl_7F493220;
    offset.y += 10.0f;
    PSVEC4Add(&offset, &sMuzzle5960, &offset);
    TransformSet(gun);
    TransformMove(&offset);
    TransformGet2(&matrix);
    speed.x = 0.0f;
    speed.y = -Random01();
    speed.z = -(40.0f * Random01() + 10.0f);
    speed.w = 0.0f;
    fn_7F2600FC(12, gun, &sMuzzle5960, &speed, 10, 240.0f, &sSpread5960, 5.0f);
    if (effects & kShotLight) {
        lamp.x = 20.0f;
        lamp.y = -860.0f;
        lamp.z = 92.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

static Vec4 sSpread5DD4 = {50.0f, 50.0f, 50.0f, 0.0f};
static Vec4 sPoints5DD4[4] = {
    {17.5f, -355.0f, 60.0f, 1.0f}, {17.5f, -455.0f, 60.0f, 1.0f}, {17.5f, -510.0f, 60.0f, 1.0f}, {17.5f, -540.0f, 60.0f, 1.0f}
};
static f32 sSizes5DD4[4] = {150.0f, 100.0f, 75.0f, 50.0f};
static u8 sGrays5DD4[4] = {56, 20, 10, 6};

void fn_7F265DD4(Matrix* gun, s32 flags, s32 effects) {
    Matrix matrix;
    Vec4 at, color, place, speed, lamp;
    Angles from, range;
    s32 isQuiet = flags & kShotQuiet;
    s32 step;

    if (isQuiet) {
        at.x = 17.5f;
        at.y = -546.5f;
        at.z = 70.5f;
        at.w = 1.0f;
    } else {
        at.x = 17.5f;
        at.y = -355.0f;
        at.z = 60.0f;
        at.w = 1.0f;
        step = -((u32)Random() % 20) - 60;
        NewGunFlash(4, gun, sPoints5DD4, sSizes5DD4, sGrays5DD4);
        NewGunFlashSlow(4, gun, &at, sSizes5DD4, sGrays5DD4, step);
    }
    TransformSet(gun);
    TransformMove(&sPoints5DD4[0]);
    TransformGet2(&matrix);
    if (!isQuiet) {
        from.x = 0x100;
        from.y = 0;
        from.z = 0;
        range.x = 0x600;
        range.y = 0x1000;
        range.z = 0;
        color.x = 50.0f;
        color.y = 25.0f;
        color.z = 25.0f;
        color.w = 100.0f;
        fn_7F1D4B50(4, &matrix, &from, &range, 36.0f, 16.0f, 0.5f, 1.0f, &color, 6);
    }
    place.x = 17.5f;
    place.y = -440.0f;
    place.z = 20.0f;
    place.w = 1.0f;
    speed.x = 0.0f;
    speed.y = 0.0f;
    speed.z = -(5.0f * Random01() + 40.0f);
    speed.w = 1.0f;
    if (flags & kShotNear) {
        fn_7F2600FC(40, gun, &place, &speed, 10, 160.0f, &sSpread5DD4, 4.0f);
        speed.z = 60.0f * Random01() + 110.0f;
        fn_7F2600FC(10, gun, &place, &speed, 10, 320.0f, &sSpread5DD4, 4.0f);
    } else {
        fn_7F2600FC(40, gun, &place, &speed, 10, 160.0f, &sSpread5DD4, 4.0f);
    }
    if (effects & kShotLight) {
        lamp.x = 17.5f;
        lamp.y = -640.0f;
        lamp.z = 60.0f;
        lamp.w = 1.0f;
        TransformSet(gun);
        TransformMove(&lamp);
        TransformGet2(&matrix);
        LightAddPoint(&matrix.mRow[3], 780.0f, 1560.0f, 0x50A0C0, 0x300);
    }
}

void fn_7F266168(Matrix* gun, s32 flags) {
    fn_7F265DD4(gun, 0, 0);
}

static Vec4 sSpread6190 = {50.0f, 50.0f, 50.0f, 0.0f};

static void fn_7F266190(Matrix* gun, Vec4* muzzle) {
    Matrix matrix;
    f32 sizes[8];
    Vec4 speed, offset;
    u8 grays[8] = {25, 25, 25, 25, 20, 20, 20, 15};
    f32 step;

    speed.x = 0.0f;
    speed.y = -Random01();
    speed.z = -(40.0f * Random01() + 10.0f);
    speed.w = 0.0f;
    RANDOM_SIZES(sizes);
    step = 40.0f * -Random01() - 15.0f;
    offset = lbl_7F493220;
    offset.x = 5.0f * RandomBothWays();
    offset.y -= 40.0f;
    PSVEC4Add(&offset, muzzle, &offset);
    NewGunFlashSlow(8, gun, &offset, sizes, grays, step);
    offset = lbl_7F493220;
    offset.y += 10.0f;
    PSVEC4Add(&offset, muzzle, &offset);
    TransformSet(gun);
    TransformMove(&offset);
    TransformGet2(&matrix);
    speed.x = 0.0f;
    speed.y = -Random01();
    speed.z = -(40.0f * Random01() + 10.0f);
    speed.w = 0.0f;
    fn_7F2600FC(12, gun, muzzle, &speed, 10, 240.0f, &sSpread6190, 5.0f);
}

static Vec4 sSpread6570 = {50.0f, 50.0f, 50.0f, 0.0f};
static u8 sGrays6570[4] = {128, 64, 32, 16};

void* fn_7F266570(Matrix* gun, Vec4* at, f32 scale) {
    f32 sizes[4] = {340.0f, 240.0f, 190.0f, 140.0f};
    Vec4 speed;

    PSVEC4Scale(sizes, sizes, scale);
    speed.x = 0.0f;
    speed.y = 2.0f * Random01();
    speed.z = -(20.0f * Random01() + 30.0f);
    speed.w = 0.0f;
    NewGunFlashSlow(4, gun, at, sizes, sGrays6570, -(rand() % 20) - 240);
    return fn_7F2600FC(40, gun, at, &speed, 10, 160.0f, &sSpread6570, 4.0f);
}

void fn_7F2666A8(Matrix* gun, Vec4* muzzle) {
    fn_7F266190(gun, muzzle);
}

void fn_7F2666C8(s32 kind, Matrix* gun, s32 flags, s32 effects) {
    switch (kind) {
    case 0:
        fn_7F260174(gun, flags, effects);
        break;
    case 1:
        fn_7F260494(gun, flags, effects);
        break;
    case 2:
        fn_7F260C78(gun, flags, effects);
        break;
    case 3:
        fn_7F260D98(gun, flags, effects);
        break;
    case 4:
        fn_7F260FEC(gun, flags, effects);
        break;
    case 5:
        fn_7F261608(gun, flags, effects);
        break;
    case 6:
        fn_7F261C78(gun, flags, effects);
        break;
    case 7:
        fn_7F261FB4(gun, flags, effects);
        break;
    case 8:
        fn_7F262E20(gun, flags, effects);
        break;
    case 9:
        fn_7F263584(gun, flags, effects);
        break;
    case 10:
        fn_7F260850(gun, flags, effects);
        break;
    case 11:
        fn_7F265960(gun, flags, effects);
        break;
    case 12:
        fn_7F2651F0(gun, flags, effects);
        break;
    case 13: {
        Vec4 at = {20.0f, -2150.0f, -170.0f, 1.0f};

        fn_7F266570(gun, &at, 1.0f);
        break;
    }
    }
}
