#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/SnakeReset.h"
#include "Game/Status.h"

/* A mirror made of doubles: every figure that a script names is there a second time, turned over at a plane that stands along an axis. */

enum { kMirrorImages = 32, kMirrorMore = 16 };

typedef struct MirrorMore {
    Model* mModel;                  /* 0x0 */
    Object* mFrom;                  /* 0x4 */
} MirrorMore;

typedef struct MirrorImage {
    s32 mName;                      /* 0x000  the control's, 0: free */
    Object* mFrom;                  /* 0x004 */
    Object* mObject;                /* 0x008 */
    s16 mCount;                     /* 0x00C  of mMore: objects in mFrom's chain */
    s16 mIsKept;                    /* 0x00E  1: shown even if the first channel doesn't draw mFrom */
    Lighting mLighting;             /* 0x010 */
    MirrorMore mMore[kMirrorMore];  /* 0x090 */
} MirrorImage;
CHECK_SIZEOF(MirrorImage, 0x110);

typedef struct FigureMirror {
    ActorListEnd mActor;            /* 0x0000  as much as an actor that has no owner needs */
    s32 mName;                      /* 0x0020 */
    s32 mMap;                       /* 0x0024  its bit: only who is there is seen */
    s32 mAxis;                      /* 0x0028  0: x, 1: y, 2: z */
    Vec4 mAt;                       /* 0x002C  a point of the plane */
    MirrorImage mImages[kMirrorImages];     /* 0x003C */
    s32 mShowsSnake;                /* 0x223C */
    Object* mSnakeBody;             /* 0x2240  in the first person: his body, */
    Object* mSnakeHead;             /* 0x2244  and his head */
    s32 mHasBox;                    /* 0x2248  1: parts within the box aren't drawn */
    Vec4 mMin;                      /* 0x224C */
    Vec4 mMax;                      /* 0x225C */
} FigureMirror;
CHECK_SIZEOF(FigureMirror, 0x226C);

enum { kImageFlags = 0x2022 };
enum { kSnakeParts = 21 };
enum { kItem8 = 8 };

static s32 BoxesMeet(const Vec4* minA, const Vec4* maxA, const Vec4* minB, const Vec4* maxB) {
    if (minB->x <= maxA->x && maxB->x >= minA->x && minB->y <= maxA->y && maxB->y >= minA->y && minB->z <= maxA->z && maxB->z >= minA->z) {
        return 1;
    }
    return 0;
}

static void BoxCorners(const Vec4* min, const Vec4* max, Vec4* to) {
    to[0] = (Vec4){min->x, min->y, min->z, 1.0f};
    to[1] = (Vec4){min->x, max->y, min->z, 1.0f};
    to[2] = (Vec4){max->x, max->y, min->z, 1.0f};
    to[3] = (Vec4){max->x, min->y, min->z, 1.0f};
    to[4] = (Vec4){max->x, max->y, max->z, 1.0f};
    to[5] = (Vec4){max->x, min->y, max->z, 1.0f};
    to[6] = (Vec4){min->x, min->y, max->z, 1.0f};
    to[7] = (Vec4){min->x, max->y, max->z, 1.0f};
}

#define LESS(a, b) ((a) < (b) ? (a) : (b))
#define MORE(a, b) ((a) > (b) ? (a) : (b))

/* The box around a box that a matrix has moved. */
static void BoxMove(const Vec4* min, const Vec4* max, const Matrix* by, Vec4* toMin, Vec4* toMax) {
    Vec4 corners[8];
    s32 i;

    BoxCorners(min, max, corners);
    for (i = 0; i < 8; i++) {
        MatrixApply(by, &corners[i], &corners[i]);
    }
    *toMin = corners[0];
    *toMax = corners[0];
    for (i = 1; i < 8; i++) {
        toMin->x = LESS(toMin->x, corners[i].x);
        toMin->y = LESS(toMin->y, corners[i].y);
        toMin->z = LESS(toMin->z, corners[i].z);
        toMax->x = MORE(toMax->x, corners[i].x);
        toMax->y = MORE(toMax->y, corners[i].y);
        toMax->z = MORE(toMax->z, corners[i].z);
    }
}

/* Hides the parts that are in the mirror's box: what stands before the plane there (a guess). */
static void FigureMirrorHideParts(FigureMirror* self, Object* object) {
    Vec4 min, max;
    s32 i;

    if (object->mFlags & 0x1000) {
        return;
    }
    BoxMove(&object->mMin, &object->mMax, &object->mMatrix, &min, &max);
    if (self->mHasBox == 1 && BoxesMeet(&self->mMin, &self->mMax, &min, &max) == 1) {
        for (i = 0; i < object->mPartCount; i++) {
            if (object->mParts[i].mModel->x42_ != -1) {
                BoxMove(&object->mParts[object->mParts[i].mModel->x42_].mMin, &object->mParts[object->mParts[i].mModel->x42_].mMax,
                        &object->mParts[object->mParts[i].mModel->x42_].mMatrix, &min, &max);
            } else {
                BoxMove(&object->mParts[i].mMin, &object->mParts[i].mMax, &object->mParts[i].mMatrix, &min, &max);
            }
            if (BoxesMeet(&self->mMin, &self->mMax, &min, &max) == 1) {
                object->mParts[i].mFlags |= 0x1000;
                if (object->mParts[i].mModel->x42_ != -1) {
                    object->mParts[object->mParts[i].mModel->x42_].mFlags |= 0x1000;
                }
            } else {
                object->mParts[i].mFlags &= ~0x1000;
                if (object->mParts[i].mModel->x42_ != -1) {
                    object->mParts[object->mParts[i].mModel->x42_].mFlags &= ~0x1000;
                }
            }
        }
    }
}

static MirrorImage* MirrorImageNew(FigureMirror* self, s32 name) {
    MirrorImage* image = self->mImages;
    s32 i;

    for (i = 0; i < kMirrorImages; i++, image++) {
        if (image->mName == 0) {
            image->mName = name;
            return image;
        }
    }
    return NULL;
}

static void MirrorImageFree(MirrorImage* image) {
    Object* object;
    Object* next;

    image->mName = 0;
    object = image->mObject;
    while (object != NULL) {
        next = object->mNext;
        ObjectHide(object);
        ObjectFree(object);
        object = next;
    }
}

static MirrorImage* MirrorImageFind(FigureMirror* self, s32 name) {
    MirrorImage* image = self->mImages;
    s32 i;

    for (i = 0; i < kMirrorImages; i++, image++) {
        if (image->mName == name) {
            return image;
        }
    }
    return NULL;
}

/* The control of that name, if it is in the mirror's map. */
static Control* FigureMirrorControl(FigureMirror* self, s32 name) {
    Control* control;
    Control** at = gControls;
    s32 i;

    for (i = 0; i < gControlCount; i++, at++) {
        control = *at;
        if (control->mName == name && (control->mMapBit & self->mMap)) {
            return control;
        }
    }
    return NULL;
}

static Object* MirrorObjectNew(Object* from, Lighting* lighting) {
    Object* object;
    s32 flags = kImageFlags;

    if (from->mFlags & kObjectCentered) {
        flags |= kObjectCentered;
    }
    object = ObjectNew(from->mModel, flags, 0);
    if (object == NULL) {
        return NULL;
    }
    ObjectShow(object);
    ObjectSetLighting(object, lighting);
    return object;
}

static void FigureMirrorAdd(FigureMirror* self, s32 name) {
    Control* control;
    Body* body;
    MirrorImage* image;
    MirrorMore* more;
    Object* from;
    Object* object;
    Object* next;
    s32 i;
    s32 flags;

    if (MirrorImageFind(self, name) != NULL) {
        return;
    }
    control = FigureMirrorControl(self, name);
    if (control == NULL) {
        return;
    }
    body = control->mBody;
    if (body == NULL) {
        return;
    }
    image = MirrorImageNew(self, name);
    if (image == NULL) {
        return;
    }
    image->mFrom = body->mObject;
    image->mIsKept = 0;
    if (gSnakeControl != NULL && name == gSnakeControl->mName) {
        image->mIsKept = 1;
        self->mShowsSnake = 1;
    } else if (body->mShadow != NULL) {
        image->mIsKept = 1;
    }
    from = image->mFrom;
    flags = kImageFlags;
    if (from->mFlags & kObjectCentered) {
        flags |= kObjectCentered;
    }
    image->mObject = object = ObjectNew(from->mModel, flags, 0);
    if (object == NULL) {
        MirrorImageFree(image);
        return;
    }
    image->mObject->mFlags |= kObjectMirrored;
    for (i = 0; i < from->mModel->mTurnCount; i++) {
        image->mObject->mParts[i].xf0_ = from->mParts[i].xf0_;
    }
    ObjectShow(object);
    ObjectSetLighting(object, &image->mLighting);
    more = image->mMore;
    image->mCount = 0;
    while ((from = from->mNext) != NULL) {
        if (image->mCount >= kMirrorMore) {
            return;
        }
        next = MirrorObjectNew(from, &image->mLighting);
        if (next == NULL) {
            return;
        }
        ObjectAttach(object, next);
        next->mFlags |= kObjectMirrored;
        image->mCount++;
        more->mModel = next->mModel;
        more->mFrom = from;
        more++;
    }
}

static void FigureMirrorRemove(FigureMirror* self, s32 name) {
    MirrorImage* image = MirrorImageFind(self, name);

    if (image != NULL) {
        if (gSnakeControl != NULL && name == gSnakeControl->mName) {
            self->mShowsSnake = 0;
        }
        MirrorImageFree(image);
    }
}

/* The objects that go with a figure come and go: so do their images. */
static void MirrorImageFollow(MirrorImage* image) {
    MirrorMore* more = image->mMore;
    Object* from = image->mFrom->mNext;
    Object* object = image->mObject->mNext;
    Object* next;
    s32 i, k;
    Object* gone;

    for (i = 0; i < image->mCount; i++) {
        if (more->mFrom != from || more->mModel != from->mModel) {
            gone = object;
            object = object->mNext;
            ObjectDetach(image->mObject, gone);
            ObjectHide(gone);
            ObjectFree(gone);
            image->mCount--;
            for (k = i; k < image->mCount; k++) {
                image->mMore[k] = image->mMore[k + 1];
            }
            i--;
        } else {
            if (from->mParent != NULL) {
                object->mMatrix = *from->mParent;
            }
            object = object->mNext;
            more++;
            from = from->mNext;
        }
    }
    while (from != NULL) {
        if (image->mCount >= kMirrorMore) {
            return;
        }
        next = MirrorObjectNew(from, &image->mLighting);
        if (next == NULL) {
            return;
        }
        ObjectAttach(image->mObject, next);
        if (from->mParent != NULL) {
            next->mMatrix = *from->mParent;
        }
        image->mCount++;
        more->mModel = next->mModel;
        more->mFrom = from;
        more++;
        from = from->mNext;
    }
}
static void FigureMirrorUpdate(FigureMirror* self) {
    Matrix place, turn;
    s32 i;
    Message* message;
    ObjectPart* fromPart;
    MirrorImage* image;
    Object* from;
    Object* object;
    Object* nextFrom;
    Control* control;
    Object* next;
    s32 isHidden, count, isSnake, k;
    ObjectPart* part;

    count = MessagesFor(self->mName, &message);
    if (count > 0) {
        for (; count > 0; count--) {
            switch (message->mWords[0]) {
            case 0:
                FigureMirrorAdd(self, message->mWords[1]);
                break;
            case 1:
                FigureMirrorRemove(self, message->mWords[1]);
                break;
            }
            message++;
        }
    }
    PSMTX44Identity(&place);
    PSMTX44Identity(&turn);
    switch (self->mAxis) {
    case 0:
        place.mRow[0].x = turn.mRow[0].x = -1.0f;
        place.mRow[3].x = 2.0f * self->mAt.x;
        break;
    case 1:
        place.mRow[1].y = turn.mRow[1].y = -1.0f;
        place.mRow[3].y = 2.0f * self->mAt.y;
        break;
    case 2:
        place.mRow[2].z = turn.mRow[2].z = -1.0f;
        place.mRow[3].z = 2.0f * self->mAt.z;
        break;
    }
    if (self->mSnakeBody == NULL) {
        if (lbl_805809A0 != NULL && self->mShowsSnake != 0) {
            self->mSnakeBody = ObjectNew(lbl_805809A0->mModel, kImageFlags, 0);
            if (self->mSnakeBody != NULL) {
                ObjectShow(self->mSnakeBody);
            }
        }
    } else if (lbl_805809A0 == NULL || self->mShowsSnake == 0) {
        ObjectHide(self->mSnakeBody);
        ObjectFree(self->mSnakeBody);
        self->mSnakeBody = NULL;
    }
    if (self->mSnakeHead == NULL) {
        if (lbl_805809A4 != NULL && self->mShowsSnake != 0) {
            self->mSnakeHead = ObjectNew(lbl_805809A4->mModel, kImageFlags, 0);
            if (self->mSnakeHead != NULL) {
                ObjectShow(self->mSnakeHead);
            }
        }
    } else if (lbl_805809A4 == NULL || self->mShowsSnake == 0) {
        ObjectHide(self->mSnakeHead);
        ObjectFree(self->mSnakeHead);
        self->mSnakeHead = NULL;
    }
    image = self->mImages;
    for (i = kMirrorImages; i > 0; i--, image++) {
        if (image->mName == 0) {
            continue;
        }
        control = FigureMirrorControl(self, image->mName);
        if (control == NULL) {
            FigureMirrorRemove(self, image->mName);
            continue;
        }
        if (control->mBody->mObject != image->mFrom) {
            FigureMirrorRemove(self, image->mName);
            continue;
        }
        MirrorImageFollow(image);
        from = image->mFrom;
        object = image->mObject;
        PSMTX44Concat(&turn, &from->mLight->mPlaces, &object->mLight->mPlaces);
        object->mLight->mColorRows = from->mLight->mColorRows;
        if (gSnakeControl != NULL && image->mName == gSnakeControl->mName) {
            if (gSnakeStatus & 0x1000) {
                isHidden = 1;
            } else {
                isHidden = 0;
            }
            if (gState->mItem == kItem8) {
                isHidden = 1;
            }
            isSnake = 1;
        } else {
            isSnake = 0;
            isHidden = from->mFlags & 0x3000;
        }
        while (object != NULL) {
            nextFrom = from->mNext;
            next = object->mNext;
            if (image->mIsKept == 0) {
                object->mFlags &= ~0x1000;
                object->mFlags |= from->mFlags & 0x1000;
            }
            if (isHidden) {
                object->mFlags |= 0x1000;
            }
            if (isSnake) {
                if (self->mSnakeHead != NULL && from == lbl_805809A8) {
                    object->mFlags |= 0x1000;
                } else if (!isHidden) {
                    object->mFlags &= ~0x1000;
                }
            }
            object->mGroups = from->mGroups;
            if (from->mParent == NULL) {
                PSMTX44Concat(&from->mMatrix, &place, &object->mMatrix);
            } else {
                PSMTX44Concat(from->mParent, &place, &object->mMatrix);
            }
            count = object->mPartCount;
            fromPart = from->mParts;
            part = object->mParts;
            while (count > 0) {
                s32 isPartHidden;

                PSMTX44Concat(&fromPart->mMatrix, &place, &part->mMatrix);
                isPartHidden = fromPart->mFlags & 0x1000;
                part->mFlags &= ~0x1000;
                part->mFlags |= isPartHidden;
                part++;
                fromPart++;
                count--;
            }
            FigureMirrorHideParts(self, object);
            from = nextFrom;
            object = next;
        }
        if (!isHidden) {
            image->mObject->mFlags &= ~0x1000;
        }
        if (isSnake && self->mSnakeBody != NULL) {
            self->mSnakeBody->mMatrix = image->mObject->mMatrix;
            self->mSnakeBody->mLight = image->mObject->mLight;
            for (k = 0; k < kSnakeParts; k++) {
                self->mSnakeBody->mParts[k].mMatrix = image->mObject->mParts[k].mMatrix;
                self->mSnakeBody->mParts[k].mLight = image->mObject->mParts[k].mLight;
                self->mSnakeBody->mParts[k].mFlags = image->mObject->mParts[k].mFlags;
                image->mObject->mParts[k].mFlags |= 0x1000;
            }
            if (self->mSnakeHead != NULL) {
                self->mSnakeHead->mMatrix = image->mObject->mMatrix;
                self->mSnakeHead->mLight = image->mObject->mLight;
                self->mSnakeHead->mParts[0].mMatrix = image->mObject->mParts[2].mMatrix;
                self->mSnakeHead->mParts[0].mLight = image->mObject->mParts[2].mLight;
                self->mSnakeHead->mParts[1].mMatrix = image->mObject->mParts[11].mMatrix;
                self->mSnakeHead->mParts[1].mLight = image->mObject->mParts[11].mLight;
                self->mSnakeHead->mParts[2].mMatrix = image->mObject->mParts[12].mMatrix;
                self->mSnakeHead->mParts[2].mLight = image->mObject->mParts[12].mLight;
                self->mSnakeHead->mParts[0].mFlags = lbl_805809A4->mParts[0].mFlags;
                self->mSnakeHead->mParts[1].mFlags = lbl_805809A4->mParts[1].mFlags;
                self->mSnakeHead->mParts[2].mFlags = lbl_805809A4->mParts[2].mFlags;
                self->mSnakeHead->mParts[0].mFlags |= 0x1000;
                self->mSnakeBody->mParts[11].mFlags |= 0x1000;
                self->mSnakeBody->mParts[12].mFlags |= 0x1000;
            }
        }
    }
}
static void FigureMirrorEnd(FigureMirror* self) {
    MirrorImage* image = self->mImages;
    s32 i;

    for (i = kMirrorImages; i > 0; i--, image++) {
        if (image->mName != 0) {
            MirrorImageFree(image);
        }
    }
    if (self->mSnakeBody != NULL) {
        ObjectHide(self->mSnakeBody);
        ObjectFree(self->mSnakeBody);
    }
    if (self->mSnakeHead != NULL) {
        ObjectHide(self->mSnakeHead);
        ObjectFree(self->mSnakeHead);
    }
}

static s32 FigureMirrorInit(FigureMirror* self, s32 name, s32 map) {
    self->mName = name;
    self->mMap = map;
    if (ScriptFind('p') != NULL) {
        self->mAt.x = ScriptNextNumber();
        self->mAt.y = ScriptNextNumber();
        self->mAt.z = ScriptNextNumber();
        self->mAt.w = 1.0f;
    }
    if (ScriptFind('a') != NULL) {
        self->mAxis = ScriptNextNumber();
    }
    if (ScriptFind('n') != NULL) {
        self->mMin.x = ScriptNextNumber();
        self->mMin.y = ScriptNextNumber();
        self->mMin.z = ScriptNextNumber();
        self->mMax.x = ScriptNextNumber();
        self->mMax.y = ScriptNextNumber();
        self->mMax.z = ScriptNextNumber();
        self->mHasBox = 1;
    } else {
        self->mHasBox = 0;
    }
    return 0;
}

void* NewFigureMirror(s32 name, s32 map) {
    FigureMirror* self = ActorNew(8, 0x2000, sizeof(FigureMirror), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FigureMirrorUpdate, (ActorFunc)FigureMirrorEnd);
        if (FigureMirrorInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
