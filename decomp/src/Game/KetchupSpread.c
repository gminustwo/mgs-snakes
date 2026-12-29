#include "Game/KetchupSpread.h"

#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/PutTools.h"

/* A picture on the ground that grows to its size from a small spot. */

typedef struct KetchupSpread {
    ActorListEnd mActor;            /* 0x00  an Actor's first fields */
    Prim* x20_;                     /* 0x20  never made */
    Prim* mPrim;                    /* 0x24 */
    s32 mSpreads;                   /* 0x28 */
    u8 x2c_[4];
} KetchupSpread;
CHECK_SIZEOF(KetchupSpread, 0x30);

static char* sTextures[4] = {"chi01_alp", "chi04_alp", "chi03_alp", "chi05_alp"};      /* "chi" is blood */

void KetchupSpreadEnd(KetchupSpread* self) {
    if (self->x20_ != NULL) {
        PrimDelete(self->x20_);
    }
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

/* The two buffers take turns: what is drawn next is made from the one drawn last. */
void KetchupSpreadUpdate(KetchupSpread* self) {
    Vec4* to;
    Vec4* from;
    s32 i;

    if (self->mSpreads != 0) {
        Prim* prim = self->mPrim;

        from = prim->mPoints[prim->mBuffer];
        prim->mBuffer ^= 1;
        to = prim->mPoints[prim->mBuffer];
        if ((s32)to->x == (s32)from->x && (s32)to->z == (s32)from->z) {
            self->mSpreads = 0;
        }
        i = 4;
        while (--i >= 0) {
            to->x = 0.85f * (from->x - to->x) + from->x;
            to->z = 0.85f * (from->z - to->z) + from->z;
            from++;
            to++;
        }
    }
}

#define ALL(field, value) \
    v0[0].field = v0[1].field = v0[2].field = v0[3].field = v1[0].field = v1[1].field = v1[2].field = v1[3].field = value

static void KetchupMakePrim(Prim* prim, u32 texture, u32 color, f32 left, f32 right, f32 top, f32 bottom) {
    PrimVertex* v0 = prim->mVertices[0];
    PrimVertex* v1 = prim->mVertices[1];

    PrimSetTexture(prim, TextureFind(texture));
    prim->mAlpha = 0x44;
    v0[0].u = v0[2].u = v1[0].u = v1[2].u = 4096.0f * left;
    v0[1].u = v0[3].u = v1[1].u = v1[3].u = 4096.0f * right;
    v0[0].v = v0[1].v = v1[0].v = v1[1].v = 4096.0f * top;
    v0[2].v = v0[3].v = v1[2].v = v1[3].v = 4096.0f * bottom;
    ALL(q, 0x1000);
    v0[0].mFlags = v0[1].mFlags = v1[0].mFlags = v1[1].mFlags = 0x8FFF;
    v0[2].mFlags = v0[3].mFlags = v1[2].mFlags = v1[3].mFlags = 0xFFF;
    ALL(r, color & 0xFF);
    ALL(g, color >> 8 & 0xFF);
    ALL(b, color >> 16 & 0xFF);
    ALL(a, color >> 24 & 0xFF);
}

static s32 KetchupSpreadInit(KetchupSpread* self, CollideBox* boxes, Vec4* at, Vec4* way, u32 color, f32 height) {
    Vec4 place;
    Vec4 down;
    Vec4 side;
    Vec4 corner;
    s32 i;
    Prim* prim;

    if (way != NULL) {
        side.x = way->x;
        side.z = way->z;
    } else {
        side.x = 4.0f * RandomBothWays();
        side.z = 4.0f * RandomBothWays();
    }
    side.y = 0.0f;
    side.w = 1.0f;
    VecNormalize(&side, &side);
    PSVEC4Scale(&side, &corner, -300.0f);
    PSVEC4Subtract(at, &corner, &place);
    down.x = down.z = down.w = 0.0f;
    down.y = -2000.0f;
    if (!(fn_7F32A51C(boxes, &place, &down, &lbl_7F48A658, &lbl_7F493220) & 1)) {
        return -1;
    }
    prim = self->mPrim = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended, 1, 4, 0);
    if (prim == NULL) {
        return Complain("Spill DG_Prim2(Maybe no Memory) : NewKetchapSpread\n");
    }
    KetchupMakePrim(self->mPrim, NameHash(sTextures[Random() & 3]), color, 0.0f, 1.0f, 0.0f, 1.0f);
    self->mSpreads = 1;
    place.y += height;
    corner.y = corner.w = 0.0f;
    i = 4;
    while (--i >= 0) {
        corner.x = (i & 2 ? 1.0f : -1.0f) * (i == 1 || i == 2 ? -side.z : side.x);
        corner.z = (i & 2 ? 1.0f : -1.0f) * (i == 1 || i == 2 ? side.x : side.z);
        PSVEC4Scale(&corner, &corner, i == 3 ? 80.0f : 30.0f);
        PSVEC4Add(&place, &corner, &self->mPrim->mPoints[prim->mBuffer][i]);
        self->mPrim->mPoints[prim->mBuffer ^ 1][i] = place;
    }
    return 0;
}

void* NewKetchupSpread(CollideBox* boxes, Vec4* at, Vec4* way, u32 color, f32 height) {
    KetchupSpread* self = ActorNew(9, 0x2000, sizeof(KetchupSpread), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)KetchupSpreadUpdate, (ActorFunc)KetchupSpreadEnd);
        if (KetchupSpreadInit(self, boxes, at, way, color, height) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
