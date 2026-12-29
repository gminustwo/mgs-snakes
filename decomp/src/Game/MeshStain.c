#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Resource.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Game/MeshStain.h"
#include "Sdk/MTX.h"

/* An object whose skin gets darker, for good, around the places where something is done to it. What it made of that for the graphics chip
 * is gone here: the numbers are worked out and nobody takes them. */

enum { kNoStain = 0x6710FC, kStainParts = 33 };     /* the file with this name: nothing to do */

typedef struct StainPart {
    s32 mCount;                     /* 0x00 */
    s32 x4_;
    Vec4* mPoints;                  /* 0x08 */
    void* xc_;                      /* 0x0C */
    u8 x10_[0x28];
} StainPart;
CHECK_SIZEOF(StainPart, 0x38);

/* The file, letter 'c'. */
typedef struct StainFile {
    s32 mName;                      /* 0x00 */
    s32 mPartCount;                 /* 0x04 */
    u8 x8_[8];
    StainPart mParts[1];            /* 0x10 */
} StainFile;

typedef struct MeshStain {
    Actor mActor;                   /* 0x00 */
    u8 x30_[4];
    s32 mName;                      /* 0x34 */
    Object* mObject;                /* 0x38 */
    StainFile* mFile;               /* 0x3C */
    s32 mFlagBefore;                /* 0x40  the object's kObjectFreeLater */
    struct {
        s16* mColors;               /* 0x0  room for each vertex, never written */
        f32* mAmounts;              /* 0x4  0: clean, to 1 */
    } mParts[kStainParts];          /* 0x44 */
    u8 x14c_[4];
} MeshStain;
CHECK_SIZEOF(MeshStain, 0x150);

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* Into the scratchpad, 4096 to one. */
static void StainColorsToWhole(Vec4* from, s32 count) {
    s16* to = (s16*)gScratchpad;
    s32 i;

    for (i = 0; i < count; i++) {
        to[0] = 4096.0f * from->x;
        to[1] = 4096.0f * from->y;
        to[2] = 4096.0f * from->z;
        to[3] = 4096.0f * from->w;
        from++;
        to += 4;
    }
}

static void StainPartColor(ObjectPart* part, s16* colors, void* xc) {
}

static void StainPartPlace(Object* object, s32 part, Vec4* to) {
    Model* model = object->mModel;
    ModelPart* at;

    to->x = 0.0f;
    to->y = 0.0f;
    to->z = 0.0f;
    at = &model->mLevel->mParts[part];
    while (at->mParent != -1) {
        to->x += at->x20_.x;
        to->y += at->x20_.y;
        to->z += at->x20_.z;
        at = &model->mLevel->mParts[at->mParent];
    }
}

void MeshStainAdd(MeshStain* self, s32 part, Vec4* at, f32 radius) {
    Matrix inverse;
    Vec4 inPart, way, place;
    StainPart* stain;
    Vec4* point;
    Vec4* color;
    f32* amount;
    s32 left;
    s32 i;

    if (self->mFile->mName != kNoStain) {
        f32 square = radius * radius;
        f32 scale = 1.0f / radius;

        MatrixInvert(&self->mObject->mParts[part].mMatrix, &inverse);
        TransformSet(&inverse);
        TransformPoints(at, &inPart, 1);
        StainPartPlace(self->mObject, part, &way);
        PSVEC4Add(&inPart, &way, &place);
        for (i = 0; i < self->mObject->mPartCount; i++) {

            StainPartPlace(self->mObject, i, &way);
            PSVEC4Subtract(&place, &way, &inPart);
            stain = &self->mFile->mParts[i];
            color = (Vec4*)gScratchpad;
            amount = self->mParts[i].mAmounts;
            point = stain->mPoints;
            for (left = stain->mCount; left > 0; left--) {
                f32 distance, light;

                way.x = point->x - inPart.x;
                way.y = point->y - inPart.y;
                way.z = point->z - inPart.z;
                distance = way.x * way.x + way.y * way.y + way.z * way.z;
                if (distance < square) {
                    f32 more = scale * (radius - SqrtAbs(distance));

                    *amount = MIN(1.0f, *amount + more);
                }
                light = 1.0f - 0.5f * *amount;
                color->x = MAX(0.1f, light);
                color->y = MAX(0.1f, light);
                color->z = MAX(0.1f, light);
                color->w = 1.0f;
                amount++;
                point++;
                color++;
            }
            StainColorsToWhole((Vec4*)gScratchpad, stain->mCount);
            StainPartColor(&self->mObject->mParts[i], self->mParts[i].mColors, stain->xc_);
        }
    }
}

void MeshStainSetObject(MeshStain* self, Object* object) {
    s32 i;
    ObjectPart* from = self->mObject->mParts;
    ObjectPart* to = object->mParts;

    for (i = object->mPartCount; i > 0; i--) {
        ObjectMesh* meshes;

        to->xf0_ = from->xf0_;
        from->xf0_ = NULL;
        meshes = to->mMeshes;
        to->mMeshes = from->mMeshes;
        from->mMeshes = meshes;
        to++;
        from++;
    }
    self->mObject = object;
}

static void MeshStainUpdate(void* data) {
}

static void MeshStainEnd(void* data) {
    MeshStain* self = data;
    s32 i, k;

    if (self->mFile != NULL && self->mFile->mName != kNoStain) {
        if (self->mParts[0].mAmounts != NULL) {
            MemoryFreeLater(self->mParts[0].mAmounts);
        }
        if (self->mParts[0].mColors != NULL) {
            MemoryFreeLater(self->mParts[0].mColors);
        }
        for (i = 0; i < self->mObject->mPartCount; i++) {
            ObjectMesh* mesh;

            self->mObject->mParts[i].xf0_ = NULL;
            mesh = self->mObject->mParts[i].mMeshes;
            for (k = self->mObject->mParts[i].mMeshCount; k > 0; k--) {
                mesh->x13_ = 0;
                mesh++;
            }
        }
        self->mObject->mFlags &= ~kObjectFreeLater;
        self->mObject->mFlags |= self->mFlagBefore;
    }
}

static s32 MeshStainInit(MeshStain* self, Object* object, s32 name) {
    s32 i, count;
    f32* amounts;
    s16* colors;
    ObjectPart* part;

    self->mName = name;
    self->mObject = object;
    if (!(object->mFlags & 0x10000)) {
        return -1;
    }
    self->mFile = ResourceGet(ResourceId(name, 'c'));
    if (self->mFile->mName == kNoStain) {
        return 0;
    }
    count = 0;
    for (i = 0; i < self->mFile->mPartCount; i++) {
        count += self->mFile->mParts[i].mCount;
    }
    amounts = GV_AllocMemory(count * sizeof(f32));
    if (amounts == NULL) {
        return -1;
    }
    MemClear(amounts, count * sizeof(f32));
    for (i = 0; i < self->mFile->mPartCount; i++) {
        self->mParts[i].mAmounts = amounts;
        amounts += self->mFile->mParts[i].mCount;
    }
    count = 0;
    for (i = 0; i < object->mModel->mTurnCount; i++) {
        count += (object->mModel->mLevel->mParts[i].mVertexCount + 1) & 0xFFFE;
    }
    colors = GV_AllocMemory(count * 8);
    if (colors == NULL) {
        return -1;
    }
    part = object->mParts;
    for (i = 0; i < object->mPartCount; i++) {
        self->mParts[i].mColors = colors;
        part->xf0_ = colors;
        part++;
    }
    self->mFlagBefore = object->mFlags & kObjectFreeLater;
    object->mFlags |= kObjectFreeLater;
    return 0;
}

MeshStain* NewMeshStain(Object* object, s32 name) {
    MeshStain* self = ActorNew(8, 0x2000, sizeof(MeshStain), 0);

    if (self != NULL) {
        ActorSetFuncs(self, MeshStainUpdate, MeshStainEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (MeshStainInit(self, object, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
