#include "Game/HungCloth.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"
#include "Game/Cloth.h"

/* The same five as in Cloth from mWindStrength on. */
typedef struct ClothSetting {
    f32 mWindStrength;
    f32 mSpringStrength;
    f32 mMostWay;
    f32 mPull;
    f32 mKeeps;
} ClothSetting;

static const ClothSetting kSettings[4] = {
    {2.5325e-05f, 0.03f, 0.6f, 0.005f, -0.1f},
    {2.5325e-05f, 0.08f, 0.6f, 0.1f, -0.1f},
    {2.5325e-05f, 0.25f, 0.6f, 0.07f, -0.06f},
    {1.2e-05f, 0.05f, 0.39999998f, 0.018f, -0.3f},
};

/* the object isn't drawn (a guess, from Body's mShadow and object) */
#define kHidden 0x3000

static void fn_7F305FE4(Cloth* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);
    s32 i;

    for (i = 0; i < count; i++, message++) {
        s32 kind = message->mWords[0];
        s32 value = message->mWords[1];

        switch (kind) {
        case 0:
            self->mPose = value;
            if (self->mPose >= self->mPoseCount) {
                self->mPose = 0;
            }
            break;
        case 1:
            self->mFirstPartsOnly = value;
            break;
        }
    }
    self->mObject->mFlags &= ~kHidden;
    if (self->mBody != NULL) {
        if (self->mAlwaysShown) {
            self->mObject->mFlags &= ~kHidden;
        } else if (self->mBody->mShadow != NULL) {
            if (self->mBody->mShadow->mFlags & 0x300) {
                self->mObject->mFlags |= kHidden;
            } else {
                self->mObject->mFlags &= ~kHidden;
            }
        } else if (self->mBody->mObject->mFlags & kHidden) {
            self->mObject->mFlags |= kHidden;
        } else {
            self->mObject->mFlags &= ~kHidden;
        }
    }
    ClothUpdate(self);
}

static void fn_7F306138(Cloth* self) {
    ClothFree(self);
    ObjectHide(self->mObject);
    ObjectFree(self->mObject);
    MeshCopyFree(&self->mCopy);
}

static void fn_7F30617C(Cloth* self) {
    ClothPose(self, &self->mObject->mParts[0].mMatrix);
    ActorSetUpdate(self, (ActorFunc)fn_7F305FE4);
}

/* A cloth's file of kind 'r'. The triangles, the springs and the vertices follow. */
typedef struct ClothFile {
    s32 x0_;
    s32 mCount;                     /* 0x4 */
    s32 mSpringCount;               /* 0x8 */
    s32 mTriangleCount;             /* 0xC */
} ClothFile;

static s32 fn_7F3061C0(Cloth* self, const s32* models, s32 count, s32 pushModel) {
    s32 name;
    Model* model;
    ClothFile* file;
    s32 i;

    self->mPoses = NULL;
    self->mPoseCount = count;
    name = models[0];
    if ((model = ResourceGet(ResourceId(name, 'k'))) == NULL) {
        return 0;
    }
    if ((self->mObject = ObjectNew(model, 0x1000022, 0)) == NULL) {
        return 0;
    }
    ObjectShow(self->mObject);
    self->mObject->mFlags |= kHidden;
    file = ResourceGet(ResourceId(name, 'r'));
    self->mCount = file->mCount;
    self->mSpringCount = file->mSpringCount;
    self->mTriangleCount = file->mTriangleCount;
    self->mTriangles = (ClothTriangle*)(file + 1);
    self->mSprings = (ClothSpring*)(self->mTriangles + self->mTriangleCount);
    self->mVertices = (ClothVertex*)(self->mSprings + self->mSpringCount);
    self->mPushModel = ResourceGet(ResourceId(pushModel, 'k'));
    if ((self->mPoses = GV_AllocMemory(self->mPoseCount * sizeof(LagFile*))) == NULL) {
        return 0;
    }
    self->mPoses[0] = ResourceGet(ResourceId(name, 'c'));
    for (i = count - 1; i > 0; i--) {
        self->mPoses[i] = ResourceGet(ResourceId(models[i], 'c'));
    }
    self->mPose = 0;
    return 1;
}

static void fn_7F306344(Cloth* self, Matrix* to, s32 kind, Body* body, s32 part, Vec4* at, Angles* turn, s32 isShown, f32 size) {
    Vec4 place;
    Angles angles;

    self->mWindStrength = 2.5325002e-05f;
    self->mSpringStrength = 0.05f;
    self->mPull = 0.01f;
    self->mKeeps = -0.1f;
    self->mMostWay = 0.5f;
    self->mBody = NULL;
    self->mPushSize = 1.1f;
    self->mObjectMatrix = NULL;
    self->mPartMatrix = NULL;
    self->mFirstPartsOnly = 0;
    self->mAlwaysShown = isShown;
    place = lbl_7F493220;
    angles = gNoAngles;
    *(ClothSetting*)&self->mWindStrength = kSettings[kind];
    if (at != NULL) {
        place = *at;
    }
    place.w = 1.0f;
    self->mBody = body;
    if (self->mBody != NULL) {
        self->mObjectMatrix = &self->mBody->mObject->mParts[0].mMatrix;
        self->mPartMatrix = &self->mBody->mObject->mParts[part].mMatrix;
        ObjectSetLighting(self->mObject, self->mBody->mObject->mLight);
    } else {
        LightsAt(&place, &self->mLighting, 0);
        ObjectSetLighting(self->mObject, &self->mLighting);
    }
    self->mPushSize = size;
    if (turn != NULL) {
        angles.x = turn->x;
        angles.y = turn->y;
        angles.z = turn->z;
    }
    TransformSet(&kIdentity);
    TransformTurnYXZ(&angles);
    TransformGet2(&self->mPlace);
    self->mPlace.mRow[3] = place;
    *to = self->mPlace;
}

static s32 fn_7F306590(Cloth* self, const s32* models, s32 count, s32 kind, Body* body, s32 part, Vec4* at, Angles* turn,
                       s32 pushModel, s32 isShown, f32 size) {
    Matrix place;

    if (!fn_7F3061C0(self, models, count, pushModel)) {
        return 0;
    }
    if (self->mPoses == NULL) {
        return 0;
    }
    MeshCopyInit(&self->mCopy, &self->mObject->mParts[0], kCopyPositions | kCopyNormals, self->mObject->mModel, self->mObject);
    if (!ClothAlloc(self)) {
        return 0;
    }
    fn_7F306344(self, &place, kind, body, part, at, turn, isShown, size);
    return 1;
}

Actor* fn_7F306668(s32 name, const s32* models, s32 count, s32 kind, Body* body, s32 part, Vec4* at, Angles* turn,
                   s32 pushModel, s32 isShown, f32 size) {
    Cloth* self = ActorNew(8, 0x2000, sizeof(Cloth), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)fn_7F30617C, (ActorFunc)fn_7F306138);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (!fn_7F306590(self, models, count, kind, body, part, at, turn, pushModel, isShown, size)) {
            ActorEnd(self);
            return NULL;
        }
    }
    return &self->mActor;
}
