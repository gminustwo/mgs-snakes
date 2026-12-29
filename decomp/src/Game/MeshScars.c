#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Resource.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Engine/GameState.h"
#include "Game/MeshScars.h"
#include "Sdk/MTX.h"

/* The skin of somebody who is hit gets redder around the wound: each vertex has an amount, 0 to 1, that its color comes from. The like of
 * Game/MeshStain.c, but here the colors arrive. */

enum { kNoScars = 0x6710FC };       /* the file with this name: nothing to do */

typedef struct ScarPart {
    s32 mCount;                     /* 0x00 */
    u8 x4_[8];
    void* xc_;                      /* 0x0C */
    u8 x10_[0x28];
} ScarPart;
CHECK_SIZEOF(ScarPart, 0x38);

/* The file, letter 'c'. */
typedef struct ScarFile {
    s32 mName;                      /* 0x00 */
    s32 mPartCount;                 /* 0x04 */
    u8 x8_[8];
    ScarPart mParts[1];             /* 0x10 */
} ScarFile;

typedef struct MeshScars {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30  messages for it, 0: takes none. Nothing here sets it */
    s32 mResource;                  /* 0x34 */
    Object* mObject;                /* 0x38 */
    ScarFile* mFile;                /* 0x3C */
    s32 mFlagBefore;                /* 0x40  the object's kObjectFreeLater */
    Vec4 mStrength;                 /* 0x44  what an amount of 1 takes from the color */
    Vec4 mClean;                    /* 0x54  the color without a wound */
    Vec4 mLowest;                   /* 0x64 */
    struct {
        u32* mColors;               /* 0x0  one for each vertex. All parts have the same */
        f32* mAmounts;              /* 0x4  0: clean, to 1 */
    } mParts[1];                    /* 0x74  as many as the model has parts */
} MeshScars;
CHECK_SIZEOF(MeshScars, 0x7C);

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* Into the scratchpad, a byte each. */
static void ScarColorsToBytes(Vec4* from, s32 count) {
    u8* to = gScratchpad;
    s32 i;

    for (i = 0; i < count; i++) {
        to[0] = 255.0f * from->x;
        to[1] = 255.0f * from->y;
        to[2] = 255.0f * from->z;
        to[3] = 255;
        from++;
        to += 4;
    }
}

static void ScarColorsStore(ObjectPart* part, u32* to, void* xc, s32 count) {
    u32* from = (u32*)gScratchpad;
    s32 i;

    for (i = 0; i < count; i++) {
        *to++ = *from++;
    }
}

void fn_7F2D8350(void* scars, s32 part, Vec4* at, f32 size) {
    MeshScars* self = scars;
    f32* amount;
    f32 square, scale;
    f32 nearest = -1.0f;
    f32 farthest = -1.0f;
    ScarFile* file = self->mFile;
    Vec4* color;
    s32 i;
    Matrix inverse;
    Vec4 inPart, way;

    if (!(gState->mFlags & 8) && self != NULL && file->mName != kNoScars) {
        square = size * size;
        scale = 1.0f / size;
        MatrixInvert(&self->mObject->mParts[part].mMatrix, &inverse);
        TransformSet(&inverse);
        TransformPoints(at, &inPart, 1);
        inPart.x += self->mObject->mParts[part].mModel->mOrigin.x;
        inPart.y += self->mObject->mParts[part].mModel->mOrigin.y;
        inPart.z += self->mObject->mParts[part].mModel->mOrigin.z;
        color = (Vec4*)gScratchpad;
        for (i = 0; i < self->mObject->mModel->mPositionCount; i++) {
            s16* point = (s16*)self->mObject->mModel->mPositions + i * 3;
            f32 distance;

            amount = &self->mParts[0].mAmounts[i];
            way.x = point[0] - inPart.x;
            way.y = point[1] - inPart.y;
            way.z = point[2] - inPart.z;
            distance = way.x * way.x + way.y * way.y + way.z * way.z;
            if (nearest == -1.0f || sqrtf(distance) < nearest) {
                nearest = sqrtf(distance);
            }
            if (farthest == -1.0f || sqrtf(distance) > farthest) {
                farthest = sqrtf(distance);
            }
            if (distance < square) {
                f32 more = scale * (size - sqrtf(distance));

                *amount = MIN(1.0f, *amount + more);
            }
            PSVEC4Scale(&self->mStrength, &way, *amount);
            PSVEC4Subtract(&self->mClean, &way, color);
            color->x = MAX(color->x, self->mLowest.x);
            color->y = MAX(color->y, self->mLowest.y);
            color->z = MAX(color->z, self->mLowest.z);
            color->w = MAX(color->w, self->mLowest.w);
            ScarColorsToBytes((Vec4*)gScratchpad, 1);
            ScarColorsStore(self->mObject->mParts, self->mParts[0].mColors + i, file->mParts[0].xc_, 1);
        }
    }
}

void fn_7F2D86D0(void* scars, Object* object) {
    MeshScars* self = scars;
    s32 i;
    ObjectPart* from = self->mObject->mParts;
    ObjectPart* to = object->mParts;

    for (i = object->mPartCount; i > 0; i--) {
        ObjectMesh* meshes;

        to->xf0_ = from->xf0_;
        meshes = to->mMeshes;
        to->mMeshes = from->mMeshes;
        from->mMeshes = meshes;
        to++;
        from++;
    }
    self->mObject->mFlags &= ~kObjectFreeLater;
    self->mObject->mFlags |= self->mFlagBefore;
    self->mObject = object;
    self->mFlagBefore = object->mFlags & kObjectFreeLater;
    object->mFlags |= kObjectFreeLater;
}

void fn_7F2D8754(void* mark, f32 much) {
    MeshScars* self = mark;
    Vec4* color;
    f32* amount;
    u32* colors;
    Vec4 way;
    s32 left, i;

    if (!(gState->mFlags & 8) && self != NULL && self->mFile->mName != kNoScars) {
        colors = self->mParts[0].mColors;
        for (i = 0; i < self->mObject->mPartCount; i++) {
            amount = self->mParts[i].mAmounts;
            color = (Vec4*)gScratchpad;
            for (left = self->mFile->mParts[i].mCount; left > 0; left--) {
                *amount *= much;
                PSVEC4Scale(&self->mStrength, &way, *amount);
                PSVEC4Subtract(&self->mClean, &way, color);
                color->x = MAX(color->x, self->mLowest.x);
                color->y = MAX(color->y, self->mLowest.y);
                color->z = MAX(color->z, self->mLowest.z);
                color->w = MAX(color->w, self->mLowest.w);
                amount++;
                color++;
            }
        }
        for (left = self->mObject->mModel->mPositionCount; left > 0; left--) {
            *colors++ = 0xFFFFFFFF;
        }
    }
}

/* A message 0: a wound; the part, its place and its size */
static void MeshScarsUpdate(MeshScars* self) {
    Message* message;
    s32 count;

    if (self->mFile->mName != kNoScars && self->mName != 0 && (count = MessagesFor(self->mName, &message)) != 0) {
        while (count > 0) {
            s32* words = message->mWords;

            switch (words[0]) {
            case 0: {
                Vec4 at;

                at.x = words[2];
                at.y = words[3];
                at.z = words[4];
                at.w = 1.0f;
                fn_7F2D8350(self, words[1], &at, words[5]);
                break;
            }
            }
            message++;
            count--;
        }
    }
}

static void MeshScarsEnd(MeshScars* self) {
    s32 i, k;

    if (self->mFile != NULL && self->mFile->mName != kNoScars) {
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

static s32 MeshScarsInit(MeshScars* self, Object* object, s32 name) {
    s32 i, size, count;
    f32* amounts;
    s32 left;
    u32* colors;
    ObjectPart* part;

    self->mResource = name;
    self->mObject = object;
    self->mStrength.x = 0.4f;
    self->mStrength.y = 2.0f;
    self->mStrength.z = 2.0f;
    self->mStrength.w = 0.0f;
    self->mClean.x = 1.0f;
    self->mClean.y = 1.0f;
    self->mClean.z = 1.0f;
    self->mClean.w = 1.0f;
    self->mLowest.x = 0.0f;
    self->mLowest.y = 0.0f;
    self->mLowest.z = 0.0f;
    self->mLowest.w = 0.0f;
    if ((self->mFile = ResourceGet(ResourceId(name, 'c'))) == NULL) {
        return -1;
    }
    if (self->mFile->mName == kNoScars) {
        return 0;
    }
    count = 0;
    for (i = 0; i < self->mFile->mPartCount; i++) {
        count += (self->mFile->mParts[i].mCount + 3) & 0xFFFC;
    }
    size = count * sizeof(f32);
    amounts = GV_AllocMemory(size);
    if (amounts == NULL) {
        return -1;
    }
    MemClear(amounts, size);
    for (i = 0; i < self->mFile->mPartCount; i++) {
        self->mParts[i].mAmounts = amounts;
        amounts += (self->mFile->mParts[i].mCount + 3) & 0xFFFC;
    }
    left = object->mModel->mPositionCount & 0xFFFE;
    colors = GV_AllocMemory(left * sizeof(u32));
    if (colors == NULL) {
        return -1;
    }
    part = object->mParts;
    for (i = 0; i < object->mPartCount; i++) {
        part->xf0_ = colors;
        self->mParts[i].mColors = colors;
        part++;
    }
    for (; left > 0; left--) {
        *colors++ = 0xFFFFFFFF;
    }
    self->mFlagBefore = object->mFlags & kObjectFreeLater;
    object->mFlags |= kObjectFreeLater;
    return 0;
}

void* fn_7F2D8CF0(Object* object, s32 name) {
    MeshScars* self = ActorNew(8, 0x2000, sizeof(MeshScars) - 8 + object->mModel->mTurnCount * 8, 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MeshScarsUpdate, (ActorFunc)MeshScarsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (MeshScarsInit(self, object, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
