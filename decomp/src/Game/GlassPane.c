#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/GlassPane.h"
#include "Game/JeepChase.h"
#include "Game/JeepSnake.h"
#include "Game/Walls.h"

/* The actor of a pane of glass: "NewPutGlassObject". Beside the road of the jeep chase it moves with the road. */

#define PI 3.1415927f

static void GlassPaneEnd(GlassPane* self) {
    if (self->mHasWall != 0 && self->mWall != NULL) {
        fn_7F10C3F0(self->mWall);
    }
    TargetEnd(&self->mTarget);
    AimTargetRemove(&self->mAim);
    if (self->x200_ != NULL) {
        MemoryFreeLater(self->x200_);
    }
    if (self->mDrawCall != NULL) {
        DrawCallHide(self->mDrawCall);
        DrawCallFree(self->mDrawCall);
    }
    if (self->mWhole != NULL) {
        PrimDelete(self->mWhole);
    }
    if (self->mEdges != NULL) {
        PrimDelete(self->mEdges);
    }
    if (self->mFaces != NULL) {
        PrimDelete(self->mFaces);
    }
    if (self->mBroken != NULL) {
        PrimDelete(self->mBroken);
    }
    if (self->x1b0_[0] != NULL) {
        PrimDelete(self->x1b0_[0]);
    }
    if (self->x1b0_[2] != NULL) {
        PrimDelete(self->x1b0_[2]);
    }
    if (self->x1b0_[1] != NULL) {
        PrimDelete(self->x1b0_[1]);
    }
    if (self->mMarks != NULL) {
        ActorEndIfAlive(self->mMarks);
    }
    if (self->mPieces != NULL) {
        GV_FreeMemory(self->mPieces);
        CommonSpotRemove(&self->mSpot);
    }
}

/* A prim's matrix has rows and columns the other way round. */
#define MOVE_WITH_ROAD(prim)                    \
    MatrixTranspose(&(prim)->mMatrix, &matrix); \
    fn_7F093F54(&matrix);                       \
    MatrixTurned(&matrix, &(prim)->mMatrix)

static void GlassPaneUpdate(GlassPane* self) {
    if (JeepSnakeIsThere()) {
        Matrix matrix;

        fn_7F093F54(&self->mMatrix);
        TargetSetMatrix(&self->mTarget, &self->mMatrix, gCurrentMap);
        MOVE_WITH_ROAD(self->mWhole);
        MOVE_WITH_ROAD(self->mEdges);
        MOVE_WITH_ROAD(self->mFaces);
        if (self->mMatrix.mRow[3].z > 32000.0f) {
            ActorEnd(self);
        }
    }
    fn_7F3291A4(self);
    if (self->x1d2_ > 0) {
        fn_7F326344(self);
    }
}

static s32 GlassPaneInit(GlassPane* self, s32 name, s32 map) {
    self->mName = name;
    self->mMap = map;
    gCurrentMap = map;
    self->mDust = 15;
    if (fn_7F328ED8(self, map)) {
        return -1;
    }
    if (fn_7F328754(self)) {
        return -1;
    }
    if (fn_7F328808(self, map)) {
        return -1;
    }
    if (fn_7F328D3C(self, map)) {
        return -1;
    }
    if (fn_7F328D90(self, map)) {
        return -1;
    }
    fn_7F328DF4(self);
    fn_7F328E5C(self);
    fn_7F3289C8(self, map);
    return 0;
}

void* NewGlassPane(s32 name, s32 map) {
    GlassPane* self = ActorNew(6, 0x2000, sizeof(GlassPane), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GlassPaneUpdate, (ActorFunc)GlassPaneEnd);
        if (GlassPaneInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static s32 GlassPaneInitAt(GlassPane* self, s32 model, s32 r5, s32 texture, s32 edgeTexture, const Angles* rotation, Vec4* place, s32 dust) {
    self->mMap = gCurrentMap;
    MatrixTurnZ(&kIdentity, &self->mMatrix, PI * rotation->z / 2048.0f);
    MatrixTurnX(&self->mMatrix, &self->mMatrix, PI * rotation->x / 2048.0f);
    MatrixTurnY(&self->mMatrix, &self->mMatrix, PI * rotation->y / 2048.0f);
    self->mModelName = model;
    self->x1e4_ = r5;
    *(Vec*)&self->mMatrix.mRow[3] = *(Vec*)place;
    self->mTexture = TextureFind(texture);
    self->mEdgeTexture = TextureFind(edgeTexture);
    self->mThickness = 10.0f;
    self->mDust = dust;
    if (fn_7F328754(self)) {
        return -1;
    }
    if (fn_7F328808(self, self->mMap)) {
        return -1;
    }
    if (fn_7F328D3C(self, self->mMap)) {
        return -1;
    }
    if (fn_7F328D90(self, self->mMap)) {
        return -1;
    }
    fn_7F328DF4(self);
    if (JeepSnakeIsThere()) {
        AimTargetSet(&self->mAim, &self->mMatrix, NULL, &self->mMap, NULL, 2);
        AimTargetSetTarget(&self->mAim, &self->mTarget);
        AimTargetAdd(&self->mAim);
    }
    return 0;
}

void* NewGlassPaneAt(s32 model, s32 r4, s32 texture, s32 edgeTexture, const Angles* rotation, Vec4* place, s32 dust) {
    GlassPane* self = ActorNew(6, 0x2000, sizeof(GlassPane), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GlassPaneUpdate, (ActorFunc)GlassPaneEnd);
        if (GlassPaneInitAt(self, model, r4, texture, edgeTexture, rotation, place, dust) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
