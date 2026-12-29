#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Engine/VectorWork.h"
#include "Game/Effects.h"
#include "Runtime/Math.h"
#include "Sdk/MTX.h"

static void WorkToFloats(void);
static void WorkFromShorts(s16* from);

/* The vertex of a part, and of those whose x42_ names it, that is nearest to a place. to: where it is, seen from its part; direction:
   its normal turned round, 128 long. (The game's compiler lost the sign of two of its numbers: it keeps x and y in memory as bytes and
   reads them back without one.) */
void FindNearestVertex(Vec4* to, Vec4* direction, Object* object, s32 part, Vec4* way) {
    s8 x;
    s8 y;
    f32 none;
    s32 last;
    s16* positions;
    u8* normals;
    s32 meshes;
    ModelStrip* strips;
    s32 count;
    s16* position;
    u8* from;
    s8 z;
    ModelStrip* strip;
    ModelMesh* mesh;
    s32 k;
    s32 i;
    ObjectPart* found;
    s32 m;
    s32 n;
    f32 nx;
    f32 ny;
    f32 nz;
    f32 best;
    f32 distance;
    Matrix inverse;
    Vec4 at;
    s32 normal[4];
    s16 vertex[3];

    positions = object->mModel->mPositions;
    normals = object->mModel->mNormals;
    none = 0.0f;
    last = none;
    best = FLT_MAX;

    for (i = 0; i < object->mPartCount; i++) {
        if (i == part || object->mParts[i].mModel->x42_ == part) {
            found = &object->mParts[i];
            mesh = found->mModel->mMeshes;
            meshes = found->mMeshCount;

            MatrixInvertTo(&inverse, &found->mMatrix);
            gVuVec = *way;
            gVuVec.w = 1.0f;
            gVuMatrix = inverse;
            MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
            for (k = 0; k < meshes; k++, mesh++) {
                strips = mesh->mStrips;
                count = (s16)mesh->mStripCount;

                for (m = 0; m < count; m++) {
                    strip = &strips[m];

                    for (n = 0; n < strip->mPointCount; n++) {
                        from = &normals[strip->x8_[n] * 3];
                        position = &positions[strip->x0_[n] * 3];
                        x = from[0];
                        y = from[1];
                        z = from[2];

                        vertex[0] = position[0] - found->mModel->mOrigin.x;
                        vertex[1] = position[1] - found->mModel->mOrigin.y;
                        vertex[2] = position[2] - found->mModel->mOrigin.z;
                        WorkFromShorts(vertex);
                        WorkToFloats();
                        normal[0] = x / 4096.0f;
                        normal[1] = y / 4096.0f;
                        normal[2] = z / 4096.0f;
                        normal[3] = last;
                        PSVECSubtract(&gVuVec2, &gVuVec, &gVuVec3);
                        at = gVuVec2;
                        WorkFromShorts(vertex);
                        normal[0] = -(nx = x);
                        normal[1] = -(ny = y);
                        normal[2] = -(nz = z);
                        normal[3] = 0;
                        distance = PSVECSquareMag(&gVuVec3);
                        WorkToFloats();
                        if (distance < best) {
                            *to = at;
                            Vec4FromInts(direction, normal);
                            direction->x = normal[0];
                            direction->y = normal[1];
                            direction->z = normal[2];
                            direction->w = normal[3];
                            best = distance;
                        }
                        normal[0] = nx / 4096.0f;
                        normal[1] = ny / 4096.0f;
                        normal[2] = nz / 4096.0f;
                        normal[3] = last;
                    }
                }
            }
        }
    }
}

/* The numbers in gVuVec2 become floats, in place. */
static void WorkToFloats(void) {
    IntsToFloat((s32*)&gVuVec2.x, &gVuVec2.x);
    IntsToFloat((s32*)&gVuVec2.y, &gVuVec2.y);
    IntsToFloat((s32*)&gVuVec2.z, &gVuVec2.z);
    IntsToFloat((s32*)&gVuVec2.w, &gVuVec2.w);
}

static void WorkFromShorts(s16* from) {
    s32 x = from[0];
    s32 y = from[1];
    s32 z = from[2];

    ((Ints4*)&gVuVec2)->x = x;
    ((Ints4*)&gVuVec2)->y = y;
    ((Ints4*)&gVuVec2)->z = z;
}
