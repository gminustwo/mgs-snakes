#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Game/GlassDust.h"
#include "Game/GlassPane.h"
#include "Game/JeepSnake.h"
#include "Game/MantisThing.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

/* What happens to a pane of glass when something hits it (Game/GlassPane.h): which pieces go, and the ragged edges they leave. */

enum { kEdgePoints = 15, kFacePoints = 16 };
enum { kPieceWhole, kPieceBare, kPieceFalls, kPieceGone };

extern s32 lbl_80581490;            /* gFrames at the last sound of a blast */

#define kHidden (kPrimHidden | kPrimHidden << 1)

/* The other buffer gets the shown one's points and alphas, and is shown. */
static void PrimCopyBuffer(Prim* prim, s32 count) {
    PrimVertex* from;
    PrimVertex* to;
    Vec4* fromPoints;
    Vec4* toPoints;

    from = prim->mVertices[prim->mBuffer];
    fromPoints = prim->mPoints[prim->mBuffer];
    prim->mBuffer ^= 1;
    to = prim->mVertices[prim->mBuffer];
    toPoints = prim->mPoints[prim->mBuffer];
    while (--count >= 0) {
        to->a = from->a;
        from++;
        to++;
        *toPoints++ = *fromPoints++;
    }
}

void fn_7F326344(GlassPane* self) {
    PrimCopyBuffer(self->mEdges, self->mPieceCount * (2 * kEdgePoints));
    PrimCopyBuffer(self->mFaces, self->mPieceCount * kFacePoints);
    self->x1d2_--;
}

/* From now on the pieces are drawn instead of the whole pane. */
static void GlassShowPieces(GlassPane* self) {
    self->mWhole->mFlags |= kHidden;
    self->mEdges->mFlags &= ~kHidden;
    self->mFaces->mFlags &= ~kHidden;
    if (self->mBrokenTexture != NULL) {
        self->mEdges->mFlags |= kPrimHidden << 1;
        self->mFaces->mFlags |= kPrimHidden << 1;
        self->mBroken->mFlags &= ~kPrimHidden;
    }
    if (self->mMarks != NULL) {
        ActorEndIfAlive(self->mMarks);
        self->mMarks = NULL;
    }
}

static s32 GlassPiecesLeft(GlassPane* self) {
    s32 left = 0;
    GlassPiece* piece = self->mPieces;
    s32 i;

    for (i = 0; i < self->mPieceCount; i++, piece++) {
        if (piece->mState < kPieceGone) {
            left++;
        }
    }
    return left;
}

/* After every hit: scripts, the noise, and the attack's own function. */
static void GlassTellHit(GlassPane* self, Target* attack, Target* target, Vec4* at) {
    if (self->x2c_ != 0) {
        ScriptCall(self->x2c_, NULL);
    }
    if (GlassPiecesLeft(self) == 0) {
        if (self->x30_ != 0) {
            ScriptCall(self->x30_, NULL);
            self->x30_ = 0;
        }
        self->mWhole->mFlags |= kHidden;
        self->mEdges->mFlags |= kHidden;
        self->mFaces->mFlags |= kHidden;
        self->mTarget.mFlags |= kTargetOff;
    }
    NoiseMake(6, at, self->mMap);
    if (self->mSpot.mValue & 0x10000001) {
        self->mSpot.mPosition = *at;
        self->mSpot.mValue = 4;
    }
    if (attack != NULL && target != NULL) {
        attack->x80_ = target->x80_;
        attack->mHit |= attack->mFlags & kTargetKinds;
        if (attack->mFunc != NULL) {
            attack->mFunc(attack, target, attack->mData);
        }
    }
}

/* Twice the area of a triangle, seen along z: above 0 one way round, below 0 the other. */
static f32 TriangleSide(Vec4* a, Vec4* b, Vec4* c) {
    return (a->x - b->x) * (c->y - b->y) - (a->y - b->y) * (c->x - b->x);
}

static s32 TriangleHolds(Vec4* at, Vec4* a, Vec4* b, Vec4* c) {
    f32 ab = TriangleSide(a, b, at);
    f32 bc = TriangleSide(b, c, at);
    f32 ca = TriangleSide(c, a, at);

    if ((ab > 0.0f && bc > 0.0f && ca > 0.0f) || (ab < 0.0f && bc < 0.0f && ca < 0.0f)) {
        return 1;
    }
    return 0;
}

/* 1: a line from a point goes through the piece, forwards or backwards */
static s32 GlassLineMeets(Vec4* from, Vec4* way, GlassPiece* piece) {
    Vec4 side1, side2, normal;
    f32 along;

    PSVEC4Subtract(piece->mCorners[0], piece->mCorners[1], &side1);
    PSVEC4Subtract(piece->mCorners[1], piece->mCorners[2], &side2);
    fn_7F1156FC(&normal, &side1, &side2);
    along = PSVECDotProduct(&normal, way);
    if (0.0f == along) {
        return 0;
    }
    PSVEC4Subtract(piece->mCorners[0], from, &side1);
    PSVEC4Scale(way, &side1, PSVECDotProduct(&side1, &normal) / along);
    PSVEC4Add(&side1, from, &side1);
    return TriangleHolds(&side1, piece->mCorners[0], piece->mCorners[1], piece->mCorners[2]);
}

/* 1: a point is nearer to the piece's middle than one of its corners is */
static s32 GlassPieceIsNear(Vec4* at, GlassPiece* piece) {
    Vec4 middle, toCorner, toPoint;
    f32 distance;

    PSVEC4Add(piece->mCorners[0], piece->mCorners[1], &middle);
    PSVEC4Add(&middle, piece->mCorners[2], &middle);
    PSVEC4Scale(&middle, &middle, 0.33333334f);
    PSVEC4Subtract(&middle, at, &toPoint);
    PSVEC4Subtract(&middle, piece->mCorners[1], &toCorner);
    distance = PSVECDotProduct(&toPoint, &toPoint);
    return PSVECDotProduct(&toCorner, &toCorner) > distance;
}

static void VerticesSetAlpha(s32 count, PrimVertex* vertex, s32 alpha) {
    while (--count >= 0) {
        vertex->a = alpha;
        vertex++;
    }
}

static void PointsClear(s32 count, Vec4* point) {
    while (--count >= 0) {
        *point++ = lbl_7F493220;
    }
}

/* The neighbor on one side has gone: that side gets a ragged edge. The strip goes from the side to the corner across it. */
static void GlassMakeEdge(GlassPane* self, GlassPiece* piece, GlassPiece* gone) {
    Vec4 at, toMiddle;
    Vec4* from;
    Vec4* to;
    Vec4* across;
    Vec4* place;
    s32 i;
    Vec4* front;
    Vec4* back;
    Vec4* face;
    PrimVertex* frontVertex;
    PrimVertex* backVertex;
    Texture* texture;
    f32 ragged, width, height, side, length, u, v;
    s32 isFirst;

    texture = self->mEdgeTexture;
    front = piece->mFrontPoints;
    back = piece->mBackPoints;
    face = piece->mFacePoints;
    frontVertex = piece->mFrontVertices;
    backVertex = piece->mBackVertices;
    width = self->mModel->mLevel->mParts->mMax.x - self->mModel->mLevel->mParts->mMin.x;
    height = self->mModel->mLevel->mParts->mMax.y - self->mModel->mLevel->mParts->mMin.y;
    if (piece->mNeighbors[0] == gone) {
        from = piece->mCorners[0];
        to = piece->mCorners[1];
        across = piece->mCorners[2];
    } else if (piece->mNeighbors[1] == gone) {
        from = piece->mCorners[1];
        to = piece->mCorners[2];
        across = piece->mCorners[0];
    } else {
        from = piece->mCorners[2];
        to = piece->mCorners[0];
        across = piece->mCorners[1];
    }
    side = -TriangleSide(from, to, across);
    PSVEC4Subtract(to, from, &at);
    ragged = 0.1f * sqrtf(PSVECDotProduct(&at, &at));
    for (i = 0; i < kEdgePoints; i++) {
        if (i == kEdgePoints - 1) {
            place = to;
        } else if (i & 1) {
            place = across;
        } else if (i == 0) {
            place = from;
        } else {
            PSVEC4Subtract(to, from, &at);
            PSVEC4Scale(&at, &at, i / 15.0f);
            PSVEC4Add(&at, from, &at);
            PSVEC4Subtract(across, &at, &toMiddle);
            length = sqrtf(toMiddle.x * toMiddle.x + toMiddle.y * toMiddle.y);
            PSVEC4Scale(&toMiddle, &toMiddle, ragged * RandomBothWays() / length);
            PSVEC4Add(&at, &toMiddle, &at);
            at.w = 1.0f;
            place = &at;
        }
        MatrixApply(&self->mMatrix, place, front);
        if (JeepSnakeIsThere()) {
            front->x -= self->mEdges->mMatrix.mRow[0].w;
            front->y -= self->mEdges->mMatrix.mRow[1].w;
            front->z -= self->mEdges->mMatrix.mRow[2].w;
        }
        u = texture->mScaleU * ((place->x - self->mModel->mLevel->mParts->mMin.x) / width) + texture->mU;
        v = texture->mScaleV * ((place->y - self->mModel->mLevel->mParts->mMin.y) / height) + texture->mV;
        u = u < 0.0f ? 0.0f : u;
        u = u > 1.0f ? 1.0f : u;
        v = v < 0.0f ? 0.0f : v;
        v = v > 1.0f ? 1.0f : v;
        frontVertex->u = 4096.0f * u;
        frontVertex->v = 4096.0f * v;
        backVertex->u = frontVertex->u;
        backVertex->v = frontVertex->v;
        isFirst = !i;
        frontVertex->mFlags = isFirst || (i & 1) ? 0x8FFF : side < 0.0f ? 0 : 0x20;
        backVertex->mFlags = isFirst || (i & 1) ? 0x8FFF : side < 0.0f ? 0x20 : 0;
        PSVEC4Scale(&self->mMatrix.mRow[2], &at, self->mThickness);
        PSVEC4Subtract(front, &at, back);
        PSVEC4Add(front, &at, front);
        front->w = 1.0f;
        back->w = 1.0f;
        if (!(i & 1)) {
            face[0] = *back;
            face[1] = *front;
            face += 2;
        }
        front++;
        back++;
        frontVertex++;
        backVertex++;
    }
    VerticesSetAlpha(kFacePoints, piece->mFaceVertices, 120);
    piece->mState = kPieceBare;
}

static void GlassDropDust(GlassPane* self, GlassPiece* piece, Vec4* at, Vec4* way, s32 sound, s32 count);

static void GlassSetState(GlassPane* self, GlassPiece* piece, GlassPiece* cause, s32 state) {
    switch (state) {
    case kPieceBare:
        GlassMakeEdge(self, piece, cause);
        /* fallthrough */
    default:
        piece->mState = state;
        break;
    case kPieceFalls:
        VerticesSetAlpha(kEdgePoints, piece->mFrontVertices, 0);
        VerticesSetAlpha(kEdgePoints, piece->mBackVertices, 0);
        VerticesSetAlpha(kFacePoints, piece->mFaceVertices, 0);
        PointsClear(kEdgePoints, piece->mFrontPoints);
        PointsClear(kEdgePoints, piece->mBackPoints);
        PointsClear(kFacePoints, piece->mFacePoints);
        piece->mState = kPieceGone;
        if (self->mAttack != NULL) {
            GlassDropDust(self, piece, &self->mTarget.x80_, &self->mAttack->mDamage->x00_, 0x209, self->mDust);
        }
        if (piece->mNeighbors[0] != NULL) {
            GlassSetState(self, piece->mNeighbors[0], piece, piece->mNeighbors[0]->mState + 1);
        }
        if (piece->mNeighbors[1] != NULL) {
            GlassSetState(self, piece->mNeighbors[1], piece, piece->mNeighbors[1]->mState + 1);
        }
        if (piece->mNeighbors[2] != NULL) {
            GlassSetState(self, piece->mNeighbors[2], piece, piece->mNeighbors[2]->mState + 1);
        }
        break;
    }
}

static void GlassDropDust(GlassPane* self, GlassPiece* piece, Vec4* at, Vec4* way, s32 sound, s32 count) {
    gCurrentMap = self->mMap;
    fn_7F329E34(self->mBoxes, &self->mMatrix, piece->mCorners[0], piece->mCorners[1], piece->mCorners[2], at, way, count, 0x7E8367, sound);
}

/* the piece that a shot goes through, or NULL */
static GlassPiece* GlassPieceShot(GlassPane* self, Target* attack, Target* target) {
    Matrix inverse;
    Vec4 way = attack->mDamage->x00_;
    Vec4 at = target->x80_;
    s32 i;
    GlassPiece* piece;

    at.w = 1.0f;
    way.w = 0.0f;
    MatrixInvert(&self->mMatrix, &inverse);
    MatrixApply(&inverse, &way, &way);
    MatrixApply(&inverse, &at, &at);
    PSVEC4Subtract(&at, &target->mOffset, &at);
    piece = self->mPieces;
    for (i = 0; i < self->mPieceCount; i++, piece++) {
        if (piece->mState < kPieceGone && GlassLineMeets(&at, &way, piece)) {
            return piece;
        }
    }
    return NULL;
}

s32 fn_7F3270F8(GlassPane* self, s32 sound, s32 hasDust) {
    s32 any = 0;
    s32 i;
    GlassPiece* piece = self->mPieces;

    for (i = 0; i < self->mPieceCount; i++, piece++) {
        if (piece->mState < kPieceGone && !(Random() & 0x110)) {
            any = 1;
            GlassSetState(self, piece, NULL, kPieceFalls);
            if (hasDust) {
                GlassDropDust(self, piece, &self->mTarget.x80_, &self->mMatrix.mRow[2], sound, self->mDust);
            }
        }
    }
    GlassShowPieces(self);
    return any;
}

s32 fn_7F3271AC(GlassPane* self, s32 sound, s32 hasDust) {
    s32 any = 0;
    s32 i;
    GlassPiece* piece = self->mPieces;

    for (i = 0; i < self->mPieceCount; i++, piece++) {
        if (piece->mState < kPieceGone) {
            any = 1;
            GlassSetState(self, piece, NULL, kPieceFalls);
            if (hasDust) {
                GlassDropDust(self, piece, &self->mTarget.x80_, &self->mMatrix.mRow[2], sound, self->mDust);
            }
        }
    }
    GlassShowPieces(self);
    return any;
}

s32 fn_7F327254(GlassPane* self) {
    s32 left = 0;
    GlassPiece* piece = self->mPieces;
    s32 i;

    for (i = 0; i < self->mPieceCount; i++, piece++) {
        if (piece->mNeighbors[0] != NULL && piece->mNeighbors[1] != NULL && piece->mNeighbors[2] != NULL && piece->mState < kPieceGone) {
            left++;
        }
    }
    return left;
}

void fn_7F3272B0(void* wall, void* data, s32 value, s32 what) {
    GlassPane* self = data;

    if (!(what & 0x1000) && !(self->mEdges->mFlags & kPrimHidden)) {
        ((MovingWall*)wall)->mFlags |= 8;
        fn_7F3271AC(self, 0x209, 1);
        SoundPlayAt(0x206, &self->mMatrix.mRow[3], 1);
        GlassTellHit(self, NULL, NULL, &self->mMatrix.mRow[3]);
    }
}

/* Nobody is held back any more once the pieces in the middle are out. */
#define OPEN_WALL()                                               \
    if (self->mWall != NULL && fn_7F327254(self) == 0) {          \
        self->mWall->mFlags |= 8;                                 \
    }

void fn_7F327330(Target* attack, Target* target, void* data) {
    GlassPane* self = data;
    GlassPiece* piece;
    s32 i;
    GlassPiece* shot;

    self->mAttack = attack;
    if (self->mHasWall != 0 && (target->mHit & 4)) {
        Vec4 way;

        if (GlassPiecesLeft(self) != 0) {
            PSVEC4Subtract(&target->mPosition, &attack->mPosition, &way);
            if (0.0f == PSVECSquareMag(&way)) {
                way.x = 1.0f;
            } else {
                VecNormalize(&way, &way);
            }
            PSVEC4Scale(&way, &way, 1000.0f);
            attack->mDamage->x00_ = way;
            fn_7F3271AC(self, 0x209, 1);
            SoundPlayAt(0x206, &self->mMatrix.mRow[3], 1);
            GlassTellHit(self, attack, target, &target->x80_);
            if (self->mWall != NULL) {
                self->mWall->mFlags |= 8;
            }
        }
    } else if (target->mHit & 1) {
        TargetForget(target);
        if (attack->mKind & 0x000800000004801ELL) {
            shot = GlassPieceShot(self, attack, target);
            if (shot != NULL) {
                GlassShowPieces(self);
                GlassSetState(self, shot, NULL, kPieceFalls);
                GlassTellHit(self, attack, target, &target->x80_);
                SoundPlayAt(0x206, &target->x80_, 1);
            }
            OPEN_WALL();
        } else if (attack->mKind & 0x203E0) {
            if (fn_7F33C2D4(&self->mMatrix.mRow[3], attack) != NULL && fn_7F3270F8(self, 0x209, 1)) {
                fn_7F33C404(&target->x80_, attack);
                SoundPlaySpaced(0x206, &self->mMatrix.mRow[3], 1, 2);
                GlassTellHit(self, attack, target, &target->x80_);
                OPEN_WALL();
            }
        } else if (attack->mKind & 0x80000000000LL) {
            Matrix inverse;
            Vec4 at;

            if (attack->mName == 8) {
                return;
            }
            if (attack->mName == 43 || attack->mName == 6) {
                attack->mSize = self->mMatrix.mRow[2];
                GlassTellHit(self, attack, target, &target->x80_);
                return;
            }
            at = target->x80_;
            at.w = 1.0f;
            MatrixInvert(&self->mMatrix, &inverse);
            MatrixApply(&inverse, &at, &at);
            PSVEC4Subtract(&at, &target->mOffset, &at);
            piece = self->mPieces;
            for (i = 0; i < self->mPieceCount; i++, piece++) {
                if (piece->mState < kPieceGone && GlassPieceIsNear(&at, piece)) {
                    GlassShowPieces(self);
                    GlassTellHit(self, attack, target, &target->x80_);
                    SoundPlayAt(0x206, &target->x80_, 1);
                    OPEN_WALL();
                }
            }
        } else if (attack->mKind & 0x1000000100000000LL) {
            self->mAttack = attack;
            if (fn_7F3270F8(self, 0x209, 1)) {
                fn_7F33C404(&target->x80_, attack);
                if (lbl_80581490 + 25 < gFrames) {
                    lbl_80581490 = gFrames;
                    SoundPlayAt(0x206, &self->mMatrix.mRow[3], 1);
                }
                OPEN_WALL();
                GlassTellHit(self, attack, target, &target->x80_);
            }
        }
    }
    self->mAttack = NULL;
}
