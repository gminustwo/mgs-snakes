#include "Engine/gcn_dgd.h"
#include "Engine/ObjectPlace.h"
#include "Engine/Matrix.h"
#include "Engine/Scratchpad.h"
#include "Engine/View.h"
#include "Game/Camera.h"
#include "Sdk/GX.h"

/* The channels' pass that places every object: the matrices of its parts, whether they are in the picture, how far away they are. */

enum { kPartAsParent = 0x4000 };    /* ModelPart.mFlags: it moves with its parent */
enum { kMaxParts = 0x80 };

/* The scratchpad during this pass. */
typedef struct PlacePad {
    Matrix mWorldToScreen;          /* 0x0000  the channel's */
    Matrix x40_;                    /* 0x0040 */
    Matrix mView;                   /* 0x0080 */
    Matrix mCamera;                 /* 0x00C0 */
    u8 x100_[0x80];
    f32 mHalfWidth, mHalfHeight;    /* 0x0180 */
    u8 x188_[0x18];
    f32 x1a0_;                      /* 0x01A0  0.5 */
    s32 mDepth;                     /* 0x01A4  what the last BoxOutside or BoxDepth found */
    s32 mOutside;                   /* 0x01A8  the object's */
    s32 mNotIn;                     /* 0x01AC  the flag of objects that aren't drawn in this channel */
    f32 mFogStart, mFogEnd;         /* 0x01B0 */
    s32 x1b8_;                      /* 0x01B8 */
    u8 x1bc_[4];
    s8 mPartOutside[kMaxParts];     /* 0x01C0 */
    Matrix mObject;                 /* 0x0240 */
    Matrix mParts[kMaxParts];       /* 0x0280 */
    Matrix x2280_;                  /* 0x2280 */
    Matrix mTemp;                   /* 0x22C0  a part's turn, or a matrix to the screen */
    u8 x2300_[0xC0];
    f32 mProjection[7];             /* 0x23C0 */
    f32 mViewport[6];               /* 0x23DC */
    Mtx mViewTurned;                /* 0x23F4 */
} PlacePad;
CHECK_OFFSETOF(PlacePad, mObject, 0x240);
CHECK_OFFSETOF(PlacePad, mTemp, 0x22C0);
CHECK_OFFSETOF(PlacePad, mViewTurned, 0x23F4);

#define PAD ((PlacePad*)gScratchpad)

typedef struct Box {
    Vec4 mMin, mMax;
} Box;



static Matrix sTransform;

static void TransformPoint(Vec4* to, Vec4* from);
static void TransformSet(Matrix* from);

/* Whether a box is outside of the picture: 0: no, 1: partly, 2: all of it. And how far away its middle is; the corner nearest to the
 * camera, for a box that has kObjectOneBox. */
static s32 BoxOutside(Matrix* toScreen, Vec4* box, s32 unused, Matrix* world, ModelPart* model, s32 flags) {
    PlacePad* pad = PAD;
    Vec4 corners[8];
    Matrix inverse;
    Vec4 point;
    Vec4 middle;
    Vec4 toCamera;
    f32 x, y, z;
    f32 edge;
    s32 all = -1;
    s32 any = 0;
    s32 sides;
    s32 i;

    middle.x = 0.5f * (box[0].x + box[1].x);
    middle.y = 0.5f * (box[0].y + box[1].y);
    middle.z = 0.5f * (box[0].z + box[1].z);
    corners[0].x = corners[2].x = corners[4].x = corners[6].x = box[0].x;
    corners[1].x = corners[3].x = corners[5].x = corners[7].x = box[1].x;
    corners[0].y = corners[1].y = corners[4].y = corners[5].y = box[0].y;
    corners[2].y = corners[3].y = corners[6].y = corners[7].y = box[1].y;
    corners[0].z = corners[1].z = corners[2].z = corners[3].z = box[0].z;
    corners[4].z = corners[5].z = corners[6].z = corners[7].z = box[1].z;
    point.w = 1.0f;
    TransformSet(toScreen);
    for (i = 0; i < 8; i++) {
        corners[i].w = 1.0f;
        TransformPoint(&point, &corners[i]);
        sides = 0;
        edge = AbsF(point.w);
        if (point.x > edge) {
            sides |= 2;
        }
        if (point.x < -edge) {
            sides |= 1;
        }
        if (point.y > edge) {
            sides |= 8;
        }
        if (point.y < -edge) {
            sides |= 4;
        }
        if (point.z < point.w) {
            sides |= 0x10;
        }
        all &= sides;
        any |= sides;
    }
    if (all & 0x3F) {
        PAD->mDepth = 0;
        return 2;
    }
    if (flags & kObjectOneBox) {
        Camera* camera = ViewGet(0);

        toCamera.x = world->mRow[3].x - camera->mEye.x;
        toCamera.y = world->mRow[3].y - camera->mEye.y;
        toCamera.z = world->mRow[3].z - camera->mEye.z;
        toCamera.w = 1.0f;
        MatrixInvert(world, &inverse);
        MatrixApply(&inverse, &toCamera, &toCamera);
        middle = box[0];
        if (toCamera.x < 0.0f) {
            middle.x = box[1].x;
        }
        if (toCamera.y < 0.0f) {
            middle.y = box[1].y;
        }
        if (toCamera.z < 0.0f) {
            middle.z = box[1].z;
        }
    }
    middle.w = 1.0f;
    MatrixApply(world, &middle, &middle);
    GXProject(middle.x, middle.y, middle.z, pad->mViewTurned, pad->mProjection, pad->mViewport, &x, &y, &z);
    if (z > 1.0f) {
        z -= 1.0f;
    }
    PAD->mDepth = 1000000.0f * z;
    if (any & 0x3F) {
        return 1;
    } else {
        return 0;
    }
}

static void TransformPoint(Vec4* to, Vec4* from) {
    Vec4 point;

    point = *from;
    point.w = 1.0f;
    MatrixApply(&sTransform, &point, to);
}

static void TransformSet(Matrix* from) {
    sTransform = *from;
}

/* How far away the point 1, 1, 1 of a part is: the middle of its box is worked out, but not used. */
static s32 BoxDepth(Matrix* unused, Vec4* box, Matrix* world, ModelPart* model) {
    PlacePad* pad = PAD;
    Vec4 middle;
    f32 x, y, z;

    middle.x = 0.5f * (box[0].x + box[1].x);
    middle.y = 0.5f * (box[0].y + box[1].y);
    middle.z = 0.5f * (box[0].z + box[1].z);
    middle.x = 1.0f;
    middle.y = 1.0f;
    middle.z = 1.0f;
    middle.w = 1.0f;
    MatrixApply(world, &middle, &middle);
    GXProject(middle.x, middle.y, middle.z, pad->mViewTurned, pad->mProjection, pad->mViewport, &x, &y, &z);
    if (z > 1.0f) {
        z -= 1.0f;
    }
    PAD->mDepth = 1000000.0f * z;
    return 0;
}

/* All parts are where the object is. Its levels as well. */
static void ObjectPlaceWhole(Object* object, s32 count) {
    PlacePad* pad;
    Matrix* world = &PAD->mObject;
    s32 j;
    s32 i;
    ObjectPart* part;
    s32 outside;

    PSMTX44Concat(&PAD->mObject, &PAD->mWorldToScreen, &PAD->mParts[0]);
    PSMTX44Concat(&PAD->mObject, &PAD->x40_, &PAD->x2280_);
    part = object->mParts;
    pad = PAD;
    for (i = count; i > 0; i--, part++) {
        s32 flags;

        part->mMatrix = *world;
        flags = part->mModelFlags;
        if (flags & kPartAsParent) {
            ObjectPart* parent = &object->mParts[part->mParent];

            part->x40_ = parent->x40_;
            part->mOutside = parent->mOutside;
            part->mDepth = parent->mDepth;
        } else {
            ModelPart* model = part->mModel;
            Matrix* matrix = &part->mMatrix;

            if (model->x42_ != -1 && model->x42_ < count) {
                matrix = &object->mParts[model->x42_].mMatrix;
            }
            if (pad->mOutside == 1) {
                if (object->mFlags & kObjectOneBox) {
                    outside = BoxOutside(&PAD->mParts[0], &object->mMin, 0, matrix, model, object->mFlags);
                } else {
                    outside = BoxOutside(&PAD->mParts[0], &part->mMin, 0, matrix, model, object->mFlags);
                }
            } else {
                outside = pad->mOutside;
                if ((flags & 2) || (part->mFlags & 0x400000) || !(part->mFlags & 1)) {
                    BoxDepth(&PAD->mParts[0], &part->mMin, matrix, model);
                }
            }
            part->mOutside = outside;
            part->mDepth = pad->mDepth;
        }
    }
    if (object->mLevels[0] != NULL) {
        for (j = 0; j < kObjectLevels; j++) {
            Box box;
            Object* level = object->mLevels[j];
            ModelLevel* shape = level->mLevel;
            s32 radius = shape->mRadius;

            box.mMin.x = shape->mCenter[0] - radius;
            box.mMin.y = shape->mCenter[1] - radius;
            box.mMin.z = shape->mCenter[2] - radius;
            box.mMax.x = shape->mCenter[0] + radius;
            box.mMax.y = shape->mCenter[1] + radius;
            box.mMax.z = shape->mCenter[2] + radius;
            pad->mOutside = BoxOutside(&PAD->mParts[0], &box.mMin, 0, &level->mMatrix, level->mParts[0].mModel, level->mFlags);
            object->mLevels[j]->x60_ = pad->mOutside;
            ObjectPlaceWhole(object->mLevels[j], object->mLevels[j]->mPartCount);
        }
    }
}

/* The parts' matrices are made: which are in the picture? */
static void ObjectSeeParts(Object* object, s32 count) {
    PlacePad* pad = PAD;
    s32 outside;
    ObjectPart* part = object->mParts;
    s32 i;
    s32 flags;

#ifndef __MWERKS__
    flags = 0;      /* never set where `outside` isn't 1; bit 2 of what the register holds then (an address, or ChannelsDraw's buffer) is 0 */
#endif
    for (i = 0; i < count; i++) {
        if (pad->mOutside != 1) {
            part->mOutside = pad->mOutside;
            pad->mPartOutside[i] = part->mOutside;
            /* the game's mistake: nobody has set the flags yet */
            if ((flags & 2) || (part->mFlags & 0x400000) || !(part->mFlags & 1)) {
                ModelPart* model = part->mModel;
                Matrix* matrix = &part->mMatrix;

                if (model->x42_ != -1 && model->x42_ < count) {
                    matrix = &object->mParts[model->x42_].mMatrix;
                }
                BoxDepth(matrix, &part->mMin, matrix, model);
            }
            part->mDepth = pad->mDepth;
            part++;
            continue;
        }
        flags = part->mModelFlags;
        if (flags & kPartAsParent) {
            ObjectPart* parent = &object->mParts[part->mParent];

            part->x80_ = parent->x80_;
            part->mMatrix = parent->mMatrix;
            part->x40_ = parent->x40_;
            part->mOutside = parent->mOutside;
            part->mDepth = parent->mDepth;
            part++;
            continue;
        } else {
            ObjectPart* parent = &object->mParts[part->mParent];
            ModelPart* model;
            Matrix* matrix;
            s32 hidden;

            part->x80_ = parent->mMatrix;
            MatrixApply(&parent->mMatrix, &part->x120_, &part->x80_.mRow[3]);
            if (part->mModel->x42_ != -1 && part->mModel->x42_ < count) {
                PSMTX44Concat(&object->mParts[part->mModel->x42_].mMatrix, &PAD->mWorldToScreen, &pad->mTemp);
            } else {
                PSMTX44Concat(&part->mMatrix, &PAD->mWorldToScreen, &pad->mTemp);
            }
            model = part->mModel;
            matrix = &part->mMatrix;
            if (model->x42_ != -1 && model->x42_ < count) {
                matrix = &object->mParts[model->x42_].mMatrix;
            }
            hidden = 0;
            if (part->mParent != -1 && pad->mPartOutside[part->mParent] == 1) {
                hidden = 1;
            }
            if (part->mMeshCount != 0 && !hidden) {
                outside = pad->mOutside;
                if (outside == 1) {
                    if (object->mFlags & kObjectOneBox) {
                        outside = BoxOutside(&pad->mTemp, &object->mMin, 0, matrix, model, object->mFlags);
                    } else {
                        outside = BoxOutside(&pad->mTemp, &part->mMin, 0, matrix, model, object->mFlags);
                    }
                } else if ((flags & 2) || (part->mFlags & 0x400000) || !(part->mFlags & 1)) {
                    BoxDepth(matrix, &part->mMin, matrix, model);
                }
            } else {
                outside = 0;
            }
            pad->mPartOutside[i] = outside;
            if (part->mParent != -1) {
                if (pad->mPartOutside[i] != pad->mPartOutside[part->mParent]) {
                    part->mOutside = 1;
                    if (part->mParent == 0) {
                        object->mParts[part->mParent].mOutside = 1;
                    }
                } else {
                    part->mOutside = outside;
                }
            } else {
                part->mOutside = outside;
            }
            part->mDepth = pad->mDepth;
            part++;
        }
    }
}

/* Every part has a place of its own, seen from its parent. */
static void ObjectPlaceMoved(Object* object, s32 count) {
    PlacePad* pad = PAD;
    Matrix* to = pad->mParts;
    Vec4* place = object->mPartPlaces;
    ObjectPart* part = object->mParts;
    s32 i;
    Vec4 at;

    for (i = count; i > 0; i--) {
        Matrix* parent = &PAD->mParts[part->mParent];

        MatrixApply(parent, place, &at);
        *to = *parent;
        to->mRow[3].x = at.x;
        to->mRow[3].y = at.y;
        to->mRow[3].z = at.z;
        part->mMatrix = *to;
        place++;
        part++;
        to++;
    }
}

/* Every part is turned. mTurns holds four floats for each part here. */
static void ObjectPlaceTurned(Object* object, s32 count) {
    PlacePad* pad;
    Matrix* turn = &PAD->mTemp;
    u32 i;
    ObjectPart* part;
    Matrix* parts;
    Vec4* angles;

    PSMTX44Identity(turn);
    angles = (Vec4*)object->mTurns;
    pad = PAD;
    part = object->mParts;
    parts = pad->mParts;
    for (i = 0; i < object->mModel->mTurnCount; i++, part++, angles++) {
        if (!(object->mFlags & kObjectQuaternions)) {
            PSMTX44Identity(turn);
            if (0.0f != angles->x) {
                MatrixTurnX(turn, turn, angles->x);
            }
            if (0.0f != angles->y) {
                MatrixTurnY(turn, turn, angles->y);
            }
            if (0.0f != angles->z) {
                MatrixTurnZ(turn, turn, angles->z);
            }
        } else {
            fn_7F113430(turn, angles);
        }
        pad->mTemp.mRow[3] = part->x120_;
        PSMTX44Concat(turn, &parts[part->mParent], &parts[i]);
        part->mMatrix = parts[i];
    }
}

static void ObjectPlace(Object* object) {
    PlacePad* pad = PAD;
    s32 count;
    s32 bones;

    if (object->mFlags & kObjectNoCull) {
        pad->mOutside = 0;
        object->x60_ = 0;
        count = object->mPartCount;
        bones = object->mModel->mSkeleton;
        if (object->mParent != NULL) {
            object->mMatrix = *object->mParent;
        }
        PAD->mObject = object->mMatrix;
        if (object->mFlags & kObjectCentered) {
            PAD->mObject.mRow[3].x += object->mCenter.x;
            PAD->mObject.mRow[3].y += object->mCenter.y;
            PAD->mObject.mRow[3].z += object->mCenter.z;
        }
        PSMTX44Concat(&PAD->mObject, &PAD->mWorldToScreen, &PAD->mTemp);
    } else if (object->mFlags & pad->mNotIn) {
        pad->mOutside = 2;
        object->x60_ = 2;
        count = object->mPartCount;
        bones = object->mModel->mSkeleton;
    } else {
        Matrix* toScreen;

        count = object->mPartCount;
        bones = object->mModel->mSkeleton;
        if (object->mParent != NULL) {
            object->mMatrix = *object->mParent;
        }
        PAD->mObject = object->mMatrix;
        if (object->mFlags & kObjectCentered) {
            PAD->mObject.mRow[3].x += object->mCenter.x;
            PAD->mObject.mRow[3].y += object->mCenter.y;
            PAD->mObject.mRow[3].z += object->mCenter.z;
        }
        toScreen = &PAD->mTemp;
        PSMTX44Concat(&PAD->mObject, &PAD->mWorldToScreen, toScreen);
        PAD->mOutside = BoxOutside(toScreen, &object->mMin, (object->mFlags >> 4 & 1) ^ 1, &object->mMatrix,
                                   object->mParts[0].mModel, object->mFlags);
        object->x60_ = PAD->mOutside;
    }
    if (PAD->mOutside != 2) {
        if (object->mFlags & kObjectCentered) {
            ObjectPlaceWhole(object, count);
        } else if (object->mFlags & kObjectPosed) {
            if (!(object->mFlags & pad->mNotIn) || (object->mFlags & 0x1000000)) {
                ObjectSeeParts(object, count);
            }
        } else {
            if (object->mTurns != NULL) {
                ObjectPlaceTurned(object, bones);
            } else if (object->mPartPlaces != NULL) {
                ObjectPlaceMoved(object, bones);
            } else {
                ObjectPlaceWhole(object, count);
                return;
            }
            ObjectSeeParts(object, count);
        }
    } else {
        if (object->mFlags & kObjectCentered) {
            ObjectPlaceWhole(object, count);
        } else if (!(object->mFlags & kObjectPosed) && object->mTurns == NULL && object->mPartPlaces == NULL) {
            ObjectPlaceWhole(object, count);
        }
    }
}

/* The model that casts its shadow stands where it stands. */
static void ObjectPlaceShadow(Object* object) {
    Object* shadow = object->mShadow;
    ObjectPart* from = object->mParts;
    ObjectPart* to = shadow->mParts;
    s32 i;

    shadow->mMatrix = object->mMatrix;
    shadow->mGroups = object->mGroups;
    shadow->x60_ = object->x60_;
    for (i = 0; i < shadow->mPartCount; i++) {
        to->mMatrix = from->mMatrix;
        to->x40_ = from->x40_;
        to->x80_ = from->x80_;
        to->mDepth = from->mDepth;
        to->xf8_ = from->xf8_;
        to->xfc_ = from->xfc_;
        from++;
        to++;
    }
}

void ObjectsPlace(Channel* channel, s32 buffer) {
    PlacePad* pad = PAD;
    DrawList* list = channel->mLists;
    f32 projection[4][4];
    Object** at;
    s32 i;

    if (list != NULL && list->mCount != 0) {
        pad->mWorldToScreen = channel->mWorldToScreen;
        pad->mView = channel->mView;
        pad->mCamera = channel->mCamera;
        PAD->mHalfWidth = channel->mWidth / 2;
        PAD->mHalfHeight = channel->mHeight / 2;
        PAD->x1a0_ = 0.5f;
        pad->mNotIn = kObjectNotIn << channel->mNumber;
        pad->mFogStart = gFogStart;
        pad->mFogEnd = gFogEnd;
        pad->x1b8_ = 0;
        MTX44Transpose(&channel->mProjection, (Matrix*)projection);
        GXSetProjection(projection, 0);
        MatrixToMtx(&pad->mView, pad->mViewTurned);
        GXGetProjectionv(pad->mProjection);
        GXGetViewportv(pad->mViewport);
        at = (Object**)list->mItems;
        for (i = list->mCount; i > 0; i--) {
            ObjectPlace(*at);
            at++;
        }
        if (lbl_7F4934CC == 0) {
            at = (Object**)list->mItems;
            for (i = list->mCount; i > 0; i--, at++) {
                Object* object = *at;

                object->mSkinBuffer = -1;
                if ((object->mFlags & pad->mNotIn) || object->x60_ == 2) {
                    if (object->mShadow != NULL) {
                        ObjectPlaceShadow(object);
                    }
                } else {
                    if (object->mFlags & kObjectOwnFog) {
                        pad->mFogStart = object->mFogStart;
                        pad->mFogEnd = object->mFogEnd;
                    }
                    if (object->mFlags & kObjectOwnFog) {
                        pad->mFogStart = gFogStart;
                        pad->mFogEnd = gFogEnd;
                    }
                    if (object->mShadow != NULL) {
                        ObjectPlaceShadow(object);
                    }
                }
            }
        }
    }
}
