#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Engine/Scratchpad.h"
#include "Game/AfterImage.h"
#include "Game/Motion.h"

/* Three copies of a figure between where it was in the last frame and where it is now, so that a fast movement looks blurred. Copies
   can have copies of their own: those follow the pose of the frame before. */

enum { kImages = 3 };

enum {                              /* what *mState says */
    kImagesHidden = 0,
    kImagesAsObject = 1,            /* shown when the object is */
    kImagesShown = 2
};

typedef struct AfterImage {
    Actor mActor;                   /* 0x00 */
    Vec4* mPose;                    /* 0x30  a quaternion for each bone, somebody else's */
    Object* mObject;                /* 0x34 */
    s32 mBones;                     /* 0x38 */
    u64 mParts;                     /* 0x40  bits: the parts that are drawn */
    Object* mImages[kImages];       /* 0x48 */
    Matrix mLast;                   /* 0x54  where the object was */
    s32* mState;                    /* 0x94 */
    s32 mMore;                      /* 0x98  how many more such actors follow this one, each a frame behind */
    Vec4 mLastPose[1];              /* 0x9C  mBones, and as many for the one that follows, if there is one */
} AfterImage;
CHECK_OFFSETOF(AfterImage, mLastPose, 0x9C);
CHECK_SIZEOF(AfterImage, 0xB0);

/* the scratchpad */
typedef struct ImageWork {
    u8 x00_[0x10];
    Vec4 mPose[260];                /* 0x0010 */
    Vec4 mPoint;                    /* 0x1050 */
    u8 x1060_[0x40];
    Matrix mRoot;                   /* 0x10A0  mMatrices[-1]: the parent of the first part */
    Matrix mMatrices[1];            /* 0x10E0 */
} ImageWork;
CHECK_OFFSETOF(ImageWork, mMatrices, 0x10E0);

static s32 AfterImageInit(AfterImage* self, Object* object, Vec4* pose, u64 parts, s32* state, s32 more);

/* The object takes the pose. */
static void ImagePlaceParts(Object* object) {
    ImageWork* work = (ImageWork*)gScratchpad;
    Vec4* turn;
    Matrix* matrix;
    ModelPart* bone;
    ObjectPart* part;
    Model* model;
    s32 i;

    model = object->mModel;
    turn = work->mPose;
    part = object->mParts;
    matrix = work->mMatrices;
    work->mPoint.w = 1.0f;
    for (i = model->mTurnCount; i > 0; i--) {
        bone = part->mModel;
        fn_7F113430(matrix, turn);
        PSMTX44Concat(matrix, &work->mRoot, matrix);
        work->mPoint = part->x120_;
        MatrixApply(&work->mMatrices[bone->mParent], &work->mPoint, &matrix->mRow[3]);
        part->mMatrix = *matrix;
        part++;
        matrix++;
        turn++;
    }
}

static void AfterImageUpdate(AfterImage* self) {
    ImageWork* work = (ImageWork*)gScratchpad;
    s32 i;
    s32 flags;
    Vec4* pose;
    Matrix* root;
    Vec4* turn;
    s32 n, k;

    flags = self->mObject->mFlags;
    flags &= ~0x1010000;
    flags |= 0x200;
    switch (*self->mState) {
    case kImagesHidden:
        flags |= 0x3000;
        break;
    case kImagesAsObject:
        break;
    case kImagesShown:
        flags &= ~0x3000;
        break;
    }
    if (flags & 0x4000080) {
        flags &= ~0x4000080;
        flags |= 0x3000;
    }
    if (self->mObject->mParent == NULL) {
        root = &self->mObject->mMatrix;
    } else {
        root = self->mObject->mParent;
    }
    pose = self->mPose;
    for (i = 0; i < kImages; i++) {
        if (self->mImages[i] != NULL) {
            f32 part = (i + 1) / 3.0f;

            if (*self->mState != kImagesHidden) {
                work->mRoot = *root;
                fn_7F1156C8(&work->mRoot.mRow[3], &self->mLast.mRow[3], &work->mRoot.mRow[3], part);
                self->mImages[i]->mMatrix = work->mRoot;
                for (k = 0; k < self->mBones; k++) {
                    turn = &work->mPose[k];
                    fn_7F11383C(turn, &pose[k], &self->mLastPose[k], part);
                    fn_7F1139E4(turn, turn);
                }
                ImagePlaceParts(self->mImages[i]);
                self->mImages[i]->mLights = self->mObject->mLights;
            }
            self->mImages[i]->mFlags = flags;
        }
    }
    if (self->mMore != 0) {
        for (k = 0; k < self->mBones; k++) {
            self->mLastPose[k + self->mBones] = self->mLastPose[k];
        }
    }
    self->mLast = *root;
    for (n = 0; n < self->mBones; n++) {
        self->mLastPose[n] = pose[n];
        fn_7F1139E4(&self->mLastPose[n], &self->mLastPose[n]);
    }
}

static void AfterImageEnd(AfterImage* self) {
    s32 i;

    for (i = 0; i < kImages; i++) {
        ObjectHide(self->mImages[i]);
        ObjectFree(self->mImages[i]);
    }
}

static s32 AfterImageInit(AfterImage* self, Object* object, Vec4* pose, u64 parts, s32* state, s32 more) {
    s32 flags;
    Object* image;
    s32 i, k;

    self->mObject = object;
    self->mPose = pose;
    self->mParts = parts;
    self->mState = state;
    flags = object->mFlags & ~0x3000;
    for (i = 0; i < kImages; i++) {
        image = ObjectNew(object->mModel, flags, 0);
        self->mImages[i] = image;
        if (image != NULL) {
            u32 n;
            u64 left;

            image->mFlags |= 0x3000;
            ObjectShow(image);
            ObjectSetLighting(image, object->mLight);
            image->mLights = object->mLights;
            left = self->mParts;
            for (n = 0; n < image->mModel->mTurnCount; n++) {
                if ((left & 1) == 0) {
                    image->mParts[n].mFlags |= 0x3000;
                }
                left >>= 1;
            }
        }
    }
    self->mLast = object->mMatrix;
    for (k = 0; k < self->mBones; k++) {
        self->mLastPose[k] = pose[k];
        fn_7F1139E4(&self->mLastPose[k], &self->mLastPose[k]);
    }
    self->mMore = more;
    if (more != 0) {
        for (k = 0; k < self->mBones; k++) {
            self->mLastPose[k + self->mBones] = self->mLastPose[k];
        }
        fn_7F2CE9D0(self->mImages[2], &self->mLastPose[self->mBones], self->mParts, state, more - 1);
    }
    return 0;
}

void* fn_7F2CE9A0(Body* body, u64 parts, s32* state) {
    return fn_7F2CE9D0(body->mObject, body->mMotion->mPose, parts, state, 0);
}

void* fn_7F2CE9D0(Object* object, Vec4* pose, u64 parts, s32* state, s32 more) {
    s32 bones = object->mModel->mTurnCount;
    AfterImage* self = ActorNew(8, 0x2000, bones * sizeof(Vec4) * (more != 0 ? 2 : 1) + sizeof(AfterImage) - sizeof(Vec4), 200 - more);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)AfterImageUpdate, (ActorFunc)AfterImageEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mBones = bones;
        if (AfterImageInit(self, object, pose, parts, state, more) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
