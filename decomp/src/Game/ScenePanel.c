#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/ScenePanel.h"

typedef struct ScenePanel {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
    Prim* mPrim;                    /* 0x70 */
    u8 x74_[0x20];
    s32 mWidth;                     /* 0x94 */
    s32 mHeight;                    /* 0x98 */
} ScenePanel;
CHECK_SIZEOF(ScenePanel, 0x9C);

static void ScenePanelPlace(ScenePanel* self) {
    Vec4 side, up, at;
    Prim* prim;
    s32 i;

    at.x = 0.0f;
    at.y = 0.0f;
    at.z = self->mWidth;
    at.w = 0.0f;
    MatrixApply(&self->mMatrix, &at, &side);
    at.x = self->mHeight;
    at.y = 0.0f;
    at.z = 0.0f;
    at.w = 0.0f;
    MatrixApply(&self->mMatrix, &at, &up);
    prim = self->mPrim;
    for (i = 0; i < 2; i++) {
        Vec4* points = prim->mPoints[i];

        points[2].x = self->mMatrix.mRow[3].x + side.x;
        points[2].y = self->mMatrix.mRow[3].y + side.y;
        points[2].z = self->mMatrix.mRow[3].z + side.z;
        points[2].w = 1.0f;
        points[3].x = side.x + (self->mMatrix.mRow[3].x + up.x);
        points[3].y = side.y + (self->mMatrix.mRow[3].y + up.y);
        points[3].z = side.z + (self->mMatrix.mRow[3].z + up.z);
        points[3].w = 1.0f;
        points[0].x = self->mMatrix.mRow[3].x;
        points[0].y = self->mMatrix.mRow[3].y;
        points[0].z = self->mMatrix.mRow[3].z;
        points[0].w = 1.0f;
        points[1].x = self->mMatrix.mRow[3].x + up.x;
        points[1].y = self->mMatrix.mRow[3].y + up.y;
        points[1].z = self->mMatrix.mRow[3].z + up.z;
        points[1].w = 1.0f;
    }
}

static void ScenePanelUpdate(ScenePanel* self) {
    self->mPrim->mBuffer ^= 1;
    self->mPrim->mFlags &= ~0x3000;
}

static void ScenePanelEnd(ScenePanel* self) {
    PrimDelete(self->mPrim);
}

static s32 ScenePanelInit(ScenePanel* self, s32 width, s32 height, s32 name) {
    void* texture;
    Prim* prim;
    s32 i;

    self->mWidth = width;
    self->mHeight = height;
    texture = TextureFind(name);
    prim = self->mPrim = PrimNew(0xB0002, 1, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    ScenePanelPlace(self);
    for (i = 0; i < 2; i++) {
        PrimVertex* vertices;

        prim->mFlags &= ~0x3000;
        vertices = prim->mVertices[i];
        vertices[2].r = 0xFF;
        vertices[2].g = 0xFF;
        vertices[2].b = 0xFF;
        vertices[2].a = 0xFF;
        vertices[2].u = 0;
        vertices[2].v = 0x1000;
        vertices[2].q = 0x1000;
        vertices[2].mFlags = 0xFFF;
        vertices[3].r = 0xFF;
        vertices[3].g = 0xFF;
        vertices[3].b = 0xFF;
        vertices[3].a = 0xFF;
        vertices[3].u = 0;
        vertices[3].v = 0;
        vertices[3].q = 0x1000;
        vertices[3].mFlags = 0xFFF;
        vertices[0].r = 0xFF;
        vertices[0].g = 0xFF;
        vertices[0].b = 0xFF;
        vertices[0].a = 0xFF;
        vertices[0].u = 0x1000;
        vertices[0].v = 0x1000;
        vertices[0].q = 0x1000;
        vertices[0].mFlags = 0x8FFF;
        vertices[1].r = 0xFF;
        vertices[1].g = 0xFF;
        vertices[1].b = 0xFF;
        vertices[1].a = 0xFF;
        vertices[1].u = 0x1000;
        vertices[1].v = 0;
        vertices[1].q = 0x1000;
        vertices[1].mFlags = 0x8FFF;
    }
    return 0;
}

/* The matrix alone: the points stay where they are. */
static s32 ScenePanelMessage(void* p, s32 message, s32 value) {
    ScenePanel* self = p;

    switch (message) {
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewScenePanel(const Matrix* at, s32 width, s32 height, s32 texture) {
    ScenePanel* self = ActorNew(9, 0x2000, sizeof(ScenePanel), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScenePanelUpdate, (ActorFunc)ScenePanelEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        if (ScenePanelInit(self, width, height, texture) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, ScenePanelMessage);
    }
    return self;
}
