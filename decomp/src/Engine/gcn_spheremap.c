#include "Engine/gcn_spheremap.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/gcn_dgd.h"
#include "Runtime/String.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

enum { kSize = 64, kLines = 30, kGXRgb565 = 4, kGXTriangleFan = 0xA0, kOnScreenX = 512 };

#define PI 3.1415927f
#define RADIANS(degrees) (0.017453292f * (degrees))

/* How each side is turned: about sAxes by sAngles, before that about y by sTurns. Degrees. */
static char sAxes[kReflectionSides] = {'y', 'y', 'y', 'y', 'x', 'x'};
static f32 sAngles[kReflectionSides] = {90.0f, 180.0f, 270.0f, 0.0f, 90.0f, -90.0f};
static f32 sTurns[kReflectionSides] = {0.0f, 0.0f, 0.0f, 0.0f, 180.0f, 180.0f};
static u8 sSideEnd = kReflectionSides;

static void* sList;                                 /* 8059EF10 */
static u32 sListSize;                               /* 8059EF14 */
static s32 lbl_8059EF18;
static s32 lbl_8059EF1C;
static s32 sCount;                                  /* 8059EF20 */
static s32 sIsReady;                                /* 8059EF24 */
static void* sImage;                                /* 8059EF28 */
static u8 sSideFirst;                               /* 8059EF2C */
static u8 lbl_8059EF2D;
static s32 sPercent;                                /* 8059EF30 */
static s32 sBrightness[kReflectionsMost];           /* 8059EF34 */
static u32 sNames[kReflectionsMost];                /* 8059EF54 */
static s32 sKinds[kReflectionsMost];                /* 8059EF74 */
static s32 sArchive;                                /* 8059EF94 */
static u32 sSideNames[kReflectionSides];            /* 8059EF98 */
static GXTexObj sTexture;                           /* 8059EFB0 */
static GXTexObj sSides[kReflectionSides];           /* 8059EFD0 */
static u8 lbl_8059F090[0xC0];
static u8 lbl_8059F150[0xC0];
static u8 lbl_8059F210;
static Mtx lbl_8059F214;


static void SphereListMake(void** list, u32* size, u16 lines);
static void SphereMapDrawSides(GXTexObj* sides, GXTexObj* to, void* list, u32 size, Channel* channel);

void SphereMapPrepare(void) {
    DrawSetCull(0, 1);
    if (sImage == NULL) {
        sImage = fn_8004DD4C(GXGetTexBufferSize(kSize, kSize, kGXRgb565, 0, 0), 1, "gcn_spheremap.c", 160);
    }
    GXInitTexObj(&sTexture, sImage, kSize, kSize, kGXRgb565, 0, 0, 0);
    sIsReady = 1;
    SphereListMake(&sList, &sListSize, kLines);
    lbl_8059F210 = 6;
    sSideFirst = 0;
    sSideEnd = kReflectionSides;
    PSMTXIdentity(lbl_8059F214);
}

/* The front half of a ball of radius 1. A point's normal is where the view is reflected to there. */
static void SphereListMake(void** list, u32* size, u16 lines) {
    s32 i, k;
    f32 r0, r1, z0, z1, n0, n1, x, y, angle;
    u32 bytes;
    f32 radius = 1.0f;

    bytes = ((lines + 1) + (lines - 2) * (lines + 1) * 2) * 6 * sizeof(f32);
    bytes = (bytes + 31) & ~31;
    if (*list == NULL) {
        *list = fn_8004DD4C(bytes, 1, "gcn_spheremap.c", 299);
        GXBeginDisplayList(*list, bytes);
        GXClearVtxDesc();
        GXSetVtxDesc(9, 1);
        GXSetVtxDesc(10, 1);
        GXBegin(kGXTriangleFan, 2, lines + 2);
        angle = PI / (f32)lines;
        r1 = radius * sinf(angle);
        z1 = radius * cosf(angle);
        n1 = 2.0f * z1 * z1 - 1.0f;
        GXPosition3f32(0.0f, 0.0f, 1.0f);
        GXNormal3f32(0.0f, 0.0f, 1.0f);
        for (i = 0, angle = 0.0f; i <= lines; i++, angle = -2.0f * PI * (f32)i / (f32)lines) {
            x = r1 * cosf(angle);
            y = r1 * sinf(angle);
            GXPosition3f32(x, y, z1);
            GXNormal3f32(2.0f * x * z1, 2.0f * y * z1, n1);
        }
        GXEnd();
        for (i = 2; i < lines; i++) {
            f32 a1 = PI * (f32)i / (f32)lines;
            f32 a0 = PI * (f32)(i - 1) / (f32)lines;

            r0 = radius * sinf(a0);
            z0 = radius * cosf(a0);
            r1 = radius * sinf(a1);
            z1 = radius * cosf(a1);
            n0 = 2.0f * z0 * z0 - 1.0f;
            n1 = 2.0f * z1 * z1 - 1.0f;
            if (fn_7F030A40(z0) < 0.01f) {
                break;
            }
            if (fn_7F030A40(z1) < 0.01f) {
                break;
            }
            GXBegin(kGXTriangleStrip, 2, 2 * (lines + 1));
            for (k = 0, angle = 0.0f; k <= lines; k++, angle = 2.0f * PI * (f32)k / (f32)lines) {
                x = r1 * cosf(angle);
                y = r1 * sinf(angle);
                GXPosition3f32(x, y, z1);
                GXNormal3f32(2.0f * x * z1, 2.0f * y * z1, n1);
                x = r0 * cosf(angle);
                y = r0 * sinf(angle);
                GXPosition3f32(x, y, z0);
                GXNormal3f32(2.0f * x * z0, 2.0f * y * z0, n0);
            }
            GXEnd();
        }
        *size = GXEndDisplayList();
    }
}

/* Each side is projected onto the ball by its normals; the light keeps what lies behind the side from showing. */
static void SphereMapDrawSides(GXTexObj* sides, GXTexObj* to, void* list, u32 size, Channel* channel) {
    GXLightObj light;
    f32 projection[4][4];
    Mtx view;
    Mtx matrix;
    Mtx frustum;
    Mtx turn;
    Mtx camera;
    Vec eye = {0.0f, 0.0f, 3.0f};
    Vec up = {0.0f, 1.0f, 0.0f};
    Vec target = {0.0f, 0.0f, -100.0f};
    GXColor color;
    u16 height, width;
    s32 i, format;
    void* image;

    width = GXGetTexObjWidth(to);
    height = GXGetTexObjHeight(to);
    format = GXGetTexObjFmt(to);
    image = GXGetTexObjData(to);
    PSMTXCopy(DrawCamera(), camera);
    MatrixToMtx(&channel->mView, camera);
    PSMTXInverse(camera, camera);
    camera[0][3] = 0.0f;
    camera[1][3] = 0.0f;
    camera[2][3] = 0.0f;
    C_MTXOrtho(projection, 1.0f, -1.0f, -1.0f, 1.0f, -100.0f, 1000.0f);
    GXSetProjection(projection, 1);
    C_MTXLookAt(view, &eye, &up, &target);
    GXLoadPosMtxImm(view, 0);
    GXSetViewport(kOnScreenX, 0.0f, width, height, -101.0f, 1.0f);
    GXSetScissor(kOnScreenX, 0, width, height);
    GXSetTexCopySrc(kOnScreenX, 0, width, height);
    GXSetTexCopyDst(width, height, format, 0);
    GXSetChanCtrl(4, 1, 0, 0, 1, 0, 0);
    color.r = color.g = color.b = color.a = 255;
    GXInitLightColor(&light, color);
    GXSetChanMatColor(4, color);
    color.r = color.g = color.b = color.a = 0;
    GXSetChanAmbColor(4, color);
    GXInitLightAttnA(&light, 0.0f, 2.0f, 0.0f);
    GXInitLightAttnK(&light, 0.0f, 1.0f, 0.0f);
    GXInitLightPos(&light, 0.0f, 0.0f, -1.0f);
    GXInitLightDir(&light, 0.0f, 0.0f, -1.0f);
    GXLoadLightObjImm(&light, 1);
    GXSetTexCoordGen(0, 0, 1, kGXTexMtx0);
    GXSetTevOrder(0, 0, 0, 4);
    GXSetTevColorIn(0, 15, 15, 15, 8);
    GXSetTevColorOp(0, 0, 0, 0, 1, 0);
    GXSetTevAlphaIn(0, 7, 4, 5, 7);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    GXSetNumTevStages(1);
    GXSetNumTexGens(1);
    GXSetNumChans(1);
    C_MTXLightFrustum(frustum, -1.02f, 1.02f, -1.02f, 1.02f, 1.0f, 0.5f, 0.5f, 0.5f, 0.5f);
    GXSetZMode(0, 7, 0);
    GXSetBlendMode(1, 4, 5, 15);
    for (i = sSideFirst; i < sSideEnd; i++) {
        GXLoadTexObj(&sides[i], 0);
        PSMTXIdentity(matrix);
        PSMTXIdentity(turn);
        GXLoadTexObj(&sides[i], 0);
        PSMTXIdentity(matrix);
        if (sTurns[i]) {
            PSMTXRotRad(turn, 'y', RADIANS(sTurns[i]));
            PSMTXConcat(matrix, turn, matrix);
        }
        PSMTXRotRad(turn, sAxes[i], RADIANS(sAngles[i]));
        PSMTXConcat(matrix, turn, matrix);
        PSMTXConcat(matrix, camera, matrix);
        PSMTXConcat(frustum, matrix, matrix);
        GXLoadTexMtxImm(matrix, kGXTexMtx0, 0);
        GXLoadNrmMtxImm(matrix, 0);
        GXCallDisplayList(list, size);
    }
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(1);
    GXCopyTex(image, 0);
}

GXTexObj* SphereMapTexture(void) {
    return &sTexture;
}

void SphereMapDraw(Channel* channel) {
    if (sList != NULL && sImage != NULL) {
        SphereMapDrawSides(sSides, &sTexture, sList, sListSize, channel);
    }
}

void SphereMapLoadSides(s32 archive, u32* names) {
    TextureImage image;
    s32 i;

    if (archive == 0) {
        return;
    }
    for (i = 0; i < kReflectionSides; i++) {
        TextureFindImageIn(archive, names[i], &image);
        sSides[i] = image.mTexture;
    }
}

/* A script command: the names of the six pictures. */
void SphereMapSidesCommand(void) {
    char letters[kReflectionSides] = {'r', 'f', 'l', 'b', 't', 'O'};
    s32 i;

    for (i = 0; i < kReflectionSides; i++) {
        ScriptFind(letters[i]);
        sSideNames[i] = ScriptNextNumber();
    }
}

u32* SphereMapSideNames(void) {
    return sSideNames;
}

void ReflectionSetArchive(s32 archive) {
    ReflectionsForget(0);
    sArchive = archive;
}

/* A script command. Returns what it was, -1: nothing was given. */
s32 ReflectionArchiveCommand(void) {
    s32 before = sArchive;

    if (ScriptFind('t') == NULL) {
        return -1;
    }
    ReflectionSetArchive(ScriptNextNumber());
    return before;
}

s32 ReflectionArchive(void) {
    return sArchive;
}

s32 SphereMapIsReady(void) {
    return sIsReady;
}

s32 ReflectionCount(void) {
    return sCount;
}

s32* ReflectionBrightness(void) {
    return sBrightness;
}

s32* ReflectionKinds(void) {
    return sKinds;
}

u32* ReflectionNames(void) {
    return sNames;
}

/* The graphics chip's number for a quarter, a half ... Others stay what they are. */
static s32 BrightnessFromPercent(s32 percent) {
    switch (percent) {
    case 25:
        return 6;
    case 50:
        return 4;
    case 75:
        return 2;
    case 100:
        return 0;
    }
    return percent;
}

void ReflectionListClear(void) {
    lbl_8059EF18 = 0;
    lbl_8059EF1C = 0;
    sSideFirst = 0;
    sSideEnd = kReflectionSides;
    lbl_8059EF2D = 0;
    sArchive = 0;
    sCount = 0;
    sIsReady = 0;
    memset(lbl_8059F150, 0, sizeof(lbl_8059F150));
    memset(lbl_8059F090, 0, sizeof(lbl_8059F090));
    memset(sSides, 0, sizeof(sSides));
    memset(&sTexture, 0, sizeof(sTexture));
    memset(sSideNames, 0, sizeof(sSideNames));
    memset(sKinds, 0, sizeof(sKinds));
    memset(sNames, 0, sizeof(sNames));
    memset(sBrightness, 0, sizeof(sBrightness));
    sPercent = 50;
}

void ReflectionListInit(void) {
    sKinds[0] = 0;
    sNames[0] = 0;
    sBrightness[0] = 0;
    sKinds[1] = 1;
    sNames[1] = 0;
    sBrightness[1] = 0;
    sKinds[2] = 2;
    sNames[2] = 0;
    sBrightness[2] = BrightnessFromPercent(sPercent);
    sKinds[3] = 3;
    sNames[3] = 0;
    sBrightness[3] = 0;
    sCount = 4;
}
