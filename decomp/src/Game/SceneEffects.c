#include "Engine/Object.h"
#include "Game/BackLight.h"
#include "Game/BladeTrail.h"
#include "Game/BloodSheet.h"
#include "Game/BloodSource.h"
#include "Game/ClothStrip.h"
#include "Game/DemoEffects.h"
#include "Game/DemoGun.h"
#include "Game/DemoHair.h"
#include "Game/Dome.h"
#include "Game/Downwash.h"
#include "Game/DustAir.h"
#include "Game/EdgeTrailSource.h"
#include "Game/Effects.h"
#include "Game/FlashAndSmoke.h"
#include "Game/FoamSource.h"
#include "Game/GearKinds.h"
#include "Game/LightTrail.h"
#include "Game/Scene.h"
#include "Game/SceneActors.h"
#include "Game/SceneBullet.h"
#include "Game/SceneLaser.h"
#include "Game/SceneSmoke.h"
#include "Game/SceneThings.h"
#include "Game/ScreenBlur.h"
#include "Game/SmokeMix.h"
#include "Game/SmokePlume.h"
#include "Game/SmokeThreads.h"
#include "Game/SnowStorm.h"
#include "Game/SparkBurst.h"
#include "Game/SpraySource.h"
#include "Game/SpreadEffects.h"
#include "Game/StreakSource.h"
#include "Game/TurningRings.h"
#include "Game/FadePicture.h"
#include "Game/SceneTasks.h"
#include "Game/SceneWind.h"
#include "Game/SpreadBlast.h"
#include "Game/ViewRange.h"

/* The cutscenes' table, from its beginning: each function makes one thing of the numbers that it gets. The first parameter, the
   thing's name, is used by one only. Most were source files of their own (a guess: their constants repeat). */

/* from one time to another, both in units of which v[0].i[2] are a second (a guess), in the 300 that the effects count */
#define FRAMES(v) ((s32)(300.0f / (v)[0].i[2] * ((v)[0].i[0] - (v)[0].i[1])))

/* what they make; most of the files aren't written yet */
void* fn_7F1E8E44(s32 r3, s32 r4);
void* fn_7F1C9478(s32 r3, Matrix* part, const f32* r5);
void* fn_7F1D6768(s32 frames, u32 color, s32 r5);
void* fn_7F1F9194(s32 r3, u32 color);
void* fn_7F230C88(u32 color, f32 f1, s32 r4, s32 r5);
void* fn_7F2303AC(s32 r3);
#ifdef __MWERKS__           /* not Game/Sights.h: the game leaves the scope's size out here, and it gets whatever float was used last */
void* NewPsg1Sight(s32 name);
void* NewScopeDisplay(void);
void* NewNightVision(void);
#else
#include "Game/Sights.h"
#endif
void* fn_7F1E8728(const Matrix* at, s32 r4, s32 r5);                    /* nor from Game/Blood.h, where it takes a place, angles and a map */

void* fn_7F1AE3E0(s32 r3, const SceneValue* values) {
    return (void*)fn_7F19840C(values[0].i);
}

void* fn_7F1AE404(s32 r3, const SceneValue* values) {
    return (void*)BackLightSet(values[0].i);
}

void* fn_7F1AE428(s32 r3, const SceneValue* values) {
    return NewBackLight(values[0].i);
}

void* fn_7F1AE44C(s32 r3, const SceneValue* values) {
    return (void*)fn_7F198440(values[0].i, (const Vec4*)values[1].f);
}

void* fn_7F1AE474(s32 r3, const SceneValue* values) {
    return fn_7F19D160(values[0].f[0], values[0].f[1], values[0].f[2], values[0].f[3]);
}

void* fn_7F1AE4A4(s32 r3, const SceneValue* values) {
    return fn_7F19D144(values[0].f[0], values[0].f[1]);
}

void* fn_7F1AE4CC(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];

    return NewDemoStraps(which, fn_7F199494(fn_7F19943C(values[1].i[0])), values[2].i[0]);
}

void* fn_7F1AE514(s32 r3, const SceneValue* values) {
    return fn_7F2CF788(values[0].i[0]);
}

void* fn_7F1AE538(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewSpreadBlast(&at, rgb | values[3].i[3] << 24);
}

void* fn_7F1AE5C8(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];

    return fn_7F1E8E44(which, fn_7F198524());
}

void* fn_7F1AE600(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];

    return fn_7F1C9478(which, fn_7F199504(fn_7F19943C(values[1].i[0]), values[1].i[1]), values[2].f);
}

void* fn_7F1AE64C(s32 r3, const SceneValue* values) {
    s32 rg, rgb;

    rg = values[1].i[0] | values[1].i[1] << 8;
    rgb = rg | values[1].i[2] << 16;
    return fn_7F1D6768(FRAMES(values), rgb | values[1].i[3] << 25, values[2].i[0]);
}

void* fn_7F1AE700(s32 r3, const SceneValue* values) {
    return NewPictureTrail(FRAMES(values), values[0].i[3] * 10, values[1].i[0] * 10, values[1].i[1] * 10, 0);
}

void* fn_7F1AE7A4(s32 r3, const SceneValue* values) {
    return fn_7F1A74DC(FRAMES(values));
}

void* fn_7F1AE824(s32 r3, const SceneValue* values) {
    s32 first = values[0].i[0];
    s32 second = values[0].i[1];

    return NewDemoGun(first, second, fn_7F199504(fn_7F19943C(values[1].i[0]), values[1].i[1]), values[2].i[0]);
}

void* fn_7F1AE878(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];

    return NewBladeTrail(which, fn_7F199504(fn_7F19943C(values[1].i[0]), values[1].i[1]), values[2].i[0], values[2].i[1]);
}

void* fn_7F1AE8C8(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneSmoke(&at, values[3].i[0]);
}

void* fn_7F1AE934(s32 r3, const SceneValue* values) {
    return NewSceneMotor(values[0].i[0]);
}

void* fn_7F1AE958(s32 r3, const SceneValue* values) {
    s32 rg, rgb;

    rg = values[1].i[0] | values[1].i[1] << 8;
    rgb = rg | values[1].i[2] << 16;
    return NewDustAir(values[0].i[0], rgb | values[1].i[3] << 25);
}

void* fn_7F1AE9A4(s32 r3, const SceneValue* values) {
    void* body = fn_7F19943C(values[0].i[0]);
    Matrix at;

    body = fn_7F199494(body);
    SCENE_TURN(at, values + 1);
    return NewSceneEyes(body, &at, values[4].i[0], values[4].f[1], values[4].f[2], values[4].f[3], values[5].f[0]);
}

void* fn_7F1AEA34(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewSceneLaser(&at, rgb | values[3].i[3] << 25, values[4].i[0], values[4].i[1], values[4].i[2]);
}

void* fn_7F1AEAD0(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneExplosion(&at);
}

void* fn_7F1AEB38(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewStreakSource(&at);
}

void* fn_7F1AEBA0(s32 r3, const SceneValue* values) {
    return NewScenePartGun(fn_7F199504(fn_7F19943C(values[0].i[0]), values[0].i[1]), values[1].i[0], values[1].i[1], 0);
}

void* fn_7F1AEBE8(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewScatter(&at, values[3].i[0], values[3].f[1], values[3].f[2], values[3].f[3], values[4].f[0], values[4].f[1],
        values[4].f[2], values[4].i[3]);
}

void* fn_7F1AEC70(s32 r3, const SceneValue* values) {
    Matrix at;
    Vec4 color;

    SCENE_TURN(at, values);
    Vec4FromInts(&color, values[3].i);
    return NewSparkSpray(&at, &color);
}

void* fn_7F1AED84(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewTurningRings(&at, values[3].i[0], rgb | values[4].i[3] << 24, values[3].f[1]);
}

void* fn_7F1AEE1C(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewGasLeak(&at, values[3].f[0], values[3].f[1], values[3].f[2]);
}

void* fn_7F1AEE90(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[5].i[0] | values[5].i[1] << 8;
    rgb = rg | values[5].i[2] << 16;
    return NewSpinBits(&at, values[3].i[0], rgb | values[5].i[3] << 24, values[3].f[1], values[3].f[2], values[3].f[3],
        values[4].f[0], values[4].f[1], values[6].f[0]);
}

void* fn_7F1AEF3C(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewSpreadWaves(&at, values[3].i[0], rgb | values[4].i[3] << 24);
}

void* fn_7F1AEFD0(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewBloodSource(&at);
}

void* fn_7F1AF038(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewFoamSource(&at, rgb | values[3].i[3] << 24, values[4].f[0]);
}

void* fn_7F1AF0CC(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSmokeMix(&at);
}

void* fn_7F1AF134(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewFlashAndSmoke(&at);
}

void* fn_7F1AF19C(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewSmokeThreads(&at, rgb | values[3].i[3] << 24);
}

void* fn_7F1AF22C(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewSpraySource(&at, rgb | values[3].i[3] << 24);
}

void* fn_7F1AF2BC(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];

    return NewNaomiHair(which, fn_7F199494(fn_7F19943C(values[1].i[0])), values[2].i[0]);
}

void* fn_7F1AF304(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewLightTrail(&at, values[3].i[0], rgb | values[4].i[3] << 24);
}

void* fn_7F1AF398(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewEdgeTrailSource(&at);
}

void* fn_7F1AF400(s32 r3, const SceneValue* values) {
    return NewSceneDepths();
}

void* fn_7F1AF420(s32 r3, const SceneValue* values) {
    return NewSceneFog();
}

void* fn_7F1AF440(s32 r3, const SceneValue* values) {
    return NewSceneFrameWait();
}

void* fn_7F1AF460(s32 r3, const SceneValue* values) {
    return NewStutter(FRAMES(values), values[0].i[3]);
}

void* fn_7F1AF4E4(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewDownwash(&at);
}

void* fn_7F1AF54C(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];

    return NewDemoLiquidCoat(which, fn_7F199494(fn_7F19943C(values[1].i[0])), values[2].i[0]);
}

void* fn_7F1AF594(s32 r3, const SceneValue* values) {
    return NewFadePicture(values[0].i[0], values[0].i[1], values[0].f[2], values[0].f[3], values[1].i[0]);
}

void* fn_7F1AF5CC(s32 r3, const SceneValue* values) {
    return fn_7F2CF678(values[0].i[0], values[1].i);
}

void* fn_7F1AF5F4(s32 r3, const SceneValue* values) {
    return NewNightVision();
}

void* fn_7F1AF614(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];

    return NewDemoOcelotCoat(which, fn_7F199494(fn_7F19943C(values[1].i[0])), values[2].i[0]);
}

void* fn_7F1AF65C(s32 r3, const SceneValue* values) {
    return fn_7F2D02B8(fn_7F1994CC(fn_7F19943C(values[0].i[0])), values[1].i[0]);
}

void* fn_7F1AF698(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[5].i[0] | values[5].i[1] << 8;
    rgb = rg | values[5].i[2] << 16;
    return NewSceneSparkle(&at, values[3].i[0], rgb | values[5].i[3] << 25, values[3].f[1], values[3].f[2], values[3].f[3],
        values[4].f[0], values[4].f[1], values[4].f[2], values[4].f[3], values[6].i[0], values[6].f[1], values[6].i[2]);
}

void* fn_7F1AF754(s32 r3, const SceneValue* values) {
    return NewSceneScripts();
}

void* fn_7F1AF774(s32 r3, const SceneValue* values) {
    return NewPsg1Sight(r3);
}

void* fn_7F1AF794(s32 r3, const SceneValue* values) {
    void* owner = (void*)fn_7F198404();

    return NewGearSet(owner, fn_7F199494(fn_7F19943C(values[0].i[0])), 1, values[1].i[0]);
}

void* fn_7F1AF7E4(s32 r3, const SceneValue* values) {
    s32 rg, rgb;

    rg = values[1].i[0] | values[1].i[1] << 8;
    rgb = rg | values[1].i[2] << 16;
    return fn_7F1F9194(values[0].i[0], rgb | values[1].i[3] << 24);
}

void* fn_7F1AF830(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];
    s32 model = values[0].i[1] + 2;

    return NewClothStrip(which, model, fn_7F199494(fn_7F19943C(values[1].i[0])), values[1].i[1], (Vec4*)values[2].f, (Angles*)values[3].f, 1, 1, 0,
        values[3].i[3], values[3].f[2]);
}

void* fn_7F1AF8A8(s32 r3, const SceneValue* values) {
    s32 rg, rgb;

    rg = values[0].i[0] | values[0].i[1] << 8;
    rgb = rg | values[0].i[2] << 16;
    return fn_7F230C88(rgb | values[0].i[3] << 25, values[1].f[0], values[1].i[1], values[1].i[2]);
}

void* fn_7F1AF900(s32 r3, const SceneValue* values) {
    return NewFilmGrain(values[0].i[0]);
}

void* fn_7F1AF924(s32 r3, const SceneValue* values) {
    return NewScreenBlur(values[0].i[0]);
}

void* fn_7F1AF948(s32 r3, const SceneValue* values) {
    return fn_7F2303AC(values[0].i[0]);
}

void* fn_7F1AF96C(s32 r3, const SceneValue* values) {
    return NewSceneBlurFar(values[0].i[0], values[0].i[1], 0.0f, 0.0f);
}

void* fn_7F1AF9A4(s32 r3, const SceneValue* values) {
    return NewSceneBlurNear(values[0].i[0], values[0].i[1], 0.0f, 0.0f);
}

void* fn_7F1AF9DC(s32 r3, const SceneValue* values) {
#ifdef __MWERKS__
    return NewScopeDisplay();
#else
    return NewScopeDisplay(1.0f);           /* as Game/Scope.c does */
#endif
}

void* fn_7F1AF9FC(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];

    return NewDemoDivingSuit(which, fn_7F199494(fn_7F19943C(values[1].i[0])), values[2].i[0]);
}

void* fn_7F1AFA44(s32 r3, const SceneValue* values) {
    s32 rg;

    rg = values[2].i[0] | values[2].i[1] << 8;
    return NewCameraDrops(values[0].i[0], values[0].i[1], values[0].i[2], values[0].i[3], values[1].i[0], values[1].i[1],
        values[1].i[2] * 2, values[1].i[3] * 2, rg | values[2].i[2] << 16);
}

void* fn_7F1AFAB0(s32 r3, const SceneValue* values) {
    return NewSceneSnowStorm(values[0].i[0]);
}

void* fn_7F1AFAD4(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[4].i[0] | values[4].i[1] << 8;
    rgb = rg | values[4].i[2] << 16;
    return NewSmokePlume(&at, values[3].i[0], rgb | values[4].i[3] << 24);
}

void* fn_7F1AFB68(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSparkBurstYellow(&at);
}

void* fn_7F1AFBD0(s32 r3, const SceneValue* values) {
    return fn_7F2CF58C();
}

void* fn_7F1AFBF0(s32 r3, const SceneValue* values) {
    return fn_7F1A9A28(values[0].i[0], values[0].i[1], values[0].i[2], values[0].i[3], values[1].i[0]);
}

void* fn_7F1AFC28(s32 r3, const SceneValue* values) {
    return NewDemoSight();
}

void* fn_7F1AFC48(s32 r3, const SceneValue* values) {
    s32 rg, rgb;

    rg = values[1].i[0] | values[1].i[1] << 8;
    rgb = rg | values[1].i[2] << 16;
    return fn_7F2CF960(values[0].i[0], rgb | values[1].i[3] << 25);
}

void* fn_7F1AFC94(s32 r3, const SceneValue* values) {
    Matrix at;
    s32 rg, rgb;

    SCENE_TURN(at, values);
    rg = values[3].i[0] | values[3].i[1] << 8;
    rgb = rg | values[3].i[2] << 16;
    return NewBloodSheets(&at, rgb | values[3].i[3] << 24);
}

void* fn_7F1AFD24(s32 r3, const SceneValue* values) {
    void* object;
    void* actor;
    struct Control* control;
    s32 color, rg2, rgb2, rgb;

    object = actor = fn_7F19943C(values[0].i[0]);
    object = fn_7F1994CC(object);
    control = fn_7F19945C(actor);
    color = values[1].i[0] | values[1].i[1] << 8;
    rgb = color | values[1].i[2] << 16;
    color = rgb | values[1].i[3] << 25;
    rg2 = values[2].i[0] | values[2].i[1] << 8;
    rgb2 = rg2 | values[2].i[2] << 16;
    return NewDemoFigureGlow(object, control, 12, 32, 0, 32, -1, 10.0f, 10.0f, color, rgb2 | values[2].i[3] << 25, 30, 40);
}

void* fn_7F1AFDF8(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return NewSceneWind(&at);
}

void* fn_7F1AFE60(s32 r3, const SceneValue* values) {
    Matrix at;

    SCENE_TURN(at, values);
    return fn_7F1E8728(&at, values[3].i[0], values[3].i[1]);
}

void* fn_7F1AFED0(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];

    return NewSceneOtacon(which, fn_7F199494(fn_7F19943C(values[1].i[0])), values[2].i[0]);
}

void* fn_7F1AFF18(s32 r3, const SceneValue* values) {
    s32 which = values[0].i[0];

    return NewDomeSource(which, fn_7F199504(fn_7F19943C(values[1].i[0]), values[1].i[1]));
}
