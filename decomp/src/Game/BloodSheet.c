#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/BloodSheet.h"
#include "Runtime/String.h"

enum { kSheets = 1 };

typedef struct BloodSheet {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    f32 mTime;                      /* 0x34  frames */
    s32 mKind;                      /* 0x38 */
    Matrix* mMatrix;                /* 0x3C */
    Vec4 mPoint;                    /* 0x40  the last corner; w isn't set */
    f32 mRed, mGreen, mBlue;        /* 0x50  what is taken away: the opposite of the color */
    f32 mAlpha;                     /* 0x5C */
    f32 mSize;                      /* 0x60 */
    f32 mAlphaNow;                  /* 0x64  less for the jets */
} BloodSheet;
CHECK_SIZEOF(BloodSheet, 0x68);

/* A jet: beside or above the place, and its far edge moves further away after 15 frames. */
#define JET_CORNER(right, up, way)                                  \
    point.x = self->mSize * jet[k][i].x;                            \
    point.y = self->mSize * jet[k][i].y;                            \
    point.z = jet[k][i].z;                                          \
    point.x += (right) * self->mSize;                               \
    point.y += (up) * self->mSize;                                  \
    part = (self->mTime - 15.0f) / length;                          \
    if (part < 0.0f) {                                              \
        part = 0.0f;                                                \
    }                                                               \
    if (i == 1 || i == 3) {                                         \
        point.y -= (way) * part * self->mSize;                      \
    }

static void BloodSheetUpdate(BloodSheet* self) {
    Vec4 corners[kSheets][4];
    Vec4 flat[kSheets][4] = {{{250.0f, 250.0f, -5.0f, 0.0f}, {250.0f, -250.0f, -5.0f, 0.0f}, {-250.0f, 250.0f, -5.0f, 0.0f},
        {-250.0f, -250.0f, -5.0f, 0.0f}}};
    Vec4 jet[kSheets][4] = {{{15.0f, 15.0f, -5.0f, 0.0f}, {15.0f, -15.0f, -5.0f, 0.0f}, {-15.0f, 15.0f, -5.0f, 0.0f},
        {-15.0f, -15.0f, -5.0f, 0.0f}}};
    Vec4 point;
    s32 alphas[2], reds[2], greens[2], blues[2];
    PrimVertex* vertex;
    Vec4* to;
    s32 i, k, buffer;
    f32 length, part;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    if (self->mKind == 0) {
        length = 60.0f;
    } else if (self->mKind == 1) {
        length = 90.0f;
    } else if (self->mKind == 2) {
        length = 60.0f;
    } else if (self->mKind == 3) {
        length = 120.0f;
    } else if (self->mKind == 4) {
        length = 100.0f;
    }
    if (self->mTime < length) {
        self->mTime += 1.0f;
    }
    for (k = 0; k < kSheets; k++) {
        for (i = 0; i < 4; i++) {
            if (self->mKind == 0) {
                point.x = self->mSize * flat[k][i].x;
                point.y = self->mSize * flat[k][i].y;
                point.z = flat[k][i].z;
            } else if (self->mKind == 1) {
                point.x = self->mSize * jet[k][i].x;
                point.y = self->mSize * jet[k][i].y;
                point.z = jet[k][i].z;
                point.y += -50.0f * self->mSize;
                part = (self->mTime - 15.0f) / length;
                if (part < 0.0f) {
                    part = 0.0f;
                }
                if (i == 1 || i == 3) {
                    point.y -= 170.0f * part * self->mSize;
                }
            } else if (self->mKind == 2) {
                JET_CORNER(100.0f, -70.0f, 100.0f)
            } else if (self->mKind == 3) {
                JET_CORNER(-80.0f, -30.0f, 70.0f)
            } else if (self->mKind == 4) {
                JET_CORNER(-60.0f, -30.0f, 50.0f)
            }
            TransformSet(self->mMatrix);
            TransformDirections(&point, &corners[k][i], 1);
            corners[k][i].x += self->mMatrix->mRow[3].x;
            corners[k][i].y += self->mMatrix->mRow[3].y;
            corners[k][i].z += self->mMatrix->mRow[3].z;
            self->mPoint.x = corners[k][i].x;
            self->mPoint.y = corners[k][i].y;
            self->mPoint.z = corners[k][i].z;
        }
    }
    if (self->mKind == 0) {
        alphas[0] = self->mAlphaNow * (1.0f - self->mTime / length);
        alphas[1] = self->mAlphaNow * (self->mTime / length);
    } else {
        alphas[1] = alphas[0] = self->mAlphaNow;
    }
    for (i = 0; i < 2; i++) {
        reds[i] = self->mRed;
        greens[i] = self->mGreen;
        blues[i] = self->mBlue;
        if (alphas[i] < 0) {
            alphas[i] = 0;
        }
        if (reds[i] < 0) {
            reds[i] = 0;
        }
        if (greens[i] < 0) {
            greens[i] = 0;
        }
        if (blues[i] < 0) {
            blues[i] = 0;
        }
    }
    vertex = self->mPrim->mVertices[buffer];
    to = self->mPrim->mPoints[buffer];
    for (k = 0; k < kSheets; k++) {
        for (i = 0; i < 4; i++) {
            to->x = corners[k][i].x;
            to->y = corners[k][i].y;
            to->z = corners[k][i].z;
            if (i % 4 == 0) {
                vertex->a = alphas[0];
                vertex->r = reds[0];
                vertex->g = greens[0];
                vertex->b = blues[0];
            } else if (i % 4 == 1) {
                vertex->a = alphas[1];
                vertex->r = reds[1];
                vertex->g = greens[1];
                vertex->b = blues[1];
            } else if (i % 4 == 2) {
                vertex->a = alphas[0];
                vertex->r = reds[0];
                vertex->g = greens[0];
                vertex->b = blues[0];
            } else if (i % 4 == 3) {
                vertex->a = alphas[1];
                vertex->r = reds[1];
                vertex->g = greens[1];
                vertex->b = blues[1];
            }
            to++;
            vertex++;
        }
    }
}

static void BloodSheetEnd(BloodSheet* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void BloodSheetInit(BloodSheet* self, Matrix* matrix, s32 kind, u32 color, f32 size) {
    f32 extra, most;

    self->mRed = (s32)(color & 0xFF);
    most = self->mRed;
    self->mGreen = (s32)(0xFF & color >> 8);
    if (most <= self->mGreen) {
        most = self->mGreen;
    }
    self->mBlue = (s32)(0xFF & color >> 16);
    if (most <= self->mBlue) {
        most = self->mBlue;
    }
    self->mAlpha = (s32)(color >> 24);
    extra = 0.1f * most;
    self->mRed = extra + (most - self->mRed);
    self->mGreen = extra + (most - self->mGreen);
    self->mBlue = extra + (most - self->mBlue);
    if (self->mRed > 255.0f) {
        self->mRed = 255.0f;
    }
    if (self->mGreen > 255.0f) {
        self->mGreen = 255.0f;
    }
    if (self->mBlue > 255.0f) {
        self->mBlue = 255.0f;
    }
    self->mPoint.x = 0.0f;
    self->mPoint.y = 0.0f;
    self->mPoint.z = 0.0f;
    self->mMatrix = matrix;
    self->mTime = 0.0f;
    self->mKind = kind;
    if (self->mKind == 0) {
        self->mAlphaNow = self->mAlpha;
    } else if (self->mKind == 1) {
        self->mAlphaNow = 0.5f * self->mAlpha;
    } else if (self->mKind == 2) {
        self->mAlphaNow = 0.4f * self->mAlpha;
    } else if (self->mKind == 3) {
        self->mAlphaNow = 0.35f * self->mAlpha;
    } else if (self->mKind == 4) {
        self->mAlphaNow = 0.45f * self->mAlpha;
    }
    self->mSize = size;
}

static s32 BloodSheetMakeVertices(BloodSheet* self, Prim* prim, Texture* texture, s32 kind) {
    Vec4* point;
    PrimVertex* vertex;
    s32 k, i, corner;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x42;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (k = 0; k < kSheets; k++) {
        for (i = 0; i < 4; i++) {
            point->x = 0.0f;
            point->y = 0.0f;
            point->z = 0.0f;
            corner = i % 4;
            if (kind == 0) {
                if (corner == 0) {
                    vertex->u = 0;
                    vertex->v = 0x1000;
                } else if (corner == 1) {
                    vertex->u = 0;
                    vertex->v = 0;
                } else if (corner == 2) {
                    vertex->u = 0x1000;
                    vertex->v = 0x1000;
                } else if (corner == 3) {
                    vertex->u = 0x1000;
                    vertex->v = 0;
                }
            } else {
                if (corner == 0) {
                    vertex->u = 0;
                    vertex->v = 0xCCC;
                } else if (corner == 1) {
                    vertex->u = 0;
                    vertex->v = 0x199;
                } else if (corner == 2) {
                    vertex->u = 0x1000;
                    vertex->v = 0xCCC;
                } else if (corner == 3) {
                    vertex->u = 0x1000;
                    vertex->v = 0x199;
                }
            }
            vertex->q = 0x1000;
            vertex->mFlags = 0xFFF;
            vertex->r = self->mRed;
            vertex->g = self->mGreen;
            vertex->b = self->mBlue;
            vertex->a = self->mAlpha;
            point++;
            vertex++;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kSheets * 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kSheets * 4 * sizeof(PrimVertex));
    return 1;
}

static s32 BloodSheetMake(BloodSheet* self, Matrix* matrix, s32 kind, u32 color, f32 size) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0002, kSheets, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    if (kind != 0) {
        texture = TextureFind(0x9D27D6);
    } else {
        texture = TextureFind(0x8D27D6);
    }
    if (texture == NULL) {
        return -1;
    }
    BloodSheetInit(self, matrix, kind, color, size);
    BloodSheetMakeVertices(self, prim, texture, kind);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewBloodSheet(Matrix* matrix, s32 kind, u32 color, f32 size) {
    BloodSheet* self = ActorNew(6, kActorNoLowMemory, sizeof(BloodSheet), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodSheetUpdate, (ActorFunc)BloodSheetEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BloodSheetMake(self, matrix, kind, color, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
