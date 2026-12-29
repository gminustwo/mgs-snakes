#include "Game/MovieDecoder.h"
#include "Lib/Vp3.h"
#include "Runtime/String.h"

/* A decoder's memory that doesn't depend on the size of the pictures. */

s32 gVp3Speed;

static void FreeTables(Vp3* self) {
    if (self->x1a8_) {
        MovieFree(self->x1a8_);
    }
    if (self->x2d8_) {
        MovieFree(self->x2d8_);
    }
    if (self->x5e8_) {
        MovieFree(self->x5e8_);
    }
    if (self->x5e0_) {
        MovieFree(self->x5e0_);
    }
    if (self->x1d88_) {
        MovieFree(self->x1d88_);
    }
    if (self->x1d90_) {
        MovieFree(self->x1d90_);
    }
    if (self->x1d98_) {
        MovieFree(self->x1d98_);
    }
    if (self->x134_) {
        MovieFree(self->x134_);
    }
    if (self->xef0_) {
        MovieFree(self->xef0_);
    }
    self->x1d90_ = NULL;
    self->x1a8_ = NULL;
    self->x2d8_ = NULL;
    self->x5e8_ = NULL;
    self->x5e0_ = NULL;
    self->x1d88_ = NULL;
    self->x1d90_ = NULL;
    self->xef0_ = NULL;
    self->x1d98_ = NULL;
    self->x134_ = NULL;
    self->xec_ = NULL;
    self->mBlockPixels = NULL;
    self->x2d4_ = NULL;
    self->x5e4_ = NULL;
    self->x5dc_ = NULL;
    self->mGrayTable = NULL;
    self->mColorTable = NULL;
    self->mChangeTable = NULL;
    self->mColorTable = NULL;
    self->mGoldenColorTable = NULL;
}

#define ALLOC(field, size)             \
    self->field = MovieAlloc(size);    \
    if (self->field == NULL) {         \
        FreeTables(self);              \
        return 0;                      \
    }

enum { kTableSize = 64 * sizeof(s16) + 0x20 };

static s32 AllocTables(Vp3* self) {
    FreeTables(self);
    ALLOC(x1a8_, kTableSize);
    ALLOC(x2d8_, kTableSize);
    ALLOC(x5e8_, kTableSize);
    ALLOC(x5e0_, kTableSize);
    ALLOC(x1d88_, kTableSize);
    ALLOC(x1d90_, 420);             /* more than the others, a slip of the authors */
    ALLOC(x1d98_, kTableSize);
    ALLOC(xef0_, kTableSize);
    self->mBlockPixels = (s16*)VP3_ALIGNED(self->x1a8_);
    self->x2d4_ = (s16*)VP3_ALIGNED(self->x2d8_);
    self->x5e4_ = (s16*)VP3_ALIGNED(self->x5e8_);
    self->x5dc_ = (s16*)VP3_ALIGNED(self->x5e0_);
    self->mGrayTable = (s16*)VP3_ALIGNED(self->x1d88_);
    self->mColorTable = (s16*)VP3_ALIGNED(self->x1d90_);
    self->mChangeTable = (s16*)VP3_ALIGNED(self->x1d98_);
    self->mGoldenColorTable = (s16*)VP3_ALIGNED(self->xef0_);
    return 1;
}

void Vp3End(Vp3** at) {
    if (*at != NULL) {
        FreeTables(*at);
    }
    MovieFree(*at);
    *at = NULL;
}

/* the fields of a Vp3 from mWidth on */
typedef struct Layout {
    u32 mWidth, mHeight, mPitch, mColorPitch, mBlockWidth, mBlockHeight;
} Layout;

Vp3* Vp3New(void) {
    Layout layout = {0, 0, 0, 0, 8, 8};
    Vp3* self = MovieAlloc(sizeof(Vp3));

    if (self == NULL) {
        return NULL;
    }
    memset(self, 0, sizeof(Vp3));
    memcpy(&self->mWidth, &layout, sizeof(layout));
    if (!AllocTables(self)) {
        MovieFree(self);
        return NULL;
    }
    self->mFilter = 9;
    self->mSkip = 0;
    self->mKeyKind = 0;
    self->x24_ = 0;
    self->x28_ = 0;
    self->x2c_ = 0;
    self->mBetter = 70;
    return self;
}

void Vp3Start(void) {
    gVp3Speed = Vp3FindSpeed();
    Vp3ClampInit();
    Vp3Nothing();
    Vp3MakeCodes();
}

void Vp3Stop(void) {
    Vp3FreeCodes();
}
