#include "Engine/Math.h"
#include "Engine/Memory.h"
#include "Game/LayoutShapes.h"

/* The shapes of a layout: how each kind of picture is shown between two of its states, and how a layout's file is read. */

static void ShapeSetFlags(LayoutShape* shape, LayoutState* state) {
    s32 flags;

    if (state->mBlends) {
        shape->mPicture->mAlpha = state->mAlpha;
        shape->mPicture->mFlags |= 1;
    } else {
        shape->mPicture->mFlags &= ~1;
    }
    shape->mStateOrder = state->mOrder;
    fn_7F2E1578(shape->mPicture, shape->mStateOrder + shape->mOrder);
    flags = 0;
    if (state->mFlag40) {
        flags |= 0x40;
    }
    if (state->mFlag80) {
        flags |= 0x80;
    }
    shape->mPicture->mFlags |= flags;
    if (state->mIsShown) {
        shape->mPicture->mFlags &= ~kPictureUnseen;
    } else {
        shape->mPicture->mFlags |= kPictureUnseen;
    }
}

#define BETWEEN(a, b) ((a) + (s32)(part * ((b) - (a)) + 0.5f))

static void PointColor(GXColor* to, LayoutPoint* from, LayoutPoint* goal, f32 part) {
    if (!from->mHasColor && !goal->mHasColor) {
        *(u32*)to = 0x80808080;
    } else if (!goal->mHasColor) {
        to->r = from->r;
        to->g = from->g;
        to->b = from->b;
        to->a = from->a;
    } else if (!from->mHasColor || part >= 1.0f) {
        from->r = to->r = goal->r;
        from->g = to->g = goal->g;
        from->b = to->b = goal->b;
        from->a = to->a = goal->a;
        from->mHasColor = 1;
    } else {
        to->r = BETWEEN(from->r, goal->r);
        to->g = BETWEEN(from->g, goal->g);
        to->b = BETWEEN(from->b, goal->b);
        to->a = BETWEEN(from->a, goal->a);
    }
}

static void PointPlace(Pair* to, LayoutPoint* from, LayoutPoint* goal, f32 part) {
    if (!from->mHasPlace && !goal->mHasPlace) {
        to->x = to->y = 0.0f;
    }
    if (!goal->mHasPlace) {
        to->x = from->mPlace.x;
        to->y = from->mPlace.y;
    } else if (part >= 1.0f || !from->mHasPlace) {
        from->mPlace.x = to->x = goal->mPlace.x;
        from->mPlace.y = to->y = goal->mPlace.y;
        from->mHasPlace = 1;
    } else {
        to->x = from->mPlace.x + part * (goal->mPlace.x - from->mPlace.x);
        to->y = from->mPlace.y + part * (goal->mPlace.y - from->mPlace.y);
    }
}

static s32 ShapeSetScale(LayoutShape* shape, s32 from, s32 to, f32 part) {
    LayoutState* goal = &shape->mStates[to];
    LayoutState* state = &shape->mStates[from];
    f32 scale = state->mScale + part * (goal->mScale - state->mScale);

    shape->mScale = scale;
    shape->mPicture->x20_ = scale;
    return 0;
}

static s32 ShowPoint(LayoutShape* shape, s32 from, s32 to, f32 part) {
    LayoutState* goal = &shape->mStates[to];
    Pair place;

    PointPlace(&place, shape->mPoints, goal->mPoints, part);
    fn_7F2E19C4(shape->mPicture, &place);
    ShapeSetScale(shape, from, to, part);
    ShapeSetFlags(shape, goal);
    return 0;
}

static s32 ShowDot(LayoutShape* shape, s32 from, s32 to, f32 part) {
    LayoutState* goal = &shape->mStates[to];
    Pair place;
    GXColor color;

    PointPlace(&place, shape->mPoints, goal->mPoints, part);
    PicturePointPlace(shape->mPicture, &place);
    PointColor(&color, shape->mPoints, goal->mPoints, part);
    PicturePointColor(shape->mPicture, color.r, color.g, color.b, color.a);
    ShapeSetScale(shape, from, to, part);
    ShapeSetFlags(shape, goal);
    return 0;
}

static s32 ShowLine(LayoutShape* shape, s32 from, s32 to, f32 part) {
    LayoutState* goal = &shape->mStates[to];
    Pair ends[2];
    GXColor color;
    s32 i;

    for (i = 0; i < 2; i++) {
        PointPlace(&ends[i], &shape->mPoints[i], &goal->mPoints[i], part);
        PointColor(&color, &shape->mPoints[i], &goal->mPoints[i], part);
        fn_7F2E1B58(shape->mPicture, i, color.r, color.g, color.b, color.a);
    }
    fn_7F2E1B1C(shape->mPicture, &ends[0], &ends[1]);
    ShapeSetScale(shape, from, to, part);
    ShapeSetFlags(shape, goal);
    return 0;
}

static s32 ShowLines(LayoutShape* shape, s32 from, s32 to, f32 part) {
    LayoutState* goal = &shape->mStates[to];
    Pair place;
    GXColor color;
    s32 i;

    for (i = 0; i < shape->mPointCount; i++) {
        PointPlace(&place, &shape->mPoints[i], &goal->mPoints[i], part);
        PointColor(&color, &shape->mPoints[i], &goal->mPoints[i], part);
        PictureLinesColor(shape->mPicture, i, color.r, color.g, color.b, color.a);
        PictureLinesPlace(shape->mPicture, i, 1, &place);
    }
    ShapeSetScale(shape, from, to, part);
    ShapeSetFlags(shape, goal);
    return 0;
}

static s32 ShowBox(LayoutShape* shape, s32 from, s32 to, f32 part) {
    LayoutState* goal = &shape->mStates[to];
    PairBox box;
    GXColor color;

    PointColor(&color, shape->mPoints, goal->mPoints, part);
    PointPlace(&box.mFrom, &shape->mPoints[0], &goal->mPoints[0], part);
    PointPlace(&box.mTo, &shape->mPoints[1], &goal->mPoints[1], part);
    fn_7F2E1C6C(shape->mPicture, &box);
    fn_7F2E1CA8(shape->mPicture, color.r, color.g, color.b, color.a);
    ShapeSetScale(shape, from, to, part);
    ShapeSetFlags(shape, goal);
    return 0;
}

/* the texture, and the part of it that is seen */
static s32 ShapeSetTexture(LayoutShape* shape, s32 from, s32 to, f32 part) {
    LayoutState* state = &shape->mStates[from];
    LayoutState* goal = &shape->mStates[to];
    f32 left, top, across, down;
    MantisPicture* picture;

    if (goal->mTexture >= 0 && (goal->mTexture != shape->mTexture || goal->mSet != shape->mSet)) {
        fn_7F2E3F94(shape->mPicture, goal->mTexture, goal->mSet);
        shape->mTexture = goal->mTexture;
        shape->mSet = goal->mSet;
        shape->mWhole.mLeft = shape->mPicture->mWhole.mLeft;
        shape->mWhole.mTop = shape->mPicture->mWhole.mTop;
        shape->mWhole.mWidth = shape->mPicture->mWhole.mWidth;
        shape->mWhole.mHeight = shape->mPicture->mWhole.mHeight;
    }
    if (shape->mTexture < 0) {
        return 0;
    }
    if (state->mTexture < 0) {
        left = goal->mLeft;
        top = goal->mTop;
        across = goal->mAcross;
        down = goal->mDown;
    } else {
        left = state->mLeft + part * (goal->mLeft - state->mLeft);
        top = state->mTop + part * (goal->mTop - state->mTop);
        across = state->mAcross + part * (goal->mAcross - state->mAcross);
        down = state->mDown + part * (goal->mDown - state->mDown);
    }
    picture = shape->mPicture;
    picture->mPart.mLeft = shape->mWhole.mLeft + shape->mWhole.mWidth * left;
    picture->mPart.mTop = shape->mWhole.mTop + shape->mWhole.mHeight * top;
    picture->mPart.mWidth = shape->mWhole.mWidth * across;
    picture->mPart.mHeight = shape->mWhole.mHeight * down;
    return 0;
}

static s32 ShowTexture(LayoutShape* shape, s32 from, s32 to, f32 part) {
    LayoutState* goal = &shape->mStates[to];
    Pair place;
    GXColor color;

    PointPlace(&place, shape->mPoints, goal->mPoints, part);
    PointColor(&color, shape->mPoints, goal->mPoints, part);
    fn_7F2E1CD4(shape->mPicture, &place);
    shape->mPicture->r = color.r;
    shape->mPicture->g = color.g;
    shape->mPicture->b = color.b;
    shape->mPicture->a = color.a;
    ShapeSetScale(shape, from, to, part);
    ShapeSetFlags(shape, goal);
    ShapeSetTexture(shape, from, to, part);
    fn_7F2E1D00(shape->mPicture, shape->mWidth + part * (goal->mWidth - shape->mWidth), shape->mHeight + part * (goal->mHeight - shape->mHeight));
    if (part >= 1.0f) {
        shape->mWidth = goal->mWidth;
        shape->mHeight = goal->mHeight;
    }
    return 0;
}

static s32 ShowTextureBox(LayoutShape* shape, s32 from, s32 to, f32 part) {
    LayoutState* goal = &shape->mStates[to];
    PairBox box;
    GXColor color;

    PointPlace(&box.mFrom, &shape->mPoints[0], &goal->mPoints[0], part);
    PointPlace(&box.mTo, &shape->mPoints[1], &goal->mPoints[1], part);
    PictureSixPlace(shape->mPicture, &box);
    PointColor(&color, shape->mPoints, goal->mPoints, part);
    shape->mPicture->mSix.mColor.r = color.r;
    shape->mPicture->mSix.mColor.g = color.g;
    shape->mPicture->mSix.mColor.b = color.b;
    shape->mPicture->mSix.mColor.a = color.a;
    ShapeSetScale(shape, from, to, part);
    ShapeSetFlags(shape, goal);
    ShapeSetTexture(shape, from, to, part);
    return 0;
}

static s32 ShowTurned(LayoutShape* shape, s32 from, s32 to, f32 part) {
    LayoutState* state = &shape->mStates[from];
    LayoutState* goal = &shape->mStates[to];
    Pair place;
    GXColor color;
    f32 angle, goalAngle, turn;

    PointPlace(&place, shape->mPoints, goal->mPoints, part);
    PointColor(&color, shape->mPoints, goal->mPoints, part);
    PictureTurnedPlace(shape->mPicture, &place);
    shape->mPicture->mTurned.mColor.r = color.r;
    shape->mPicture->mTurned.mColor.g = color.g;
    shape->mPicture->mTurned.mColor.b = color.b;
    shape->mPicture->mTurned.mColor.a = color.a;
    ShapeSetScale(shape, from, to, part);
    ShapeSetFlags(shape, goal);
    ShapeSetTexture(shape, from, to, part);
    PictureTurnedSize(shape->mPicture, shape->mWidth + part * (goal->mWidth - shape->mWidth), shape->mHeight + part * (goal->mHeight - shape->mHeight));
    if (part >= 1.0f) {
        shape->mWidth = goal->mWidth;
        shape->mHeight = goal->mHeight;
    }
    angle = state->mAngle;
    goalAngle = goal->mAngle;
    if (shape->mTurnsFar == 0) {
        turn = goalAngle - angle;
        if (turn < 0.0f) {
            turn += 4096.0f;
        }
        angle += turn * part;
    } else {
        turn = angle - goalAngle;
        if (turn < 0.0f) {
            turn += 4096.0f;
        }
        angle -= turn * part;
    }
    shape->mPicture->mTurned.mAngle = 2.0f * (3.1415927f * angle) / 4096.0f;
    place.x = state->mMiddleX + part * (goal->mMiddleX - state->mMiddleX);
    place.y = state->mMiddleY + part * (goal->mMiddleY - state->mMiddleY);
    PictureTurnedMiddle(shape->mPicture, &place);
    return 0;
}

static s32 ShowCorners(LayoutShape* shape, s32 from, s32 to, f32 part) {
    LayoutState* goal = &shape->mStates[to];
    Pair corners[4];
    GXColor color;
    s32 i;

    for (i = 0; i < 4; i++) {
        PointPlace(&corners[i], &shape->mPoints[i], &goal->mPoints[i], part);
        PointColor(&color, &shape->mPoints[i], &goal->mPoints[i], part);
        fn_7F2E1E54(shape->mPicture, i, color.r, color.g, color.b, color.a);
    }
    fn_7F2E1E08(shape->mPicture, corners);
    ShapeSetScale(shape, from, to, part);
    ShapeSetFlags(shape, goal);
    ShapeSetTexture(shape, from, to, part);
    return 0;
}

static s32 ShowTriangle(LayoutShape* shape, s32 from, s32 to, f32 part) {
    LayoutState* goal = &shape->mStates[to];
    Pair corners[3];
    GXColor color;
    s32 i;

    for (i = 0; i < 3; i++) {
        PointPlace(&corners[i], &shape->mPoints[i], &goal->mPoints[i], part);
        PointColor(&color, &shape->mPoints[i], &goal->mPoints[i], part);
        PictureTriangleColor(shape->mPicture, i, color.r, color.g, color.b, color.a);
    }
    PictureTrianglePlace(shape->mPicture, corners);
    ShapeSetScale(shape, from, to, part);
    ShapeSetFlags(shape, goal);
    ShapeSetTexture(shape, from, to, part);
    return 0;
}

/* by the kind in the file: the kind of picture, how many points it has (-1: the file tells) and what shows it */
static const s32 kPictureKinds[10] = {
    kPicturePlace, kPicturePoint, kPictureLine, kPictureLines, kPictureBox, kPictureTexture, kPictureKind6, kPictureTurned, kPictureCorners,
    kPictureTriangle
};
static const s32 kPointCounts[10] = {1, 1, 2, -1, 2, 1, 2, 1, 4, 3};
static s32 (*sShow[10])(LayoutShape* shape, s32 from, s32 to, f32 part) = {
    ShowPoint, ShowDot, ShowLine, ShowLines, ShowBox, ShowTexture, ShowTextureBox, ShowTurned, ShowCorners, ShowTriangle
};

static void ShapeClear(LayoutShape* shape) {
    shape->x04_ = 0xFFFF;
    shape->mPicture = NULL;
    shape->mPointCount = 0;
    shape->mPoints = NULL;
    shape->mTexture = -1;
    shape->mSet = -1;
    shape->mWhole.mLeft = 0;
    shape->mWhole.mTop = 0;
    shape->mWhole.mWidth = 0;
    shape->mWhole.mHeight = 0;
    shape->mWidth = 0.0f;
    shape->mHeight = 0.0f;
    shape->mState = -1;
    shape->mStateCount = 0;
    shape->mStates = NULL;
    shape->mShow = NULL;
    shape->mScale = 1.0f;
}

static LayoutData* ReadShapes(LayoutData* layout, s32* file, s32 order) {
    LayoutShape* shape;
    s32* at;
    s32 count, i, points;
    LayoutShape* shapes;
    s32 isNew, k, parent, kind;

    at = file;
    count = *at++;
    shapes = GV_AllocMemory(count * sizeof(LayoutShape));
    if (shapes == NULL) {
        return NULL;
    }
    isNew = (layout->mVersion[1] << 16) + (layout->mVersion[2] << 8) + layout->mVersion[3] >= 0x100;
    for (i = 0; i < count; i++) {
        shape = &shapes[i];
        ShapeClear(&shapes[i]);
        shape->mName = -1;
        if (isNew) {
            shape->mName = *at++;
        }
        shape->x04_ = ((s16*)at)[0];
        parent = ((s16*)at)[1];
        kind = ((s8*)at)[4];
        points = ((s8*)at)[5];
        at += 2;
        if (isNew) {
            at++;
        }
        shape->mOrder = layout->mOrder;
        shape->mStateOrder = 0;
        shape->mPicture = fn_7F2E17D4(kPictureKinds[kind], order, parent < 0 ? NULL : shapes[parent].mPicture);
        if (shape->mPicture == NULL) {
            for (k = i - 1; k >= 0; k--) {
                fn_7F2E18D4(shapes[k].mPicture);
                GV_FreeMemory(shapes[k].mPoints);
            }
            GV_FreeMemory(shapes);
            return NULL;
        }
        fn_7F2E1578(shape->mPicture, layout->mOrder);
        shape->mPicture->mFlags |= kPictureUnseen;
        shape->mShow = sShow[kind];
        if (kPictureKinds[kind] == kPictureLines) {
            PictureLinesCount(shape->mPicture, points);
        } else {
            points = kPointCounts[kind];
        }
        shape->mPointCount = points;
        shape->mPoints = GV_AllocMemory(points * sizeof(LayoutPoint));
        if (shape->mPoints == NULL) {
            fn_7F2E18D4(shapes[i].mPicture);
            for (k = i - 1; k >= 0; k--) {
                fn_7F2E18D4(shapes[k].mPicture);
                GV_FreeMemory(shapes[k].mPoints);
            }
            GV_FreeMemory(shapes);
            return NULL;
        }
        for (k = 0; k < points; k++) {
            shape->mPoints[k].mHasPlace = 0;
            shape->mPoints[k].mHasColor = 0;
        }
        shape->mStateCount = 0;
        shape->mStates = NULL;
    }
    layout->mShapeCount = count;
    layout->mShapes = shapes;
    return layout;
}

/* A state is a list of words. The highest four bits say what comes, 0: the end; most have more in the words that follow. */
enum {
    kStateFlags = 0x10000000, kStateTexture = 0x20000000, kStatePlaces = 0x30000000, kStateColors = 0x40000000, kStateSize = 0x50000000,
    kStateCorner = 0x60000000, kStateExtent = 0x70000000, kStateAlpha = 0x80000000, kStateOrder = 0x90000000, kStateMiddle = 0xA0000000,
    kStateAngle = 0xB0000000, kStateScale = 0xC0000000, kStateCornerOf = 0xD0000000, kStateExtentOf = 0xE0000000
};

/* two numbers in the next word */
#define READ_PAIR()                 \
    {                               \
        u16 first = ((u16*)at)[0];  \
        u16 second = ((u16*)at)[1]; \
                                    \
        at++;                       \
        x = HalfToFloat(first);     \
        y = HalfToFloat(second);    \
    }

/* the states in the file: words of any number (the size here is a guess, no list needs to be as long) */
typedef struct LayoutStateList {
    s32 mCount;                     /* 0x0 */
    s32 mWords[255];                /* 0x4  the shape and how many states, then these; or -1 and a set of textures */
} LayoutStateList;

static LayoutData* ReadStates(LayoutData* layout, LayoutStateList* file) {
    s32* at;
    LayoutState* states;
    s32 count, i, k, stateCount, set, pointCount;
    LayoutState* state;
    s32 word, which, n;
    u32 all, above1, below1, above2, below2;
    f32 x, y;

    at = (s32*)file;
    count = *at++;
    set = -1;
    for (i = 0; i < count; i++) {
        which = ((s16*)at)[0];
        stateCount = ((s16*)at)[1];
        at++;
        if (which < 0 && stateCount < 0) {
            set = fn_7F2E425C(*at++ & 0xFFFFFF);
            if (set >= 0 && layout->mSetCount < kLayoutSets) {
                layout->mSets[layout->mSetCount] = set;
                layout->mSetCount++;
            }
            continue;
        }
        pointCount = layout->mShapes[which].mPointCount;
        states = GV_AllocMemory(stateCount * sizeof(LayoutState));
        if (states == NULL) {
            layout->mShapes[which].mStateCount = 0;
            layout->mShapes[which].mStates = NULL;
            return NULL;
        }
        for (k = 0; k < stateCount; k++) {
            state = &states[k];
            state->mPoints = GV_AllocMemory(pointCount * sizeof(LayoutPoint));
            if (state->mPoints == NULL) {
                for (n = 0; n < k; n++) {
                    GV_FreeMemory(states[n].mPoints);
                }
                GV_FreeMemory(states);
                layout->mShapes[which].mStateCount = 0;
                layout->mShapes[which].mStates = NULL;
                return NULL;
            }
            for (n = 0; n < pointCount; n++) {
                state->mPoints[n].mHasPlace = 0;
                state->mPoints[n].mHasColor = 0;
            }
            state->mName = *at++;
            state->mTexture = -1;
            state->mSet = -1;
            state->mBlends = 0;
            state->mAlpha = 0;
            state->mLeft = -1.0f;
            state->mTop = -1.0f;
            state->mAcross = -1.0f;
            state->mDown = -1.0f;
            state->mScale = 1.0f;
            state->mOrder = 0;
            while (word = *at++, word & 0xF0000000) {
                switch ((s32)(word & 0xF0000000)) {
                case kStateFlags:
                    state->mIsShown = (s8)(word & 1);
                    state->mFlag40 = (s8)((word >> 1) & 1);
                    state->mFlag80 = (s8)((word >> 2) & 1);
                    break;
                case kStateTexture:
                    state->mTexture = word & 0xFFFFFF;
                    state->mSet = set;
                    if (state->mLeft < 0.0f) {
                        state->mLeft = state->mTop = 0.0f;
                    }
                    if (state->mAcross < 0.0f) {
                        state->mAcross = state->mDown = 1.0f;
                    }
                    break;
                case kStatePlaces: {
                    s32 start = word & 0xFF;
                    s32 left = (word >> 8) & 0xFF;
                    s32 n;

                    for (n = 0; n < left; n++) {
                        READ_PAIR()
                        state->mPoints[start + n].mPlace.x = x;
                        state->mPoints[start + n].mPlace.y = y;
                        state->mPoints[start + n].mHasPlace = 1;
                    }
                    break;
                }
                case kStateColors: {
                    s32 start = word & 0xFF;
                    s32 left = (word >> 8) & 0xFF;
                    s32 n;
                    u32 color;

                    for (n = 0; n < left; n++) {
                        color = *at++;
                        state->mPoints[start + n].r = color >> 24;
                        state->mPoints[start + n].g = color >> 16;
                        state->mPoints[start + n].b = color >> 8;
                        state->mPoints[start + n].a = color;
                        state->mPoints[start + n].mHasColor = 1;
                    }
                    break;
                }
                case kStateSize:
                    READ_PAIR()
                    state->mWidth = x;
                    state->mHeight = y;
                    break;
                case kStateCorner:
                    READ_PAIR()
                    state->mLeft = x;
                    state->mTop = y;
                    break;
                case kStateExtent:
                    READ_PAIR()
                    state->mAcross = x;
                    state->mDown = y;
                    break;
                case kStateAlpha:
                    state->mBlends = 1;
                    state->mAlpha = (word & 0xFFFF) | ((word & 0xFF0000) << 16);
                    break;
                case kStateOrder:
                    state->mOrder = word & 7;
                    break;
                case kStateMiddle: {
                    u16 first = ((u16*)at)[0];
                    u16 second = ((u16*)at)[1];

                    at++;
                    state->mMiddleX = HalfToFloat(first);
                    state->mMiddleY = HalfToFloat(second);
                    break;
                }
                case kStateAngle:
                    state->mAngle = HalfToFloat(word);
                    break;
                case kStateScale:
                    state->mScale = HalfToFloat(word);
                    break;
                case kStateCornerOf:
                    above1 = (word >> 16) & 0xFFF;
                    below1 = word & 0xFFF;
                    all = *at++;
                    above2 = (all >> 16) & 0xFFF;
                    below2 = all & 0xFFF;
                    state->mLeft = (f32)above1 / (f32)below1;
                    state->mTop = (f32)above2 / (f32)below2;
                    break;
                case kStateExtentOf:
                    above1 = (word >> 16) & 0xFFF;
                    below1 = word & 0xFFF;
                    all = *at++;
                    above2 = (all >> 16) & 0xFFF;
                    below2 = all & 0xFFF;
                    state->mAcross = (f32)above1 / (f32)below1;
                    state->mDown = (f32)above2 / (f32)below2;
                    break;
                }
            }
        }
        layout->mShapes[which].mStateCount = stateCount;
        layout->mShapes[which].mStates = states;
    }
    return layout;
}

static LayoutData* ReadMoves(LayoutData* layout, s32* file) {
    s32* at;
    LayoutMove* moves;
    LayoutMove* move;
    s32 count, i, k;
    u32 kind;
    LayoutTrack* track;

    at = file;
    count = *at++;
    moves = GV_AllocMemory(count * sizeof(LayoutMove));
    if (moves == NULL) {
        layout->mMoveCount = 0;
        layout->mMoves = NULL;
        return NULL;
    }
    for (i = 0; i < count; i++) {
        move = &moves[i];
        move->mName = *at++;
        move->mTrackCount = *at++;
        move->mTracks = GV_AllocMemory(move->mTrackCount * sizeof(LayoutTrack));
        if (move->mTracks == NULL) {
            for (k = 0; k < i; k++) {
                GV_FreeMemory(moves[k].mTracks);
            }
            GV_FreeMemory(moves);
            layout->mMoveCount = 0;
            layout->mMoves = NULL;
            return NULL;
        }
        for (k = 0; k < move->mTrackCount; k++) {
            s32 which = *(s16*)at;

            at++;
            track = &move->mTracks[k];
            track->mShape = &layout->mShapes[which];
            track->mStart = at;
            track->mAt = 0;
            track->mWord = 0;
            track->mTo = -1;
            track->mFrom = -1;
            track->mTime = 0;
            track->mLength = 0;
            do {
                kind = *at++ & 0xF0000000;
                switch ((s32)kind) {
                case 0x10000000:
                case 0xC0000000:
                    at++;
                    break;
                }
            } while (kind != 0);
        }
    }
    layout->mMoves = moves;
    layout->mMoveCount = count;
    return layout;
}

LayoutData* fn_7F2E7510(LayoutData* layout, s32 flags) {
    s32 i;

    if (layout == NULL) {
        return NULL;
    }
    for (i = 0; i < layout->mShapeCount; i++) {
        layout->mShapes[i].mPicture->mFlags |= flags;
    }
    layout->mFlags = flags;
    return layout;
}

LayoutData* fn_7F2E7560(LayoutData* layout, s32 flags) {
    s32 i;

    if (layout == NULL) {
        return NULL;
    }
    for (i = 0; i < layout->mShapeCount; i++) {
        layout->mShapes[i].mPicture->mFlags &= ~flags;
    }
    layout->mFlags = 0;
    return layout;
}

LayoutData* fn_7F2E75B8(LayoutFile* file, s32 kind, s32 order, s32 flags) {
    LayoutData* layout = GV_AllocMemory(sizeof(LayoutData));
    s32* shapes;
    s32* states;
    s32* moves;
    s32* at;

    if (layout == NULL) {
        return NULL;
    }
    layout->mShapeCount = 0;
    layout->mShapes = NULL;
    layout->mMoveCount = 0;
    layout->mMoves = NULL;
    layout->mSetCount = 0;
    at = (s32*)file;
    *(s32*)layout->mVersion = *at++;
    layout->mOrder = order;
    shapes = (s32*)((u8*)file + *at++);
    states = (s32*)((u8*)file + *at++);
    moves = (s32*)((u8*)file + *at++);
    if (ReadShapes(layout, shapes, kind) == NULL) {
        fn_7F2E76B8(layout);
        return NULL;
    }
    if (ReadStates(layout, (LayoutStateList*)states) == NULL) {
        fn_7F2E76B8(layout);
        return NULL;
    }
    if (ReadMoves(layout, moves) == NULL) {
        fn_7F2E76B8(layout);
        return NULL;
    }
    fn_7F2E7510(layout, flags);
    return layout;
}

void fn_7F2E76B8(LayoutData* layout) {
    s32 i, k;
    LayoutShape* shape;

    for (i = 0; i < layout->mMoveCount; i++) {
        GV_FreeMemory(layout->mMoves[i].mTracks);
    }
    if (layout->mMoves != NULL) {
        GV_FreeMemory(layout->mMoves);
    }
    for (i = 0; i < layout->mSetCount; i++) {
        fn_7F2E4330(layout->mSets[i]);
    }
    for (i = layout->mShapeCount - 1; i >= 0; i--) {
        shape = &layout->mShapes[i];
        fn_7F2E18D4(shape->mPicture);
        GV_FreeMemory(shape->mPoints);
        for (k = 0; k < shape->mStateCount; k++) {
            GV_FreeMemory(shape->mStates[k].mPoints);
        }
        if (shape->mStates != NULL) {
            GV_FreeMemory(shape->mStates);
        }
    }
    if (layout->mShapes != NULL) {
        GV_FreeMemory(layout->mShapes);
    }
    GV_FreeMemory(layout);
}

LayoutShape* fn_7F2E77DC(LayoutData* layout, s32 name) {
    LayoutShape* shape;
    s32 i;

    for (i = 0; i < layout->mShapeCount; i++) {
        shape = &layout->mShapes[i];
        if (name == shape->mName) {
            return shape;
        }
    }
    return NULL;
}

MantisPicture* fn_7F2E781C(LayoutData* layout, s32 name) {
    LayoutShape* shape = fn_7F2E77DC(layout, name);

    if (shape == NULL) {
        return NULL;
    }
    return shape->mPicture;
}

void fn_7F2E788C(void* data, MantisPicture* picture, void (*each)(void* data, MantisPicture* picture)) {
    MantisPicture* child;

    each(data, picture);
    for (child = picture->mChild; child != NULL; child = child->mNext) {
        fn_7F2E788C(data, child, each);
    }
}
