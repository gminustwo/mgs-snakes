#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HeldCamera.h"
#include "Game/PhotoCheck.h"
#include "Game/Target.h"
#include "Sdk/MTX.h"

/* Is this in the picture of the held camera, and large enough? */

enum { kLineFlags = 0x5051010 };    /* a line that attacks, ends at the first thing in its way, and does no harm */

/* A square on a wall, or the like. */
typedef struct PhotoSquare {
    Vec4 mCorners[4];               /* 0x000 */
    Vec4 mNormal;                   /* 0x040 */
    Vec4 mMiddle;                   /* 0x050 */
    Target mLine;                   /* 0x060 */
    f32 mLeast;                     /* 0x120  how large it has to be */
    s32 mOnResult;                  /* 0x124  the script's function, 0: none */
    s32 mMostPitch;                 /* 0x128  how far from the side it may be looked at */
    s32 mMostYaw;                   /* 0x12C */
    s32 mIsHidden;                  /* 0x130 */
    u8 x134_[0xC];
} PhotoSquare;
CHECK_SIZEOF(PhotoSquare, 0x140);

/* A part of an object. */
typedef struct PhotoPart {
    Target mLine;                   /* 0x00 */
    Body* mBody;                    /* 0xC0 */
    u16 mIsHidden;                  /* 0xC4 */
    s16 mPart;                      /* 0xC6 */
    f32 mLeast;                     /* 0xC8 */
    s32 mOnResult;                  /* 0xCC */
} PhotoPart;
CHECK_SIZEOF(PhotoPart, 0xD0);

/* What mOnResult is told of a square; of a part 1 is what kPhotoIsRight is here. */
enum { kPhotoIsNotSeen = 0, kPhotoIsCut = 1, kPhotoIsCovered = 2, kPhotoIsSmall = 3, kPhotoIsRight = 4 };

extern PhotoSquare* lbl_8057FFB0;
extern PhotoPart* lbl_8057FFB4;
/* where the last one was seen, -100 to 100, and its size: percent of the picture, times 100 */
extern f32 lbl_8057FFB8;
extern f32 lbl_8057FFBC;
extern f32 lbl_8057FFC0;

#define CROSS(a, b, c) ((c.x - b.x) * (b.y - a.y) - (b.x - a.x) * (c.y - b.y))

static f32 QuadArea(Vec4* corners) {
    return AbsF((CROSS(corners[0], corners[1], corners[2]) + CROSS(corners[0], corners[2], corners[3])) / 2.0f);
}

#define SIDE(a, b) ((y - a.y) * (b.x - a.x) - (x - a.x) * (b.y - a.y))

static s32 QuadHolds(Vec4* corners, f32 x, f32 y) {
    if (SIDE(corners[0], corners[1]) < 0.0f) {
        return 0;
    }
    if (SIDE(corners[1], corners[2]) < 0.0f) {
        return 0;
    }
    if (SIDE(corners[2], corners[3]) < 0.0f) {
        return 0;
    }
    return !(SIDE(corners[3], corners[0]) < 0.0f);
}

static void PhotoPartHit(Target* line, Target* target, PhotoPart* part) {
    Vec4 at;

    MatrixGetPlace(&part->mBody->mObject->mParts[part->mPart].mMatrix, &at);
    if (VecDistance(&line->x80_, &at) > 1000.0f) {
        part->mIsHidden = 1;
    }
}

static void PhotoPartsPrepare(HeldCamera* camera) {
    PhotoPart* part;
    Vec4 at;
    s32 i;

    for (i = 0, part = lbl_8057FFB4; i < lbl_80580954; i++, part++) {
        MatrixGetPlace(&part->mBody->mObject->mParts[part->mPart].mMatrix, &at);
        part->mIsHidden = 0;
        TargetInit(&part->mLine, kLineFlags, 0, 2, &lbl_7F493220, &lbl_7F493220);
        TargetSetKind(&part->mLine, 0x40000000000LL);
        TargetSetFunc(&part->mLine, (TargetFunc)PhotoPartHit, part);
        TargetSetLine(&part->mLine, &camera->mCamera->mEye, &at, lbl_80580AA8);
        TargetAdd(&part->mLine);
    }
}

static void PhotoSquareHit(Target* line, Target* target, PhotoSquare* square) {
    if (target->mSize.x > 120.0f || target->mSize.y > 120.0f || target->mSize.z > 120.0f) {
        square->mIsHidden = 1;
    }
}

static void PhotoSquaresPrepare(HeldCamera* camera) {
    PhotoSquare* square;
    Target* line;
    s32 i;

    for (i = 0, square = lbl_8057FFB0; i < lbl_80580950; i++, square++) {
        line = &square->mLine;
        square->mIsHidden = 0;
        TargetInit(line, kLineFlags, 0, 2, &lbl_7F493220, &lbl_7F493220);
        TargetSetKind(line, 0x40000000000LL);
        TargetSetFunc(line, (TargetFunc)PhotoSquareHit, square);
        TargetSetLine(line, &camera->mCamera->mEye, &square->mMiddle, lbl_80580AA8);
        TargetAdd(line);
    }
}

#define TELL(script, what)                            \
    lbl_8057FFC0 = 100.0 * middle.x;                  \
    lbl_8057FFBC = 100.0 * middle.y;                  \
    lbl_8057FFB8 = 10000.0f * (area / 4.0f);         \
    if (script != 0) {                                \
        args.mCount = 1;                              \
        args.mValues = &value;                        \
        value = what;                                 \
        GameScriptCallInPlay(script, &args);          \
    }

void PhotoCheck(HeldCamera* camera, s32 step) {
    Vec4 way, middle;
    s32 n;
    Vec4 at, most, least, corner;
    Vec4* to;
    Vec4 shown;
    ScriptArgs args;
    s32 isRight, value;
    f32 x1, y1, z1, x2, y2, z2;
    s32 i, k;
    s16 angle;
    Vec4* from;
    s32 m, result;
    Vec4 corners[4];
    s32 outside, covered;
    ModelPart* model;
    f32 area;
    PhotoSquare* square;
    PhotoPart* part;
    f32 facing;
    Matrix* matrix;

    if (step == kPhotoPrepare) {
        PhotoPartsPrepare(camera);
        PhotoSquaresPrepare(camera);
    } else if (step == kPhotoLook) {
        PSVEC4Subtract(&camera->mCamera->mEye, &camera->mCamera->mTarget, &way);
        for (i = 0, square = lbl_8057FFB0; i < lbl_80580950; i++, square++) {
            facing = PSVECDotProduct(&square->mNormal, &way);
            result = kPhotoIsNotSeen;
            /* the square's own angle is measured first */
            if (facing <= 0.0f ||
                (angle = VecYaw(&square->mNormal), AngleBetween(VecYaw(&way), angle)) > square->mMostYaw ||
                (angle = VecPitch(&square->mNormal), AngleBetween(VecPitch(&way), angle)) > square->mMostPitch ||
                square->mIsHidden != 0) {
            } else {
                covered = 0;
                outside = 0;
                for (k = 0; k < 4; k++) {
                    from = &square->mCorners[k];
                    to = &corners[k];
                    PointToChannel(to, from, 0);
                    to->x = to->x / to->w;
                    to->y = to->y / to->w;
                    if (to->z < to->w) {
                        if (AbsF(to->x) < 1.0f && AbsF(to->y) < 1.0f) {
                            if (fn_7F10B744(gShownGrounds, &camera->mCamera->mEye, from, 15, 0x10004, 0x10004) != 0) {
                                covered |= 1 << k;
                            }
                        } else {
                            outside |= 1 << k;
                        }
                    } else {
                        outside |= 1 << k;
                    }
                }
                PointToChannel(&middle, &square->mMiddle, 0);
                middle.x = middle.x / middle.w;
                middle.y = middle.y / middle.w;
                if (outside == 15 && QuadHolds(corners, -1.0f, -1.0f) && QuadHolds(corners, 1.0f, -1.0f) &&
                    QuadHolds(corners, -1.0f, 1.0f) && QuadHolds(corners, 1.0f, 1.0f)) {
                    result = kPhotoIsCut;
                } else if (outside != 0) {
                    if (middle.z > middle.w || AbsF(middle.x) > 0.3f || AbsF(middle.y) > 0.3f) {
                        result = kPhotoIsNotSeen;
                    } else {
                        result = kPhotoIsCut;
                    }
                } else if (covered != 0) {
                    result = kPhotoIsCovered;
                } else {
                    area = QuadArea(corners);
                    if (square->mLeast > 100.0f * (area / 4.0f)) {
                        result = kPhotoIsSmall;
                    } else {
                        result = kPhotoIsRight;
                    }
                }
            }
            TELL(square->mOnResult, result);        /* the numbers of one before if it isn't seen */
        }
        for (n = isRight = 0, part = lbl_8057FFB4; n < lbl_80580954; n++, part++) {
            if ((!(part->mBody->mObject->mFlags & kObjectNotIn) || part->mBody->mShadow != NULL && !(part->mBody->mShadow->mFlags & 0x100)) &&
                !ChannelMissesPart(part->mBody->mObject, part->mPart, 0)) {
                matrix = &part->mBody->mObject->mParts[part->mPart].mMatrix;
                model = &part->mBody->mObject->mModel->mLevel->mParts[part->mPart];
                MatrixGetPlace(matrix, &at);
                PointToChannel(&middle, &at, 0);
                middle.x = middle.x / middle.w;
                middle.y = middle.y / middle.w;
                if (middle.z > middle.w || AbsF(middle.x) > 0.85f || AbsF(middle.y) > 0.85f) {
                    isRight = 0;
                } else if (part->mIsHidden != 0) {
                    isRight = 0;
                } else if (fn_7F10B744(gShownGrounds, &camera->mCamera->mEye, &at, 15, 0x10004, 0x10004) != 0) {
                    isRight = 0;
                } else {
                    x1 = model->mMin.x;
                    y1 = model->mMin.y;
                    z1 = model->mMin.z;
                    x2 = model->mMax.x;
                    y2 = model->mMax.y;
                    z2 = model->mMax.z;
                    most.x = -1000000.0f;
                    most.y = -1000000.0f;
                    most.z = -1000000.0f;
                    least.x = 1000000.0f;
                    least.y = 1000000.0f;
                    least.z = 1000000.0f;
                    TransformSet(matrix);
                    for (m = 0; m < 8; m++) {
                        corner.x = m & 1 ? x1 : x2;
                        corner.y = m & 2 ? y1 : y2;
                        corner.z = m & 4 ? z1 : z2;
                        corner.w = 1.0f;
                        TransformPoints(&corner, &corner, 1);
                        PointToChannel(&shown, &corner, 0);
                        shown.x = shown.x / shown.w;
                        shown.y = shown.y / shown.w;
                        if (shown.x > most.x) {
                            most.x = shown.x;
                        }
                        if (shown.x < least.x) {
                            least.x = shown.x;
                        }
                        if (shown.y > most.y) {
                            most.y = shown.y;
                        }
                        if (shown.y < least.y) {
                            least.y = shown.y;
                        }
                    }
                    corners[0] = least;
                    corners[2] = most;
                    corners[1] = corners[0];
                    corners[1].y = corners[2].y;
                    corners[3] = corners[2];
                    corners[3].y = corners[0].y;
                    area = QuadArea(corners);
                    if (part->mLeast > 100.0f * (area / 4.0f)) {
                        isRight = 0;
                    } else {
                        isRight = 1;
                    }
                }
            }
            TELL(part->mOnResult, isRight);
        }
        if (lbl_80580958 != 0) {
            GameScriptCallInPlay(lbl_80580958, NULL);
        }
    }
}
