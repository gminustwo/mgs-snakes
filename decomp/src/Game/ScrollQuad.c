#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"

/* A textured quad of a stage whose picture runs along it. */

typedef struct ScrollQuad {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    s32 mName;                      /* 0x20 */
    s32 mScript;                    /* 0x24 */
    Prim* mPrim;                    /* 0x28 */
    s32 mIsHidden;                  /* 0x2C */
    s16 mSpeedU, mSpeedV;           /* 0x30 */
    s16 mU, mV;                     /* 0x34  how far it has run, 4096 = the whole picture */
    s16 mCornerU[4];                /* 0x38 */
    s16 mCornerV[4];                /* 0x40 */
} ScrollQuad;
CHECK_SIZEOF(ScrollQuad, 0x48);

static void ScrollStep(s16* at, s32 speed) {
    *at += speed;
    if (*at > 4095) {
        *at -= 4095;
    } else if (*at < 0.0f) {
        *at += 4095;
    }
}

static void ScrollQuadMessages(ScrollQuad* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsHidden = 1;
            break;
        case 1:
            self->mIsHidden = 0;
            break;
        case 2:
            ActorEnd(self);
            break;
        }
        message++;
    }
}

static void ScrollQuadUpdate(ScrollQuad* self) {
    Prim* prim;
    PrimVertex* vertices;

    ScrollQuadMessages(self);
    ScrollStep(&self->mU, self->mSpeedU);
    ScrollStep(&self->mV, self->mSpeedV);
    prim = self->mPrim;
    prim->mBuffer ^= 1;
    if (self->mIsHidden == 0) {
        prim->mHidden &= ~0x3000;
    } else {
        prim->mHidden |= 0x3000;
    }
    vertices = prim->mVertices[prim->mBuffer];
    vertices[0].u = self->mCornerU[0] + self->mU;
    vertices[0].v = self->mCornerV[0] + self->mV;
    vertices[1].u = self->mCornerU[3] + self->mU;
    vertices[1].v = self->mCornerV[3] + self->mV;
    vertices[2].u = self->mCornerU[1] + self->mU;
    vertices[2].v = self->mCornerV[1] + self->mV;
    vertices[3].u = self->mCornerU[2] + self->mU;
    vertices[3].v = self->mCornerV[2] + self->mV;
}

static void ScrollQuadEnd(ScrollQuad* self) {
    PrimDelete(self->mPrim);
}

/* One corner, in both copies. */
#define VERTEX(n, corner, flags)                                            \
    vertices1[n].r = vertices0[n].r = 0xFF;                                 \
    vertices1[n].g = vertices0[n].g = 0xFF;                                 \
    vertices1[n].b = vertices0[n].b = 0xFF;                                 \
    vertices1[n].a = vertices0[n].a = 0xFF;                                 \
    vertices1[n].u = vertices0[n].u = self->mCornerU[corner];               \
    vertices1[n].v = vertices0[n].v = self->mCornerV[corner];               \
    vertices1[n].q = vertices0[n].q = 0x1000;                               \
    vertices1[n].mFlags = vertices0[n].mFlags = flags

static s32 ScrollQuadInit(ScrollQuad* self) {
    s32 name;
    Texture* texture;
    Prim* prim;
    Vec4* points0;
    Vec4* points1;
    PrimVertex* vertices0;
    PrimVertex* vertices1;
    Vec4 corner0, corner2, corner3, corner1;

    if (ScriptFind('p') != NULL) {
        ScriptFloats3(ScriptMore(), &corner0.x);
        ScriptFloats3(ScriptMore(), &corner1.x);
        ScriptFloats3(ScriptMore(), &corner2.x);
        ScriptFloats3(ScriptMore(), &corner3.x);
        corner1.w = corner3.w = corner2.w = corner0.w = 1.0f;
    }
    if (ScriptFind('t') != NULL) {
        name = ScriptNextNumber();
    }
    if (ScriptFind('s') != NULL) {
        self->mSpeedU = ScriptNextNumber();
        self->mSpeedV = ScriptNextNumber();
    }
    if (ScriptFind('x') != NULL) {
        self->mCornerU[0] = (f32)ScriptNextNumber();
        self->mCornerV[0] = (f32)ScriptNextNumber();
        self->mCornerU[3] = (f32)ScriptNextNumber();
        self->mCornerV[3] = (f32)ScriptNextNumber();
        self->mCornerU[1] = (f32)ScriptNextNumber();
        self->mCornerV[1] = (f32)ScriptNextNumber();
        self->mCornerU[2] = (f32)ScriptNextNumber();
        self->mCornerV[2] = (f32)ScriptNextNumber();
    }
    texture = TextureFindIn(0xB22F3F, name);
    prim = self->mPrim = PrimNew(0xB0002, 1, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    self->mIsHidden = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    prim->mHidden &= ~0x3000;
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    vertices0 = prim->mVertices[0];
    vertices1 = prim->mVertices[1];
    VERTEX(0, 0, 0x8FFF);
    VERTEX(1, 3, 0x8FFF);
    VERTEX(2, 1, 0xFFF);
    VERTEX(3, 2, 0xFFF);
    points0[0] = corner0;
    points1[0] = corner0;
    points0[1] = corner1;
    points1[1] = corner1;
    points0[2] = corner2;
    points1[2] = corner2;
    points0[3] = corner3;
    points1[3] = corner3;
    return 0;
}

void* NewScrollQuad(s32 name, s32 script) {
    ScrollQuad* self = ActorNew(9, 0x2000, sizeof(ScrollQuad), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScrollQuadUpdate, (ActorFunc)ScrollQuadEnd);
        self->mName = name;
        self->mScript = script;
        if (ScrollQuadInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
