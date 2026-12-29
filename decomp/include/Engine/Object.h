#ifndef ENGINE_OBJECT_H
#define ENGINE_OBJECT_H

#include "Engine/Light.h"
#include "Engine/Prim.h"
#include "Sdk/GX.h"

struct Texture;                     /* Engine/Texture.h */

/* A model file in memory: parts that hang on each other like bones, each made of meshes, a mesh of strips of triangles. */

typedef struct ModelStrip {
    u16* x0_;                       /* 0x00  for each point: which position (and color) */
    u16* x4_;                       /* 0x04  which texture coordinates */
    u16* x8_;                       /* 0x08  which normal */
    u16* xc_;                       /* 0x0C  tangent, + 1 */
    u16* x10_;                      /* 0x10  binormal, + 2 */
    s16* mVertices;                 /* 0x14  which of the model's mWeights each vertex has, or -1 */
    void* x18_;                     /* 0x18  s16s: which of mVertices each point has */
    u16 mPointCount;                /* 0x1C */
    u16 mVertexCount;               /* 0x1E */
} ModelStrip;
CHECK_SIZEOF(ModelStrip, 0x20);

typedef struct ModelMesh {
    s32 mFlags;                     /* 0x00 */
    struct Texture* mTextures[3];   /* 0x04  names in the file, pointers once it is loaded */
    u16 mStripCount;                /* 0x10 */
    u16 mPointCount;                /* 0x12  of all its strips */
    s16* x14_;                      /* 0x14  pairs */
    void* x18_;                     /* 0x18 */
    u8 x1c_[2];
    s16 mKind;                      /* 0x1E */
    ModelStrip* mStrips;            /* 0x20 */
} ModelMesh;
CHECK_SIZEOF(ModelMesh, 0x24);

typedef struct ModelPart {
    s32 mFlags;                     /* 0x00 */
    s32 mPlainTexture;              /* 0x04  1: all its meshes have the texture 0x9576EF of their set */
    Vec mMin;                       /* 0x08 */
    Vec mMax;                       /* 0x14 */
    Vec x20_;                       /* 0x20 */
    Vec mOrigin;                    /* 0x2C  the point it turns about, in the model */
    u16 mMeshCount;                 /* 0x38 */
    s16 mParent;                    /* 0x3A */
    s32 mName;                      /* 0x3C */
    s16 mVertexCount;               /* 0x40  positions, 6 bytes each, and as many normals */
    s16 x42_;                       /* 0x42  -1: none */
    ModelMesh* mMeshes;             /* 0x44 */
} ModelPart;
CHECK_SIZEOF(ModelPart, 0x48);

/* One version of the model; those for afar are coarser. */
typedef struct ModelLevel {
    s16 mCenter[3];                 /* 0x00  a ball around it all */
    s16 mRadius;                    /* 0x06 */
    s16 mPartCount;                 /* 0x08 */
    struct ModelLevel* mFarther;    /* 0x0C  eight more, or NULL */
    ModelPart* mParts;              /* 0x10 */
} ModelLevel;
CHECK_SIZEOF(ModelLevel, 0x14);

/* The up to four parts that move a vertex, and how much each does (0-255). */
typedef struct ModelWeights {
    u8 mWeights[4];                 /* 0x0 */
    u8 mParts[4];                   /* 0x4  0xFF: none */
} ModelWeights;

typedef struct Model {
    s32 mName;                      /* 0x00 */
    u32 mSkeleton;                  /* 0x04  the number of parts: Game/BoneChain.c counts with it. Equal in models that can stand in for each other */
    u32 mTurnCount;                 /* 0x08  parts that are turned one by one (Object.mTurns) */
    s32 mTextureSet;                /* 0x0C */
    u32 mResource;                  /* 0x10  its file's number: what others find it by */
    u8 x14_[4];
    Vec mMin;                       /* 0x18 */
    Vec mMax;                       /* 0x24 */
    Vec mCenter;                    /* 0x30 */
    s16 mWeightCount;               /* 0x3C */
    s16 mPartCount;                 /* 0x3E  of all its levels together */
    s16 mLevelCount;                /* 0x40 */
    s16 mPositionCount;             /* 0x42 */
    s16 mNormalCount;               /* 0x44 */
    s16 mTexCoordCount;             /* 0x46 */
    s16 x48_;                       /* 0x48  0: none of something (Game/SceneBodyCopy.c looks at it) */
    s16 x4a_;                       /* 0x4A */
    ModelWeights* mWeights;         /* 0x4C */
    void* mPositions;               /* 0x50  6 bytes each */
    void* mNormals;                 /* 0x54  3 bytes */
    void* mTexCoords;               /* 0x58  4 bytes */
    ModelLevel* mLevel;             /* 0x5C  the nearest one */
} Model;
CHECK_SIZEOF(Model, 0x60);

/* A stretch of triangles as the graphics chip takes it, made from a part (Engine/ObjectDraw.h). */
typedef struct PartList {
    void* mList;                    /* 0x00 */
    ModelWeights* mWeights;         /* 0x04  the model's */
    s32 x8_[10];                    /* 0x08  0 */
    s32 mSize;                      /* 0x30  0: not to be drawn */
    s32 mPart;                      /* 0x34  -1: none */
    s32 x38_[9];                    /* 0x38  -1 */
    s32 x5c_[10];                   /* 0x5C  -1 */
    s32 mHasTriangles;              /* 0x84 */
} PartList;
CHECK_SIZEOF(PartList, 0x88);

enum { kListsPlain = 0, kListsBlended = 1, kListsShadow = 2, kListKinds = 3 };     /* the last one is a guess */

typedef struct ObjectLists {
    struct {
        PartList* mFirst;           /* 0x0  NULL: not made */
        PartList* mLast;            /* 0x4 */
    } mKinds[kListKinds];
} ObjectLists;

/* A model drawn somewhere: one block of memory with the object, its parts, and the same again for each level. */

typedef struct ObjectMesh {
    s32 mFlags;                     /* 0x00 */
    u8 x4_[4];
    s16 x8_;                        /* 0x08 */
    u8 xa_[2];
    s16 mKind;                      /* 0x0C */
    u8 xe_, xf_;                    /* 0x0E */
    u8 x10_, x11_, x12_;            /* 0x10  used with the flags 0x40, 0x80, 0x100 */
    u8 x13_;
    u8* mTextures[3];               /* 0x14  each a Texture's x20_, or NULL */
    u8 x20_[0x10];
} ObjectMesh;
CHECK_SIZEOF(ObjectMesh, 0x30);

typedef struct ObjectPart {
    Matrix mMatrix;                 /* 0x000 */
    Matrix x40_;                    /* 0x040  this and the next: a part with the model flag 0x4000 has its parent's */
    Matrix x80_;                    /* 0x080 */
    s32 mFlags;                     /* 0x0C0 */
    s32 mDepth;                     /* 0x0C4  how far away it is: up to 1000000 (Engine/ObjectPlace.c) */
    s16 mOutside;                   /* 0x0C8  of the picture; 0: no, 1: partly, 2: all of it */
    s16 mParent;                    /* 0x0CA */
    s16 mMeshCount;                 /* 0x0CC */
    s16 mModelFlags;                /* 0x0CE */
    u8 xd0_[4];
    Lighting* mLight;               /* 0x0D4 */
    ModelPart* mModel;              /* 0x0D8 */
    void* xdc_[5];                  /* 0x0DC */
    void* xf0_;                     /* 0x0F0  the first part's: if set, a pass leaves the object to another once */
    ObjectMesh* mMeshes;            /* 0x0F4 */
    s32 xf8_, xfc_;                 /* 0x0F8 */
    Vec4 mMin;                      /* 0x100 */
    Vec4 mMax;                      /* 0x110 */
    Vec4 x120_;                     /* 0x120 */
    u8 x130_[0x10];
    s16 mNumber;                    /* 0x140 */
} ObjectPart;
CHECK_SIZEOF(ObjectPart, 0x144);

enum {                              /* as far as they are known */
    kObjectCentered = 0x10,         /* it is moved by mCenter, and its parts have no places of their own */
    kObjectPosed = 0x20,            /* its parts' matrices are made elsewhere */
    kObjectQuaternions = 0x40,      /* mTurns */
    kObjectOwnFog = 0x400,
    kObjectOneBox = 0x40000000,     /* its parts are in the picture when mMin, mMax is */
    kObjectNoCull = 0x80000000,     /* taken to be in the picture, wherever it is */
    kObjectHidden = 0x80,           /* no pass draws it */
    kObjectNotIn = 0x1000,          /* << channel: not drawn there */
    kObjectFreeLater = 0x20000,     /* its memory is freed at the end of the frame */
    kObjectTexturesReplaced = 0x40000,
    kObjectNoFog = 4,
    kObjectWarm = 0x100,            /* bright, and without fog, in the goggles that show warmth (lbl_8059F24C bit 0; a guess) */
    kObjectBlends = 0x800,          /* it has parts that are drawn with the transparent ones */
    kObjectMirrored = 0x80000,      /* the other sides of its triangles are seen */
    kObjectPlainColor = 0x800000,   /* mColor alone, whatever its textures */
    kObjectWhole = 0x10000000       /* its transparent parts are not sorted: all at the place of the first */
};

enum { kObjectLevels = 8 };

typedef struct Object {
    s32 mSerial;                    /* 0x000  counts the objects made */
    union {
        Matrix mMatrix;             /* 0x004  where it is */
        u8 mBones[0x40];            /*        the same, under its first name here */
    };
    Matrix* mParent;                /* 0x044  the part of another object it hangs on, or NULL */
    Model* mModel;                  /* 0x048 */
    struct Object* mNext;           /* 0x04C  a chain of objects that go with it */
    s32 mFlags;                     /* 0x050 */
    union {
        s32 mGroups;                /* 0x054  bits of the maps it is in; 0: drawn in all */
        void* mTextures;            /*        the same, under its first name here */
    };
    s32 mShadowGroup;               /* 0x058 */
    s16 mPartCount;                 /* 0x05C */
    s16 x5e_;                       /* 0x05E */
    s16 x60_;                       /* 0x060  2: not drawn now */
    s8 x62_;                        /* 0x062  for BumpSetScale */
    u8 x63_;
    Lighting* mLight;               /* 0x064 */
    Angles* mTurns;                 /* 0x068  for its bones, on top of the motion's, or NULL */
    Vec4* mPartPlaces;              /* 0x06C  without mTurns: where each part is, seen from its parent, or NULL */
    u8 x70_[4];
    GXColor mColor;                 /* 0x074 */
    s32 mTextureSet;                /* 0x078 */
    u8 x7c_[4];
    f32 mFogStart, mFogEnd;         /* 0x080  with kObjectOwnFog */
    u8 x88_[8];
    struct Object* mShadow;         /* 0x090  the simpler model that casts its shadow */
    u8 x94_[8];
    LightSources mLights;           /* 0x09C  what mLight is made from. mMode 3: one of its meshes is of kind 3 */
    f32* mSkin[4];                  /* 0x100  matrices for each of mModel->mWeights, two sets in turn: 0x30 bytes */
    f32* mSkinNormals[4];           /* 0x110  0x24 bytes */
    f32* mSkin2[4];                 /* 0x120  0x30 bytes */
    s32 mSkinBuffer;                /* 0x130  the set made last, -1: none */
    s32 mAlpha;                     /* 0x134  how it blends: the PlayStation 2's ALPHA register, 0: it doesn't */
    s32 mName;                      /* 0x138 */
    s32 x13c_[3];                   /* 0x13C */
    s32 x148_;                      /* 0x148 */
    s16 x14c_;                      /* 0x14C  bits: passes it was left to; ObjectPassAdded draws those with 1 */
    u8 x14e_[2];
    Vec4 mMin;                      /* 0x150 */
    Vec4 mMax;                      /* 0x160 */
    Vec4 mCenter;                   /* 0x170 */
    ModelLevel* mLevel;             /* 0x180 */
    struct Object* mLevels[kObjectLevels];      /* 0x184  the coarser ones, or none */
    union {
        struct {
            void** x0_;
            s32 x4_;
        } x1a4_[3];                 /* 0x1A4 */
        ObjectLists mLists;         /*        the same: what was made of its parts for drawing */
    };
    ObjectPart mParts[1];           /* 0x1BC  as many as mPartCount */
} Object;
CHECK_OFFSETOF(Object, mTextures, 0x54);
CHECK_OFFSETOF(Object, mLights, 0x9C);
CHECK_OFFSETOF(Object, mSkinBuffer, 0x130);
CHECK_OFFSETOF(Object, mLevels, 0x184);
CHECK_OFFSETOF(Object, mParts, 0x1BC);

/* What ObjectReplaceTextures wants: a part's name and a texture's. */
typedef struct PartTexture {
    s32 mPart;                      /* 0x0 */
    u32 mTexture;                   /* 0x4 */
} PartTexture;

enum { kObjectHeadSize = 0x1BC };   /* the object without its parts */

/* Making and freeing them. x5e: goes to the object's x5e_. Nothing is drawn before ObjectShow (Engine/Channel.h). */
Object* ObjectNew(Model* model, s32 flags, s32 x5e);
Object* ObjectNewFromParts(Model* model, s32 flags, s32 x5e, ModelPart** parts, s32 count);
void* ObjectInit(Object* object, Model* model, Object* whole, ModelLevel* level, s32 flags, s32 x5e);       /* returns its end */
void* ObjectInitFromParts(Object* object, Model* model, Object* whole, ModelLevel* level, s32 flags, s32 x5e, ModelPart** parts,
                          s32 count);
void ObjectFree(Object* object);                                                /* and its shadow and levels */
void ObjectFreeLevel(Object* object);
s32 ObjectNextSerial(void);

void ObjectSetPart(Object* object, Model* model, s32 number, s32 which);        /* a part of another model in place of its own */
void ObjectSpreadPlace(Object* object);                                         /* its levels go where it is */
void ObjectAttach(Object* object, Object* more);                                /* at the end of its chain (mNext) */
void ObjectDetach(Object* object, Object* more);
void ObjectSetShadow(Object* object, Object* shadow);
void ObjectSetAlpha(Object* object, s32 alpha);
void ObjectSimplifyWeights(Object* object);                                     /* its model's, for all */
void fn_7F3AFD10(Object* object);
struct Part;
void fn_7F3AF720(s32 set, struct Part* part);                                   /* empty; for each part of a file in ModelLoad.c */

struct Channel;
struct Object* ChannelFindObject(struct Channel* channel, u32 resource);        /* the first with that model, or NULL */
struct Object* ChannelFindObjectNamed(struct Channel* channel, s32 name);
void ModelMeshFindTextures(s32 archive, ModelMesh* mesh, Model* model);         /* names to pointers; model is not used */
s32 ModelReplaceTextures(u32 resource, PartTexture* list, s32 count);           /* of ChannelFindObject's; 1: some were */
s32 ObjectReplaceTextures(Object* object, PartTexture* list, struct Texture** textures, s32 count);

/* What was prepared for drawing goes, to be made again. */
void ObjectDropAll(Object* object, s32 later);
void ObjectDropLevel(Object* object, s32 later);
void ChannelDropObjects(struct Channel* channel);
void ChannelObjectsFreed(struct Channel* channel);                              /* does nothing */
void ObjectsDropAll(void);

INLINE void ObjectUseTextures(Object* object, s32 set) {
    object->mTextures = CurrentTexture(set);
}

#endif
