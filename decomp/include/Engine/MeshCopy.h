#ifndef ENGINE_MESHCOPY_H
#define ENGINE_MESHCOPY_H

#include "Engine/Object.h"

/* A part's positions, normals and texture coordinates copied to memory, twice: one is drawn while the other is written. For faces
   and other things that bend. */

enum {
    kCopyPositions = 1,
    kCopyNormals = 2,
    kCopyTexCoords = 4,
    kCopyOnce = 0x8000              /* both copies are the same memory */
};

typedef struct MeshCopy {
    void* mMemory[2];               /* 0x00 */
    s32 mFlags;                     /* 0x08 */
    ObjectPart* mPart;              /* 0x0C  the object's first */
    s16* mPositions[2];             /* 0x10 */
    s16* mNormals[2];               /* 0x18 */
    s16* mTexCoords[2];             /* 0x20 */
    s32 mBuffer;                    /* 0x28 */
    u8 x2c_[4];
} MeshCopy;
CHECK_SIZEOF(MeshCopy, 0x30);

void MeshCopyInit(MeshCopy* copy, ObjectPart* part, s32 flags, Model* model, Object* object);
void MeshCopyUse(MeshCopy* copy);               /* the part is drawn with what was written */
void fn_7F3B6F40(MeshCopy* copy);
void MeshCopyFree(MeshCopy* copy);
void MeshCopySwap(MeshCopy* copy);

/* For each vertex of a strip: which of the part's it is, less than 2000. */
typedef struct VertexNumber {
    s16 mNumber;
} VertexNumber;

/* First to a work space, then from there to the copy. */
void MeshWorkPositions(Vec4* from, s32 count);
void MeshWorkNormals(Vec4* from, s32 count);
void MeshWorkTexCoords(Vec4* from, s32 count);
void fn_7F3B6F88(Vec4* from, s32 count);         /* does nothing; called where the positions would go to the work space */
void MeshCopyPutAll(MeshCopy* copy, const VertexNumber* index);  /* as many as the model has; index isn't used */
void MeshCopyPutPositions(MeshCopy* copy, const VertexNumber* index, s32 count);
void MeshCopyPutNormals(MeshCopy* copy, const VertexNumber* index, s32 count);
void MeshCopyPutTexCoords(MeshCopy* copy, const VertexNumber* index, s32 count);

#endif
