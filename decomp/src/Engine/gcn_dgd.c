#include "Engine/Display.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Actor.h"
#include "Engine/CRSystem.h"
#include "Engine/FrameBars.h"
#include "Engine/GameState.h"
#include "Engine/gcn_spheremap.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/ModelLoad.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Pad.h"
#include "Engine/Refraction.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/View.h"
#include "Engine/ViewClear.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/GXVert.h"
#include "Sdk/OS.h"

typedef struct DebugCamera {
    Vec mPosition;                  /* 0x00 */
    f32 xc_[3];                     /* 0x0C */
    f32 mAngle;                     /* 0x18 */
    u8 mIsOn;                       /* 0x1C */
    Vec mStart;                     /* 0x20 */
} DebugCamera;
CHECK_SIZEOF(DebugCamera, 0x2C);

typedef struct LoadedTextures {
    s32 mBumpFile;             /* 0x00 */
    s32 mBump;                      /* 0x04 */
    s32 mPictureFile;          /* 0x08 */
    s32 mPicture;                   /* 0x0C */
    s32 mThirdFile;            /* 0x10 */
    s32 mThird;                     /* 0x14 */
    s32 mReflection;                /* 0x18 */
    s32 x1c_;                       /* 0x1C */
} LoadedTextures;

enum { kPictures = 8, kFirstOfStage = 4, kBallSize = 64, kBallLines = 32, kBallListSize = 0xC800 };

/* The kinds of picture of a ball. */
enum {
    kBallPlain = 1,
    kBallMoving = 2                 /* with a picture that changes (a guess) */
};

/* others' */
extern s32 lbl_7F4932E0;

/* its own */
extern s32 lbl_8059BA58;
extern s32 lbl_8059BA60;
extern s32 gReflectionsReady;
extern s32 lbl_8059BA6C;
extern s32 lbl_8059BA70;
extern s32 lbl_8059BA74;
extern s32 lbl_8059BA78;
extern void* gBallList;
extern s32 lbl_8059BA84;
extern u32 gFrameSkips;
extern GXLightObj gBallLight;
extern Mtx gCamera;
extern ActorListEnd gFrameEndActor;
extern ActorListEnd gFrameStartActor;
extern u32 gBallListSize;
extern TextureImage gReflectionImages[kPictures];
extern GXTexObj gReflectionTextures[kPictures];
extern GXTexObj gBallTextures[kPictures];
extern TPLFile* gDummyTpl;
extern s32* lbl_8059BEE4;
extern s32 lbl_8059BEE8;
extern s32 gDrawThisFrame;

/* the video part of the main program */
s32* fn_80006A00(s32* x);            /* empty: gives back what it gets */
s32 OSDisableInterrupts(void);
s32 OSRestoreInterrupts(s32 on);

/* the lights of the models (7F3BA130 on) */

/* which reflections the stage has (7F3BD1A8 on) */

u8 fn_7F2DA0F8(void);               /* how dark the screen is */


static DebugCamera sDebugCamera = {{-843.4f, 528.5f, 1304.4f}, {0.0f, 0.0f, 0.0f}, 60.0f};
static void* sPictures[kPictures] = {NULL};             /* the balls' */
s32 lbl_7F493330 = 1;
s32 lbl_7F493334 = 3;
s32 lbl_7F493338 = 3;
static s32 sIsFirstFrame = 1;
static LoadedTextures sLoaded = {-1, -1, -1, -1, -1, -1, -1, -1};

static void BallsInit(void);
static void BallsDraw(Mtx camera, s32 r4, Channel* channel);
static void BallLight(s32 light, s32 channel, s32 alpha, Mtx camera, s32 which, s32 number);
static void BallSettings(s32 map, s32 kind, s32 brightness, Channel* channel);
static void BallListMake(void** list, u32* size);
static void BallDrawPlain(Mtx camera, s32 number, Channel* channel);
static void BallLoadTexture(s32 kind, s32 map);
static void ModelSharpenTexture(s32 model, s32 name);
static void DrawStages(s32 stages);
static void fn_7F3B7568(void);
static void FrameStart(void* actor);
static void FrameDraw(void* actor);
static void BallViewport(u16 x, u16 y, u16 width, u16 height);
static GXTexObj* BallTexture(s32 number);

void DrawReset(void) {
    LightsReset();
    ViewReset();
    gShownGroups = 0;
    gFrameWait = 0;
    ChannelsReset(0);
}

static s32 VBlankCount(void) {
    gVBlanks++;
    gVBlankTotal++;
    return 0;
}

void DrawInit(void) {
    s32 interrupts;

    gDrawBuffer = 0;
    gDrawThisFrame = 1;
    fn_8004C3B8((VIRetraceCallback)VBlankCount);
    fn_7F3B9B88();
    interrupts = OSDisableInterrupts();
    BallsInit();
    OSRestoreInterrupts(interrupts);
    ScreenSetOffset(0, 0, 0);
    ChannelsInit(0);
    DrawReset();
    fn_7F3B7568();
    ResourceSetLoader(kLoaderAlways | 'k', (ResourceLoader)ModelLoad);
    ResourceSetLoader(kLoaderAlways | 't', (ResourceLoader)TextureArchiveLoad);
    ResourceSetLoader(kLoaderAlways | 'l', LightsLoad);
    ResourceSetLoader(kLoaderAlways | 'c', MotionPlacesLoad);
    ResourceSetLoader(kLoaderAlways | 'e', LoadE);
    ResourceSetLoader(kLoaderAlways | 'z', ModelPackLoad);
    ActorAdd(0, &gFrameStartActor, NULL);
    ActorSetFuncs(&gFrameStartActor, FrameStart, NULL);
    ActorAdd(11, &gFrameEndActor, NULL);
    ActorSetFuncs(&gFrameEndActor, FrameDraw, NULL);
    GXSetCurrentGXThread();
}

void ScreenSetOffset(s32 x, s32 y, s32 r5) {
    fn_8004DA68(x, y);
}

static void fn_7F3B7568(void) {
    lbl_8059BEE8 = 0;
    lbl_8059BEE4 = fn_80006A00(&lbl_8059BEE8);
}

void TexturesReset(void) {
    TextureArchivesFree();
}

/* Shows the last picture when the frame has lasted long enough, and decides whether the next one is drawn. */
static void FrameFlip(s32 frames) {
    s32 late;
    s32 inTime = 0;

    if (lbl_7F4934CC > 0) {
        lbl_7F4934CC--;
        gDrawThisFrame = 0;
    }
    late = frames <= gVBlanks;
    if (gDrawThisFrame) {
        fn_8004B8A8(lbl_7F4932E0);
    } else {
        fn_8004B8A8(0);
    }
    if (!late && gVBlanks >= frames) {
        inTime = 1;
    }
    fn_8004C2F0(frames);
    fn_8004C388();
    gVBlanks = 0;
    inTime |= fn_8004BA98() == 0;
    if (gFrameSkips & 1) {
        FrameBarsSetDrawColor(0xC8C800FF);
    } else {
        FrameBarsSetDrawColor(0x00327DFF);
    }
    if (gFrameSkips & 2) {
        FrameBarsSetFrameColor(0xC8C800FF);
    } else {
        FrameBarsSetFrameColor(0x4B1900FF);
    }
    if (lbl_805732DC || gFrameSkips) {
        gFrameSkips = 0;
    } else {
        gFrameSkips = 0;
        if (inTime) {
            gFrameSkips |= 1;
        }
        if (late) {
            gFrameSkips |= 2;
        }
    }
    if (gFrameSkips) {
        fn_8004B44C();
        gDrawThisFrame = 0;
    } else {
        gDrawThisFrame = 1;
    }
    fn_8004BACC();
}

static void FrameStart(void* actor) {
    if (sIsFirstFrame == 0) {
        gDrawBuffer ^= 1;
        LightsNextFrame();
        FrameFlip(gFrameWait >= 1 ? gFrameWait : 1);
    } else {
        sIsFirstFrame = 0;
    }
    lbl_8059BA58 = gVBlankTotal - lbl_8059BA60;
    lbl_8059BA60 = gVBlankTotal;
    if (lbl_8059BA58 < 0) {
        lbl_8059BA58 = 1;
    }
}

static void DebugCameraSwitch(DebugCamera* camera) {
    if (gPads[0].mButtons & kPadCross) {
        camera->mIsOn = !camera->mIsOn;
        camera->mStart = camera->mPosition;
    }
}

void ChannelTurnCamera(Channel* channel, s32 r4) {
    MatrixToMtx(&channel->mView, gCamera);
}

/* With lbl_8059F24C (what makes the picture of the special goggles, a guess) the balls get other lights for this moment. */
void DrawReflections(Channel* channel) {
    GXColor light;
    GXColor light2;
    GXColor color;
    GXColor color2;
    GXColor shade;
    GXColor ambient;
    s32 changed = 0;
    s16 stage;
    s32 level;

    if (lbl_8059F24C & 1) {
        stage = fn_7F022504();
        level = 0x40;
        changed = 1;
        LightGetBall(&light);
        LightGetBallBack(&light2);
        LightGetShade(&shade);
        LightGetMain(&color);
        LightGetBack(&color2);
        LightGetAmbient(&ambient);
        LightSetBall(0x40, 0x40, 0x40);
        LightSetBallBack(0x40, 0x40, 0x40);
        LightSetShade(0x80, 0x80, 0x80);
        switch (stage) {
        case 0x1F:
            level = 250;
            break;
        case 0x24:
            level = 10;
            break;
        }
        LightSetMain(level, level, level);
        LightSetBack(level, level, level);
        LightSetAmbient(0x20, 0x20, 0x20);
    }
    BallsDraw(gCamera, 0, channel);
    if (changed) {
        LightSetBall(light.r, light.g, light.b);
        LightSetBallBack(light2.r, light2.g, light2.b);
        LightSetShade(shade.r, shade.g, shade.b);
        LightSetMain(color.r, color.g, color.b);
        LightSetBack(color2.r, color2.g, color2.b);
        LightSetAmbient(ambient.r, ambient.g, ambient.b);
    }
}

f32 (*DrawCamera(void))[4] {
    return gCamera;
}

static void FrameDraw(void* actor) {
    DebugCameraSwitch(&sDebugCamera);
    fn_8004C820();
    if (gDrawThisFrame) {
        ChannelsDraw(gDrawBuffer);
        if (lbl_805732DC) {
            GXColor dark = {0, 0, 0, 0};

            dark.a = fn_7F2DA0F8();
            if (dark.a != 0) {
                fn_7F2EAFE0();
                fn_7F2EA944();
                fn_7F2EAEA0(0, 0, 0x2000, 0x1C00, dark);
            }
        }
    }
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetNumChans(1);
    GXSetNumIndStages(0);
    GXSetTevDirect(0);
    GXSetTexCoordGen(0, 1, 4, kGXIdentity);
    GXSetTevOrder(0, 0, 0, 4);
    FrameBarsSetWait(gFrameWait);
    fn_8004C830(1, 0);
}

#define MAKE_PICTURE(n, line)                                                                                                    \
    if (sPictures[n] == NULL) {                                                                                                  \
        sPictures[n] = fn_8004DD4C(GXGetTexBufferSize(kBallSize, kBallSize, kGXRgba8, 0, 0), 1, "gcn_dgd.c", line);              \
        GXInitTexObj(&gBallTextures[n], sPictures[n], kBallSize, kBallSize, kGXRgba8, 0, 0, 0);                                  \
    }

static void BallsInit(void) {
    if (sPictures[0] == NULL) {
        TPLGetPalette(&gDummyTpl, "shared/dummy.tpl");
        sPictures[0] = fn_8004DD4C(GXGetTexBufferSize(kBallSize, kBallSize, kGXRgba8, 0, 0), 1, "gcn_dgd.c", 1717);
        GXInitTexObj(&gBallTextures[0], sPictures[0], kBallSize, kBallSize, kGXRgba8, 0, 0, 0);
    }
    MAKE_PICTURE(1, 1722)
    MAKE_PICTURE(2, 1728)
    MAKE_PICTURE(3, 1733)
    ReflectionListInit();
    if (gBallList == NULL) {
        BallListMake(&gBallList, &gBallListSize);
    }
}

/* Draws the lit balls in a corner of the frame buffer and copies them to textures. */
static void BallsDraw(Mtx camera, s32 r4, Channel* channel) {
    GXColor none = {0, 0, 0, 0};
    GXColor white = {255, 255, 255, 255};
    GXColor black = {0, 0, 0, 255};
    s32 count, i, map;
    s32* kinds;
    s32* brightness;
    s32 format;

    DrawSetCull(0, 1);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    GXSetScissorBoxOffset(0, 0);
    format = fn_8004C5CC();
    if (format != 1) {
        GXSetPixelFmt(1, 0);
    }
    if (SphereMapIsReady()) {
        SphereMapDraw(channel);
    }
    BallViewport(512, 0, kBallSize, kBallSize);
    BallDrawPlain(camera, 0, channel);
    BallDrawPlain(camera, 3, channel);
    count = ReflectionCount();
    kinds = ReflectionKinds();
    brightness = ReflectionBrightness();
    DrawSetCull(0, 0);
    GXSetTexCopySrc(512, 0, kBallSize, kBallSize);
    GXSetTexCopyDst(kBallSize, kBallSize, kGXRgba8, 0);
    GXSetTevColor(2, none);
    for (i = 1; i < count; i++) {
        if (i != 1 && !ReflectionsReady()) {
            continue;
        }
        if (i == 3) {
            continue;
        }
        map = 1;
        ScreenClear(512, 0, kBallSize, kBallSize, 0);
        DrawSetCull(0, 0);
        BallLight(1, 0, 2, camera, 0, i);
        BallLight(2, 0, 2, camera, 2, i);
        if (kinds[i] == kBallPlain) {
            map = 0xFF;
        }
        BallSettings(map, kinds[i], brightness[i], channel);
        GXSetZMode(1, 7, 0);
        GXCallDisplayList(gBallList, gBallListSize);
        GXSetColorUpdate(1);
        GXSetAlphaUpdate(1);
        GXCopyTex(sPictures[kinds[i]], 0);
    }
    GXPixModeSync();
    if (format != 1) {
        GXSetPixelFmt(format, 0);
    }
    GXSetZMode(1, 3, 1);
    GXSetChanAmbColor(4, black);
    GXSetChanMatColor(4, white);
}

/* The library's macro: how a light shines on something polished. */
#define GXInitLightShininess(light, s) GXInitLightAttn(light, 0.0f, 0.0f, 1.0f, (s) / 2.0f, 0.0f, 1.0f - (s) / 2.0f)

/* which 0: from the light, 2: from the other side */
static void BallLight(s32 light, s32 channel, s32 alpha, Mtx camera, s32 which, s32 number) {
    Mtx inverse;
    Mtx turn;
    Vec direction = {-1.0f, -1.0f, -1.0f};
    GXColor color = {0x77, 0x88, 0x9B, 0xFF};
    static const GXColor kAmbient = {0, 0, 0, 32};
    static const GXColor kMaterial = {255, 255, 255, 255};
    static const GXColor kAmbientAlpha = {0, 0, 0, 0};
    static const GXColor kMaterialAlpha = {127, 127, 127, 127};

    switch (number) {
    case 3:
        LightGetBallDirection(&direction);
        if (which == 2) {
            direction.z = -direction.z;
            direction.x = -direction.x;
            direction.y = -direction.y;
            LightGetBallBack(&color);
        } else {
            LightGetBall(&color);
        }
        break;
    default:
        LightGetMainDirection(&direction);
        if (which == 2) {
            direction.z = -direction.z;
            direction.x = -direction.x;
            direction.y = -direction.y;
            LightGetBack(&color);
        } else {
            LightGetMain(&color);
        }
        break;
    }
    if (PSMTXInverse(camera, inverse)) {
        PSMTXCopy(camera, turn);
        turn[2][3] = turn[1][3] = turn[0][3] = 0.0f;
        PSMTXMultVec(turn, &direction, &direction);
        PSVECNormalize(&direction, &direction);
        GXInitLightColor(&gBallLight, color);
        GXInitSpecularDir(&gBallLight, direction.x, direction.y, direction.z);
        GXInitLightShininess(&gBallLight, 256.0f);
        GXLoadLightObjImm(&gBallLight, light);
        GXSetChanAmbColor(channel, kAmbient);
        GXSetChanMatColor(channel, kMaterial);
        GXSetChanAmbColor(alpha, kAmbientAlpha);
        GXSetChanMatColor(alpha, kMaterialAlpha);
    }
}

static void BallViewport(u16 x, u16 y, u16 width, u16 height) {
    GXSetViewport(x, y, width, height, 0.0f, 1.0f);
    GXSetScissor(x, y, width, height);
}

/* map 0xFF: no picture on it, only light. */
static void BallSettings(s32 map, s32 kind, s32 brightness, Channel* channel) {
    f32 projection[4][4];
    Mtx identity;
    Mtx scale;
    Mtx move;
    Mtx texture;

    C_MTXOrtho(projection, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, 15.0f);
    GXSetProjection(projection, 1);
    GXSetChanCtrl(0, 1, 0, 0, 3, 2, 2);
    GXSetChanCtrl(2, 1, 0, 0, 3, 0, 0);
    PSMTXScale(move, 0.5f, -0.5f, 0.0f);
    PSMTXTrans(scale, 0.5f, 0.5f, 1.0f);
    PSMTXConcat(scale, move, texture);
    PSMTXIdentity(identity);
    GXLoadNrmMtxImm(identity, 0);
    GXLoadPosMtxImm(identity, 0);
    GXSetCurrentMtx(0);
    GXLoadTexMtxImm(identity, kGXTexMtx0, 0);
    GXLoadTexMtxImm(texture, kGXTexMtxPost0, 0);
    GXSetTexCoordGen2(0, 0, 1, kGXTexMtx0, 1, kGXTexMtxPost0);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GXSetNumTexGens(1);
    GXSetNumChans(1);
    if (map == 0xFF) {
        if (kind == kBallPlain) {
            GXSetTevOrder(0, 0, 0xFF, 4);
            GXSetTevColorIn(0, 15, 15, 15, 15);
            GXSetTevColorOp(0, 0, 0, 0, 1, 0);
            GXSetTevAlphaIn(0, 7, 7, 7, 7);
            GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
        } else {
            GXSetTevOrder(0, 0, 0xFF, 4);
            GXSetTevColorIn(0, 15, 10, 12, 15);
            GXSetTevColorOp(0, 0, 0, 0, 1, 0);
            GXSetTevAlphaIn(0, 7, 7, 7, 5);
            GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
        }
    } else {
        BallLoadTexture(kind, map);
        GXSetTevKColorSel(0, brightness);
        GXSetTevOrder(0, 0, 1, 4);
        if (kind == kBallMoving) {
            GXSetTevColorIn(0, 10, 8, 14, 15);
        } else {
            GXSetTevColorIn(0, 10, 8, 14, 8);
        }
        GXSetTevColorOp(0, 0, 0, 0, 1, 0);
        GXSetTevAlphaIn(0, 7, 7, 7, 5);
        GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    }
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(10, 1);
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(1);
    GXSetBlendMode(0, 4, 5, 0);
}

/* A square whose normals are those of a ball; beyond its edge they lie flat. */
static void BallDrawStrips(void) {
    u32 i, k;
    f32 x, y, yy, x2, d, z;

    for (i = 0; i < kBallLines; i++) {
        GXBegin(kGXTriangleStrip, 2, 2 * (kBallLines + 1));
        for (k = 0; k <= kBallLines; k++) {
            x = 2.0f * i / kBallLines - 1.0f;
            x2 = 2.0f * (i + 1) / kBallLines - 1.0f;
            y = 2.0f * k / kBallLines - 1.0f;
            yy = y * y;
            d = x * x + yy;
            if (d < 1.0f) {
                z = sqrtf(1.0f - d);
            } else {
                z = 0.0f;
            }
            GXPosition3f32(x, y, -2.0f);
            GXNormal3f32(x, y, z);
            d = x2 * x2 + yy;
            if (d < 1.0f) {
                z = sqrtf(1.0f - d);
            } else {
                z = 0.0f;
            }
            GXPosition3f32(x2, y, -2.0f);
            GXNormal3f32(x2, y, z);
        }
        GXEnd();
    }
}

void DrawForgetTextures(void) {
    memset(&sLoaded, -1, sizeof(sLoaded));
}

void DrawForgetTextures2(void) {
    memset(&sLoaded, -1, sizeof(sLoaded));
}

/* A script command: k a model, t one of its textures. */
void ModelSharpenCommand(char* at) {
    s32 model = 0;
    s32 name = 0;

    if (ScriptFind('k') != NULL) {
        model = ScriptNextNumber();
    }
    if (ScriptFind('t') != NULL) {
        name = ScriptNextNumber();
    }
    if (model != 0 && name != 0) {
        ModelSharpenTexture(model, name);
    }
}

static void ModelSharpenTexture(s32 model, s32 name) {
    Texture* texture;
    s32 i, k;
    Object* object;
    s32 archive = 0;
    s32 index;
    TPLFile* tpl;
    TPLImage* image;

    object = ChannelFindObject(&gChannels[kChannelMain], model);
    if (object != NULL) {
        archive = object->mModel->mTextureSet;
    }
    for (i = 0; i < gTextureArchiveCount; i++) {
        if (archive == (s32)gTextureArchives[i]->mName) {
            texture = gTextureArchives[i]->mTextures;
            for (k = gTextureArchives[i]->mFile->mCount; k > 0; k--, texture++) {
                if (texture->mName == name) {
                    index = texture->mIndex;
                    tpl = gTextureArchives[i]->mTpl;
                    if (tpl != NULL) {
                        image = tpl->mEntries[index].mImage;
                        image->mMinFilter = 0;
                        image->mMagFilter = 0;
                        ObjectDropLists(object, 0);
                    }
                }
            }
        }
    }
}

void ObjectSharpenTexture(Object* object, u32 name) {
    Texture* texture;
    s32 i, k;
    s32 archive = object->mModel->mTextureSet;
    s32 index;
    TPLFile* tpl;
    TPLImage* image;

    for (i = 0; i < gTextureArchiveCount; i++) {
        if (archive == (s32)gTextureArchives[i]->mName) {
            texture = gTextureArchives[i]->mTextures;
            for (k = gTextureArchives[i]->mFile->mCount; k > 0; k--, texture++) {
                if (texture->mName == name) {
                    index = texture->mIndex;
                    tpl = gTextureArchives[i]->mTpl;
                    if (tpl != NULL) {
                        image = tpl->mEntries[index].mImage;
                        image->mMinFilter = 0;
                        image->mMagFilter = 0;
                        ObjectDropLists(object, 0);
                    }
                }
            }
        }
    }
}

void DrawLoadTextures(TPLFile* file, s32 bumps, s32 picture, s32 third, s32 reflection, s32 r8) {
    GXTexObj texture;
    GXTlutObj palette;
    s32 tpl = (s32)file;

    if (bumps == -1) {
        bumps = 1;
        tpl = (s32)gDummyTpl;
        picture = 1;
        third = 2;
    }
    if ((sLoaded.mBumpFile != tpl || sLoaded.mBump != bumps) && !lbl_8059A428) {
        DrawGetTexture((TPLFile*)tpl, bumps, &texture, &palette, 1);
        GXLoadTexObj(&texture, 3);
        sLoaded.mBumpFile = tpl;
        sLoaded.mBump = bumps;
    }
    if (picture == -1 || third == -1) {
        picture = 1;
        tpl = (s32)gDummyTpl;
        third = 2;
    }
    if (sLoaded.mPictureFile != tpl || sLoaded.mPicture != picture) {
        DrawGetTexture((TPLFile*)tpl, picture, &texture, &palette, 2);
        GXLoadTexObj(&texture, 0);
        sLoaded.mPictureFile = tpl;
        sLoaded.mPicture = picture;
    }
    if (sLoaded.mThirdFile != tpl || sLoaded.mThird != third) {
        DrawGetTexture((TPLFile*)tpl, third, &texture, &palette, 0);
        GXLoadTexObj(&texture, 2);
        sLoaded.mThirdFile = tpl;
        sLoaded.mThird = third;
    }
    if (sLoaded.mReflection != reflection) {
        GXLoadTexObj(BallTexture(reflection), 1);
        sLoaded.mReflection = reflection;
    }
}

static GXTexObj* BallTexture(s32 number) {
    return &gBallTextures[number];
}

void DrawGetTexture(TPLFile* file, s32 index, GXTexObj* texture, GXTlutObj* palette, s32 slot) {
    if (TPLGet(file, index)->mPalette != NULL) {
        TPLGetGXTexObjFromPaletteCI(file, texture, palette, slot, index);
        GXLoadTlut(palette, slot);
    } else {
        TPLGetGXTexObjFromPalette(file, texture, index);
    }
}

/* Four script commands that set the lights: d where from, c the color, b the light from the other side. */

void LightAmbientCommand(char* at) {
    s32 values[3];
    GXColor color;

    if (ScriptFind('c') != NULL) {
        ScriptInts(ScriptMore(), values);
        color.r = values[0];
        color.g = values[1];
        color.b = values[2];
        LightSetAmbient(color.r, color.g, color.b);
    }
}

void LightShadeCommand(char* at) {
    s32 values[3];
    GXColor color;

    if (ScriptFind('c') != NULL) {
        ScriptInts(ScriptMore(), values);
        color.r = values[0];
        color.g = values[1];
        color.b = values[2];
        LightSetShade(color.r, color.g, color.b);
    }
}

void LightMainCommand(char* at) {
    s32 values[4];
    Vec4 place;
    Vec direction;
    GXColor color;
    GXColor back;

    if (ScriptFind('d') != NULL) {
        ScriptInts(ScriptMore(), values);
        IntsToVec4(values, &place);
        direction.x = place.x;
        direction.y = place.y;
        direction.z = place.z;
        LightSetMainDirection(direction.x, direction.y, direction.z);
    }
    if (ScriptFind('c') != NULL) {
        ScriptInts(ScriptMore(), values);
        color.r = values[0];
        color.g = values[1];
        color.b = values[2];
        LightSetMain(color.r, color.g, color.b);
        LightSetBack(color.r, color.g, color.b);
    }
    if (ScriptFind('b') != NULL) {
        ScriptInts(ScriptMore(), values);
        back.r = values[0];
        back.g = values[1];
        back.b = values[2];
        LightSetBack(back.r, back.g, back.b);
    }
}

void LightBallCommand(char* at) {
    Vec4 place;
    s32 values[3];
    Vec direction;
    GXColor color;
    GXColor back;

    if (ScriptFind('d') != NULL) {
        ScriptInts(ScriptMore(), values);
        IntsToVec4(values, &place);
        direction.x = place.x;
        direction.y = place.y;
        direction.z = place.z;
        LightSetBallDirection(direction.x, direction.y, direction.z);
    }
    if (ScriptFind('c') != NULL) {
        ScriptInts(ScriptMore(), values);
        color.r = values[0];
        color.g = values[1];
        color.b = values[2];
        LightSetBall(color.r, color.g, color.b);
    }
    if (ScriptFind('b') != NULL) {
        ScriptInts(ScriptMore(), values);
        back.r = values[0];
        back.g = values[1];
        back.b = values[2];
        LightSetBallBack(back.r, back.g, back.b);
    }
}

void DrawBegin(s32 cull, s32 width, s32 height, s32 x, s32 y, s32 alphaTest, s32 stages, s32 alpha) {
    DrawSetCull(cull, 0);
    fn_8004D778(width, height, x, y);
    DrawStages(stages);
    GXClearVtxDesc();
    GXSetVtxDesc(0, 1);
    GXSetVtxDesc(2, 1);
    GXSetVtxDesc(3, 1);
    GXSetVtxDesc(4, 1);
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(25, 3);
    GXSetVtxDesc(13, 3);
    GXSetVtxDesc(14, 3);
    GXSetTexCoordGen(0, 1, 4, kGXIdentity);
    GXSetTexCoordGen(1, 1, 2, kGXTexMtx0);
    GXSetTexCoordGen(2, 1, 3, kGXTexMtx0);
    GXSetTexCoordGen2(3, 1, 1, kGXTexMtx0, 0, 82);
    GXSetTexCoordGen(4, 1, 5, kGXIdentity);
    DrawSetBlend(alpha);
    GXSetZMode(1, 3, 1);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    GXSetZCompLoc(1);
    if (alphaTest) {
        GXSetZCompLoc(0);
        GXSetAlphaCompare(6, 15, 0, 3, 255);
    }
    fn_7F3A911C(NULL, 1);
}

void DrawBeginSkin(s32 cull, s32 width, s32 height, s32 x, s32 y, s32 stages, s32 alphaTest) {
    DrawSetCull(cull, 0);
    fn_8004D778(width, height, x, y);
    DrawStages(stages);
    GXClearVtxDesc();
    GXSetVtxDesc(0, 1);
    GXSetVtxDesc(2, 1);
    GXSetVtxDesc(3, 1);
    GXSetVtxDesc(4, 1);
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(25, 3);
    GXSetVtxDesc(11, 3);
    GXSetVtxDesc(13, 3);
    GXSetVtxDesc(14, 3);
    GXSetTexCoordGen(0, 1, 4, kGXIdentity);
    GXSetTexCoordGen(1, 1, 2, kGXTexMtx0);
    GXSetTexCoordGen(2, 1, 3, kGXTexMtx0);
    GXSetTexCoordGen2(3, 1, 1, kGXTexMtx0, 0, 82);
    GXSetTexCoordGen(4, 1, 5, kGXIdentity);
    GXSetBlendMode(1, 4, 5, 0);
    GXSetZMode(1, 3, 1);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    GXSetZCompLoc(1);
    if (alphaTest) {
        GXSetZCompLoc(0);
        GXSetAlphaCompare(6, 15, 0, 3, 255);
    }
    fn_7F3A911C(NULL, 1);
}

/* The PlayStation 2 works out (A - B) * C + D, two bits each for what they are. Returns 0 when the picture's color is added, 1 when it is
 * subtracted, else 2. */
s32 DrawSetBlend(u32 alpha) {
    s32 kind = 2;

    if (alpha == 0) {
        GXSetBlendMode(1, 4, 5, 0);
    } else {
        switch (alpha & 0xCF) {
        case 0x40:
        case 0x45:
        case 0x4A:
            GXSetBlendMode(2, 0, 1, 5);
            break;
        case 0x05:
        case 0x0A:
            GXSetBlendMode(2, 1, 0, 3);
            break;
        case 0x42:
        case 0x81:
            GXSetBlendMode(3, 1, 1, 0);
            kind = 1;
            break;
        case 0x89:
            GXSetBlendMode(1, 0, 4, 0);
            break;
        case 0x46:
            GXSetBlendMode(1, 0, 5, 0);
            break;
        case 0x01:
            GXSetBlendMode(1, 5, 4, 0);
            break;
        case 0x02:
            GXSetBlendMode(1, 5, 0, 0);
            break;
        case 0x44:
            GXSetBlendMode(1, 4, 5, 0);
            break;
        case 0x48:
            GXSetBlendMode(1, 4, 1, 0);
            kind = 0;
            break;
        case 0x88:
            GXSetBlendMode(1, 4, 0, 0);
            break;
        case 0x09:
            GXSetBlendMode(1, 1, 4, 0);
            break;
        case 0x82:
            GXSetBlendMode(1, 3, 5, 0);
            break;
        case 0x86:
            GXSetBlendMode(1, 3, 4, 0);
            break;
        case 0x47:
        case 0x49:
            break;
        }
    }
    return kind;
}

/* A script command: m a model, s pairs: a part and the texture that it is to have. */
s32 ModelTexturesCommand(char* at) {
    PartTexture pairs[10];
    s32 model;
    s32 count = 0;

    memset(pairs, 0, sizeof(pairs[0]));
    if (ScriptFind('m') == NULL) {
        return -1;
    }
    model = ScriptNextNumber();
    if (ScriptFind('s') != NULL) {
        while (ScriptMore() != NULL) {
            pairs[count].mPart = ScriptNextNumber();
            pairs[count].mTexture = ScriptNextNumber();
            count++;
        }
        ModelReplaceTextures(model, pairs, count);
    } else {
        return -1;
    }
    return 0;
}

/* Five steps: the picture times the light, moved by the bumps, the reflection, the fog. */
static void DrawStages(s32 stages) {
    GXSetNumTexGens(5);
    GXSetNumTevStages(5);
    GXSetNumIndStages(1);
    GXSetIndTexOrder(0, 4, 2);
    GXSetIndTexCoordScale(0, 0, 0);
    GXSetTevDirect(0);
    GXSetTevOrder(0, 0, 0, 4);
    GXSetTevColorIn(0, 15, 10, 12, 8);
    if (stages & 2) {
        GXSetTevColorIn(0, 15, 10, 12, 15);
    }
    GXSetTevAlphaIn(0, 6, 7, 4, 7);
    if (stages & 4) {
        GXSetTevAlphaIn(0, 7, 7, 7, 7);
    }
    GXSetTevColorOp(0, 0, 0, 0, 1, 0);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    GXSetTevIndBumpST(1, 0, 1);
    GXSetTevOrder(1, 1, 0x101, 0xFF);
    GXSetTevColorIn(1, 15, 15, 15, 0);
    GXSetTevAlphaIn(1, 7, 7, 7, 0);
    GXSetTevColorOp(1, 0, 0, 0, 1, 0);
    GXSetTevAlphaOp(1, 0, 0, 0, 1, 0);
    GXSetTevOrder(2, 2, 0x101, 0xFF);
    GXSetTevColorIn(2, 15, 15, 15, 0);
    GXSetTevAlphaIn(2, 7, 7, 7, 0);
    GXSetTevColorOp(2, 0, 0, 0, 1, 0);
    GXSetTevAlphaOp(2, 0, 0, 0, 1, 0);
    GXSetTevOrder(3, 3, 1, 0xFF);
    GXSetTevColorIn(3, 15, 12, 8, 0);
    GXSetTevAlphaIn(3, 7, 0, 4, 7);
    GXSetTevColorOp(3, 0, 0, 0, 1, 0);
    GXSetTevAlphaOp(3, 0, 0, 0, 1, 0);
    GXSetTevOrder(4, 4, 3, 0xFF);
    if (stages & 1) {
        GXSetTevColorIn(4, 15, 0, 12, 1);
        GXSetTevAlphaIn(4, 7, 6, 7, 4);
    } else {
        GXSetTevColorIn(4, 15, 0, 8, 1);
        GXSetTevAlphaIn(4, 7, 6, 7, 4);
    }
    GXSetTevColorOp(4, 0, 0, 0, 1, 0);
    GXSetTevAlphaOp(4, 0, 0, 0, 1, 0);
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(0);
}

static void fn_7F3B9B44(void) {
    lbl_8059BA70 = 0;
    lbl_8059BA74 = 0;
    lbl_8059BA78 = 0;
    lbl_8059BA6C = 0;
    lbl_8059BA80 = 0;
    lbl_7F493330 = 1;
    lbl_8059BA84 = 0;
}

void fn_7F3B9B88(void) {
    lbl_7F493334 = 3;
    lbl_7F493338 = 11;
    fn_7F3B9B44();
    ReflectionsForget(1);
}

s32 DrawSetCull(s32 mode, s32 always) {
    s32 before;

    GXGetCullMode(&before);
    if (mode != before || always) {
        GXSetCullMode(mode);
    }
    return before;
}

static void ReflectionLoad(s32 kind, u32 archive, u32 name) {
    TPLEntry* entry;

    TextureFindImageIn(archive, name, &gReflectionImages[kind]);
    entry = TPLGet(gReflectionImages[kind].mTpl, gReflectionImages[kind].mIndex);
    GXInitTexObj(&gReflectionTextures[kind], entry->mImage->mData, entry->mImage->mWidth, entry->mImage->mHeight, entry->mImage->mFormat, 0, 0, 0);
    GXInitTexObjLOD(&gReflectionTextures[kind], entry->mImage->mMinFilter, entry->mImage->mMagFilter, entry->mImage->mMinLod, entry->mImage->mMaxLod, entry->mImage->mLodBias,
                    0, entry->mImage->mEdgeLod, 0);
    if (sPictures[kind] == NULL) {
        sPictures[kind] = fn_8004DD4C(GXGetTexBufferSize(kBallSize, kBallSize, kGXRgba8, 0, 0), 1, "gcn_dgd.c", 4136);
        GXInitTexObj(&gBallTextures[kind], sPictures[kind], kBallSize, kBallSize, kGXRgba8, 0, 0, 0);
    }
}

static void ReflectionsFree(void) {
    s32 i;

    for (i = kFirstOfStage; i < kPictures; i++) {
        if (sPictures[i] != NULL) {
            fn_8004DDC0(sPictures[i], "gcn_dgd.c", 4158);
        }
        sPictures[i] = NULL;
    }
}

/* Once the stage's textures are there. */
void ReflectionsPrepare(void) {
    s32 archive, count, i;
    s32* kinds;
    u32* names;
    void* more;

    if (gTextureArchiveCount != 0 && !gReflectionsReady) {
        ReflectionListInit();
        archive = ReflectionArchive();
        if (archive != 0) {
            count = ReflectionCount();
            kinds = ReflectionKinds();
            names = ReflectionNames();
            for (i = kFirstOfStage; i < count; i++) {
                ReflectionLoad(kinds[i], archive, names[i]);
            }
            SphereMapPrepare();
            more = SphereMapSideNames();
            SphereMapLoadSides(archive, more);
            gReflectionsReady = 1;
        }
    }
}

s32 ReflectionsReady(void) {
    return gReflectionsReady;
}

static void BallLoadTexture(s32 kind, s32 map) {
    GXTexObj texture;
    GXTlutObj palette;

    if (kind == kBallMoving) {
        GXLoadTexObj(SphereMapTexture(), map);
    } else {
        TPLGet(gReflectionImages[kind].mTpl, gReflectionImages[kind].mIndex);
        DrawGetTexture(gReflectionImages[kind].mTpl, gReflectionImages[kind].mIndex, &texture, &palette, 3);
        GXLoadTexObj(&texture, map);
    }
}

static void BallListMake(void** list, u32* size) {
    *list = fn_8004DD4C(kBallListSize, 1, "gcn_dgd.c", 4293);
    GXBeginDisplayList(*list, kBallListSize);
    BallDrawStrips();
    *size = GXEndDisplayList();
}

void ReflectionsForget(s32 all) {
    if (all) {
        ReflectionsFree();
    }
    gReflectionsReady = 0;
    ReflectionListClear();
}

static void BallDrawPlain(Mtx camera, s32 number, Channel* channel) {
    GXColor none = {0, 0, 0, 0};

    GXSetTexCopySrc(512, 0, kBallSize, kBallSize);
    GXSetTexCopyDst(kBallSize, kBallSize, kGXRgba8, 0);
    DrawSetCull(0, 0);
    BallLight(1, 0, 2, camera, 0, number);
    BallLight(2, 0, 2, camera, 2, number);
    GXSetTevColor(2, none);
    BallSettings(0xFF, number, 0, channel);
    GXSetZMode(1, 7, 0);
    GXCallDisplayList(gBallList, gBallListSize);
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(1);
    GXCopyTex(sPictures[number], 0);
    ScreenClear(512, 0, kBallSize, kBallSize, 0);
    GXSetZMode(1, 3, 1);
}
