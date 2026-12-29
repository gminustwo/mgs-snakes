#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/GameState.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/GlassPane.h"
#include "Game/JeepSnake.h"
#include "Game/Map.h"
#include "Game/MarkedWall.h"
#include "Game/PutTools.h"
#include "Game/Walls.h"

/* The second half of the glass pane: how it is made. */

#define PI 3.1415927f
#define RADIANS(angle) (PI * (angle) / 2048.0f)

enum { kEdgePoints = 15, kFacePoints = 16 };

/* How many triangles the strips of a model's part have. */
static s32 CountTriangles(ModelPart* part) {
    s32 i, j, k, a;
    s32 count = 0;
    s32 c, b;

    for (i = part->mMeshCount; --i >= 0;) {
        for (j = 0; j < part->mMeshes[i].mStripCount; j++) {
            c = b = ((s16*)part->mMeshes[i].mStrips[j].x0_)[0];
            for (k = 0; k < part->mMeshes[i].mStrips[j].mPointCount; k++) {
                a = b;
                b = c;
                c = ((s16*)part->mMeshes[i].mStrips[j].x0_)[k];
                if (c != b && c != a && b != a) {
                    count++;
                }
            }
        }
    }
    return count;
}

/* Another piece that has both corners. */
static GlassPiece* PieceBeside(GlassPane* self, GlassPiece* piece, Vec4* a, Vec4* b) {
    GlassPiece* other = self->mPieces;
    s32 left = self->mPieceCount;

    while (--left >= 0) {
        if (other != piece) {
            if ((other->mCorners[0] == a && (other->mCorners[1] == b || other->mCorners[2] == b))
                || (other->mCorners[1] == a && (other->mCorners[0] == b || other->mCorners[2] == b))
                || (other->mCorners[2] == a && (other->mCorners[0] == b || other->mCorners[1] == b))) {
                return other;
            }
        }
        other++;
    }
    return NULL;
}

/* The start of the file whose points these are. */
typedef struct Cv2 {
    u8 x00_[0x18];
    Vec4* mPoints;                  /* 0x18 */
} Cv2;

static s32 MakePieces(GlassPane* self) {
    Cv2* cv2 = self->mCv2;
    GlassPiece* piece;
    s32 i, j, k, c, b, a;
    ModelPart* part;

    part = self->mModel->mLevel->mParts;
    if ((self->mPieceCount = CountTriangles(part)) == 0) {
        return Complain("No polygon-mesh illeagal model : NewPutGlassObject\n");
    }
    if ((piece = self->mPieces = GV_AllocMemory(self->mPieceCount * sizeof(GlassPiece))) == NULL) {
        return Complain("No memory Polygon-Data : NewPutGlassObject\n");
    }
    for (k = 0; k < self->mModel->mPositionCount; k++) {
        cv2->mPoints[k].x = ((s16*)self->mModel->mPositions)[k * 3];
        cv2->mPoints[k].y = ((s16*)self->mModel->mPositions)[k * 3 + 1];
        cv2->mPoints[k].z = ((s16*)self->mModel->mPositions)[k * 3 + 2];
        cv2->mPoints[k].w = 1.0f;
    }
    for (i = 0; i < part->mMeshCount; i++) {
        for (j = 0; j < part->mMeshes[i].mStripCount; j++) {
            c = b = ((s16*)part->mMeshes[i].mStrips[j].x0_)[0];
            for (k = 0; k < part->mMeshes[i].mStrips[j].mPointCount; k++) {
                a = b;
                b = c;
                c = ((s16*)part->mMeshes[i].mStrips[j].x0_)[k];
                if (c != b && c != a && b != a) {
                    piece->mState = 0;
                    piece->mCorners[0] = &cv2->mPoints[piece->mPoints[0] = c];
                    piece->mCorners[1] = &cv2->mPoints[piece->mPoints[1] = b];
                    piece->mCorners[2] = &cv2->mPoints[piece->mPoints[2] = a];
                    piece->mCorners[0]->z = piece->mCorners[1]->z = piece->mCorners[2]->z = 0.0f;
                    piece++;
                }
            }
        }
    }
    piece = self->mPieces;
    for (i = self->mPieceCount; --i >= 0; piece++) {
        piece->mNeighbors[0] = PieceBeside(self, piece, piece->mCorners[0], piece->mCorners[1]);
        piece->mNeighbors[1] = PieceBeside(self, piece, piece->mCorners[1], piece->mCorners[2]);
        piece->mNeighbors[2] = PieceBeside(self, piece, piece->mCorners[2], piece->mCorners[0]);
    }
    return 0;
}

static f32 TriangleSide(Vec4* a, Vec4* b, Vec4* c);

/* The prims of the broken pane: for each piece a strip along its sides, as thick as the pane, and one for its face. Where the corners
   are the same the strips are only laid out; the pieces are opened when they break. */
static void MakeEdges(GlassPane* self, Prim** edges, u64 edgeAlpha, Prim** faces, u64 faceAlpha, GlassPiece* piece, s32 count, s32 flags,
                      Texture* texture, u8 r, u8 g, u8 b, u8 a, s32 isLast, f32 thickness) {
    Vec4 depth;
    ModelPart* part = self->mModel->mLevel->mParts;
    f32 width = part->mMax.x - part->mMin.x;
    f32 height = part->mMax.y - part->mMin.y;
    s32 i, j;

    flags |= 0x490202;
    if (texture != NULL) {
        flags |= kPrimTextured;
    }
    if ((*faces = PrimNew(flags & ~kPrimNoBuffers, count, kFacePoints, 0)) == NULL) {
        return;
    }
    if (texture != NULL) {
        PrimSetTexture(*faces, texture);
        (*faces)->mAlpha = faceAlpha;
        (*faces)->mHidden |= 0x3000;
    }
    flags |= kPrimStrip3;
    if ((*edges = PrimNew(flags & ~kPrimNoBuffers, count, 2 * kEdgePoints, 0)) == NULL) {
        return;
    }
    if (texture != NULL) {
        PrimSetTexture(*edges, texture);
        (*edges)->mAlpha = edgeAlpha;
        (*edges)->mHidden |= 0x3000;
    }
    if (!(flags & kPrimNoBuffers) && texture != NULL) {
        for (i = 0; i < count; i++, piece++) {
            PrimVertex *front, *back, *face;
            Vec4 *frontPoint, *backPoint, *facePoint;
            f32 turn;

            front = &((PrimVertex*)(*edges)->mVertices[0])[i * 2 * kEdgePoints];
            frontPoint = &(*edges)->mPoints[0][i * 2 * kEdgePoints];
            back = &((PrimVertex*)(*edges)->mVertices[0])[(i * 2 + 1) * kEdgePoints];
            backPoint = &(*edges)->mPoints[0][(i * 2 + 1) * kEdgePoints];
            face = ((PrimVertex*)(*faces)->mVertices[0]);
            face += i * kFacePoints;
            facePoint = (*faces)->mPoints[0];
            facePoint += i * kFacePoints;
            if (texture != NULL) {
                piece->mFrontPoints = frontPoint;
                piece->mFrontVertices = front;
                piece->mBackPoints = backPoint;
                piece->mBackVertices = back;
                piece->mFacePoints = facePoint;
                piece->mFaceVertices = face;
            }
            turn = TriangleSide(piece->mCorners[0], piece->mCorners[1], piece->mCorners[2]);
            for (j = 0; j < kEdgePoints; j++) {
                Vec4* corner;
                s32 isFirst = !j;

                face->q = front->q = back->q = 0x1000;
                front->mFlags = isFirst || (j & 1) ? 0x8FFF : turn < 0.0f ? 0 : 0x20;
                back->mFlags = isFirst || (j & 1) ? 0x8FFF : turn < 0.0f ? 0x20 : 0;
                face->mFlags = j <= 1 ? 0x8FFF : 0xFFF;
                front->r = back->r = face->r = r;
                front->g = back->g = face->g = g;
                front->b = back->b = face->b = b;
                front->a = back->a = a;
                face->a = 22;
                if (isLast == 0) {
                    back->a = 0;
                }
                corner = isFirst ? piece->mCorners[0] : (j & 1) ? piece->mCorners[1] : piece->mCorners[2];
                MatrixApply(&self->mMatrix, corner, backPoint);
                PSVEC4Scale(&self->mMatrix.mRow[2], &depth, thickness);
                PSVEC4Add(backPoint, &depth, frontPoint);
                PSVEC4Subtract(backPoint, &depth, backPoint);
                *facePoint = (*edges)->mPoints[0][0];
                if (texture != NULL) {
                    f32 u = texture->mU + texture->mScaleU * ((corner->x - self->mModel->mLevel->mParts->mMin.x) / width);
                    f32 v = texture->mV + texture->mScaleV * ((corner->y - self->mModel->mLevel->mParts->mMin.y) / height);

                    u = u < 0.0f ? 0.0f : u;
                    u = u > 1.0f ? 1.0f : u;
                    v = v < 0.0f ? 0.0f : v;
                    v = v > 1.0f ? 1.0f : v;
                    front->u = (4096.0f * u);
                    front->v = (4096.0f * v);
                    face->u = 0x800;
                    face->v = 0x800;
                    back->u = front->u;
                    back->v = front->v;
                }
                front++;
                frontPoint++;
                back++;
                backPoint++;
                face++;
                facePoint++;
            }
            face->q = 0x1000;
            face->mFlags = 0xFFF;
            face->r = r;
            face->g = g;
            face->b = b;
            face->a = a;
            face->u = 0x800;
            face->v = 0x800;
            *facePoint = (*edges)->mPoints[0][0];
        }
    }
}

/* twice the area of a triangle, below 0 when it turns the other way */
static f32 TriangleSide(Vec4* a, Vec4* b, Vec4* c) {
    return (a->x - b->x) * (c->y - b->y) - (a->y - b->y) * (c->x - b->x);
}

/* The pane as one rectangle. color: a, b, g, r */
static Prim* MakeWhole(GlassPane* self, Texture* texture, u64 alpha, u32 color, f32 z) {
    Vec4 at;
    PrimVertex* vertex;
    Vec4* point;
    s32 i;
    Prim* prim;
    s32 kind = 0x490202;

    if (texture != NULL) {
        kind |= kPrimTextured;
    }
    prim = PrimNew(kind, 1, 4, 0);
    if (prim != NULL) {
        if (texture != NULL) {
            PrimSetTexture(prim, texture);
        }
        prim->mAlpha = alpha;
        vertex = prim->mVertices[0];
        point = prim->mPoints[0];
        at.w = 1.0f;
        at.z = z;
        for (i = 0; i < 4; i++) {
            at.x = i & 1 ? self->mModel->mLevel->mParts->mMax.x : self->mModel->mLevel->mParts->mMin.x;
            at.y = i > 1 ? self->mModel->mLevel->mParts->mMax.y : self->mModel->mLevel->mParts->mMin.y;
            MatrixApply(&self->mMatrix, &at, point);
            vertex->q = 0x1000;
            vertex->mFlags = i > 1 ? 0xFFF : 0x8FFF;
            vertex->r = color & 0xFF;
            vertex->g = (color >> 8) & 0xFF;
            vertex->b = (color >> 16) & 0xFF;
            vertex->a = (color >> 24) & 0xFF;
            if (texture != NULL) {
                vertex->u = i & 1 ? 0 : 0x1000;
                vertex->v = i > 1 ? 0 : 0x1000;
            }
            vertex++;
            point++;
        }
    }
    return prim;
}

/* The same for the picture of the broken one. z isn't used. */
static Prim* MakeBroken(GlassPane* self, Texture* texture, u64 alpha, u32 color, f32 z) {
    Vec4 at;
    PrimVertex* vertex;
    Vec4* point;
    s32 i;
    Prim* prim;
    s32 kind = 0x490202;

    if (texture != NULL) {
        kind |= kPrimTextured;
    }
    prim = PrimNew(kind, 1, 4, 0);
    if (prim != NULL) {
        if (texture != NULL) {
            PrimSetTexture(prim, texture);
        }
        prim->mAlpha = alpha;
        vertex = prim->mVertices[0];
        point = prim->mPoints[0];
        at.w = 1.0f;
        at.z = 0.0f;
        for (i = 0; i < 4; i++) {
            at.x = i & 1 ? self->mModel->mLevel->mParts->mMax.x : self->mModel->mLevel->mParts->mMin.x;
            at.y = i > 1 ? self->mModel->mLevel->mParts->mMax.y : self->mModel->mLevel->mParts->mMin.y;
            MatrixApply(&self->mMatrix, &at, point);
            vertex->q = 0x1000;
            vertex->mFlags = i > 1 && i < 4 ? 0xFFF : 0x8FFF;
            vertex->r = color & 0xFF;
            vertex->g = (color >> 8) & 0xFF;
            vertex->b = (color >> 16) & 0xFF;
            vertex->a = (color >> 24) & 0xFF;
            if (texture != NULL) {
                vertex->u = i & 1 ? 0 : 0x1000;
                vertex->v = i > 1 ? 0 : 0x1000;
            }
            vertex++;
            point++;
        }
    }
    return prim;
}

static s32 MakePrims(GlassPane* self) {
    s32 isLast = 1;

    if (self->mBrokenTexture != NULL) {
        isLast = 0;
    }
    MakeEdges(self, &self->mEdges, 0x44, &self->mFaces, 0x44, self->mPieces, self->mPieceCount, 0, self->mEdgeTexture, 0x7F, 0x7F, 0x7F, 0x7F,
              isLast, self->mThickness);
    self->mWhole = MakeWhole(self, self->mTexture, 0x44, 0x7F7F7F7F, 0.0f);
    if (self->mBrokenTexture != NULL) {
        self->mEdges->mHidden |= kPrimWritesDepth;
        self->mBroken = MakeBroken(self, self->mBrokenTexture, 0x44, 0x7F7F7F7F, -1.0f);
        self->mBroken->mHidden |= 0x3000;
        self->mBroken->mPriority = 0;
        self->mWhole->mHidden |= 0x2000;
        self->mEdges->mHidden |= 0x2000;
        self->mFaces->mHidden |= 0x2000;
        self->mBroken->mHidden |= 0x2000;
        self->mEdges->mPriority = -20000;
        self->mFaces->mPriority = -2000;
    }
    return 0;
}

s32 fn_7F328754(GlassPane* self) {
    if ((self->mModel = ResourceGet(ResourceId(self->mModelName, 'k'))) == NULL) {
        return Complain("Need KMS(%d) : NewPutGlassObject\n", self->mModelName);
    }
    if ((self->mCv2 = ResourceGet(ResourceId(self->mModelName, 'c'))) == NULL) {
        return Complain("Need CV2(%d) : NewPutGlassObject\n", self->mModelName);
    }
    if (MakePieces(self) < 0) {
        return -1;
    }
    if (MakePrims(self) < 0) {
        return -1;
    }
    return 0;
}

s32 fn_7F328808(GlassPane* self, s32 map) {
    Target* target = &self->mTarget;
    Vec4 high, low, size, middle;

    high = (Vec4){self->mModel->mLevel->mParts->mMax.x, self->mModel->mLevel->mParts->mMax.y, self->mModel->mLevel->mParts->mMax.z, 0.0f};
    low = (Vec4){self->mModel->mLevel->mParts->mMin.x, self->mModel->mLevel->mParts->mMin.y, self->mModel->mLevel->mParts->mMin.z, 0.0f};
    PSVEC4Subtract(&high, &low, &size);
    PSVEC4Add(&high, &low, &middle);
    PSVEC4Scale(&size, &size, 0.5f);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(target, 0xA105005, map, 3, &size, &middle);
    TargetSetDamage(target, &self->mDamage, 1, gState->mLife, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, fn_7F327330, self);
    TargetAdd(target);
    TargetSetMatrix(target, &self->mMatrix, map);
    return 0;
}

s32 fn_7F3289C8(GlassPane* self, s32 map) {
    s32 ends[2][4];
    Vec4 at;
    s32 flags;

    self->mWall = NULL;
    if (self->mStart != 2 && fn_7F327254(self) > 0 && self->mHasWall) {
        ends[0][0] = self->mModel->mLevel->mParts->mMin.x;
        ends[0][1] = self->mModel->mLevel->mParts->mMin.y;
        ends[0][2] = self->mModel->mLevel->mParts->mMin.z;
        Vec4FromInts(&at, ends[0]);
        at.w = 0.0f;
        MatrixApply(&self->mMatrix, &at, &at);
        at.x += self->mMatrix.mRow[3].x;
        at.y += self->mMatrix.mRow[3].y;
        at.z += self->mMatrix.mRow[3].z;
        Vec4ToInts(ends[0], &at.x);
        ends[0][3] = __abs((s32)(self->mModel->mLevel->mParts->mMax.y - self->mModel->mLevel->mParts->mMin.y));
        ends[1][0] = self->mModel->mLevel->mParts->mMax.x;
        ends[1][1] = self->mModel->mLevel->mParts->mMin.y;
        ends[1][2] = self->mModel->mLevel->mParts->mMax.z;
        Vec4FromInts(&at, ends[1]);
        at.w = 0.0f;
        MatrixApply(&self->mMatrix, &at, &at);
        at.x += self->mMatrix.mRow[3].x;
        at.y += self->mMatrix.mRow[3].y;
        at.z += self->mMatrix.mRow[3].z;
        Vec4ToInts(ends[1], &at.x);
        ends[1][3] = __abs((s32)(self->mModel->mLevel->mParts->mMax.y - self->mModel->mLevel->mParts->mMin.y));
        flags = 0x3140;
        flags |= self->mWallKind << 28;
        self->mWall = fn_7F10C1C8(MapsGrounds(map), ends[0], ends[1], flags);
        RiderAdd(self->mWall, &self->mRider, fn_7F3272B0, self, 0);
    }
    return 0;
}

s32 fn_7F328D3C(GlassPane* self, s32 map) {
    self->mBoxes = fn_7F329F4C(JeepSnakeIsThere() ? 1 : ScriptNumber('D', 1));
    return 0;
}

s32 fn_7F328D90(GlassPane* self, s32 map) {
    Vec4 middle;

    MatrixApply(&self->mMatrix, &self->mTarget.mOffset, &middle);
    PSVEC4Add(&middle, &self->mMatrix.mRow[3], &middle);
    self->mMarks = NewMarkedWall(&middle, &self->mMatrix.mRow[2], self->mTarget.mSize.x, self->mTarget.mSize.y);
    return 0;
}

void fn_7F328DF4(GlassPane* self) {
    s32 map, zone, place;

    fn_7F103FE4(&self->mTarget.mPosition, &map, &zone);
    place = PlaceMake(map, zone, zone);
    SpotInit(&self->mSpot, &self->mTarget.mPosition, place, 1);
    CommonSpotAdd(&self->mSpot);
}

void fn_7F328E5C(GlassPane* self) {
    self->mStart = ScriptNumber('B', 0);
    if (self->mStart == 1) {
        fn_7F3270F8(self, 0, 0);
    } else if (self->mStart == 2) {
        fn_7F3271AC(self, 0, 0);
        self->mTarget.mFlags |= kTargetOff;
    }
}

s32 fn_7F328ED8(GlassPane* self, s32 map) {
    Vec4 place;
    s32 ints[4];

    if (ScriptFind('r') != NULL) {
        ScriptInts(ScriptMore(), ints);
        MatrixTurnZ(&kIdentity, &self->mMatrix, RADIANS(ints[2]));
        MatrixTurnX(&self->mMatrix, &self->mMatrix, RADIANS(ints[0]));
        MatrixTurnY(&self->mMatrix, &self->mMatrix, RADIANS(ints[1]));
    } else {
        PSMTX44Copy(&kIdentity, &self->mMatrix);
    }
    if (ScriptFind('m') != NULL) {
        self->mModelName = ScriptNextNumber();
        if (ScriptMore() != NULL) {
            self->x1e4_ = ScriptNextNumber();
        }
    }
    if (ScriptFind('t') != NULL) {
        self->mTexture = TextureFind(ScriptNextNumber());
        self->mEdgeTexture = TextureFind(ScriptNextNumber());
        if (ScriptMore() != NULL) {
            self->mBrokenTexture = TextureFind(ScriptNextNumber());
        }
    }
    if (ScriptFind('O') != NULL) {
        self->x2c_ = ScriptNextNumber();
    }
    if (ScriptFind('W') != NULL) {
        self->x30_ = ScriptNextNumber();
    }
    if (ScriptFind('p') != NULL) {
        ScriptNextVector(ints);
        IntsToVec4(ints, &place);
        *(Vec*)&self->mMatrix.mRow[3] = *(Vec*)&place;
    }
    self->mThickness = ScriptNumber('K', 10);
    if (ScriptFind('c') != NULL) {
        self->mHasWall = ScriptNextNumber();
        self->mWallKind = ScriptNextNumber();
    }
    return 0;
}

void fn_7F3291A4(GlassPane* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    for (; count > 0; message++, count--) {
        switch (message->mWords[0]) {
        case 0:
            break;
        case 2:
            fn_7F3271AC(self, 0x209, 1);
            break;
        case 3:
            fn_7F3270F8(self, 0x209, 1);
            break;
        }
    }
}
