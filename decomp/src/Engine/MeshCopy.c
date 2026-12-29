#include "Engine/MeshCopy.h"
#include "Engine/Memory.h"
#include "Engine/Scratchpad.h"

typedef struct Position {
    s16 x, y, z;
} Position;

typedef struct TexCoord {
    s16 u, v;
} TexCoord;

/* The work space. */
#define gWork ((Angles*)gScratchpad)

enum { kMostVertices = 2000 };


void MeshCopyInit(MeshCopy* copy, ObjectPart* part, s32 flags, Model* model, Object* object) {
    ModelPart* counts;
    s16* a;
    s16* b;
    s32 size, i;

    MemClear(copy, sizeof(MeshCopy));
    copy->mFlags = flags;
    copy->mPart = object->mParts;
    size = 0;
    copy->mBuffer = 0;
    counts = part->mModel;
    if (flags & kCopyPositions) {
        size += counts->mVertexCount * 6;
    }
    if (flags & kCopyNormals) {
        size += counts->mVertexCount * 6;
    }
    if (flags & kCopyTexCoords) {
        size += model->mTexCoordCount * 4;
    }
    a = GV_AllocMemory(size);
    copy->mMemory[0] = a;
    if (flags & kCopyOnce) {
        copy->mMemory[1] = b = a;
    } else {
        b = GV_AllocMemory(size);
        copy->mMemory[1] = b;
    }
    if (a == NULL || b == NULL) {
        if (a != NULL) {
            GV_FreeMemory(a);
            copy->mMemory[0] = NULL;
        }
        if (b != NULL) {
            GV_FreeMemory(b);
            copy->mMemory[1] = NULL;
        }
        return;
    }
    copy->mPositions[0] = a;
    copy->mPositions[1] = b;
    if (flags & kCopyPositions) {
        s16* to = a;
        s16* to2 = b;
        s16* from = model->mPositions;

        copy->mPositions[0] = a;
        copy->mPositions[1] = b;
        part->xdc_[0] = copy->mPositions[copy->mBuffer];
        for (i = 0; i < counts->mVertexCount * 3; i++) {
            *to++ = *from;
            *to2++ = *from++;
        }
        a = to;
        b = to2;
    }
    if (flags & kCopyNormals) {
        s16* to = a;
        s16* to2 = b;
        s32 i;
        s16* from = model->mNormals;

        copy->mNormals[0] = a;
        copy->mNormals[1] = b;
        part->xdc_[1] = copy->mNormals[copy->mBuffer];
        for (i = 0; i < counts->mVertexCount * 3; i++) {
            *to++ = *from;
            *to2++ = *from++;
        }
        a = to;
        b = to2;
    }
    if (flags & kCopyTexCoords) {
        s16* to = a;
        s16* to2 = b;
        s32 i;
        s16* from = model->mTexCoords;

        copy->mTexCoords[0] = a;
        copy->mTexCoords[1] = b;
        part->xdc_[2] = copy->mTexCoords[copy->mBuffer];
        for (i = 0; i < model->mTexCoordCount * 2; i++) {
            *to++ = *from;
            *to2++ = *from++;
        }
    }
}

/* With normals it sets the positions once more, not the normals. */
void MeshCopyUse(MeshCopy* copy) {
    ObjectPart* part;
    s32 flags;

    flags = copy->mFlags;
    part = copy->mPart;

    if (flags & kCopyPositions) {
        part->xdc_[0] = copy->mPositions[copy->mBuffer];
    }
    if (flags & kCopyNormals) {
        part->xdc_[0] = copy->mPositions[copy->mBuffer];
    }
    if (flags & kCopyTexCoords) {
        part->xdc_[2] = copy->mTexCoords[copy->mBuffer];
    }
}

void fn_7F3B6F40(MeshCopy* copy) {
}

void MeshCopyFree(MeshCopy* copy) {
    MemoryFreeLater(copy->mMemory[0]);
    if (!(copy->mFlags & kCopyOnce)) {
        MemoryFreeLater(copy->mMemory[1]);
    }
}

void fn_7F3B6F88(Vec4* from, s32 count) {
}

void MeshCopyPutAll(MeshCopy* copy, const VertexNumber* index) {
    Angles* from;
    ModelPart* counts;
    s32 i;
    Position* to;

    counts = copy->mPart->mModel;
    to = (Position*)copy->mPositions[copy->mBuffer];
    from = gWork;
    for (i = 0; i < counts->mVertexCount; i++, from++, to++) {
        to->x = from->x;
        to->y = from->y;
        to->z = from->z;
    }
}

void MeshWorkPositions(Vec4* from, s32 count) {
    s32 i;
    Angles* to = gWork;

    for (i = count; i > 0; i--) {
        to->x = from->x;
        to->y = from->y;
        to->z = from->z;
        to->w = 0x1000;
        from++;
        to++;
    }
}

void MeshCopyPutPositions(MeshCopy* copy, const VertexNumber* index, s32 count) {
    char done[kMostVertices];
    Angles* work = gWork;
    Position* to;
    s32 i;
    s16 x, y, z;

    to = (Position*)copy->mPositions[copy->mBuffer];
    MemClear(done, sizeof(done));
    copy->mPart->xdc_[0] = to;
    for (i = 0; i < count; i++) {
        x = work[index[i].mNumber].x;
        y = work[index[i].mNumber].y;
        z = work[index[i].mNumber].z;
        if (!done[index[i].mNumber]) {
            to->x = x;
            to->y = y;
            to->z = z;
            to++;
            done[index[i].mNumber] = 1;
        }
    }
}

void MeshWorkNormals(Vec4* from, s32 count) {
    Angles* to = gWork;
    f32 scale;

    while (count > 0) {
        scale = 1.0f / SqrtAbs(from->x * from->x + from->y * from->y + from->z * from->z);
        scale = 32767.0f * scale;
        to->x = from->x * scale;
        to->y = from->y * scale;
        to->z = from->z * scale;
        from++;
        to++;
        count--;
    }
}

/* Its marks are not cleared first, it begins one after the last vertex, and it reads the normals as if they were closer together than
   MeshWorkNormals put them. */
void MeshCopyPutNormals(MeshCopy* copy, const VertexNumber* index, s32 count) {
    char done[kMostVertices];
    Position* work = (Position*)gWork;
    Position* to = (Position*)copy->mNormals[copy->mBuffer];
    s32 i;
    s16 x, y, z;

    copy->mPart->xdc_[1] = to;
    for (i = count; i > 0; i--) {
        x = work[index[i].mNumber].x;
        y = work[index[i].mNumber].y;
        z = work[index[i].mNumber].z;
        if (!done[index[i].mNumber]) {
            to->x = x;
            to->y = y;
            to->z = z;
            to++;
            done[index[i].mNumber] = 1;
        }
    }
}

void MeshWorkTexCoords(Vec4* from, s32 count) {
    TexCoord* to = (TexCoord*)gWork;
    s32 i;

    for (i = 0; i < count; i++) {
        to->u = 32767.0f * from->x;
        to->v = 32767.0f * from->y;
        from++;
        to++;
    }
}

void MeshCopyPutTexCoords(MeshCopy* copy, const VertexNumber* index, s32 count) {
    char done[kMostVertices];
    TexCoord* work = (TexCoord*)gWork;
    TexCoord* to = (TexCoord*)copy->mTexCoords[copy->mBuffer];
    s32 i;
    s16 u, v;

    copy->mPart->xdc_[2] = to;
    for (i = count; i > 0; i--) {
        u = work[index[i].mNumber].u;
        v = work[index[i].mNumber].v;
        if (!done[index[i].mNumber]) {
            to->u = u;
            to->v = v;
            to++;
            done[index[i].mNumber] = 1;
        }
    }
}

void MeshCopySwap(MeshCopy* copy) {
    if (!(copy->mFlags & kCopyOnce)) {
        copy->mBuffer = 1 - copy->mBuffer;
    }
}
