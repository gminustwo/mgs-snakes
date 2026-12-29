#include "Engine/Refraction.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawHook.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/ObjectPass.h"
#include "Engine/Scratchpad.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/View.h"
#include "Engine/gcn_dgd.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"

/* Objects that bend the picture behind them. The screen so far is copied to a texture and put on the model from the camera's side; a
   small texture of circular waves moves the coordinates it is read with. */

enum { kRefractions = 70, kWaves = 32, kObjectRefracts = 0x4000000 };

typedef struct Refraction {
    Object* mObject;                /* 0x00 */
    GXColor mColor;                 /* 0x04 */
    f32 (*mMatrix)[4];              /* 0x08  NULL: it never got one */
    s8 xc_;                         /* 0x0C  only kept */
    s8 mUsed;                       /* 0x0D */
    s8 mOwnMatrix;                  /* 0x0E */
    s8 mShadow;                     /* 0x0F */
    s8 mAdded;                      /* 0x10 */
    s8 mAlpha;                      /* 0x11 */
} Refraction;
CHECK_SIZEOF(Refraction, 0x14);

typedef struct RefractionWanted {
    Object* mObject;                /* 0x0 */
    s32 mTextureSet;                /* 0x4 */
    s8 mNumber;                     /* 0x8 */
} RefractionWanted;

typedef struct RefractionFound {
    Object* mObject;                /* 0x0 */
    TextureArchive* mArchive;       /* 0x4 */
    s8 mNumber;                     /* 0x8 */
} RefractionFound;

/* What the pass keeps in the scratchpad. */
typedef struct RefractionPad {
    u8 x0_[0x80];
    Matrix mView;                   /* 0x080 */
    Matrix mViewTurned;             /* 0x0C0 */
    u8 x100_[0x40];
    Matrix mProjection;             /* 0x140 */
    s32 mNotIn;                     /* 0x180  kObjectNotIn << channel */
    Mtx mToScreen;                  /* 0x184  from the camera's space to the copy of the screen */
    f32 mAngle;                     /* 0x1B4  how wide the view is, in degrees */
    RefractionWanted mWanted[1];    /* 0x1B8 */
} RefractionPad;
CHECK_OFFSETOF(RefractionPad, mWanted, 0x1B8);

/* A number with its name, as a debug menu would show it. */
typedef struct Setting {
    f32 mValue;
    const char* mName;
} Setting;

enum { kFrequency, kAmplitude, kVectorAngle, kRotation };

extern Setting gWaveSettings[4];
extern s32 gWaveOffsets[kWaves];    /* -2048 to 1920 */
extern f32 gFixedFrequency, gFixedAmplitude, gFixedSpeed;               /* 15, 1, 0.08 */
extern f32 gWaveFrequency, gWaveAmplitude, gWaveFar;                    /* 150, 0.5, 10000 */
extern f32 gFarSpeed, gNearSpeed;                                       /* 0.005, 0.08 */

extern s32 gRefractionReady;
extern f32 gWavePhase;
extern u8 gWavePicture[kWaves * kWaves * 2];
extern GXTexObj gWaveTexture;
extern GXTexObj gScreenTexture;
extern DrawHook gRefractionHook;
extern Refraction gRefractions[kRefractions];

/* others' */
extern s32 lbl_805757F8;                            /* not 0: the waves don't depend on the distance */

static void RefractionDraw(Channel* channel, s32 buffer, DrawList* list, s32 stage);
static void RefractionPass(Channel* channel, s32 buffer);
static void RefractionTakeScreen(void);
static void RefractionTakePicture(void);
static void RefractionSetStages(void);
static void RefractionBegin(u8 added);
static void ObjectSkinToScreen(Object* object, s32 buffer, s32 channel, Mtx by);
static void RefractionDrawObject(Channel* channel, Object* object, s32 kind, s32 buffer, s32 whole, Mtx by);
static void WavesMake(s32 r3, f32 phase, f32 frequency, f32 amplitude, f32 rotation);
static void WavesMove(Object* object, Mtx view);

void RefractionSetAlpha(Object* object, s8 alpha) {
    s32 i;

    for (i = 0; i < kRefractions; i++) {
        if (gRefractions[i].mUsed && gRefractions[i].mObject == object) {
            gRefractions[i].mAlpha = alpha;
            return;
        }
    }
}

void RefractionSetAdded(Object* object, s8 on) {
    s32 i;

    for (i = 0; i < kRefractions; i++) {
        if (gRefractions[i].mUsed && gRefractions[i].mObject == object) {
            gRefractions[i].mAdded = on;
            return;
        }
    }
}

void RefractionSetMatrix(Object* object, Mtx matrix) {
    s32 i;

    for (i = 0; i < kRefractions; i++) {
        if (gRefractions[i].mUsed && gRefractions[i].mObject == object) {
            if (gRefractions[i].mMatrix == NULL) {
                gRefractions[i].mMatrix = GV_AllocMemory(sizeof(Mtx));
            }
            PSMTXCopy(matrix, gRefractions[i].mMatrix);
            return;
        }
    }
}

void RefractionSetXC(Object* object, s8 value) {
    s32 i;

    for (i = 0; i < kRefractions; i++) {
        if (gRefractions[i].mUsed && gRefractions[i].mObject == object) {
            gRefractions[i].xc_ = value;
            return;
        }
    }
}

void RefractionSetColor(Object* object, GXColor color) {
    s32 i;

    for (i = 0; i < kRefractions; i++) {
        if (gRefractions[i].mUsed && gRefractions[i].mObject == object) {
            gRefractions[i].mColor = color;
            return;
        }
    }
}

void RefractionSwitchMatrix(Object* object) {
    s32 i;

    for (i = 0; i < kRefractions; i++) {
        if (gRefractions[i].mUsed && gRefractions[i].mObject == object) {
            gRefractions[i].mOwnMatrix ^= 1;
            return;
        }
    }
}

void RefractionSwitchShadow(Object* object) {
    s32 i;

    for (i = 0; i < kRefractions; i++) {
        if (gRefractions[i].mUsed && gRefractions[i].mObject == object) {
            gRefractions[i].mShadow ^= 1;
            return;
        }
    }
}

s32 RefractionFind(Object* object) {
    s32 found = -1;
    s32 i;

    for (i = 0; i < kRefractions && found == -1; i++) {
        if (gRefractions[i].mUsed && gRefractions[i].mObject == object) {
            found = i;
        }
    }
    return found;
}

s32 RefractionAdd(Object* object, GXColor color, s8 xc) {
    s32 result = RefractionFind(object);
    s32 i;

    if (result == -1) {
        ObjectDropLists(object, 1);
        for (i = 0; i < kRefractions; i++) {
            if (!gRefractions[i].mUsed) {
                gRefractions[i].mObject = object;
                gRefractions[i].mUsed = 1;
                gRefractions[i].mColor = color;
                gRefractions[i].xc_ = xc;
                gRefractions[i].mMatrix = NULL;
                gRefractions[i].mOwnMatrix = 0;
                gRefractions[i].mShadow = 0;
                gRefractions[i].mAdded = 0;
                gRefractions[i].mAlpha = -1;
                object->mFlags |= kObjectRefracts | kObjectHidden;
                result = 1;
                break;
            }
        }
    }
    return result;
}

void RefractionGet(Object* object, GXColor* color, Mtx matrix, s8* xc, s8* ownMatrix, s8* shadow) {
    s32 i;

    for (i = 0; i < kRefractions; i++) {
        if (gRefractions[i].mUsed && gRefractions[i].mObject == object) {
            if (color != NULL) {
                *color = gRefractions[i].mColor;
            }
            if (matrix != NULL && gRefractions[i].mMatrix != NULL) {
                PSMTXCopy(gRefractions[i].mMatrix, matrix);
            }
            if (xc != NULL) {
                *xc = gRefractions[i].xc_;
            }
            if (ownMatrix != NULL) {
                *ownMatrix = gRefractions[i].mOwnMatrix;
            }
            if (shadow != NULL) {
                *shadow = gRefractions[i].mShadow;
            }
            return;
        }
    }
}

void RefractionGetAdded(Object* object, s8* added, s8* alpha) {
    s32 i;

    for (i = 0; i < kRefractions; i++) {
        if (gRefractions[i].mUsed && gRefractions[i].mObject == object) {
            if (added != NULL) {
                *added = gRefractions[i].mAdded;
            }
            if (alpha != NULL) {
                *alpha = gRefractions[i].mAlpha;
            }
            return;
        }
    }
}

void RefractionInit(void) {
    if (!gRefractionReady) {
        DrawHookInit(&gRefractionHook, 0x7136AD, 0xF0, 4, 0, RefractionDraw, 0);
        DrawHookAdd(&gRefractionHook);
        memset(gRefractions, 0, sizeof(gRefractions));
        gRefractionReady = 1;
    }
}

static void RefractionDraw(Channel* channel, s32 buffer, DrawList* list, s32 stage) {
    RefractionPass(channel, buffer);
}

static void RefractionPass(Channel* channel, s32 buffer) {
    RefractionPad* pad = (RefractionPad*)gScratchpad;
    Mtx view;
    Mtx matrix;
    Matrix projection;
    f32 bend[2][3] = {{0.5f, 0.0f, 0.0f}, {0.0f, 0.5f, 0.0f}};
    GXColor color;
    Object* object;
    s32 count;
    s32 foundCount;
    s32 k;
    s32 m;
    s32 i;
    TextureArchive* at;
    RefractionWanted* wanted;
    TextureArchive** archive;
    RefractionFound* found;
    s32 last;

    MatrixSlotsForget();
    PSMTXTrans(matrix, 0.5f, 0.5f, 0.0f);
    GXLoadTexMtxImm(matrix, 0x52, 0);
    ChannelSetPlanes(channel);
    if (channel->mLists == NULL) {
        return;
    }
    fn_7F3A911C(NULL, 1);
    lbl_80561AB4.xc_ = 0;
    memcpy(&pad->mViewTurned, &channel->mViewTurned, sizeof(Matrix));
    pad->mView = channel->mView;
    pad->mProjection = channel->mProjection;
    pad->mNotIn = kObjectNotIn << channel->mNumber;
    pad->mAngle = 2.0 * (57.295780181884766 * atan(1.0f / channel->mZoom));
    MTX44Transpose(&pad->mProjection, &projection);
    GXSetProjection((f32(*)[4])&projection, 0);
    wanted = pad->mWanted;
    count = 0;
    for (i = 0; i < kRefractions; i++) {
        object = gRefractions[i].mObject;
        if (gRefractions[i].mUsed && object->mFlags & kObjectRefracts && !(object->mFlags & pad->mNotIn)) {
            wanted[count].mObject = object;
            wanted[count].mTextureSet = object->mTextureSet;
            wanted[count].mNumber = i;
            count++;
        }
    }
    if (count == 0) {
        lbl_80561AB4.xc_ = 1;
        return;
    }
    found = (RefractionFound*)lbl_80585E18;
    foundCount = 0;
    archive = gTextureArchives;
    for (k = gTextureArchiveCount; k > 0; k--) {
        at = *archive;
        if (!(at->mFile->mFlags & kTextureFileShared)) {
            for (m = 0; m < count; m++) {
                if ((s32)at->mName == wanted[m].mTextureSet) {
                    found->mObject = wanted[m].mObject;
                    found->mArchive = at;
                    found->mNumber = wanted[m].mNumber;
                    foundCount++;
                    found++;
                }
            }
        }
        archive++;
    }
    last = -1;
    found = (RefractionFound*)lbl_80585E18;
    DrawForgetTextures();
    MatrixToMtx(&pad->mView, view);
    fn_7F1DED48(1);
    DrawBegin(2, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, lbl_8059BA80 | 6, 0);
    WavesMove(found->mObject, view);
    RefractionBegin(gRefractions[found->mNumber].mAdded);
    for (i = foundCount; i > 0; i--) {
        at = found->mArchive;
        if ((s32)at != last) {
            at->x348 = 1;
            gDrawTpl = at->mTpl;
            last = (s32)found->mArchive;
        }
        if (gRefractions[found->mNumber].mShadow && found->mObject->mShadow != NULL) {
            DrawBegin(2, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, lbl_8059BA80 | 6, 0);
            BumpSetScale(found->mObject->mShadow->x62_);
            GXSetIndTexMtx(1, bend, found->mObject->mShadow->x62_);
            if (gRefractions[found->mNumber].mOwnMatrix) {
                RefractionDrawObject(channel, found->mObject->mShadow, 0, buffer, 0, gRefractions[found->mNumber].mMatrix);
            } else {
                RefractionDrawObject(channel, found->mObject->mShadow, 0, buffer, 0, gIdentityMatrix);
            }
            RefractionBegin(gRefractions[found->mNumber].mAdded);
        }
        if (found->mObject->mParts[0].xf0_ != NULL) {
            lbl_80561AB4.mAdded = 1;
            DrawBeginSkin(2, channel->mWidth, channel->mHeight, channel->mX, channel->mY, lbl_8059BA80 | 6, 0);
            RefractionBegin(gRefractions[found->mNumber].mAdded);
        }
        color = gRefractions[found->mNumber].mColor;
        BumpSetScale(0);
        GXSetIndTexMtx(1, bend, 0);
        if (gRefractions[found->mNumber].mAdded) {
            GXColor material = (GXColor){color.r, color.g, color.b, gRefractions[found->mNumber].mAlpha};

            GXSetChanMatColor(4, material);
        } else {
            GXColor material = (GXColor){color.r, color.g, color.b, color.a};

            GXSetChanMatColor(4, material);
        }
        if (gRefractions[found->mNumber].mOwnMatrix) {
            RefractionDrawObject(channel, found->mObject, 0, buffer, 1, gRefractions[found->mNumber].mMatrix);
        } else {
            RefractionDrawObject(channel, found->mObject, 0, buffer, 1, gIdentityMatrix);
        }
        if (found->mObject->mParts[0].xf0_ != NULL) {
            lbl_80561AB4.mAdded = 0;
            DrawBegin(2, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, lbl_8059BA80 | 6, 0);
            RefractionBegin(gRefractions[found->mNumber].mAdded);
        }
        found++;
    }
    GXSetTevDirect(0);
    lbl_80561AB4.xc_ = 1;
}

void RefractionRemove(Object* object) {
    s32 i;

    ObjectDropLists(object, 1);
    for (i = 0; i < kRefractions; i++) {
        if (gRefractions[i].mUsed && object == gRefractions[i].mObject) {
            gRefractions[i].mObject->mFlags &= ~(kObjectRefracts | kObjectHidden);
            gRefractions[i].mUsed = 0;
            if (gRefractions[i].mMatrix != NULL) {
                GV_FreeMemory(gRefractions[i].mMatrix);
            }
            gRefractions[i].mMatrix = NULL;
            return;
        }
    }
}

/* The screen as it is now becomes the texture that the objects show. */
static void RefractionTakeScreen(void) {
    RefractionPad* pad = (RefractionPad*)gScratchpad;
    Mtx matrix;
    void* picture = fn_8004C6F0();

    fn_8004B784(4, 7);
    GXSetTexCopySrc(0, 0, 512, 448);
    GXSetTexCopyDst(512, 448, 4, 0);
    GXCopyTex(picture, 0);
    GXPixModeSync();
    GXInitTexObj(&gScreenTexture, picture, 512, 448, 4, 0, 0, 0);
    GXLoadTexObj(&gScreenTexture, 3);
    C_MTXLightPerspective(matrix, 35.0f, 1.333f, 0.5f, -0.5f, 0.5f, 0.5f);
    matrix[0][0] = pad->mProjection.mRow[0].x / 2.0f;
    matrix[1][1] = -(pad->mProjection.mRow[1].y / 2.0f);
    memcpy(pad->mToScreen, matrix, sizeof(Mtx));
}

/* A picture of the archive 0x56136F instead, spread over the screen in the same way. */
static void RefractionTakePicture(void) {
    RefractionPad* pad = (RefractionPad*)gScratchpad;
    Mtx matrix;
    TextureImage image;
    GXTexObj texture;
    TPLEntry* entry;

    TextureFindImageIn(0xF8991F, 0x56136F, &image);
    entry = TPLGet(image.mTpl, image.mIndex);
    GXInitTexObj(&texture, entry->mImage->mData, entry->mImage->mWidth, entry->mImage->mHeight, entry->mImage->mFormat, 1, 1, 0);
    GXInitTexObjLOD(&texture, entry->mImage->mMinFilter, entry->mImage->mMagFilter, entry->mImage->mMinLod, entry->mImage->mMaxLod,
                    entry->mImage->mLodBias, 0, entry->mImage->mEdgeLod, 0);
    GXLoadTexObj(&texture, 3);
    C_MTXLightPerspective(matrix, 35.0f, 1.333f, 0.5f, -0.5f, 0.5f, 0.5f);
    matrix[0][0] = pad->mProjection.mRow[0].x / 2.0f;
    matrix[1][1] = -(pad->mProjection.mRow[1].y / 2.0f);
    memcpy(pad->mToScreen, matrix, sizeof(Mtx));
}

/* Two stages, both the texture at 3 times the light: moved by the waves, then by the model's bumps as well. */
static void RefractionSetStages(void) {
    GXSetNumTexGens(5);
    GXSetTexCoordGen(0, 1, 4, kGXIdentity);
    GXSetTexCoordGen(1, 1, 2, kGXIdentity);
    GXSetTexCoordGen(2, 0, 1, kGXIdentity);
    GXSetTexCoordGen(3, 0, 0, kGXTexMtx0);
    GXSetTexCoordGen(4, 0, 5, kGXIdentity);
    GXInitTexObj(&gWaveTexture, gWavePicture, kWaves, kWaves, 3, 1, 1, 0);
    GXInitTexObjLOD(&gWaveTexture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    GXLoadTexObj(&gWaveTexture, 4);
    GXSetNumTevStages(2);
    GXSetNumIndStages(2);
    GXSetIndTexOrder(0, 3, 4);
    GXSetIndTexCoordScale(0, 4, 4);
    GXSetIndTexOrder(1, 4, 2);
    GXSetIndTexCoordScale(1, 0, 0);
    GXSetTevIndirect(0, 0, 0, 7, 1, 6, 6, 0, 0, 0);
    GXSetTevIndirect(1, 1, 0, 7, 1, 0, 0, 1, 0, 0);
    GXSetTevOrder(0, 3, 0x103, 4);
    GXSetTevOrder(1, 3, 3, 4);
    GXSetTevColorIn(0, 15, 10, 12, 8);
    GXSetTevAlphaIn(0, 7, 7, 7, 5);
    GXSetTevColorOp(0, 0, 0, 0, 1, 0);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    GXSetTevColorIn(1, 15, 10, 12, 8);
    GXSetTevAlphaIn(1, 7, 7, 7, 5);
    GXSetTevColorOp(1, 0, 0, 0, 1, 0);
    GXSetTevAlphaOp(1, 0, 0, 0, 1, 0);
    {
        GXColor material = {255, 255, 255, 255};
        GXColor ambient = {0, 0, 0, 255};

        GXSetChanAmbColor(4, ambient);
        GXSetChanMatColor(4, material);
    }
    GXSetChanCtrl(4, 0, 0, 0, 0, 2, 1);
}

static void RefractionBegin(u8 added) {
    if (added) {
        RefractionTakePicture();
    } else {
        RefractionTakeScreen();
    }
    RefractionSetStages();
    if (added) {
        GXSetZMode(1, 3, 1);
        GXSetBlendMode(1, 4, 1, 0);
        BumpSetScale(-17);
    }
}

/* mSkin2: from the model's vertices to the texture of the screen */
static void ObjectSkinToScreen(Object* object, s32 buffer, s32 channel, Mtx by) {
    RefractionPad* pad = (RefractionPad*)gScratchpad;
    s32 which = buffer + channel * 2;
    s32 i;

    for (i = 0; i < object->mModel->mWeightCount; i++) {
        PSMTXConcat(pad->mToScreen, ((Mtx*)object->mSkin[which])[i], ((Mtx*)object->mSkin2[which])[i]);
        PSMTXConcat(((Mtx*)object->mSkin2[which])[i], by, ((Mtx*)object->mSkin2[which])[i]);
    }
}

static void RefractionDrawObject(Channel* channel, Object* object, s32 kind, s32 buffer, s32 whole, Mtx by) {
    RefractionPad* pad = (RefractionPad*)gScratchpad;
    Mtx view;
    s32 i;

    MatrixToMtx(&pad->mView, view);
    ObjectMakeSkin(object, channel->mNumber);
    if (kind == 1) {
        return;
    }
    for (i = 0; i < gRefractModelCount; i++) {
        if (object->mModel->mResource == gRefractModels[i]) {
            ObjectSetSkin(object, buffer, channel->mNumber);
            ObjectSkin(object, view, buffer, channel->mNumber);
            ObjectSkinToScreen(object, buffer, channel->mNumber, by);
            ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, channel->mNumber);
            ObjectDrawLists(gRefractOwners[i], object, object, view, kind, 1, 0, 0, pad->mNotIn, channel->mNumber, 0);
            return;
        }
    }
    if (gRefractModelCount == kMostModels) {
        return;
    }
    GXSetArray(9, object->mModel->mPositions, 6);
    GXSetArray(25, object->mModel->mNormals, 3);
    GXSetArray(14, object->mModel->mTexCoords, 4);
    GXSetArray(13, object->mModel->mTexCoords, 4);
    ObjectSetSkin(object, buffer, channel->mNumber);
    if (whole) {
        lbl_8059A428 = 1;
    }
    gRefractOwners[gRefractModelCount] = ObjectMakeLists(object, object, 3, 0, 1, 1, 0);
    lbl_8059A428 = 0;
    gRefractModels[gRefractModelCount] = object->mModel->mResource;
    gRefractModelCount++;
    ObjectSkin(object, view, buffer, channel->mNumber);
    ObjectSkinToScreen(object, buffer, channel->mNumber, by);
    ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, channel->mNumber);
    ObjectDrawLists(gRefractOwners[gRefractModelCount - 1], object, object, view, kind, 1, 0, 0, pad->mNotIn, channel->mNumber, 0);
}

/* Where a pixel's two bytes are in a picture of 4 x 4 tiles. */
#define WAVE_AT(x, y) (&gWavePicture[(((y) >> 2) * 128 | (((y) & 3) * 4 | (((x) >> 2) * 16 | ((x) & 3)))) * 2])

/* Rings around the middle. r3 and the rotation aren't used. */
static void WavesMake(s32 r3, f32 phase, f32 frequency, f32 amplitude, f32 rotation) {
    s32 y, x;
    s32 dx, dy;
    s32 length;
    s32 square;
    f32 size;
    u8 u, v;

    amplitude = 127.0f * amplitude;
    for (y = 0; y < kWaves; y++) {
        dy = gWaveOffsets[y];
        square = dy * dy;
        for (x = 0; x < kWaves; x++) {
            dx = gWaveOffsets[x];
            if (dx != 0 || dy != 0) {
                length = (s32)sqrt((f64)(dx * dx + square));
                size = amplitude * sinf(length * frequency + phase) / length;
                u = (s32)(dx * size) + 128;
                v = (s32)(dy * size) + 128;
            } else {
                u = 128;
                v = 128;
            }
            WAVE_AT(x, y)[0] = u;
            WAVE_AT(x, y)[1] = v;
        }
    }
    DCFlushRange(gWavePicture, sizeof(gWavePicture));
}

/* One step of the waves: the farther the object, the finer they are. */
static void WavesMove(Object* object, Mtx view) {
    Vec4 at;
    f32 distance;
    f32 far;

    if (lbl_805757F8) {
        gWavePhase += gFixedSpeed;
        gWaveSettings[kAmplitude].mValue = gFixedAmplitude;
        gWaveSettings[kFrequency].mValue = gFixedFrequency;
    } else {
        PointToChannel(&at, &object->mMatrix.mRow[3], 0);
        distance = AbsF(at.w);
        far = distance / gWaveFar;
        if (distance > 1500.0f) {
            gWavePhase += far * gFarSpeed;
        } else {
            gWavePhase -= far * gNearSpeed;
        }
        gWaveSettings[kAmplitude].mValue = far * gWaveAmplitude;
        gWaveSettings[kFrequency].mValue = far * gWaveFrequency;
        gWavePhase = 0.0f > gWavePhase ? 0.0f : gWavePhase;
        if (gWavePhase > 6.2831855f) {
            gWavePhase = 0.0f;
        }
    }
    WavesMake(0, gWavePhase, gWaveSettings[kFrequency].mValue / 4096.0f, gWaveSettings[kAmplitude].mValue,
              gWaveSettings[kRotation].mValue);
}
