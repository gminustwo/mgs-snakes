#include "Engine/Crc.h"
#include "Engine/FrameBars.h"
#include "Engine/ObjectDraw.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ObjectPass.h"
#include "Engine/Refraction.h"
#include "Engine/Scratchpad.h"
#include "Engine/View.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"
#include "Game/Camera.h"
#include "Game/Situation.h"
#include "Runtime/Convert.h"
#include "Runtime/String.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/OS.h"

enum { kBuckets = 64, kMostSorted = 768, kSlots = 10, kPlanes = 5 };

/* A part that is drawn with the transparent things. */
typedef struct SortedPart {
    struct SortedPart* mNext;       /* 0x00 */
    u32 mKey;                       /* 0x04  its distance: the greater, the farther */
    s32 mNumber;                    /* 0x08  of mPart in the object */
    ObjectPart* mPart;              /* 0x0C */
    Object* mObject;                /* 0x10 */
} SortedPart;

typedef struct SortedParts {
    SortedPart mItems[kMostSorted]; /* 0x0000 */
    SortedPart* mSorted[kBuckets];  /* 0x3C00  three rounds of sorting by six bits each: this is the last */
    SortedPart* mMiddle[kBuckets];  /* 0x3D00 */
    SortedPart* mFirst[kBuckets];   /* 0x3E00 */
} SortedParts;
CHECK_OFFSETOF(SortedParts, mSorted, 0x3C00);

/* What is kept in the scratchpad. */
typedef struct DrawPad {
    u8 x000_[0xA90];
    s32 mChannel;                   /* 0xA90 */
    u8 xa94_[0xC4];
    f32 mFogStart, mFogEnd;         /* 0xB58 */
    u8 xb60_[0x20];
    Matrix mWorldToScreen;          /* 0xB80 */
    Matrix mView;                   /* 0xBC0 */
    Matrix mCamera;                 /* 0xC00 */
    Matrix mProjection;             /* 0xC40 */
    s32 mSortedCount;               /* 0xC80 */
    SortedPart* mSortedNext;        /* 0xC84 */
    s32 mNotIn;                     /* 0xC88  kObjectNotIn << mChannel */
    s32 xc8c_;                      /* 0xC8C  0 */
    u8 xc90_[8];
    union {
        WantedObject mWanted[1];    /* 0xC98 */
        Mtx mBones[1];
    };
} DrawPad;
CHECK_OFFSETOF(DrawPad, mWanted, 0xC98);

/* One of the chip's ten places for a matrix, while a display list is made. */
typedef struct MatrixSlot {
    u32 mKey;                       /* 0x0  which bones, how much of each: a checksum */
    s32 mUsed;                      /* 0x4  when */
} MatrixSlot;

typedef struct Plane {
    f32 x, y, z;
    f32 mDistance;
} Plane;

enum { kSlotPosition = 1, kSlotNormal = 2, kSlotTexture = 4 };

s32 lbl_7F492FE0 = 1;               /* the bump map's stages are set anew for every kind of part */
/* A Lighting: the compiler can't give one its first values (a union without a name). Rows: x, y, z and power of three lights. */
static Matrix sGogglesLight[2] = {
    {{{0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}}},
    {{{255.0f, 255.0f, 255.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {160.0f, 160.0f, 160.0f, 0.0f}}}
};
s32 lbl_7F493064 = 1;

extern s32 lbl_7F493338;            /* gcn_dgd.c: the bump map's scale now */


extern s32 lbl_80585DE8;            /* counts the changes of the settings */
extern u16* lbl_80585DEC;           /* a picture of the objects that are seen, by serial number (a guess); nobody sets it */
extern s32 sListCount;
extern s32 sListsSize;
extern PartList* sOldList;          /* the list that is replaced, while another is made */
extern s32 sPrimModelCount;
extern s32 lbl_80585E0C;
extern u32 sSkinKey;
extern MatrixSlot sSlots[kSlots];
extern s32 lbl_80589E68;            /* counts: found in a slot, loaded, asked for */
extern s32 lbl_80589E6C;
extern s32 lbl_80589E70;
extern s32 sSortedSerial;           /* the object whose settings are there, -1: none */
extern s32 sSortedIsSet;
extern s32 sSortedViewIsSet;
extern u32 sPrimModels[1];
extern Object* sPrimModelOwners[1];
extern Object* sSkinModelOwners[kMostModels];
extern u8 lbl_8058A808[1];          /* 1: the object with that number is seen */
extern Plane sPlanes[kPlanes];
extern Mtx sHalf;                   /* moves by 0.5, 0.5, 0.5 */


/* In the goggles that show warmth the picture has one color, as when the stage says so. */
#define IS_PLAIN(object) \
    ((lbl_8059F24C & 1 && (object)->mFlags & kObjectWarm) || lbl_8059BA80 & 1 || (object)->mFlags & kObjectPlainColor)

/* Which of two is drawn first: the part or the prim's piece. Either can be missing. */
#define PART_IS_FIRST(isFirst, part, piece)         \
    if ((part) != NULL) {                           \
        if ((piece) != NULL) {                      \
            if ((part)->mKey > (piece)->mDepth) {   \
                isFirst = 1;                        \
            } else {                                \
                isFirst = 0;                        \
            }                                       \
        } else {                                    \
            isFirst = 1;                            \
        }                                           \
    } else {                                        \
        isFirst = 0;                                \
    }

static void SortedAdd(Object* object) {
    DrawPad* pad = (DrawPad*)gScratchpad;
    SortedParts* sorted = (SortedParts*)lbl_80585E18;
    SortedPart* item = pad->mSortedNext;
    ObjectPart* part = object->mParts;
    s32 i;
    u32 key;
    s32 slot;

    for (i = 0; i < object->mPartCount; i++, part++) {
        if (object->mFlags & kObjectWhole) {
            if (i != 0) {
                continue;
            }
        } else {
            if (part->mOutside & 2) {
                continue;
            }
            if (part->mModel->mMeshCount == 0) {
                continue;
            }
            if (!(object->mFlags & kObjectBlends)) {
                continue;
            }
        }
        if (!(part->mFlags & 0x400000)) {
            continue;
        }
        if (part->mFlags & pad->mNotIn) {
            continue;
        }
        key = part->mDepth + 0x800000 - 1 - object->x148_;
        item->mNumber = i;
        item->mObject = object;
        slot = (key >> 6) & 63;
        item->mPart = part;
        item->mKey = key >> 6;
        item->mNext = sorted->mFirst[slot];
        sorted->mFirst[slot] = item;
        item++;
        pad->mSortedCount++;
    }
    pad->mSortedNext = item;
}

static void SortedSort(void) {
    SortedParts* sorted = (SortedParts*)lbl_80585E18;
    s32 i;
    s32 slot;
    SortedPart* item;
    SortedPart* next;

    for (i = kBuckets - 1; i >= 0; i--) {
        next = sorted->mFirst[i];
        while (next != NULL) {
            item = next;
            next = next->mNext;
            slot = (item->mKey >> 6) & 63;
            item->mNext = sorted->mMiddle[slot];
            sorted->mMiddle[slot] = item;
        }
    }
    for (i = 0; i < kBuckets; i++) {
        next = sorted->mMiddle[i];
        while (next != NULL) {
            item = next;
            next = next->mNext;
            slot = (item->mKey >> 12) & 63;
            item->mNext = sorted->mSorted[slot];
            sorted->mSorted[slot] = item;
        }
    }
}

/* A prim whose vertices are an object's: the object is drawn with the prim's picture, the picture's place made from positions. */
static void PrimDrawObject(Channel* channel, Prim* prim, s32 buffer) {
    GXTexObj texture;
    GXTlutObj palette;
    Object* object;
    s32 i;

    DrawGetTexture(prim->mTpl, prim->mTplIndex, &texture, &palette, 0);
    GXInitTexObjWrapMode(&texture, 0, 0);
    GXLoadTexObj(&texture, 0);
    GXSetNumTevStages(1);
    GXSetTevAlphaIn(0, 4, 7, 7, 7);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    GXSetTevColorIn(0, 8, 15, 15, 15);
    GXSetTevColorOp(0, 0, 0, 0, 1, 0);
    GXSetTevOrder(0, 0, 0, 4);
    DrawSetCull(2, 0);
    GXLoadTexMtxImm(prim->mObjectMatrix, kGXTexMtx0, 0);
    GXSetCurrentMtx(0);
    GXClearVtxDesc();
    GXSetVtxDesc(0, 1);
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(10, 3);
    if (prim->mFlags & (kPrimBlended | kPrimBlended2)) {
        GXSetZMode(1, 3, 0);
        DrawSetBlend(prim->mAlpha);
    } else {
        DrawSetBlend(0);
    }
    GXSetTexCoordGen(0, 0, 0, kGXTexMtx0);
    fn_7F1DED48(0);
    if (!(prim->mFlags & kPrimPlain)) {
        return;
    }
    GXSetZMode(1, 3, 0);
    object = prim->mObject;
    fn_8004DAA4(channel->mX, channel->mY, channel->mWidth, channel->mHeight, 0.0f, 1.0f - (lbl_805732DC == 1 ? 0.00005f : 0.00002f));
    GXSetArray(9, object->mModel->mPositions, 6);
    GXSetArray(25, object->mModel->mNormals, 3);
    GXSetNumChans(1);
    ObjectMakeSkin(object, channel->mNumber);
    object->mSkinBuffer = -1;
    for (i = 0; i < sPrimModelCount; i++) {
        if (object->mModel->mResource == sPrimModels[i]) {
            ObjectSetSkin(object, buffer, channel->mNumber);
            if (ObjectSkin(object, (f32(*)[4])&channel->mViewTurned, buffer, channel->mNumber)) {
                ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, channel->mNumber);
            }
            if (!(object->mFlags & kObjectWhole)) {
                ObjectDrawLists(sPrimModelOwners[i], object, object, (f32(*)[4])&channel->mViewTurned, kListsPlain, 0, 0, 0, 0,
                                channel->mNumber, 0);
            }
            break;
        }
    }
    if (i >= sPrimModelCount && sPrimModelCount < 1) {
        sPrimModelOwners[sPrimModelCount] = ObjectMakeLists(object, object, kListsPlain, 0, 0, 0, 0);
        sPrimModels[sPrimModelCount] = object->mModel->mResource;
        sPrimModelCount++;
        ObjectSetSkin(object, buffer, channel->mNumber);
        if (ObjectSkin(object, (f32(*)[4])&channel->mViewTurned, buffer, channel->mNumber)) {
            ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, channel->mNumber);
        }
        if (!(object->mFlags & kObjectWhole)) {
            ObjectDrawLists(sPrimModelOwners[sPrimModelCount - 1], object, object, (f32(*)[4])&channel->mViewTurned, kListsPlain,
                            0, 0, 0, 0, channel->mNumber, 0);
        }
    }
    fn_8004DAA4(channel->mX, channel->mY, channel->mWidth, channel->mHeight, 0.0f, 1.0f);
}

/* The matrices that prims have on the chip are lost: theirs have to be given again. From this piece on to the farthest ... */
static void PiecesForgetUp(s32 slot, PrimPiece* first) {
    s32 isFirst = 1;
    PrimPiece* piece;

    s32 i;

    for (i = slot; (u32)i < kBuckets; i++) {
        if (isFirst) {
            piece = first;
            isFirst = 0;
        } else {
            piece = gPrimsByDepth[i];
        }
        while (piece != NULL) {
            piece->mPrim->mMatrixIndex = -1;
            piece = piece->mNext;
        }
    }
}

/* ... or to the nearest: those that are still to be drawn. */
static void PiecesForgetDown(s32 slot, PrimPiece* first) {
    s32 isFirst = 1;
    PrimPiece* piece;

    s32 i;

    for (i = slot; i >= 0; i--) {
        if (isFirst) {
            piece = first;
            isFirst = 0;
        } else {
            piece = gPrimsByDepth[i];
        }
        while (piece != NULL) {
            piece->mPrim->mMatrixIndex = -1;
            piece = piece->mNext;
        }
    }
}

static PartList* PartListFind(ObjectLists* lists, s32 part);
static s32 MatrixSlotFor(s32 number, u32 key, s32 flags, s32* isKnown, s32 always, s32 textured);
static void MatrixLoad(Mtx matrix, s32 place, s32 slot, s32 flags);
static void MatrixLoadNumber(s32 number, s32 place, s32 slot, s32 textured);
static void SeenRead(s32 width, s32 height, s32 channel);
static void ListsAdd(s32 size);
static s32 ListsSize(void);
static s32 ListsCount(void);
static void ListsReset(void);
static PartList* PartListsAlloc(s32 count);
static void PartListsFree(PartList* lists);
static PartList* ObjectBuildLists(Object* object, Object* view, s32 kind, s32 keep, s32 textured, s32 bumps);
static void ObjectFreeSkin(Object* object, s32 later);
static void ObjectSkinAgain(Object* object, Mtx from, Mtx view, s32 buffer, s32 channel);
static void SkinSetNormals(Mtx matrix, s32 i, f32* normals, f32* textures);
static void SortedViewSet(Channel* channel, Mtx to);
static void SortedViewForget(void);
static void SortedObjectSet(Object* object, Channel* channel, s32 kind);
static void SortedObjectForget(void);
static Object* SortedOwner(Object* object, s32 buffer, Mtx view, s32 channel);
static void SortedPartDraw(Object* owner, Object* object, Object* view, ObjectPart* part, Mtx matrix, s32 kind, s32 r9, s32 lit, s32 r0,
                           s32 notIn, s32 number, PartList* list);
static void SortedPartDrawFaint(Object* owner, Object* object, ObjectPart* part, Channel* channel, Mtx matrix, s32 notIn, s32 number,
                                PartList* list);

/* Parts and prims in turn, the farthest first, from one place in the two tables up to another. */
static void SortedDrawRange(s32 slot, SortedPart* firstItem, PrimPiece* firstPiece, s32 lastSlot, SortedPart* lastItem,
                            PrimPiece* lastPiece, Channel* channel, s32 buffer) {
    Mtx view;
    s32 i;
    s32 isFirst = 1;
    SortedPart* item;
    PrimPiece* piece;
    ObjectPart* part;
    Object* object;
    s32 number;
    Object* owner;
    PartList* list;
    DrawPad* pad;
    Prim* prim;
    s32 partIsNext;
    SortedParts* sorted = (SortedParts*)lbl_80585E18;

    SortedViewForget();
    SortedObjectForget();
    PrimMatricesLoad();
    for (i = slot; i >= lastSlot; i--) {
        if (isFirst) {
            item = firstItem;
            piece = firstPiece;
            isFirst = 0;
        } else {
            piece = gPrimsByDepth[i];
            item = sorted->mSorted[i];
        }
        while ((item != NULL || piece != NULL) && (item != lastItem || piece != lastPiece)) {
            PART_IS_FIRST(partIsNext, item, piece)
            if (partIsNext) {
                pad = (DrawPad*)gScratchpad;
                part = item->mPart;
                object = item->mObject;
                number = item->mNumber;
                PrimFogRestore();
                if (part->mFlags & 0x400000 && !(object->mFlags & kObjectWhole)) {
                    ObjectMakeSkin(object, pad->mChannel);
                    SortedViewSet(channel, view);
                    owner = SortedOwner(object, buffer, view, pad->mChannel);
                    if (owner != NULL) {
                        list = PartListFind(&owner->mLists, number);
                        if (list != NULL) {
                            if (object->mSerial != sSortedSerial) {
                                SortedObjectForget();
                            }
                            SortedObjectSet(object, channel, 0);
                            GXSetNumIndStages(0);
                            GXSetTevDirect(1);
                            GXSetTevDirect(2);
                            GXSetTevDirect(3);
                            fn_7F1DED48(1);
                            if (object->mColor.a != 255 && ObjectHasLists(object)) {
                                SortedPartDrawFaint(owner, object, part, channel, view, pad->mNotIn, number, list);
                            } else {
                                GXSetZMode(1, 3, 0);
                                SortedPartDraw(owner, object, object, part, view, 1, 1, 1, 0, pad->mNotIn, number, list);
                                GXSetZMode(1, 3, 1);
                            }
                            GXSetZCompLoc(1);
                            GXSetAlphaCompare(7, 0, 0, 7, 0);
                        }
                    }
                    PrimDrawReset();
                } else if (object->mFlags & kObjectWhole) {
                    if (object->mSerial != sSortedSerial) {
                        SortedObjectForget();
                    }
                    SortedViewSet(channel, view);
                    ObjectMakeSkin(object, pad->mChannel);
                    SortedObjectSet(object, channel, 0);
                    fn_7F1DED48(1);
                    if (object->mColor.a != 255 && ObjectHasLists(object)) {
                        /* see-through: first only its depth, then the nearest surface */
                        DrawBegin(2, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 1, 0, 0);
                        GXSetColorUpdate(0);
                        GXSetAlphaUpdate(0);
                        GXSetZCompLoc(0);
                        GXSetAlphaCompare(6, 200, 0, 3, 255);
                        lbl_80561AB4.x14_ = 0;
                        for (lbl_80561AB4.mRound = 0; lbl_80561AB4.mRound < 2; lbl_80561AB4.mRound++) {
                            GXSetZMode(1, 3, 1);
                            ObjectDraw(object, kListsPlain, buffer, 1);
                            GXSetZCompLoc(0);
                            GXSetAlphaCompare(6, 15, 0, 3, 255);
                            ObjectDrawWhole(object, part, 0, kListsBlended, buffer, channel, 0, view);
                        }
                        lbl_80561AB4.x14_ = 1;
                        GXSetColorUpdate(1);
                        GXSetZMode(1, 2, 0);
                        GXSetZCompLoc(1);
                        GXSetAlphaCompare(7, 0, 0, 7, 0);
                        for (lbl_80561AB4.mRound = 0; lbl_80561AB4.mRound < 2; lbl_80561AB4.mRound++) {
                            ObjectDraw(object, kListsPlain, buffer, 1);
                            ObjectDrawWhole(object, part, 0, kListsBlended, buffer, channel, 0, view);
                        }
                        GXSetZMode(1, 3, 1);
                        GXSetColorUpdate(1);
                    } else if (ObjectHasLists(object)) {
                        GXSetZMode(1, 3, 1);
                        for (lbl_80561AB4.mRound = 0; lbl_80561AB4.mRound < 2; lbl_80561AB4.mRound++) {
                            ObjectDraw(object, kListsPlain, buffer, 1);
                            ObjectDrawWhole(object, part, 0, kListsBlended, buffer, channel, 0, view);
                        }
                        GXSetZMode(1, 3, 1);
                        GXSetColorUpdate(1);
                    }
                    GXSetZCompLoc(1);
                    GXSetAlphaCompare(7, 0, 0, 7, 0);
                    PrimDrawReset();
                }
                PrimFogKeep();
                item = item->mNext;
            } else {
                prim = piece->mPrim;
                SortedObjectForget();
                if (prim->mFlags & kPrimPlain) {
                    PrimDrawObject(channel, prim, buffer);
                    PrimDrawReset();
                } else {
                    PrimPieceDraw(piece, 0, 0, channel->mNumber);
                }
                piece = piece->mNext;
            }
        }
    }
}

/* The chip has room for some prims' matrices only: goes on until it is full, draws up to there and begins anew. */
static void SortedDraw(Channel* channel, s32 buffer) {
    SortedParts* sorted;
    s32 i;
    s32 partIsNext;
    SortedPart* item;
    PrimPiece* piece;
    SortedPart* lastItem;
    PrimPiece* lastPiece;
    PrimPiece** pieces;
    s32 matrix = -2;
    s32 firstSlot;
    s32 hasParts = 0;
    SortedPart* firstItem;
    PrimPiece* firstPiece;

    PrimFogKeep();
    sorted = (SortedParts*)lbl_80585E18;
    GXSetNumChans(1);
    GXSetChanCtrl(4, 0, 1, 1, 0, 0, 2);
    GXSetNumTexGens(1);
    GXSetNumIndStages(0);
    GXEnableTexOffsets(0, 1, 1);
    PrimDrawReset();
    PrimMatricesReset();
    PiecesForgetUp(0, gPrimsByDepth[0]);
    SortedViewForget();
    GXInvalidateVtxCache();
    FrameBarsSortedBegin();
    pieces = gPrimsByDepth;
    firstSlot = kBuckets - 1;
    firstItem = sorted->mSorted[kBuckets - 1];
    firstPiece = pieces[kBuckets - 1];
    for (i = kBuckets - 1; i >= 0; i--) {
        piece = pieces[i];
        item = sorted->mSorted[i];
        while (item != NULL || piece != NULL) {
            SortedPart** next = (SortedPart**)item;

            lastItem = item;
            lastPiece = piece;
            PART_IS_FIRST(partIsNext, item, piece)
            if (partIsNext) {
                item = *next;
                hasParts = 1;
            } else {
                matrix = PrimPieceMatrix(piece);
                if (matrix >= 0) {
                    piece = piece->mNext;
                }
            }
            if (matrix == -1) {
                SortedDrawRange(firstSlot, firstItem, firstPiece, i, lastItem, lastPiece, channel, buffer);
                firstItem = lastItem;
                firstPiece = lastPiece;
                firstSlot = i;
                matrix = -2;
                hasParts = 0;
                PrimMatricesReset();
                PiecesForgetDown(i, lastPiece);
            }
        }
    }
    if (matrix != -2 || hasParts == 1) {
        SortedDrawRange(firstSlot, firstItem, firstPiece, 0, NULL, NULL, channel, buffer);
    }
    memset(gPrimsByDepth, 0, sizeof(gPrimsByDepth));
    PrimFogRestore();
    fn_7F1DED48(1);
    PrimDrawEnd();
    FrameBarsSortedEnd();
}

void ObjectPassSorted(Channel* channel, s32 buffer) {
    DrawPad* pad = (DrawPad*)gScratchpad;
    Matrix projection;
    SortedParts* sorted;
    void** item;
    DrawList* list = channel->mLists;
    s32 i;
    s32 groups;
    Object* object;

    if (list == NULL) {
        return;
    }
    groups = gShownGroups;
    sorted = (SortedParts*)lbl_80585E18;
    MemClear(sorted->mSorted, sizeof(sorted->mSorted) * 3);
    pad->mSortedCount = 0;
    pad->mSortedNext = sorted->mItems;
    pad->mNotIn = kObjectNotIn << channel->mNumber;
    pad->xc8c_ = 0;
    pad->mFogStart = gFogStart;
    pad->mFogEnd = gFogEnd;
    fn_7F3A911C(NULL, 1);
    pad->mCamera = channel->mCamera;
    pad->mProjection = channel->mProjection;
    MTX44Transpose(&pad->mProjection, &projection);
    GXSetProjection((f32(*)[4])&projection, 0);
    pad->mChannel = channel->mNumber;
    item = list->mItems;
    for (i = list->mCount; i > 0; i--, item++) {
        object = *item;
        if (object->mFlags & pad->mNotIn) {
            continue;
        }
        if (object->mFlags & kObjectHidden) {
            continue;
        }
        if (object->x60_ == 2) {
            continue;
        }
        if (!gShowAllMaps && !(object->mGroups & gShownGroups)) {
            continue;
        }
        if (object->mFlags & 0x2000080) {
            continue;
        }
        if (!gShowAllMaps && object->mGroups != 0 && !(object->mGroups & groups)) {
            continue;
        }
        SortedAdd(object);
    }
    SortedSort();
    SortedDraw(channel, buffer);
}

/* Makes the display lists of one kind, moves them together behind each other and gives back the memory that is left. */
Object* ObjectMakeLists(Object* object, Object* view, s32 kind, s32 again, s32 keep, s32 textured, s32 bumps) {
    ObjectLists lists = object->mLists;
    s32 size;
    s32 i;
    s32 rounded;
    PartList* made;
    PartList* old;
    u32 kept;
    PartList* list;
    s32 count;
    s32 all;

    if (bumps) {
        fn_7F3A911C(NULL, 1);
    }
    if (kind != kListsBlended && object->mLevels[0] != NULL && !again) {
        for (i = 0; i < kObjectLevels; i++) {
            if (object->mLevels[i] != NULL) {
                ObjectMakeLists(object->mLevels[i], view, kind, again, keep, textured, bumps);
            }
        }
    }
    if (object->mPartCount != 0) {
        ListsReset();
        made = ObjectBuildLists(object, view, kind, again, keep, textured);
        size = ListsSize();
        count = ListsCount();
        all = size + (count + 1) * sizeof(PartList);
        rounded = (all + 0x180 + 31) & ~31;
        kept = all + 0x80;
        if (kind == kListsBlended) {
            object->x13c_[1] = rounded;
        } else if (kind == kListsShadow) {
            object->x13c_[2] = rounded;
        } else if (kind == kListsPlain) {
            object->x13c_[0] = rounded;
        }
        if (again) {
            old = lists.mKinds[0].mFirst;
            if (kind == kListsBlended) {
                old = lists.mKinds[1].mFirst;
            } else if (kind == kListsShadow) {
                old = lists.mKinds[2].mFirst;
            }
            DisplayListFree(old->mList, 1);
        }
        list = (PartList*)&((u8*)made->mList)[size + 0x80];
        memcpy(list, made, count * sizeof(PartList));
        MemoryShrink(list->mList, kept);
        if (kind == kListsBlended) {
            lists.mKinds[1].mFirst = list;
            lists.mKinds[1].mLast = &list[count - 1];
        } else if (kind == kListsShadow) {
            lists.mKinds[2].mFirst = list;
            lists.mKinds[2].mLast = &list[count - 1];
        } else {
            lists.mKinds[0].mFirst = list;
            lists.mKinds[0].mLast = &list[count - 1];
        }
        DCFlushRange(list->mList, size);
        if (made != NULL) {
            PartListsFree(made);
        }
    } else if (kind == kListsBlended) {
        lists.mKinds[1].mFirst = NULL;
        lists.mKinds[1].mLast = NULL;
    } else if (kind == kListsShadow) {
        lists.mKinds[2].mFirst = NULL;
        lists.mKinds[2].mLast = NULL;
    } else {
        lists.mKinds[0].mFirst = NULL;
        lists.mKinds[0].mLast = NULL;
    }
    object->mLists = lists;
    return object;
}

/* The settings for a part: with a bump map or without (its model's mPlainTexture). Returns whether they were changed.
 * always: with one, whatever was set. */
s32 fn_7F3A911C(ObjectPart* part, s32 always) {
    s32 bumps = 0;
    s32 plain = 0;

    if (always) {
        bumps = 1;
    } else if (!always) {
        if (part->mModel->mPlainTexture && lbl_80561AB4.x0_) {
            plain = 1;
        } else if (!part->mModel->mPlainTexture && !lbl_80561AB4.x0_) {
            bumps = 1;
        }
    }
    if (bumps) {
        lbl_80561AB4.x0_ = 1;
        GXSetNumIndStages(1);
        GXSetTevIndBumpST(1, 0, 1);
        if (lbl_7F492FE0) {
            GXSetNumTevStages(5);
            GXSetTevOrder(1, 1, 0x101, 255);
            GXSetTevColorIn(1, 15, 15, 15, 0);
            GXSetTevAlphaIn(1, 7, 7, 7, 0);
            GXSetTevColorOp(1, 0, 0, 0, 1, 0);
            GXSetTevAlphaOp(1, 0, 0, 0, 1, 0);
            GXSetTevOrder(2, 2, 0x101, 255);
            GXSetTevColorIn(2, 15, 15, 15, 0);
            GXSetTevAlphaIn(2, 7, 7, 7, 0);
            GXSetTevColorOp(2, 0, 0, 0, 1, 0);
            GXSetTevAlphaOp(2, 0, 0, 0, 1, 0);
            GXSetTevOrder(3, 3, 1, 255);
            GXSetTevColorIn(3, 15, 12, 8, 0);
            GXSetTevAlphaIn(3, 7, 0, 4, 7);
            GXSetTevColorOp(3, 0, 0, 0, 1, 0);
            GXSetTevAlphaOp(3, 0, 0, 0, 1, 0);
        }
        GXClearVtxDesc();
        GXSetVtxDesc(0, 1);
        GXSetVtxDesc(2, 1);
        GXSetVtxDesc(3, 1);
        GXSetVtxDesc(4, 1);
        GXSetVtxDesc(9, 3);
        GXSetVtxDesc(25, 3);
        if (lbl_80561AB4.mAdded) {
            GXSetVtxDesc(11, 3);
        }
        GXSetVtxDesc(13, 3);
        GXSetVtxDesc(14, 3);
        GXSetNumTexGens(5);
        GXSetTexCoordGen(0, 1, 4, kGXIdentity);
        GXSetTexCoordGen(1, 1, 2, kGXTexMtx0);
        GXSetTexCoordGen(2, 1, 3, kGXTexMtx0);
        GXSetTexCoordGen2(3, 1, 1, kGXTexMtx0, 0, 0x52);
        GXSetTexCoordGen(4, 1, 5, kGXIdentity);
    } else if (plain) {
        lbl_80561AB4.x0_ = 0;
        GXSetNumIndStages(0);
        GXSetTevDirect(1);
        GXSetTevDirect(2);
        GXSetTevDirect(3);
        if (lbl_7F492FE0) {
            GXSetNumTevStages(3);
            GXSetTevOrder(1, 1, 1, 255);
            GXSetTevColorIn(1, 15, 12, 8, 0);
            GXSetTevAlphaIn(1, 7, 0, 4, 7);
            GXSetTevColorOp(1, 0, 0, 0, 1, 0);
            GXSetTevAlphaOp(1, 0, 0, 0, 1, 0);
            GXSetTevOrder(2, 2, 3, 255);
            GXSetTevColorIn(2, 15, 0, 8, 1);
            GXSetTevAlphaIn(2, 7, 6, 7, 4);
            GXSetTevColorOp(2, 0, 0, 0, 1, 0);
            GXSetTevAlphaOp(2, 0, 0, 0, 1, 0);
        }
        GXClearVtxDesc();
        GXSetVtxDesc(0, 1);
        GXSetVtxDesc(2, 1);
        GXSetVtxDesc(9, 3);
        GXSetVtxDesc(10, 3);
        if (lbl_80561AB4.mAdded) {
            GXSetVtxDesc(11, 3);
        }
        GXSetVtxDesc(13, 3);
        GXSetVtxDesc(14, 3);
        GXSetNumTexGens(3);
        GXSetTexCoordGen(0, 1, 4, kGXIdentity);
        GXSetTexCoordGen2(1, 1, 1, kGXTexMtx0, 0, 0x52);
        GXSetTexCoordGen(2, 1, 5, kGXIdentity);
    }
    if (bumps || plain) {
        lbl_80561AB4.mState = -1;
        lbl_80585DE8++;
    }
    return bumps || plain;
}

/* Draws an object with the lists its model's owner has. view: the object whose levels count (the same, but for prims). */
void ObjectDrawLists(Object* owner, Object* object, Object* view, Mtx matrix, s32 kind, s32 r8, s32 lit, s32 r10, s32 notIn, s32 channel,
                     s32 rounds) {
    LightSources lights;
    s32 cull;
    s32 i;
    PartList* list;
    PartList* last;
    s32 number;
    ObjectPart* part;
    s32 colors, hidden;
    s32 flags;
    Camera* camera;
    s32 plain;

    GXGetCullMode(&cull);
    if (owner->mFlags & kObjectBlends) {
        object->mFlags |= kObjectBlends;
    }
    if (kind != kListsBlended && owner->mLevels[0] != NULL && object->x60_ != 2) {
        for (i = 0; i < kObjectLevels; i++) {
            if (object->mLevels[i]->x60_ != 2) {
                ObjectDrawLists(owner->mLevels[i], object->mLevels[i], view, matrix, kind, r8, lit, r10, notIn, channel, rounds);
            }
        }
    }
    if (kind != kListsShadow && object->mFlags & kObjectTexturesReplaced) {
        while (fn_8004C5F4() > 0) {
        }
        fn_8004C388();
        gVBlanks = 0;
        ObjectMakeLists(owner, view, kind, 1, 1, 1, rounds);
        if (object->mFlags & kObjectBlends) {
            if (kind == kListsBlended) {
                object->mFlags &= ~kObjectTexturesReplaced;
            }
        } else {
            object->mFlags &= ~kObjectTexturesReplaced;
        }
    }
    GXSetArray(9, object->mModel->mPositions, 6);
    GXSetArray(25, object->mModel->mNormals, 3);
    GXSetArray(14, object->mModel->mTexCoords, 4);
    GXSetArray(13, object->mModel->mTexCoords, 4);
    if (kind == kListsBlended) {
        list = owner->mLists.mKinds[1].mFirst;
        last = owner->mLists.mKinds[1].mLast;
    } else if (kind == kListsShadow) {
        list = owner->mLists.mKinds[2].mFirst;
        last = owner->mLists.mKinds[2].mLast;
    } else {
        list = owner->mLists.mKinds[0].mFirst;
        last = owner->mLists.mKinds[0].mLast;
    }
    for (; list != NULL && list <= last; list++) {
        number = list->mPart;
        colors = 0;
        hidden = 0;
        flags = object->mParts[number].mFlags;
        part = &object->mParts[number];
        if (rounds && lbl_80561AB4.mRound != part->mModel->mPlainTexture) {
            continue;
        }
        if (!(flags & 0x400000) || object->mFlags & kObjectWhole) {
            if (view->mLevels[0] == NULL && number != -1 && object->mParts[number].mModel->x42_ != -1) {
                flags = object->mParts[object->mParts[number].mModel->x42_].mFlags;
            }
            if (flags & notIn || object->mParts[number].mOutside == 2 || part->mMeshCount == 0) {
                hidden = 1;
            }
            if (rounds) {
                fn_7F3A911C(part, 0);
                plain = 0;
                if (IS_PLAIN(object)) {
                    plain = 1;
                }
                ObjectSetColor(plain, object);
            }
            if (number != -1 && !hidden) {
                if (part->xf0_ != NULL) {
                    colors = 1;
                }
                if (lit) {
                    if (lbl_8059F24C & 1 && channel != 2) {
                        camera = ViewGet(0);
                        lights.mKinds[0] = kLightLamp;
                        lights.mLights[0] = NULL;
                        lights.mCount = 1;
                        lights.mMode = 0;
                        sGogglesLight[0].mRow[0].x = camera->mEye.x;
                        sGogglesLight[0].mRow[1].x = camera->mEye.y;
                        sGogglesLight[0].mRow[2].x = camera->mEye.z;
                        sGogglesLight[0].mRow[3].x = 100.0f;
                        if (!(object->mFlags & kObjectWarm)) {
                            switch (fn_7F022504()) {
                            case 0x1F:
                                sGogglesLight[0] = part->mLight->mPlaces;
                                sGogglesLight[1] = part->mLight->mColorRows;
                                sGogglesLight[1].mRow[3].x = sGogglesLight[1].mRow[3].y = sGogglesLight[1].mRow[3].z = 255.0f;
                                sGogglesLight[0].mRow[3].x = 100.0f;
                                lights = object->mLights;
                                break;
                            case 0x24:
                                sGogglesLight[0] = part->mLight->mPlaces;
                                sGogglesLight[1] = part->mLight->mColorRows;
                                sGogglesLight[1].mRow[3].x = sGogglesLight[1].mRow[3].y = sGogglesLight[1].mRow[3].z = 0.0f;
                                sGogglesLight[0].mRow[3].x = 1.0f;
                                lights = object->mLights;
                                break;
                            default:
                                sGogglesLight[1].mRow[3].x = sGogglesLight[1].mRow[3].y = sGogglesLight[1].mRow[3].z = 32.0f;
                                sGogglesLight[0].mRow[3].x = 100.0f;
                                break;
                            }
                        } else {
                            sGogglesLight[1].mRow[3].x = sGogglesLight[1].mRow[3].y = sGogglesLight[1].mRow[3].z = 160.0f;
                            sGogglesLight[0].mRow[3].x = 10.0f;
                        }
                        LightingUse(&lights, matrix, (Lighting*)sGogglesLight, colors, channel);
                    } else {
                        LightingUse(&object->mLights, matrix, part->mLight, colors, channel);
                    }
                }
                if (part->xdc_[0] != NULL) {
                    GXSetArray(9, part->xdc_[0], 6);
                } else {
                    GXSetArray(9, object->mModel->mPositions, 6);
                }
                if (part->xdc_[2] != NULL) {
                    GXSetArray(14, part->xdc_[2], 4);
                } else {
                    GXSetArray(14, object->mModel->mTexCoords, 4);
                }
                if (colors) {
                    GXSetArray(11, part->xf0_, 4);
                }
                if (object->mParts[number].mModel->mMeshes != NULL && object->mParts[number].mModel->mMeshes->mFlags & 0x2000) {
                    DrawSetCull(0, 0);
                } else {
                    DrawSetCull(cull, 0);
                }
            } else if (!hidden) {
                DrawSetCull(cull, 0);
            }
            if (!hidden) {
                GXCallDisplayList(list->mList, list->mSize);
            }
        }
        if (number != -1 && object->mParts[number].mModel->mMeshes != NULL && object->mParts[number].mModel->mMeshes->mFlags & 0x2000) {
            DrawSetCull(cull, 0);
        }
    }
}

/* The models seen most lately keep their lists; when kMostModels have some, others aren't drawn. */
void ObjectDraw(Object* object, s32 kind, s32 buffer, s32 always) {
    DrawPad* pad = (DrawPad*)gScratchpad;
    Mtx view;
    s32 i;

    MatrixToMtx(&pad->mView, view);
    ObjectMakeSkin(object, pad->mChannel);
    if (kind == kListsBlended) {
        return;
    }
    for (i = 0; i < gSkinModelCount; i++) {
        if (object->mModel->mResource == gSkinModels[i]) {
            ObjectSetSkin(object, buffer, pad->mChannel);
            if (ObjectSkin(object, view, buffer, pad->mChannel)) {
                ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, pad->mChannel);
            }
            if (sSkinModelOwners[i]->mFlags & kObjectBlends) {
                object->mFlags |= kObjectBlends;
            }
            if (!(object->mFlags & kObjectWhole) || always) {
                ObjectDrawLists(sSkinModelOwners[i], object, object, view, kind, 1, 1, 0, pad->mNotIn, pad->mChannel, 1);
            }
            return;
        }
    }
    if (gSkinModelCount == kMostModels) {
        return;
    }
    GXSetArray(9, object->mModel->mPositions, 6);
    GXSetArray(25, object->mModel->mNormals, 3);
    GXSetArray(14, object->mModel->mTexCoords, 4);
    GXSetArray(13, object->mModel->mTexCoords, 4);
    ObjectSetSkin(object, buffer, pad->mChannel);
    sSkinModelOwners[gSkinModelCount] = ObjectMakeLists(object, object, kind, 0, 1, 1, 1);
    gSkinModels[gSkinModelCount] = object->mModel->mResource;
    gSkinModelCount++;
    if (ObjectSkin(object, view, buffer, pad->mChannel)) {
        ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, pad->mChannel);
    }
    if (!(object->mFlags & kObjectWhole) || always) {
        ObjectDrawLists(sSkinModelOwners[gSkinModelCount - 1], object, object, view, kind, 1, 1, 0, pad->mNotIn, pad->mChannel, 1);
    }
}

void ChannelSetPlanes(Channel* channel) {
    f32 width = channel->mWidth;
    f32 height = channel->mHeight;
    f32 zoom = channel->mZoom;
    f32 aspect = 7.0f / 6.0f * width / height;
    f32 x = SqrtAbs(1.0f + zoom * zoom);
    f32 y = SqrtAbs(aspect * aspect + zoom * zoom);

    sPlanes[0].y = 0.0f;
    sPlanes[0].x = 0.0f;
    sPlanes[0].z = -1.0f;
    sPlanes[0].mDistance = gViewNear;
    sPlanes[1].mDistance = 0.0f;
    sPlanes[1].x = zoom / x;
    sPlanes[1].y = 0.0f;
    sPlanes[1].z = -(1.0f / x);
    sPlanes[2].mDistance = 0.0f;
    sPlanes[2].x = -(zoom / x);
    sPlanes[2].y = 0.0f;
    sPlanes[2].z = -(1.0f / x);
    sPlanes[3].mDistance = 0.0f;
    sPlanes[3].x = 0.0f;
    sPlanes[3].y = zoom / y;
    sPlanes[3].z = -(aspect / y);
    sPlanes[4].mDistance = 0.0f;
    sPlanes[4].x = 0.0f;
    sPlanes[4].y = -zoom / y;
    sPlanes[4].z = -(aspect / y);
}

void ObjectPassPlain(Channel* channel, s32 buffer) {
    s32 cull = 2;

    if (channel->mFlags & kChannelMirrored) {
        cull = 1;
    }
    DrawBegin(cull, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 0, 0);
    RenderView(channel, buffer, 0, cull);
}

void ObjectPassSkin(Channel* channel, s32 buffer) {
    s32 cull = 2;

    if (channel->mFlags & kChannelMirrored) {
        cull = 1;
    }
    DrawBeginSkin(cull, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 0);
    lbl_80561AB4.mAdded = 1;
    RenderView(channel, buffer, 1, cull);
    lbl_80561AB4.mAdded = 0;
}

void ObjectPass2(Channel* channel, s32 buffer) {
    s32 cull = 2;

    if (channel->mFlags & kChannelMirrored) {
        cull = 1;
    }
    DrawBegin(cull, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 0, 0);
    RenderView(channel, buffer, 2, cull);
}

void ObjectPass4And8(Channel* channel, s32 buffer) {
    s32 cull = 2;

    if (channel->mFlags & kChannelMirrored) {
        cull = 1;
    }
    DrawBegin(cull, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 0, 0);
    RenderView(channel, buffer, 4, cull);
    RenderView(channel, buffer, 8, cull);
}

/* Of the shown objects all that don't blend. */
void RenderView(Channel* channel, s32 buffer, s32 mask, s32 cull) {
    DrawPad* pad = (DrawPad*)gScratchpad;
    Mtx view;
    Mtx half;
    Matrix projection;
    s32 k;
    s32 lastArchive;
    s32 round;
    s32 foundCount;
    Object* object;
    s32 groups;
    TextureArchive* at;
    WantedObject* wanted;
    s32 count;
    TextureArchive** archive;
    FoundObject* found;
    void** item;
    DrawList* list;
    s32 i;
    s32 mirrored;
    s32 plain;

    MatrixSlotsForget();
    PSMTXTrans(half, 0.5f, 0.5f, 0.0f);
    GXLoadTexMtxImm(half, 0x52, 0);
    ChannelSetPlanes(channel);
    SeenRead(channel->mWidth / 4, channel->mHeight / 4, channel->mNumber);
    fn_7F3A911C(NULL, 1);
    lbl_80585DE8 = 0;
    list = channel->mLists;
    if (list == NULL) {
        return;
    }
    groups = gShownGroups;
    pad->mWorldToScreen = channel->mWorldToScreen;
    pad->mView = channel->mView;
    pad->mCamera = channel->mCamera;
    pad->mProjection = channel->mProjection;
    pad->mChannel = channel->mNumber;
    pad->mNotIn = kObjectNotIn << channel->mNumber;
    pad->xc8c_ = 0;
    pad->mFogStart = gFogStart;
    pad->mFogEnd = gFogEnd;
    MTX44Transpose(&pad->mProjection, &projection);
    GXSetProjection((f32(*)[4])&projection, 0);
    wanted = pad->mWanted;
    item = list->mItems;
    if (list->mCount != 0 && channel->mNumber == kChannelMain) {
        ReflectionsPrepare();
        DrawSetCull(cull, 0);
    }
    count = 0;
    for (i = list->mCount; i > 0; i--, item++) {
        object = *item;
        if (mask) {
            if (!(object->x14c_ & mask)) {
                continue;
            }
        } else if (object->x14c_ != 0) {
            continue;
        }
        if (object->mFlags & kObjectFreeLater >> 1) {
            continue;
        }
        if (object->mFlags & pad->mNotIn) {
            continue;
        }
        if (object->mFlags & kObjectHidden) {
            continue;
        }
        if (!gShowAllMaps && !(object->mGroups & gShownGroups)) {
            continue;
        }
        if (object->mFlags & 0x2000080) {
            continue;
        }
        if (!gShowAllMaps && object->mGroups != 0 && !(object->mGroups & groups)) {
            continue;
        }
        if (object->x60_ == 2) {
            continue;
        }
        if (object->mParts[0].xf0_ != NULL && !(object->x14c_ & 1)) {
            object->x14c_ |= 1;
            continue;
        }
        wanted[count].mObject = object;
        wanted[count].mTextureSet = object->mTextureSet;
        count++;
    }
    if (count == 0) {
        return;
    }
    found = (FoundObject*)lbl_80585E18;
    foundCount = 0;
    archive = gTextureArchives;
    for (k = gTextureArchiveCount; k > 0; k--) {
        at = *archive;
        if (!(at->mFile->mFlags & kTextureFileShared)) {
            for (i = 0; i < count; i++) {
                if ((s32)at->mName == wanted[i].mTextureSet) {
                    found->mObject = wanted[i].mObject;
                    foundCount++;
                    found->mArchive = at;
                    found++;
                }
            }
        }
        archive++;
    }
    lastArchive = -1;
    DrawForgetTextures();
    MatrixToMtx(&pad->mView, view);
    for (lbl_80561AB4.mRound = 0; lbl_80561AB4.mRound < 2; lbl_80561AB4.mRound++) {
        found = (FoundObject*)lbl_80585E18;
        for (i = foundCount; i > 0; i--) {
            at = found->mArchive;
            mirrored = 0;
            if ((s32)at != lastArchive) {
                at->x348 = 1;
                gDrawTpl = at->mTpl;
                lastArchive = (s32)found->mArchive;
            }
            BumpSetScale(found->mObject->x62_);
            if (channel->mNumber == kChannelSecond) {
                GXSetNumIndStages(0);
                GXSetTevDirect(1);
                GXSetTevDirect(2);
                GXSetTevDirect(3);
            }
            if (found->mObject->mFlags & kObjectMirrored || channel->mFlags & kChannelMirrored) {
                DrawSetCull(1, 0);
                mirrored = 1;
            }
            if (found->mObject->mFlags & kObjectNoFog) {
                fn_7F1DED48(0);
            } else if (lbl_8059F24C & 1 && (found->mObject->mFlags & kObjectWarm || found->mObject->mFlags & 0x20000000)) {
                fn_7F1DED48(0);
            } else {
                fn_7F1DED48(1);
            }
            DrawSetBlend(found->mObject->mAlpha);
            if (found->mObject->mColor.a != 255 && ObjectHasLists(found->mObject)) {
                if (lbl_80561AB4.mRound == 0) {
                    /* see-through: first only its depth, then the nearest surface */
                    GXSetNumTevStages(1);
                    GXSetNumTexGens(0);
                    GXSetNumIndStages(0);
                    GXSetTevDirect(0);
                    GXSetTevColorOp(0, 0, 0, 0, 1, 0);
                    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
                    GXSetColorUpdate(0);
                    GXSetAlphaUpdate(0);
                    GXSetZMode(1, 3, 1);
                    GXSetTevColorIn(0, 15, 15, 15, 12);
                    GXSetTevAlphaIn(0, 7, 7, 7, 6);
                    for (round = 0; round < 2; round++) {
                        lbl_80561AB4.mRound = round;
                        ObjectDraw(found->mObject, kListsPlain, buffer, 0);
                    }
                    if (mask & 1) {
                        DrawBeginSkin(cull, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 0);
                    } else {
                        DrawBegin(cull, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 0, found->mObject->mAlpha);
                    }
                    plain = 0;
                    if (IS_PLAIN(found->mObject)) {
                        plain = 1;
                    }
                    ObjectSetColor(plain, found->mObject);
                    GXSetZMode(1, 2, 1);
                    for (round = 0; round < 2; round++) {
                        lbl_80561AB4.mRound = round;
                        ObjectDraw(found->mObject, kListsPlain, buffer, 0);
                    }
                    GXSetZMode(1, 3, 1);
                    lbl_80561AB4.mRound = 0;
                }
            } else {
                if (mask == 8) {
                    GXSetZMode(1, 1, 0);
                }
                ObjectDraw(found->mObject, kListsPlain, buffer, 0);
            }
            if (mirrored) {
                DrawSetCull(cull, 0);
            }
            found++;
        }
    }
    lbl_80561AB4.mRound = 1;
    GXSetZCompLoc(1);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
}

/* The strips of one part. Returns the list it was given. */
static PartList* PartBuildList(Object* view, ModelPart* first, ModelPart* model, ObjectPart* place, s32 set, Object* object, PartList* list,
                               ObjectPart* part, s32 kind, s32 textured, s32 bumps) {
    Mtx matrix;
    s32 slots[kSlots];
    struct Texture* bump;
    s16* uvs2;
    s32 k;
    u16 uv;
    s32 a;
#ifdef __MWERKS__
    TPLFile* tpl;               /* not set for a texture from any other archive: the one of the strip before, or what the register held */
#else
    TPLFile* tpl = gDrawTpl;
#endif
    s32 isNew;
    s32 only = 0;
    struct Texture* shine;
    ModelWeights* weights;
    ModelMesh* mesh;
    s32 flushed = 1;
    s32 m;
    u16 normal;
    s32 c;
    ObjectMesh* own;
    s32 normals = bumps ? 3 : 1;
    s16* numbers;
    s32 isOther;
    s32 b;
    s16* uvs;
    struct Texture* plain;
    ModelStrip* strip;
    u16 position;
    s32 isFirst;
    s32 i;
    s32 slot;

    if (lbl_80561AB4.xc_) {
        if (part->mModel->mPlainTexture == 0) {
            normals = 3;
            GXSetTevOrder(4, 4, 3, 255);
            GXSetTevOrder(2, 2, 0x101, 255);
        } else {
            normals = 1;
            GXSetTevOrder(2, 2, 3, 255);
        }
    }
    if (first->mMeshes != NULL) {
        only = 0;
    }
    weights = object->mModel->mWeights;
    list->mWeights = weights;
    mesh = model->mMeshes;
    own = part->mMeshes;
    if (view->mLevels[0] == NULL && part->mModel->x42_ != -1) {
        MatrixToMtx(&object->mParts[part->mModel->x42_].mMatrix, matrix);
    } else {
        MatrixToMtx(&place->mMatrix, matrix);
    }
    for (i = 0; i < model->mMeshCount; mesh++, own++, i++) {
        strip = mesh->mStrips;
        if (object->mModel->mPositions == NULL) {
            break;
        }
        if (own->mFlags & 0x2000) {
            isFirst = 0;
            if (!flushed) {
                flushed = 1;
                isFirst = 1;
            }
            if (isFirst) {
                GXFlush();
            }
        }
        if (!(object->x14c_ & 0xE)) {
            if (kind == kListsBlended) {
                if (!(own->mFlags & 0x1000)) {
                    break;
                }
            } else if (kind != 3) {
                if (own->mFlags & 0x1000) {
                    object->mFlags |= kObjectBlends;
                    part->mFlags |= 0x800;
                    break;
                }
            }
        }
        uvs = mesh->x14_;
        uvs2 = uvs;
        if (mesh->x18_ != NULL) {
            uvs = mesh->x18_;
        }
        for (k = 0; k < mesh->mStripCount; strip++, k++) {
            memset(slots, -1, sizeof(slots));
            numbers = strip->mVertices;
            if (textured) {
                bump = mesh->mTextures[1];
                shine = mesh->mTextures[2];
                plain = mesh->mTextures[0];
                isOther = 0;
                if (bump != NULL && shine != NULL && plain != NULL && !only) {
                    a = bump->mIndex;
                    b = shine->mIndex;
                    c = plain->mIndex;
                    if (set != -1 && object->mModel->mTextureSet != bump->mArchive) {
                        isOther = 1;
                    }
                } else {
                    if (plain != NULL) {
                        uvs2 = mesh->x14_;
                        a = plain->mIndex;
                    } else {
                        a = -1;
                    }
                    b = -1;
                    c = -1;
                    if (object->mModel->mTextureSet != plain->mArchive) {
                        isOther = 1;
                    }
                    uvs = mesh->x14_;
                }
                if (set != -1) {
                    if (isOther) {
                        if ((plain->mArchive & 0xFFFFFF) == 0x573DE0) {
                            tpl = lbl_8058A860;
                        } else if ((plain->mArchive & 0xFFFFFF) == 0x1C6F3) {
                            tpl = lbl_8058A85C;
                        }
                    } else {
                        tpl = gDrawTpl;
                    }
                    DrawLoadTextures(tpl, a, b, c, own->mKind, 0);
                }
            }
            for (m = 0; m < strip->mVertexCount; m++) {
                if (numbers[(u16)m] != -1) {
                    sSkinKey = Crc((const u8*)&weights[numbers[(u16)m]], sizeof(ModelWeights));
                    slots[(u16)m] = MatrixSlotFor(numbers[(u16)m], sSkinKey, only | kSlotTexture, &isNew, 0, textured);
                }
            }
            GXBegin(kGXTriangleStrip, normals, strip->mPointCount);
            list->mHasTriangles = 1;
            for (m = 0; m < strip->mPointCount; m++) {
                position = strip->x0_[m];
                slot = slots[((s16*)strip->x18_)[m]];
                normal = strip->x8_[m];
                GXMatrixIndex1x8(slot);
                if (textured && set != -1) {
                    GXMatrixIndex1x8(slot + kGXTexMtx0);
                    if (normals == 3) {
                        GXMatrixIndex1x8(slot + kGXTexMtx0);
                        GXMatrixIndex1x8(slot + kGXTexMtx0);
                    }
                }
                GXPosition1x16(position);
                GXNormal1x16(normal);
                if (textured && set != -1) {
                    uv = strip->x4_[m];
                    if (bumps && normals == 3) {
                        u16 tangent = strip->xc_[m] - 1;
                        u16 binormal = strip->x10_[m] - 2;

                        GXNormal1x16(tangent);
                        GXNormal1x16(binormal);
                    }
                    if (part->xf0_ != NULL) {
                        GXColor1x16(position);
                    }
                    GXTexCoord1x16(uvs[uv]);
                    GXTexCoord1x16(uvs2[uv]);
                }
            }
            GXEnd();
        }
    }
    return list;
}

void MatrixSlotsForget(void) {
    s32 i;

    lbl_80589E70 = 0;
    lbl_80589E68 = 0;
    memset(sSlots, 0, sizeof(sSlots));
    for (i = 0; i < kSlots; i++) {
        sSlots[i].mKey = -1;
    }
    lbl_80585E0C = 0;
}

/* The place of a matrix on the chip. If it isn't there, it takes the one that was used least lately; the list loads it from its
 * array, by its number. */
static s32 MatrixSlotFor(s32 number, u32 key, s32 flags, s32* isKnown, s32 always, s32 textured) {
    s32 oldest = 0;
    s32 i;
    s32 time = ++lbl_80589E70;
    s32 place;
    MatrixSlot* slot = sSlots;

    if (isKnown != NULL) {
        *isKnown = 0;
    }
    for (i = 0; i < kSlots; i++) {
        if (!always && slot->mKey == key) {
            slot->mUsed = lbl_80589E70;
            lbl_80589E68++;
            if (isKnown != NULL) {
                *isKnown = 1;
            }
            return i * 3;
        }
        if (slot->mUsed < time) {
            time = slot->mUsed;
            oldest = i;
        }
        slot++;
    }
    slot = &sSlots[oldest];
    slot->mUsed = lbl_80589E70;
    slot->mKey = key;
    place = oldest * 3;
    if (!(flags & kSlotNormal)) {
        if (flags & kSlotTexture) {
            MatrixLoadNumber(number, place, oldest, textured);
        } else {
            MatrixLoad((f32(*)[4])number, place, oldest, kSlotPosition | kSlotNormal | kSlotTexture);
        }
    }
    return place;
}

static void MatrixLoad(Mtx matrix, s32 place, s32 slot, s32 flags) {
    Mtx scale;
    Mtx direction;
    Mtx half;
    Mtx texture;

    if (flags & kSlotPosition) {
        GXLoadPosMtxImm(matrix, place);
    }
    PSMTXCopy(matrix, direction);
    direction[0][3] = 0.0f;
    direction[1][3] = 0.0f;
    direction[2][3] = 0.0f;
    if (flags & kSlotTexture) {
        PSMTXScale(half, 0.5f, 0.5f, 0.5f);
        PSMTXConcat(half, direction, texture);
        PSMTXTrans(scale, 0.5f, 0.5f, 0.0f);
        GXLoadTexMtxImm(texture, slot * 3 + kGXTexMtx0, 1);
        GXLoadTexMtxImm(scale, 0x52, 0);
    }
    if (flags & kSlotNormal) {
        GXLoadNrmMtxImm(direction, place);
    }
    lbl_80589E6C++;
}

static void MatrixLoadNumber(s32 number, s32 place, s32 slot, s32 textured) {
    GXLoadPosMtxIndx(number, place);
    GXLoadNrmMtxIndx3x3(number, place);
    if (textured) {
        GXLoadTexMtxIndx(number, slot * 3 + kGXTexMtx0, 0);
    }
    lbl_80589E6C++;
}

void PassStateInit(void) {
    lbl_80561AB4.x0_ = 0;
    lbl_80561AB4.xc_ = 1;
    lbl_80561AB4.x14_ = 1;
}

void ObjectDrawInit(void) {
    gSkinModelCount = 0;
    gModelCount = 0;
    sPrimModelCount = 0;
    gStageModelCount = 0;
    ListsReset();
    memset(sSkinModelOwners, 0, sizeof(sSkinModelOwners));
    memset(gSkinModels, 0, kMostModels * sizeof(u32));
    memset(gModelOwners, 0, kMostModels * sizeof(Object*));
    memset(gModels, 0, kMostModels * sizeof(u32));
    memset(sPrimModelOwners, 0, sizeof(sPrimModelOwners));
    memset(sPrimModels, 0, sizeof(sPrimModels));
    memset(gStageModelOwners, 0, sizeof(gStageModelOwners));
    memset(gStageModels, 0, sizeof(gStageModels));
    memset(gRefractOwners, 0, sizeof(gRefractOwners));
    memset(gRefractModels, 0, sizeof(gRefractModels));
    PassStateInit();
}

/* An owner goes: out of each of the tables. */
#define FORGET(name, total, owners, models)     \
    static void name(Object* object) {          \
        s32 kept = 0;                           \
        s32 i;                                  \
        u32 model;                              \
                                                \
        for (i = 0; i < total; i++) {           \
            model = models[i];                  \
            owners[kept] = owners[i];           \
            models[kept] = model;               \
            if (owners[i] != object) {          \
                kept++;                         \
            }                                   \
        }                                       \
        if (kept != total) {                    \
            owners[kept] = NULL;                \
            models[kept] = 0;                   \
            total--;                            \
        }                                       \
    }

FORGET(SkinForget, gSkinModelCount, sSkinModelOwners, gSkinModels)
FORGET(OtherForget, gRefractModelCount, gRefractOwners, gRefractModels)
FORGET(PrimForget, sPrimModelCount, sPrimModelOwners, sPrimModels)
FORGET(StageForget, gStageModelCount, gStageModelOwners, gStageModels)

void ObjectDropLists(Object* object, s32 later) {
    SkinForget(object);
    ObjectForget(object);
    PrimForget(object);
    StageForget(object);
    OtherForget(object);
    fn_7F3AB8E4(object, later);
}

/* Which objects were seen, from a small picture of their numbers. Without one (always, as it seems) all are. */
static void SeenRead(s32 width, s32 height, s32 channel) {
    s32 count = width * height;
    u16* at = lbl_80585DEC;
    s32 i;

    if (lbl_7F493064 || channel) {
        memset(lbl_8058A808, 1, sizeof(lbl_8058A808));
        return;
    }
    for (i = 0; i < count; i++) {
        if (*at < 0x1000 && !lbl_8058A808[*at]) {
            lbl_8058A808[*at] = 1;
        }
        at++;
    }
}

static void ListsAdd(s32 size) {
    sListCount++;
    sListsSize += size;
}

static s32 ListsSize(void) {
    return sListsSize;
}

static s32 ListsCount(void) {
    return sListCount;
}

static void ListsReset(void) {
    sListCount = 0;
    sListsSize = 0;
    sOldList = NULL;
}

static PartList* PartListsAlloc(s32 count) {
    s32 size = count * sizeof(PartList);
    PartList* lists = GV_AllocMemory(size);

    if (lists != NULL) {
        memset(lists, 0, size);
    }
    return lists;
}

void* DisplayListAlloc(s32 size) {
    void* list = GV_AllocMemory(size);

    if (list != NULL) {
        memset(list, 0, size);
    }
    return list;
}

void DisplayListFree(void* list, s32 later) {
    if (list != NULL) {
        if (later) {
            MemoryFreeLater(list);
        } else {
            GV_FreeMemory(list);
        }
    }
}

static void PartListsFree(PartList* lists) {
    if (lists != NULL) {
        GV_FreeMemory(lists);
    }
}

void fn_7F3AB8E4(Object* object, s32 later) {
    s32 i;

    if (object->mLists.mKinds[0].mFirst != NULL) {
        DisplayListFree(object->mLists.mKinds[0].mFirst->mList, later);
        object->mLists.mKinds[0].mFirst = NULL;
    }
    if (object->mLists.mKinds[1].mFirst != NULL) {
        DisplayListFree(object->mLists.mKinds[1].mFirst->mList, later);
        object->mLists.mKinds[1].mFirst = NULL;
    }
    if (object->mLists.mKinds[2].mFirst != NULL) {
        DisplayListFree(object->mLists.mKinds[2].mFirst->mList, later);
        object->mLists.mKinds[2].mFirst = NULL;
    }
    memset(&object->mLists, 0, sizeof(object->mLists));
    ObjectFreeSkin(object, later);
    if (object->mLevels[0] != NULL) {
        for (i = 0; i < kObjectLevels; i++) {
            fn_7F3AB8E4(object->mLevels[i], later);
        }
    }
}

/* Lets the chip's library write down what drawing each part would send. The first of the entries it returns has the memory, big enough
 * for the last time's size or anything. */
static PartList* ObjectBuildLists(Object* object, Object* view, s32 kind, s32 keep, s32 textured, s32 bumps) {
    DrawPad* pad = (DrawPad*)gScratchpad;
    Mtx matrix;
    ObjectLists lists;
    s32 all;
    ObjectPart* part;
    ModelPart* model;
    s32 i;
    s32 size;
    PartList* list;
    PartList* first;
    u8* end;
    s32 written;
    s32 k;

    first = NULL;
    lists = object->mLists;
    sOldList = NULL;
    size = 0x32C00;
    if (kind == kListsBlended) {
        if (object->x13c_[1] != -1) {
            size = object->x13c_[1];
        }
    } else if (kind == kListsShadow) {
        if (object->x13c_[2] != -1) {
            size = object->x13c_[2];
        }
    } else if (kind == kListsPlain) {
        if (object->x13c_[0] != -1) {
            size = object->x13c_[0];
        }
    }
    if (object->mPartCount != 0) {
        ListsReset();
        first = list = PartListsAlloc(200);
        list->mList = first->mList = DisplayListAlloc(size);
        list->mSize = 0;
        memset(list->x8_, 0, sizeof(list->x8_));
        memset(list->x5c_, -1, sizeof(list->x5c_));
        memset(&list->mPart, -1, 0x28);
        sOldList = lists.mKinds[0].mFirst;
        lists.mKinds[0].mFirst = list;
        if (kind == kListsBlended) {
            sOldList = lists.mKinds[1].mFirst;
        } else if (kind == kListsShadow) {
            sOldList = lists.mKinds[2].mFirst;
        }
        MatrixToMtx(&pad->mView, matrix);
        part = object->mParts;
        model = part->mModel;
        all = size;
        DCInvalidateRange(list->mList, size);
        GXFlush();
        GXResetWriteGatherPipe();
        GXBeginDisplayList(list->mList, size);
        GXResetWriteGatherPipe();
        DrawForgetTextures2();
        MatrixSlotsForget();
        for (i = 0; i < object->mPartCount; i++, part++) {
            end = list->mList;
            if (part->mModel->mMeshCount != 0) {
                list->mHasTriangles = 0;
                if (kind != kListsBlended) {
                    list = PartBuildList(view, model, part->mModel, part, object->mModel->mTextureSet, object, list, part, kind, textured,
                                         bumps);
                } else if (part->mFlags & 0x800) {
                    DrawForgetTextures2();
                    MatrixSlotsForget();
                    list = PartBuildList(view, model, part->mModel, part, object->mModel->mTextureSet, object, list, part, kind, textured,
                                         bumps);
                }
            }
            list->mPart = i;
            if (list->mHasTriangles) {
                written = GXEndDisplayList();
                GXResetWriteGatherPipe();
                if (written == 0x20) {
                    for (k = 32; k > 0; k--) {
                    }
                }
                list->mSize = written;
                end += written + 0x80;
                ListsAdd(list->mSize + 0x80);
                list++;
                list->mList = end;
                if (!keep) {
                    list->mSize = 0;
                }
                if (sOldList != NULL) {
                    sOldList++;
                }
                DrawForgetTextures2();
                GXFlush();
                MatrixSlotsForget();
                GXBeginDisplayList(list->mList, size);
                GXResetWriteGatherPipe();
            }
        }
        written = GXEndDisplayList();
        GXResetWriteGatherPipe();
        DCFlushRange(first->mList, all);
        list->mSize = written;
        ListsAdd(list->mSize + 0x80);
    }
    return first;
}

static const GXColor kWhite = {255, 255, 255, 255};

/* For the pictures of shadows: only depth, in a square of the frame buffer. */
void ShadowSettings(s32 matrices, f32 width, f32 height, f32 x, f32 y) {
    u32 left, top, wide, high;

    DrawSetCull(2, 0);
    GXSetViewport(x, y, width, height, 0.0f, 1.0f);
    high = TO_U32(height);
    wide = TO_U32(width);
    top = TO_U32(y);
    left = TO_U32(x);
    GXSetScissor(left, top, wide, high);
    GXSetScissorBoxOffset(0, 0);
    GXSetDispCopySrc(0, 0, 512, 448);
    GXSetDispCopyDst(512, 448);
    GXInvalidateVtxCache();
    GXClearVtxDesc();
    if (matrices) {
        GXSetVtxDesc(0, 1);
        GXSetVtxDesc(9, 3);
        GXSetVtxDesc(10, 3);
    } else {
        GXSetVtxDesc(9, 3);
    }
    GXSetTevColor(1, kWhite);
    GXSetNumChans(1);
    GXSetChanCtrl(4, 0, 1, 1, 0, 0, 2);
    GXSetTevOrder(0, 255, 255, 4);
    GXSetTevAlphaIn(0, 7, 7, 7, 6);
    GXSetTevColorIn(0, 15, 15, 15, 2);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GXSetBlendMode(0, 1, 0, 3);
    GXSetAlphaUpdate(0);
    GXSetDither(0);
}

void fn_7F3ABF14(void) {
    s32 i;

    for (i = 0; i < sPrimModelCount; i++) {
        ObjectDropAll(sPrimModelOwners[i], 0);
    }
}

#define SKIN_SETS(channel) (((channel) & 1) * 2)

void ObjectMakeSkin(Object* object, s32 channel) {
    s32 size = object->mModel->mWeightCount * sizeof(Mtx);
    s32 normals = object->mModel->mWeightCount * 0x24;
    s32 first = SKIN_SETS(channel);
    s32 end = first + 2;
    s32 i;
    u8* at;

    if (object->mSkin[SKIN_SETS(channel)] == NULL) {
        s32 all = size * 2;

        all += normals;
        at = GV_AllocMemory(all * 2);
        for (i = first; i < end; i++) {
            object->mSkin[i] = (f32*)at;
            at += size;
            object->mSkinNormals[i] = (f32*)at;
            at += normals;
            object->mSkin2[i] = (f32*)at;
            at += size;
        }
    }
}

static void ObjectFreeSkin(Object* object, s32 later) {
    s32 first, i, end;

    for (first = 0; first <= 2; first += 2) {
        if (object->mSkin[first] != NULL) {
            end = first + 2;
            if (later) {
                MemoryFreeLater(object->mSkin[first]);
            } else {
                GV_FreeMemory(object->mSkin[first]);
            }
            for (i = first; i < end; i++) {
                object->mSkin[i] = NULL;
                object->mSkinNormals[i] = NULL;
                object->mSkin2[i] = NULL;
            }
        }
    }
    object->mSkinBuffer = -1;
}

#ifndef __MWERKS__
/* PSMTXInverse sets nothing for a bone without an inverse (one made as small as 0). The game's SkinSetNormals then goes on with
 * what its stack has: the inverse of the bone before, and for the first bone what ObjectBones left there. */
static Mtx sInverse;
#endif

/* What each part does to the model's points: they are given where the model stands. */
static void ObjectBones(Object* object, Mtx* bones) {
    Matrix matrix;
    Vec4 back;
    s32 i;
    Matrix* place;

    back.w = 1.0f;
    for (i = 0; i < object->mPartCount; i++) {
        place = &object->mParts[i].mMatrix;
        memcpy(&matrix, place, sizeof(matrix));
        if (i < object->mPartCount) {
            back.x = -object->mParts[i].mModel->mOrigin.x;
            back.y = -object->mParts[i].mModel->mOrigin.y;
            back.z = -object->mParts[i].mModel->mOrigin.z;
            MatrixApply(place, &back, &matrix.mRow[3]);
        }
        MatrixToMtx(&matrix, bones[i]);
    }
#ifndef __MWERKS__
    if (object->mPartCount > 0) {
        memcpy(sInverse[0], &back, sizeof(back));
        memcpy(sInverse[1], &matrix, 2 * sizeof(back));
    }
#endif
}

/* If the other buffer has them, it is only the camera that moved since. */
s32 ObjectSkin(Object* object, Mtx view, s32 buffer, s32 channel) {
    DrawPad* pad = (DrawPad*)gScratchpad;
    Mtx other;
    Mtx matrix;
    ModelWeights* weights;
    s32 i;
    s32 now, before;
    s32 count;
    Mtx* bones = pad->mBones;
    ModelWeights* weigh;
    s32 k, n;
    s32 weight, part;
    f32 scale;
    f32* from;
    f32* to;

    if (channel == 2) {
        channel = 0;
    }
    now = buffer + channel * 2;
    before = buffer + (channel ^ 1) * 2;
    if (object->mSkinBuffer == now) {
        return 0;
    }
    if (object->mSkinBuffer == before) {
        MatrixToMtx(&gChannels[before].mView, other);
        ObjectSkinAgain(object, other, view, buffer, channel);
        object->mSkinBuffer = now;
        return 1;
    }
    object->mSkinBuffer = now;
    weights = object->mModel->mWeights;
    count = object->mModel->mWeightCount;
    PSMTXScale(sHalf, 0.5f, 0.5f, 0.5f);
    ObjectBones(object, bones);
    for (i = 0; i < count; i++) {
        weigh = &weights[(u16)i];
        memset(matrix, 0, sizeof(matrix));
        for (k = 0; k < 4; k++) {
            weight = weigh->mWeights[k];
            part = weigh->mParts[k];
            if (weight == 0x80) {
                memcpy(matrix, bones[part], sizeof(matrix));
            } else if (weight != 0 && part != 0xFF) {
                scale = weight / 128.0f;
                from = (f32*)bones[part];
                to = (f32*)matrix;
                for (n = 0; n < 12; n++) {
                    *to = *from++ * scale + *to;
                    to++;
                }
            }
        }
        PSMTXConcat(view, matrix, ((Mtx*)object->mSkin[now])[i]);
        SkinSetNormals(((Mtx*)object->mSkin[now])[i], i, object->mSkinNormals[now], object->mSkin2[now]);
    }
    return 1;
}

/* For directions: the matrix that keeps them at right angles, and the same moved by a half for looking up in a picture. */
static void SkinSetNormals(Mtx matrix, s32 i, f32* normals, f32* textures) {
    Mtx turned;
#ifdef __MWERKS__
    Mtx inverse;
#else
#define inverse sInverse
#endif
    Mtx half;
    f32* to;

    PSMTXInverse(matrix, inverse);
    PSMTXTranspose(inverse, turned);
    PSMTXConcat(turned, sHalf, half);
    PSMTXCopy(half, ((Mtx*)textures)[i]);
    to = &normals[i * 9];
    memcpy(to, turned[0], 12);
    memcpy(to + 3, turned[1], 12);
    memcpy(to + 6, turned[2], 12);
#undef inverse
}

void ObjectFlushSkin(Object* object, s32 count, s32 buffer, s32 channel) {
    s32 now;
    u32 size;

    if (channel == 2) {
        channel = 0;
    }
    now = buffer + channel * 2;
    size = count * 0x30;
    DCFlushRange(object->mSkin[now], size);
    DCFlushRange(object->mSkinNormals[now], count * 0x24);
    DCFlushRange(object->mSkin2[now], size);
}

void ObjectSetSkin(Object* object, s32 buffer, s32 channel) {
    s32 now;

    if (channel == 2) {
        channel = 0;
    }
    now = buffer + channel * 2;
    GXSetArray(21, object->mSkin[now], 0x30);
    GXSetArray(22, object->mSkinNormals[now], 0x24);
    GXSetArray(23, object->mSkin2[now], 0x30);
}

s32 BumpSetScale(s8 scale) {
    f32 matrix[2][3] = {{0.5f, 0.0f, 0.0f}, {0.0f, 0.5f, 0.0f}};
    s32 before = lbl_7F493338;

    if (before != scale) {
        lbl_7F493338 = scale;
        GXSetIndTexMtx(1, matrix, scale);
    }
    return before;
}

void ObjectSetColor(s32 plain, Object* object) {
    s32 stage, picture;
    GXColor color;

    if (!lbl_80561AB4.x0_) {
        stage = 2;
        picture = 2;
    } else {
        stage = 4;
        picture = 4;
    }
    if (stage != lbl_80561AB4.mState) {
        GXSetTevOrder(stage, picture, 3, 255);
        GXSetTevColorOp(stage, 0, 0, 0, 1, 0);
        GXSetTevAlphaOp(stage, 0, 0, 0, 1, 0);
        lbl_80561AB4.mState = stage;
    }
    color = object->mColor;
    GXSetTevColor(1, color);
    if (lbl_80561AB4.x14_) {
        GXSetTevAlphaIn(stage, 7, 4, 1, 7);
    } else {
        GXSetTevAlphaIn(stage, 7, 6, 7, 4);
    }
    if (plain) {
        GXSetTevColorIn(lbl_80561AB4.mState, 15, 0, 2, 1);
    } else {
        GXSetTevColorIn(lbl_80561AB4.mState, 15, 0, 8, 1);
    }
}

/* One transparent part: ObjectDrawLists for a single list. */
static void SortedPartDraw(Object* owner, Object* object, Object* view, ObjectPart* part, Mtx matrix, s32 kind, s32 r9, s32 lit, s32 r0,
                           s32 notIn, s32 number, PartList* list) {
    DrawPad* pad = (DrawPad*)gScratchpad;
    s32 cull;
    s32 i;
    s32 flags;
    s32 colors;
    s32 plain;

    GXGetCullMode(&cull);
    if (owner->mFlags & kObjectBlends) {
        object->mFlags |= kObjectBlends;
    }
    if (object->mSerial < 1 && (object->mPartCount == 0 || (kind == kListsPlain && !lbl_8058A808[object->mSerial]))) {
        return;
    }
    if (kind != kListsShadow && object->mFlags & kObjectTexturesReplaced) {
        while (fn_8004C5F4() > 0) {
        }
        fn_8004C388();
        gVBlanks = 0;
        ObjectMakeLists(object, view, kind, 1, 1, 1, 1);
        object->mFlags &= ~kObjectTexturesReplaced;
    }
    fn_7F3A911C(part, 0);
    plain = 0;
    if (IS_PLAIN(object)) {
        plain = 1;
    }
    ObjectSetColor(plain, object);
    GXSetArray(9, object->mModel->mPositions, 6);
    GXSetArray(25, object->mModel->mNormals, 3);
    GXSetArray(14, object->mModel->mTexCoords, 4);
    GXSetArray(13, object->mModel->mTexCoords, 4);
    if (list == NULL) {
        return;
    }
    i = list->mPart;
    if (i < 0) {
        return;
    }
    if (i >= object->mPartCount) {
        return;
    }
    flags = part->mFlags;
    colors = 0;
    if (i != number) {
        return;
    }
    if (part->xf0_ != NULL) {
        colors = 1;
    }
    if (lit) {
        if (lbl_8059F24C & 1 && pad->mChannel != 2) {
            Camera* camera = ViewGet(0);
            LightSources lights;
            Matrix light[2] = {
                {{{0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}}},
                {{{255.0f, 255.0f, 255.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {160.0f, 160.0f, 160.0f, 0.0f}}}
            };                          /* a Lighting, as sGogglesLight */

            lights.mKinds[0] = kLightLamp;
            lights.mLights[0] = NULL;
            lights.mCount = 1;
            lights.mMode = 0;
            light[0].mRow[0].x = camera->mEye.x;
            light[0].mRow[1].x = camera->mEye.y;
            light[0].mRow[2].x = camera->mEye.z;
            light[0].mRow[3].x = 100.0f;
            if (!(object->mFlags & kObjectWarm)) {
                switch (fn_7F022504()) {
                case 0x1F:
                    light[0] = part->mLight->mPlaces;
                    light[1] = part->mLight->mColorRows;
                    light[1].mRow[3].x = light[1].mRow[3].y = light[1].mRow[3].z = 255.0f;
                    light[0].mRow[3].x = 100.0f;
                    lights = object->mLights;
                    break;
                case 0x24:
                    light[0] = part->mLight->mPlaces;
                    light[1] = part->mLight->mColorRows;
                    light[1].mRow[3].x = light[1].mRow[3].y = light[1].mRow[3].z = 0.0f;
                    light[0].mRow[3].x = 1.0f;
                    lights = object->mLights;
                    break;
                default:
                    light[1].mRow[3].x = light[1].mRow[3].y = light[1].mRow[3].z = 32.0f;
                    light[0].mRow[3].x = 100.0f;
                    break;
                }
            } else {
                light[1].mRow[3].x = light[1].mRow[3].y = light[1].mRow[3].z = 160.0f;
                light[0].mRow[3].x = 10.0f;
            }
            LightingUse(&lights, matrix, (Lighting*)light, colors, pad->mChannel);
        } else {
            LightingUse(&object->mLights, matrix, part->mLight, colors, pad->mChannel);
        }
    }
    if (part->xdc_[0] != NULL) {
        GXSetArray(9, part->xdc_[0], 6);
    } else {
        GXSetArray(9, object->mModel->mPositions, 6);
    }
    if (part->xdc_[2] != NULL) {
        GXSetArray(14, part->xdc_[2], 4);
    } else {
        GXSetArray(14, object->mModel->mTexCoords, 4);
    }
    if (colors) {
        GXSetArray(11, part->xf0_, 4);
    }
    if (view->mLevels[0] == NULL && i != -1 && object->mParts[i].mModel->x42_ != -1) {
        flags = object->mParts[object->mParts[i].mModel->x42_].mFlags;
    }
    if (object->mParts[i].mModel->mMeshes != NULL && object->mParts[i].mModel->mMeshes->mFlags & 0x2000) {
        DrawSetCull(0, 0);
    } else {
        DrawSetCull(cull, 0);
    }
    if (view->mLevels[0] == NULL && flags & notIn) {
        return;
    }
    if (list->mList != NULL) {
        GXCallDisplayList(list->mList, list->mSize);
    }
}

void ObjectDrawWhole(Object* object, ObjectPart* part, s32 r5, s32 kind, s32 buffer, Channel* channel, s32 r9, Mtx matrix) {
    DrawPad* pad = (DrawPad*)gScratchpad;
    Matrix projection;
    s32 i;
    s32 plain;

    MTX44Transpose(&channel->mProjection, &projection);
    GXSetProjection((f32(*)[4])&projection, 0);
    MatrixToMtx(&channel->mView, matrix);
    BumpSetScale(object->x62_);
    if (object->mFlags & kObjectMirrored) {
        DrawSetCull(1, 0);
    } else {
        DrawSetCull(2, 0);
    }
    if (object->mParts[0].xf0_ != NULL) {
        if (channel->mFlags & kChannelMirrored) {
            DrawBeginSkin(1, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 0);
            object->x14c_ |= 1;
        } else {
            DrawBeginSkin(2, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 0);
            object->x14c_ |= 1;
        }
    }
    DrawSetBlend(object->mAlpha);
    if (channel->mNumber == kChannelSecond) {
        GXSetNumIndStages(0);
        GXSetTevDirect(1);
        GXSetTevDirect(2);
        GXSetTevDirect(3);
    }
    plain = 0;
    if (IS_PLAIN(object)) {
        plain = 1;
    }
    ObjectSetColor(plain, object);
    ObjectMakeSkin(object, channel->mNumber);
    GXSetZMode(1, 3, 0);
    for (i = 0; i < gModelCount; i++) {
        if (object->mModel->mResource == gModels[i]) {
            ObjectSetSkin(object, buffer, pad->mChannel);
            if (ObjectSkin(object, matrix, buffer, pad->mChannel)) {
                ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, pad->mChannel);
            }
            ObjectDrawLists(gModelOwners[i], object, object, matrix, kind, 1, 1, 0, pad->mNotIn, pad->mChannel, 1);
            return;
        }
    }
    if (gModelCount != kMostModels) {
        gModelOwners[gModelCount] = ObjectMakeLists(object, object, kind, 0, 1, 1, 1);
        gModels[gModelCount] = object->mModel->mResource;
        ObjectSetSkin(object, buffer, pad->mChannel);
        if (ObjectSkin(object, matrix, buffer, pad->mChannel)) {
            ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, pad->mChannel);
        }
        ObjectDrawLists(gModelOwners[gModelCount], object, object, matrix, kind, 1, 1, 0, pad->mNotIn, pad->mChannel, 1);
        gModelCount++;
        return;
    }
    GXSetZMode(1, 3, 1);
}

static PartList* PartListFind(ObjectLists* lists, s32 part) {
    PartList* list = lists->mKinds[1].mFirst;
    PartList* last = lists->mKinds[1].mLast;
    PartList* found = NULL;

    for (; list != NULL && list <= last; list++) {
        if (list->mPart == part) {
            found = list;
            break;
        }
    }
    return found;
}

static void SortedViewSet(Channel* channel, Mtx to) {
    Matrix projection;

    if (sSortedViewIsSet == -1) {
        MTX44Transpose(&channel->mProjection, &projection);
        GXSetProjection((f32(*)[4])&projection, 0);
        MatrixToMtx(&channel->mView, to);
        sSortedViewIsSet = 1;
    }
}

static void SortedViewForget(void) {
    sSortedViewIsSet = -1;
}

/* An object's settings, once for all of its parts that follow each other. */
static void SortedObjectSet(Object* object, Channel* channel, s32 kind) {
    s32 cull, alphaTest, alpha;
    s32 plain;

    if (sSortedIsSet != -1) {
        return;
    }
    BumpSetScale(object->x62_);
    cull = 2;
    switch (kind) {
    case 1:
        alphaTest = 1;
        alpha = 0;
        break;
    case 2:
        alpha = object->mAlpha;
        alphaTest = 0;
        break;
    default:
        if (channel->mFlags & kChannelMirrored) {
            cull = 1;
            alphaTest = 0;
        } else {
            alphaTest = 1;
        }
        alpha = object->mAlpha;
        break;
    }
    DrawBegin(cull, channel->mWidth, channel->mHeight, channel->mX, channel->mY, alphaTest, 0, alpha);
    if (object->mFlags & kObjectMirrored || channel->mFlags & kChannelMirrored) {
        DrawSetCull(1, 0);
    }
    if (object->mParts[0].xf0_ != NULL) {
        if (channel->mFlags & kChannelMirrored) {
            DrawBeginSkin(1, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 0);
            object->x14c_ |= 1;
        } else {
            DrawBeginSkin(2, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 0);
            object->x14c_ |= 1;
        }
    }
    if (channel->mNumber == kChannelSecond) {
        GXSetNumIndStages(0);
        GXSetTevDirect(1);
        GXSetTevDirect(2);
        GXSetTevDirect(3);
    }
    DrawSetBlend(object->mAlpha);
    plain = 0;
    if (IS_PLAIN(object)) {
        plain = 1;
    }
    ObjectSetColor(plain, object);
    ObjectMakeSkin(object, channel->mNumber);
    sSortedIsSet = 1;
    sSortedSerial = object->mSerial;
}

/* A see-through object's part: first only its depth, then the nearest surface. */
static void SortedPartDrawFaint(Object* owner, Object* object, ObjectPart* part, Channel* channel, Mtx matrix, s32 notIn, s32 number,
                                PartList* list) {
    s32 plain;

    lbl_80561AB4.x14_ = 0;
    DrawBegin(2, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 1, 0, 0);
    GXSetColorUpdate(0);
    GXSetAlphaUpdate(0);
    GXSetZCompLoc(0);
    GXSetAlphaCompare(6, 200, 0, 3, 255);
    SortedPartDraw(owner, object, object, part, matrix, 1, 1, 1, 0, notIn, number, list);
    lbl_80561AB4.x14_ = 1;
    DrawBegin(2, channel->mWidth, channel->mHeight, channel->mX, channel->mY, 0, 0, object->mAlpha);
    plain = 0;
    if (IS_PLAIN(object)) {
        plain = 1;
    }
    ObjectSetColor(plain, object);
    GXSetZMode(1, 3, 1);
    SortedPartDraw(owner, object, object, part, matrix, 1, 1, 1, 0, notIn, number, list);
    GXSetZMode(1, 3, 1);
    GXSetColorUpdate(1);
}

static void SortedObjectForget(void) {
    sSortedIsSet = -1;
    sSortedSerial = -1;
}

/* The object that has the lists for this one's transparent parts, or NULL. Its matrices are made as well. */
static Object* SortedOwner(Object* object, s32 buffer, Mtx view, s32 channel) {
    s32 i;

    for (i = 0; i < gModelCount; i++) {
        if (object->mModel->mResource == gModels[i]) {
            ObjectSetSkin(object, buffer, channel);
            if (ObjectSkin(object, view, buffer, channel)) {
                ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, channel);
            }
            return gModelOwners[i];
        }
    }
    return NULL;
}

/* The matrices from those of the other channel: out of its view, into this one. */
static void ObjectSkinAgain(Object* object, Mtx from, Mtx view, s32 buffer, s32 channel) {
    Mtx inverse;
    Mtx matrix;
    s32 i;
    s32 now, before;

    if (channel == 2) {
        channel = 0;
    }
    PSMTXInverse(from, inverse);
    PSMTXConcat(from, view, matrix);
    before = buffer + (channel ^ 1) * 2;
    now = buffer + channel * 2;
    for (i = 0; i < object->mModel->mWeightCount; i++) {
        PSMTXConcat(inverse, ((Mtx*)object->mSkin[before])[i], matrix);
        PSMTXConcat(view, matrix, ((Mtx*)object->mSkin[now])[i]);
        SkinSetNormals(((Mtx*)object->mSkin[now])[i], i, object->mSkinNormals[now], object->mSkin2[now]);
    }
}

void ObjectScrollTexture(Object* object, s16 du, s16 dv) {
    s16* uv = object->mParts[0].xdc_[2];
    s32 i;

    if (uv[0] + du >= 0x1000) {
        du -= 0x1000;
    } else if (uv[0] + du <= -0x1000) {
        du += 0x1000;
    }
    if (uv[1] + dv >= 0x1000) {
        dv -= 0x1000;
    } else if (uv[1] + dv <= -0x1000) {
        dv += 0x1000;
    }
    for (i = 0; i < object->mModel->mTexCoordCount; i++) {
        uv[0] += du;
        uv[1] += dv;
        uv += 2;
    }
    DCFlushRange(object->mParts[0].xdc_[2], object->mModel->mTexCoordCount * 4);
}

s32 ChannelSeesPoint(s32 channel, const Vec* point, f32 margin) {
    Vec at;
    Channel* from = &gChannels[channel];
    u32 i;
    Plane* plane;

    ChannelSetPlanes(from);
    PSMTXMultVec((f32(*)[4])&from->mViewTurned, point, &at);
    for (i = 0; i < kPlanes; i++) {
        plane = &sPlanes[i];
        if (PSVECDotProduct(plane, &at) + plane->mDistance < margin) {
            return 0;
        }
    }
    return 1;
}

/* Around its parts' boxes, seen from where it is. */
void ObjectMakeBox(Object* object) {
    Matrix inverse;
    Vec4 corner;
    Vec4 at;
    s32 i, k, place;
    f32 maxX, maxY, maxZ, minX, minY, minZ;

    MatrixInvert(&object->mMatrix, &inverse);
    for (i = 0; i < object->mPartCount; i++) {
        place = i;
        if (object->mParts[i].mModel->x42_ != -1) {
            place = object->mParts[i].mModel->x42_;
        }
        for (k = 0; k < 8; k++) {
            corner.x = k & 1 ? object->mParts[i].mMax.x : object->mParts[i].mMin.x;
            corner.y = k & 2 ? object->mParts[i].mMax.y : object->mParts[i].mMin.y;
            corner.z = k & 4 ? object->mParts[i].mMax.z : object->mParts[i].mMin.z;
            corner.w = 1.0f;
            MatrixApply(&object->mParts[place].mMatrix, &corner, &at);
            MatrixApply(&inverse, &at, &at);
            if (i == 0 && k == 0) {
                maxX = minX = at.x;
                maxY = minY = at.y;
                maxZ = minZ = at.z;
            } else {
                f32 x = at.x;
                f32 y;
                f32 z;

                minX = minX < x ? minX : x;
                y = at.y;
                minY = minY < y ? minY : y;
                z = at.z;
                minZ = minZ < z ? minZ : z;
                maxX = maxX > x ? maxX : x;
                maxY = maxY > y ? maxY : y;
                maxZ = maxZ > z ? maxZ : z;
            }
        }
    }
    object->mMin.x = minX;
    object->mMin.y = minY;
    object->mMin.z = minZ;
    object->mMin.w = 1.0f;
    object->mMax.x = maxX;
    object->mMax.y = maxY;
    object->mMax.z = maxZ;
    object->mMax.w = 1.0f;
}
