#include "Game/SceneWaves.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resident.h"
#include "Engine/System.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

/* The last frame's picture drawn over the new one in eight strips whose points go up and down in turn: one column after the other,
   at random times. */

enum { kWidth = 512, kHeight = 448, kStrips = 8, kStripPoints = 16, kColumns = kStripPoints / 2 };

typedef struct SceneWaves {
    Actor mActor;                   /* 0x000 */
    DrawCall* mDraw;                /* 0x030 */
    Vec4 mPoints[kStrips * kStripPoints];   /* 0x034  pixels from the middle */
    s32 mFrames;                    /* 0x834  up to 3; only counted */
    u8 x838_[0x70];
    f32 mTime;                      /* 0x8A8  only counted */
    f32 mHeight;                    /* 0x8AC  of the waves, pixels */
    f32 mPhases[kColumns];          /* 0x8B0  degrees, 180 is a wave; 0: none */
    void* mPicture;                 /* 0x8D0 */
} SceneWaves;
CHECK_SIZEOF(SceneWaves, 0x8D4);

static void SceneWavesPlace(SceneWaves* self) {
    Matrix camera;
    Vec4 at;
    Vec4 start = {0.0f, 0.0f, 0.0f, 0.0f};
    Vec4* place;
    s32 n, i, k;

    camera = gChannels[0].mCamera;      /* nothing comes of it */
    place = &camera.mRow[3];
    place->z = place->y = place->x = 0.0f;
    at = start;
    for (n = i = 0; i < kStrips; i++) {
        for (k = 0; k < kStripPoints; k++) {
            self->mPoints[n] = at;
            if (k & 1) {
                at.y = start.y;
                at.x -= 350.0f;
            } else {
                at.y += 350.0f;
            }
            n++;
        }
        start.y += 350.0f;
        at = start;
    }
    for (n = i = 0; i < kStrips; i++) {
        for (k = 0; k < kStripPoints; k++) {
            self->mPoints[n].x = 256.0f + 512.0f * self->mPoints[n].x / 2450.0f;
            self->mPoints[n].y = 448.0f * self->mPoints[n].y / 2800.0f - 224.0f;
            n++;
        }
    }
}

static void SceneWavesDraw(void* data) {
    SceneWaves* self = data;
    /* only the first is used */
    Vec normals[4] = {{1.0f, 1.0f, 0.0f}, {1.0f, -1.0f, 0.0f}, {-1.0f, 1.0f, 0.0f}, {-1.0f, -1.0f, 0.0f}};
    Mtx textureMatrix;
    Mtx view;
    f32 screen[4][4];
    Mtx unused;
    Mtx matrix;
    Matrix place;
    f32 phases[kColumns];
    GXTexObj texture;
    f32 projection[7];
    f32 viewport[6];
    f32 u, v, z;
    f32 phase;
    s32 i, row, m;
    void* picture;
    s32 n;

    C_MTXOrtho(screen, 224.0f, -224.0f, -256.0f, 256.0f, 1.0f, 3000.0f);
    GXSetProjection(screen, 1);
    PSMTXIdentity(view);
    GXGetProjectionv(projection);
    GXGetViewportv(viewport);
    picture = self->mPicture;
    GXInitTexObj(&texture, picture, kWidth, kHeight, kGXRgba8, 0, 0, 0);
    GXSetZMode(1, 3, 0);
    GXSetTevAlphaIn(0, 7, 7, 7, 1);
    GXSetTevColorIn(0, 15, 15, 15, 8);
    GXLoadTexObj(&texture, 0);
    PSMTXIdentity(textureMatrix);
    GXLoadTexMtxImm(textureMatrix, kGXTexMtx0, 0);
    GXSetTexCoordGen(0, 1, 4, kGXTexMtx0);
    GXSetTevOrder(0, 0, 0, 4);
    GXSetTevColor(1, (GXColor){0x80, 0x80, 0x80, 0x64});
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(11, 1);
    GXSetVtxDesc(10, 1);
    GXSetVtxDesc(13, 1);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    PSMTX44Identity(&place);
    place.mRow[3].z = -1.0f;
    PSMTXIdentity(unused);
    MatrixToMtx(&place, matrix);
    GXLoadPosMtxImm(matrix, 0);
    GXLoadNrmMtxImm(matrix, 0);
    for (i = 0; i < kColumns; i++) {
        if (self->mPhases[i] > 0.0f) {
            self->mPhases[i] += 30.0f * lbl_7F47E5D0;
            if (self->mPhases[i] > 1080.0f) {
                self->mPhases[i] = 0.0f;
            }
        } else if (Random01() * Random01() > 0.5f) {
            self->mPhases[i] = 30.0f * lbl_7F47E5D0;
        }
        phases[i] = self->mPhases[i];
    }
    fn_8004D870();
    for (row = n = 0; row < kStrips; row++) {
        GXBegin(kGXTriangleStrip, 2, kStripPoints);
        for (i = 0; i < kColumns; i++) {
            for (m = 0; m < 2; m++) {
                phase = phases[i];
                if (phase > 180.0f) {
                    phase = 0.0f;
                }
                GXProject(self->mPoints[n].x, self->mPoints[n].y, self->mPoints[n].z, view, projection, viewport, &u, &v, &z);
                GXPosition3f32(self->mPoints[n].x, self->mHeight * sinf(3.1415927f * (phase / 180.0f)) + self->mPoints[n].y,
                               self->mPoints[n].z);
                GXColor4u8(0xFF, 0xFF, 0xFF, 0xFF);
                GXNormal3f32(normals[0].x, normals[0].y, normals[0].z);
                u /= 512.0f;
                if (u < 0.0f) {
                    u = 0.0f;
                } else if (u > 1.0f) {
                    u = 1.0f;
                }
                v /= 448.0f;
                if (v < 0.0f) {
                    v = 0.0f;
                } else if (v > 1.0f) {
                    v = 1.0f;
                }
                GXTexCoord2f32(u, v);
                if (m == 0) {
                    phases[i] -= 90.0f;
                    if (phases[i] < 0.0f) {
                        phases[i] = 0.0f;
                    }
                }
                n++;
            }
        }
        GXEnd();
    }
    fn_8004D990();
    GXSetZMode(1, 3, 1);
    GXSetTexCopySrc(0, 0, kWidth, kHeight);
    GXSetTexCopyDst(kWidth, kHeight, kGXRgba8, 0);
    GXCopyTex(picture, 0);
    GXPixModeSync();
    if (self->mFrames < 3) {
        self->mFrames++;
    }
    self->mTime += 0.3f;
}

/* Keeps the picture as it is now. */
static void SceneWavesTake(SceneWaves* self) {
    GXTexObj texture;
    void* picture = self->mPicture;

    GXInitTexObj(&texture, picture, kWidth, kHeight, kGXRgba8, 0, 0, 0);
    GXSetTexCopySrc(0, 0, kWidth, kHeight);
    GXSetTexCopyDst(kWidth, kHeight, kGXRgba8, 0);
    GXCopyTex(picture, 0);
    GXPixModeSync();
}

static void SceneWavesUpdate(SceneWaves* self) {
    SceneWavesPlace(self);
}

static void SceneWavesEnd(SceneWaves* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
}

static s32 SceneWavesInit(SceneWaves* self) {
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, 0x8C);
    if (self->mDraw == NULL) {
        return -1;
    }
    SceneWavesPlace(self);
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, SceneWavesDraw, self);
    self->mFrames = 0;
    self->mTime = 0.0f;
    self->mHeight = 10.0f;
    self->mDraw->mFlags |= kDrawCallNotIn;
    self->mPicture = ResidentShare(1, kWidth * kHeight * 4, 2);
    DCFlushRange(self->mPicture, kWidth * kHeight * 4);
    return 0;
}

static s32 SceneWavesMessage(SceneWaves* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        SceneWavesTake(self);
        break;
    case 1:
        self->mDraw->mFlags |= kDrawCallNotIn;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneWaves(void) {
    SceneWaves* self = ActorNew(9, 0x2000, sizeof(SceneWaves), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)SceneWavesUpdate, (ActorFunc)SceneWavesEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (SceneWavesInit(self) != 0) {
        ActorEnd(self);
        return NULL;
    }
    ActorSetMessage(self, (ActorMessageFunc)SceneWavesMessage);
    return self;
}
