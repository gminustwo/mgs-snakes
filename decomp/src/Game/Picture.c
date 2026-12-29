#include "Game/Picture.h"
#include "Runtime/String.h"

/* Pictures of the screen: made, changed and freed. Those without a parent are in the screen's list (Game/PictureScreen.c). */

/* The memory of each kind. */
enum {
    kSizePlace = 0x2C,
    kSizePoint = 0x30,
    kSizeLine = 0x3C,
    kSizeLines = 0x30,
    kSizeBox = 0x38,
    kSizeTexture = 0x98,
    kSizeSix = 0x98,
    kSizeTurned = 0xA4,
    kSizeCorners = 0xB4,
    kSizeTriangle = 0xA8
};

enum { kGray = 0xFFFFFF80 };        /* white, half to be seen */

#define PACKED(color) (*(u32*)&(color))

/* Hangs it on another one, or on the screen. */
static s32 PictureHang(MantisPicture* picture, MantisPicture* parent) {
    MantisPicture* old = picture->mParent;

    if (old != NULL) {
        if (old->mChild == picture) {
            old->mChild = picture->mNext;
        }
        picture->mParent = NULL;
    } else {
        PictureScreenRemove(picture);
    }
    if (picture->mNext != NULL) {
        picture->mNext->mBefore = picture->mBefore;
    }
    if (picture->mBefore != NULL) {
        picture->mBefore->mNext = picture->mNext;
    }
    picture->mNext = NULL;
    picture->mBefore = NULL;
    picture->mParent = parent;
    if (parent != NULL) {
        if ((picture->mNext = parent->mChild) != NULL) {
            picture->mNext->mBefore = picture;
        }
        parent->mChild = picture;
    } else {
        PictureScreenAdd(picture);
    }
    return 0;
}

s32 fn_7F2E1578(MantisPicture* picture, u8 x15) {
    picture->x15_ = x15;
    return 0;
}

static s32 PictureInit(s32 kind, s32 order, MantisPicture* picture, MantisPicture* parent) {
    s32 flags;
    s32 i;

    picture->mParent = NULL;
    picture->mChild = NULL;
    picture->mNext = NULL;
    picture->mBefore = NULL;
    picture->mFree = PictureFreeFunc();
    picture->mKind = kind;
    picture->x15_ = 0;
    picture->x20_ = 1.0f;
    picture->mOrder = order;
    picture->x17_ = 0xFF;
    picture->mAlpha = 0x44;
    flags = kPictureUnseen;
    switch (kind) {
    case kPicturePlace:
        picture->mPlace.x = picture->mPlace.y = 0.0f;
        break;
    case kPicturePoint:
        picture->mPoint.x = picture->mPoint.y = 0.0f;
        PACKED(picture->mPoint.mColor) = 0;
        break;
    case kPictureLine:
        picture->mLine.mFrom.x = picture->mLine.mTo.x = picture->mLine.mFrom.y = picture->mLine.mTo.y = 0.0f;
        PACKED(picture->mLine.mColors[0]) = PACKED(picture->mLine.mColors[1]) = 0;
        break;
    case kPictureLines:
        picture->mLines.mAlloc = PictureAllocFunc();
        picture->mLines.mCount = 0;
        picture->mLines.mPoints = NULL;
        break;
    case kPictureBox:
        picture->mBox.mFrom.x = picture->mBox.mTo.x = picture->mBox.mFrom.y = picture->mBox.mTo.y = 0.0f;
        PACKED(picture->mLine.mColors[0]) = 0;
        break;
    case kPictureTexture:
        picture->mAt.x = picture->mAt.y = 0.0f;
        PACKED(picture->r) = kGray;
        flags |= kPictureNoTexture;
        break;
    case kPictureKind6:
        picture->mSix.mBox.mFrom.x = picture->mSix.mBox.mFrom.y = picture->mSix.mBox.mTo.x = picture->mSix.mBox.mTo.y = 0.0f;
        PACKED(picture->mSix.mColor) = kGray;
        flags |= kPictureNoTexture;
        break;
    case kPictureTurned:
        picture->mTurned.mAt.x = picture->mTurned.mAt.y = picture->mTurned.mMiddle.x = picture->mTurned.mMiddle.y = 0.0f;
        PACKED(picture->mTurned.mColor) = kGray;
        flags |= kPictureNoTexture;
        break;
    case kPictureCorners:
        flags |= kPictureNoTexture;
        for (i = 0; i < 4; i++) {
            picture->mCorners.mAt[i].x = picture->mCorners.mAt[i].y = 0.0f;
            PACKED(picture->mCorners.mColors[i]) = kGray;
        }
        break;
    case kPictureTriangle:
        flags |= kPictureNoTexture;
        for (i = 0; i < 3; i++) {
            picture->mTriangle.mAt[i].x = picture->mTriangle.mAt[i].y = 0.0f;
            PACKED(picture->mTriangle.mColors[i]) = kGray;
        }
        break;
    default:
        return -1;
    }
    picture->mFlags = flags;
    if (flags & kPictureNoTexture) {
        picture->mFound = NULL;
    }
    PictureHang(picture, parent);
    return 0;
}

MantisPicture* fn_7F2E17D4(s32 kind, s32 order, MantisPicture* parent) {
    MantisPicture* picture;
    s32 size;

    if (PictureScreenIsMissing() != 0) {
        return NULL;
    }
    switch (kind) {
    case kPicturePlace:
        size = kSizePlace;
        break;
    case kPicturePoint:
        size = kSizePoint;
        break;
    case kPictureLine:
        size = kSizeLine;
        break;
    case kPictureLines:
        size = kSizeLines;
        break;
    case kPictureBox:
        size = kSizeBox;
        break;
    case kPictureTexture:
        size = kSizeTexture;
        break;
    case kPictureKind6:
        size = kSizeSix;
        break;
    case kPictureTurned:
        size = kSizeTurned;
        break;
    case kPictureCorners:
        size = kSizeCorners;
        break;
    case kPictureTriangle:
        size = kSizeTriangle;
        break;
    default:
        return NULL;
    }
    picture = PictureAlloc(size);
    if (picture == NULL) {
        return NULL;
    }
    if (PictureInit(kind, order, picture, parent) != 0) {
        PictureFree(picture);
        return NULL;
    }
    return picture;
}

s32 fn_7F2E18D4(MantisPicture* picture) {
    MantisPicture* child;
    MantisPicture* next;

    if (PictureScreenIsMissing() != 0) {
        return -1;
    }
    if (picture == NULL) {
        return -1;
    }
    for (child = picture->mChild; child != NULL; child = next) {
        next = child->mNext;
        fn_7F2E18D4(child);
    }
    if (picture->mParent != NULL && picture->mBefore == NULL) {
        picture->mParent->mChild = picture->mNext;
    }
    if (picture->mNext != NULL) {
        picture->mNext->mBefore = picture->mBefore;
    }
    if (picture->mBefore != NULL) {
        picture->mBefore->mNext = picture->mNext;
    }
    PictureScreenRemove(picture);
    if (picture->mKind == kPictureLines && picture->mLines.mPoints != NULL) {
        picture->mFree(picture->mLines.mPoints);
    }
    picture->mFree(picture);
    return 0;
}

s32 fn_7F2E19C4(MantisPicture* picture, const Pair* place) {
    if (picture->mKind != kPicturePlace) {
        return -1;
    }
    picture->mPlace = *place;
    return 0;
}

s32 PictureLinesCount(MantisPicture* picture, s32 count) {
    PicturePoint* points;
    s32 i;

    if (picture->mKind != kPictureLines) {
        return -1;
    }
    points = picture->mLines.mAlloc(count * sizeof(PicturePoint));
    if (points == NULL) {
        return -1;
    }
    if (picture->mLines.mCount > 0) {
        for (i = 0; i < picture->mLines.mCount && i < count; i++) {
            points[i] = picture->mLines.mPoints[i];
        }
        picture->mFree(picture->mLines.mPoints);
    }
    picture->mLines.mCount = count;
    picture->mLines.mPoints = points;
    return 0;
}

s32 PicturePointPlace(MantisPicture* picture, const Pair* place) {
    if (picture->mKind != kPicturePoint) {
        return -1;
    }
    picture->mPlace = *place;
    return 0;
}

s32 PicturePointColor(MantisPicture* picture, u8 r, u8 g, u8 b, u8 a) {
    if (picture->mKind != kPicturePoint) {
        return -1;
    }
    picture->mPoint.mColor.r = r;
    picture->mPoint.mColor.g = g;
    picture->mPoint.mColor.b = b;
    picture->mPoint.mColor.a = a;
    return 0;
}

s32 fn_7F2E1B1C(MantisPicture* picture, const Pair* from, const Pair* to) {
    if (picture->mKind != kPictureLine) {
        return -1;
    }
    picture->mLine.mFrom = *from;
    picture->mLine.mTo = *to;
    return 0;
}

s32 fn_7F2E1B58(MantisPicture* picture, s32 end, s32 r, s32 g, s32 b, s32 a) {
    if (picture->mKind != kPictureLine) {
        return -1;
    }
    picture->mLine.mColors[end].r = r;
    picture->mLine.mColors[end].g = g;
    picture->mLine.mColors[end].b = b;
    picture->mLine.mColors[end].a = a;
    return 0;
}

s32 PictureLinesPlace(MantisPicture* picture, s32 first, s32 count, const Pair* places) {
    s32 i;

    if (picture->mKind != kPictureLines) {
        return -1;
    }
    if (first >= picture->mLines.mCount) {
        return -1;
    }
    if (first + count - 1 >= picture->mLines.mCount) {
        return -1;
    }
    for (i = 0; i < count; i++) {
        picture->mLines.mPoints[first + i].x = places[i].x;
        picture->mLines.mPoints[first + i].y = places[i].y;
    }
    return 0;
}

s32 PictureLinesColor(MantisPicture* picture, s32 point, u8 r, u8 g, u8 b, u8 a) {
    if (picture->mKind != kPictureLines) {
        return -1;
    }
    picture->mLines.mPoints[point].mColor.r = r;
    picture->mLines.mPoints[point].mColor.g = g;
    picture->mLines.mPoints[point].mColor.b = b;
    picture->mLines.mPoints[point].mColor.a = a;
    return 0;
}

s32 fn_7F2E1C6C(MantisPicture* picture, const PairBox* box) {
    if (picture->mKind != kPictureBox) {
        return -1;
    }
    picture->mBox.mFrom = box->mFrom;
    picture->mBox.mTo = box->mTo;
    return 0;
}

s32 fn_7F2E1CA8(MantisPicture* picture, u8 r, u8 g, u8 b, u8 a) {
    if (picture->mKind != kPictureBox) {
        return -1;
    }
    picture->mLine.mColors[0].r = r;
    picture->mLine.mColors[0].g = g;
    picture->mLine.mColors[0].b = b;
    picture->mLine.mColors[0].a = a;
    return 0;
}

s32 fn_7F2E1CD4(MantisPicture* picture, const Pair* place) {
    if (picture->mKind != kPictureTexture) {
        return -1;
    }
    picture->mAt = *place;
    return 0;
}

s32 fn_7F2E1D00(MantisPicture* picture, f32 width, f32 height) {
    if (picture->mKind != kPictureTexture) {
        return -1;
    }
    picture->mWidth = width;
    picture->mHeight = height;
    return 0;
}

s32 fn_7F2E1D24(MantisPicture* picture, u8 r, u8 g, u8 b, u8 a) {
    if (picture->mKind != kPictureTexture) {
        return -1;
    }
    picture->r = r;
    picture->g = g;
    picture->b = b;
    picture->a = a;
    return 0;
}

s32 PictureTurnedSize(MantisPicture* picture, f32 width, f32 height) {
    if (picture->mKind != kPictureTurned) {
        return -1;
    }
    picture->mTurned.mWidth = width;
    picture->mTurned.mHeight = height;
    return 0;
}

s32 PictureTurnedMiddle(MantisPicture* picture, const Pair* middle) {
    if (picture->mKind != kPictureTurned) {
        return -1;
    }
    picture->mTurned.mMiddle = *middle;
    return 0;
}

s32 PictureSixPlace(MantisPicture* picture, const PairBox* box) {
    if (picture->mKind != kPictureKind6) {
        return -1;
    }
    picture->mSix.mBox.mFrom = box->mFrom;
    picture->mSix.mBox.mTo = box->mTo;
    return 0;
}

s32 PictureTurnedPlace(MantisPicture* picture, const Pair* place) {
    if (picture->mKind != kPictureTurned) {
        return -1;
    }
    picture->mTurned.mAt = *place;
    return 0;
}

s32 fn_7F2E1E08(MantisPicture* picture, const Pair* corners) {
    s32 i;

    if (picture->mKind != kPictureCorners) {
        return -1;
    }
    for (i = 0; i < 4; i++) {
        picture->mCorners.mAt[i] = corners[i];
    }
    return 0;
}

s32 fn_7F2E1E54(MantisPicture* picture, s32 corner, u8 r, u8 g, u8 b, u8 a) {
    if (picture->mKind != kPictureCorners) {
        return -1;
    }
    picture->mCorners.mColors[corner].r = r;
    picture->mCorners.mColors[corner].g = g;
    picture->mCorners.mColors[corner].b = b;
    picture->mCorners.mColors[corner].a = a;
    return 0;
}

s32 PictureTrianglePlace(MantisPicture* picture, const Pair* corners) {
    s32 i;

    if (picture->mKind != kPictureTriangle) {
        return -1;
    }
    for (i = 0; i < 3; i++) {
        picture->mTriangle.mAt[i] = corners[i];
    }
    return 0;
}

s32 PictureTriangleColor(MantisPicture* picture, s32 corner, u8 r, u8 g, u8 b, u8 a) {
    if (picture->mKind != kPictureTriangle) {
        return -1;
    }
    picture->mTriangle.mColors[corner].r = r;
    picture->mTriangle.mColors[corner].g = g;
    picture->mTriangle.mColors[corner].b = b;
    picture->mTriangle.mColors[corner].a = a;
    return 0;
}

MantisPicture* PictureCopy(MantisPicture* picture, MantisPicture* parent) {
    MantisPicture* copy;
    MantisPicture* child;
    MantisPicture* next;
    s32 size;
    MantisPicture* itsParent;
    MantisPicture* itsChild;
    MantisPicture* itsNext;
    MantisPicture* itsBefore;
    void* (*itsAlloc)(s32 size);
    void (*itsFree)(void* memory);

    copy = fn_7F2E17D4(picture->mKind, picture->mOrder, parent);
    if (copy == NULL) {
        return NULL;
    }
    itsParent = copy->mParent;
    itsChild = copy->mChild;
    itsNext = copy->mNext;
    itsBefore = copy->mBefore;
    itsFree = copy->mFree;
    if (copy->mKind == kPictureLines) {
        itsAlloc = copy->mLines.mAlloc;
    }
    switch (picture->mKind) {
    case kPicturePlace:
        size = kSizePlace;
        break;
    case kPicturePoint:
        size = kSizePoint;
        break;
    case kPictureLine:
        size = kSizeLine;
        break;
    case kPictureBox:
        size = kSizeBox;
        break;
    case kPictureLines:
        size = kSizeLines;
        break;
    case kPictureTexture:
        size = kSizeTexture;
        break;
    case kPictureKind6:
        size = kSizeSix;
        break;
    case kPictureTurned:
        size = kSizeTurned;
        break;
    case kPictureCorners:
        size = kSizeCorners;
        break;
    case kPictureTriangle:
        size = kSizeTriangle;
        break;
    }
    memcpy(copy, picture, size);
    copy->mFree = itsFree;
    if (copy->mKind == kPictureLines) {
        copy->mLines.mAlloc = itsAlloc;
    }
    copy->mParent = itsParent;
    copy->mChild = itsChild;
    copy->mNext = itsNext;
    copy->mBefore = itsBefore;
    if (picture->mKind == kPictureLines) {
        PictureLinesCount(copy, picture->mLines.mCount);
        memcpy(copy->mLines.mPoints, picture->mLines.mPoints, picture->mLines.mCount * sizeof(PicturePoint));
    }
    for (child = picture->mChild; child != NULL; child = child->mNext) {
        if (PictureCopy(child, copy) == NULL) {
            fn_7F2E18D4(copy);
            return NULL;
        }
    }
    /* each one came to the front: turn the chain round */
    for (child = copy->mChild; child != NULL; child = next) {
        next = child->mNext;
        child->mNext = child->mBefore;
        child->mBefore = next;
        copy->mChild = child;
    }
    return copy;
}

MantisPicture* fn_7F2E20A8(MantisPicture* picture) {
    return PictureCopy(picture, picture->mParent);
}

s32 fn_7F2E20CC(MantisPicture* picture, f32 left, f32 top, f32 width, f32 height) {
    picture->mPart.mLeft = 16.0f * left;
    picture->mPart.mTop = 16.0f * top;
    picture->mPart.mWidth = 16.0f * width;
    picture->mPart.mHeight = 16.0f * height;
    return 0;
}

#define FADE(color) \
    (color).r *= r; \
    (color).g *= g; \
    (color).b *= b; \
    (color).a *= a

void PictureFade(MantisPicture* picture, f32 r, f32 g, f32 b, f32 a) {
    s32 i;

    for (; picture != NULL; picture = picture->mNext) {
        switch (picture->mKind) {
        case kPictureLine:
            for (i = 0; i < 2; i++) {
                FADE(picture->mLine.mColors[i]);
            }
            break;
        case kPictureLines:
            for (i = 0; i < picture->mLines.mCount; i++) {
                FADE(picture->mLines.mPoints[i].mColor);
            }
            break;
        case kPictureBox:
            FADE(picture->mLine.mColors[0]);
            break;
        case kPictureTexture:
            FADE(*picture);
            break;
        case kPictureKind6:
            break;
        case kPictureTurned:
            FADE(picture->mTurned.mColor);
            break;
        case kPictureCorners:
            for (i = 0; i < 4; i++) {
                FADE(picture->mCorners.mColors[i]);
            }
            break;
        case kPictureTriangle:
            /* one too many, the game's own mistake: a triangle has three */
            for (i = 0; i < 4; i++) {
                FADE(picture->mTriangle.mColors[i]);
            }
            break;
        }
        if (picture->mChild != NULL) {
            PictureFade(picture->mChild, r, g, b, a);
        }
    }
}

void PictureSetText(MantisPicture* picture, const char* text, const LetterSizes* sizes, s32 keepsPlaces) {
    s32 step = -1;
    s32 left;
    s32 top;
    s32 letter;

    for (; picture != NULL; picture = picture->mChild) {
        letter = *text;
        if (step >= 0 && !keepsPlaces) {
            picture->mAt.x = step;
        }
        if (letter != 0) {
            if (letter >= 'a') {
                letter -= 'a';
                left = sizes->mWidth * letter;
                top = sizes->mHeight * 2;
                step = sizes->mSmall[letter];
            } else if (letter >= 'A') {
                letter -= 'A';
                left = sizes->mWidth * letter;
                top = sizes->mHeight;
                step = sizes->mCapitals[letter];
            } else {
                letter -= ' ';
                left = sizes->mWidth * letter;
                top = 0;
                step = sizes->mSigns[letter];
            }
            text++;
        } else {
            left = 0;
            top = 0;
        }
        picture->mPart.mLeft = 16.0f * left;
        picture->mPart.mTop = 16.0f * top;
    }
}

void PictureSetNumber(MantisPicture* picture, s32 number, const LetterSizes* sizes, s32 keepsPlaces) {
    MantisPicture* digit = picture;
    s32 letter;

    if (picture != NULL) {
        while (digit->mChild != NULL) {
            digit = digit->mChild;
        }
        while (digit != NULL) {
            if (digit->mKind == kPictureTexture) {
                letter = number % 10 + 16;
                number /= 10;
                if (!keepsPlaces) {
                    digit->mAt.x = sizes->mSigns[letter];
                }
                digit->mPart.mLeft = 16.0f * (sizes->mWidth * letter);
                digit->mPart.mTop = 0;
            }
            if (digit == picture) {
                break;
            }
            digit = digit->mParent;
        }
    }
}

static void PictureSetAlpha(MantisPicture* picture, u8 alpha) {
    for (; picture != NULL; picture = picture->mChild) {
        switch (picture->mKind) {
        case kPictureBox:
            picture->mLine.mColors[0].a = alpha;
            break;
        case kPictureTexture:
            picture->a = alpha;
            break;
        }
        if (picture->mNext != NULL) {
            PictureSetAlpha(picture->mNext, alpha);
        }
    }
}

void PictureSpreadAlpha(MantisPicture* picture) {
    u8 alpha;

    if (picture != NULL) {
        switch (picture->mKind) {
        default:
            return;
        case kPictureBox:
            alpha = picture->mLine.mColors[0].a;
            break;
        case kPictureTexture:
            alpha = picture->a;
            break;
        }
        PictureSetAlpha(picture->mChild, alpha);
    }
}

static void PictureSetColor(MantisPicture* picture, u8 r, u8 g, u8 b) {
    for (; picture != NULL; picture = picture->mChild) {
        switch (picture->mKind) {
        case kPictureBox:
            picture->mLine.mColors[0].r = r;
            picture->mLine.mColors[0].g = g;
            picture->mLine.mColors[0].b = b;
            break;
        case kPictureTexture:
            picture->r = r;
            picture->g = g;
            picture->b = b;
            break;
        }
        if (picture->mNext != NULL) {
            PictureSetColor(picture->mNext, r, g, b);
        }
    }
}

void PictureSpreadColor(MantisPicture* picture) {
    u8 r, g, b;

    if (picture != NULL) {
        switch (picture->mKind) {
        default:
            return;
        case kPictureBox:
            r = picture->mLine.mColors[0].r;
            g = picture->mLine.mColors[0].g;
            b = picture->mLine.mColors[0].b;
            break;
        case kPictureTexture:
            r = picture->r;
            g = picture->g;
            b = picture->b;
            break;
        }
        PictureSetColor(picture->mChild, r, g, b);
    }
}

void PictureShowChildren(MantisPicture* picture, s32 isShown) {
    MantisPicture* child;

    if (picture == NULL) {
        return;
    }
    child = picture->mChild;
    if (isShown) {
        for (; child != NULL; child = child->mNext) {
            child->mFlags &= ~kPictureUnseen;
        }
    } else {
        for (; child != NULL; child = child->mNext) {
            child->mFlags |= kPictureUnseen;
        }
    }
}
