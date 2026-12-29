#include "Engine/Math.h"
#include "Engine/Transform.h"
#include "Game/Cartridges.h"
#include "Game/Effects.h"
#include "Game/GunShots.h"
#include "Game/SceneShots.h"

/* Shots of the weapon that Snake holds in a cutscene (Game/SceneWeapon.c): a case that flies off, a bullet, and the flash. */

enum {                              /* what is seen of a shot */
    kSceneShotCase = 1,
    kSceneShotBullet = 2,           /* the difference between the two isn't known */
    kSceneShotBullet2 = 4,
    kSceneShotLight = 8,
    kSceneShotQuiet = 0x40
};

enum { kPistol = 1, kSocom = 2 };   /* the two weapons used here, of sMuzzles */

/* Where the bullet leaves each weapon, from the hand. */
static Vec4 sMuzzles[26] = {
    {17.5f, -420.0f, 79.5f, 1.0f},
    {17.5f, -270.5f, 70.5f, 1.0f},
    {17.5f, -274.0f, 78.7f, 1.0f},
    {17.5f, -461.0f, 78.7f, 1.0f},
    {20.5f, -233.5f, 54.5f, 1.0f},
    {18.0f, -273.5f, 60.0f, 1.0f},
    {22.5f, -322.0f, 68.0f, 1.0f},
    {19.5f, -527.5f, 85.5f, 1.0f},
    {19.5f, -774.0f, 77.0f, 1.0f},
    {19.5f, -726.0f, 74.0f, 1.0f},
    {19.5f, -726.0f, 74.0f, 1.0f},
    {20.0f, -654.0f, 92.0f, 1.0f},
    {17.5f, -395.0f, 57.5f, 1.0f},
    {17.5f, -641.0f, 112.7f, 1.0f},
    {20.0f, -511.0f, 44.0f, 1.0f},
    {21.0f, -1080.0f, 99.0f, 1.0f},
    {20.0f, -654.0f, 92.0f, 1.0f},
    {20.0f, -557.0f, 99.0f, 1.0f},
    {5.0f, -690.0f, 79.0f, 1.0f},
    {5.0f, -670.0f, 24.0f, 1.0f},
    {20.0f, -670.0f, 82.0f, 1.0f},
    {20.0f, -653.0f, 27.0f, 1.0f},
    {20.0f, -675.0f, 80.0f, 1.0f},
    {17.5f, -954.0f, 89.7f, 1.0f},
    {17.0f, -321.0f, 60.0f, 1.0f},
    {0.0f, 0.0f, 0.0f, 1.0f},
};

static void PistolShot(Matrix* hand, s32 weapon, s32 what) {
    s8 effects = 0;
    s8 flags = 0;

    if (what & kSceneShotCase) {
        fn_7F26E308(hand, NULL, NULL);
    }
    if (what & (kSceneShotBullet | kSceneShotBullet2)) {
        s32 bullet = 0x20;
        Matrix from = *hand;

        TransformSet(hand);
        TransformPoints(&sMuzzles[weapon], &from.mRow[3], 1);
        if (what & kSceneShotBullet) {
            bullet |= 1;
        }
        if (what & kSceneShotBullet2) {
            bullet |= 2;
        }
        fn_7F27727C(&from, bullet, 3, 25, 0, 20000, 1000, 2);
    }
    if (what & kSceneShotLight) {
        effects |= kShotLight;
    }
    if (what & kSceneShotQuiet) {
        flags |= kShotQuiet;
    }
    fn_7F260494(hand, flags, effects);
}

static void SocomShot(Matrix* hand, s32 weapon, s32 what) {
    s8 effects = 0;
    s8 flags = 0;

    if (what & kSceneShotCase) {
        fn_7F26E52C(hand, NULL, NULL);
    }
    if (what & (kSceneShotBullet | kSceneShotBullet2)) {
        s32 bullet = 0x20;
        Matrix from = *hand;

        TransformSet(hand);
        TransformPoints(&sMuzzles[weapon], &from.mRow[3], 1);
        if (what & kSceneShotBullet) {
            bullet |= 1;
        }
        if (what & kSceneShotBullet2) {
            bullet |= 2;
        }
        fn_7F27727C(&from, bullet, 3, 25, 0, 20000, 1000, 3);
    }
    if (what & kSceneShotLight) {
        effects |= kShotLight;
    }
    if (what & kSceneShotQuiet) {
        flags |= kShotQuiet;
    }
    fn_7F260850(hand, flags, effects);
}

void fn_7F25A324(s32 r3, s32 what, Matrix* at) {
    PistolShot(at, kPistol, what);
}

void fn_7F25A354(s32 r3, s32 what, Matrix* at) {
    SocomShot(at, kSocom, what);
}
