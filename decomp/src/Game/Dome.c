#include "Game/Dome.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Sdk/MTX.h"

/* A dome of light that grows and fades, more and more slowly, always flat towards the camera. Two layers of it turn on their own; both are
   drawn with the same vertices, only their matrices differ. Now and then it leaves a smaller one behind. */

#define PI 3.1415937f

enum { kLayers = 2, kStripPoints = kDomeColumns * 2, kDomeVertices = kDomeStrips * kStripPoints };

typedef struct Dome {
    Actor mActor;                                   /* 0x0000 */
    PrimVertex mVertices[2][kDomeVertices];         /* 0x0030 */
    Prim* mPrims[kLayers];                          /* 0x1530 */
    Matrix mMatrices[kLayers];                      /* 0x1538 */
    Vec4 mPlaces[kLayers];                          /* 0x15B8 */
    Vec4 mSpeeds[kLayers];                          /* 0x15D8 */
    Vec4 mAngles[kLayers];                          /* 0x15F8  radians */
    Vec4 mSpins[kLayers];                           /* 0x1618 */
    f32 mSizes[kLayers];                            /* 0x1638 */
    f32 mShifts[kDomeRings][kDomeColumns];          /* 0x1640  to the side, in the picture */
    f32 mSize;                                      /* 0x1840 */
    f32 mLastGrowth;                                /* 0x1844  it goes when it grows this slowly */
    f32 mNextSize;                                  /* 0x1848  of those it leaves behind */
    f32 mFirstGrowth;                               /* 0x184C */
    f32 mGrowth;                                    /* 0x1850 */
    f32 mU;                                         /* 0x1854 */
    f32 mWidthU;                                    /* 0x1858  half of the picture: the other half is for moving */
    f32 mTime;                                      /* 0x185C  the picture moves through it, */
    f32 mTimeWhole;                                 /* 0x1860  and begins again after this */
    f32 mDrag;                                      /* 0x1864 */
    f32 mAlpha;                                     /* 0x1868 */
    u32 mColor;                                     /* 0x186C  red is the highest byte */
    s32 mMore;                                      /* 0x1870 */
    s32 mTimer;                                     /* 0x1874  until it leaves the next one */
    u8 x1878_[8];
} Dome;
CHECK_OFFSETOF(Dome, mPrims, 0x1530);
CHECK_OFFSETOF(Dome, mSize, 0x1840);
CHECK_SIZEOF(Dome, 0x1880);


#define WRAP_ANGLE(angle)             \
    if (angle > PI) {                 \
        angle -= 2.0f * PI;           \
    } else if (angle < -PI) {         \
        angle += 2.0f * PI;           \
    }

static void DomeUpdate(Dome* self) {
    Prim* prim;
    Prim* other;
    s32 i;
    PrimVertex* low;
    PrimVertex* high;
    f32* shift;
    s32 k, buffer;
    f32 alpha, u;
    Vec4* place;
    Vec4* speed;
    Vec4* angle;
    Vec4* spin;
    Matrix* matrix;
    f32* size;

    self->mSize += self->mGrowth;
    self->mGrowth *= self->mDrag;
    if (self->mGrowth <= self->mLastGrowth || gDomesEnd) {
        self->mPrims[0]->mFlags |= 0x3000;
        self->mPrims[1]->mFlags |= 0x3000;
        ActorEnd(self);
        return;
    }
    alpha = self->mAlpha * sinf(PI * ((self->mGrowth - self->mLastGrowth) / (self->mFirstGrowth - self->mLastGrowth)));
    if (alpha < 0.0f) {
        alpha = 0.0f;
    } else if (alpha > 255.0f) {
        alpha = 255.0f;
    }
    prim = self->mPrims[0];
    prim->mFlags &= ~0x3000;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    other = self->mPrims[1];
    other->mFlags &= ~0x3000;
    PrimUseTexture(other, gTextureSet);
    other->mBuffer ^= 1;
    low = prim->mVertices[buffer];
    high = low + 1;
    shift = &self->mShifts[0][0];
    u = self->mU + self->mWidthU * self->mTime / self->mTimeWhole;
    for (i = 0; i < kDomeRings; i++) {
        f32 atU = self->mWidthU * i / 8.0f + u;

        if (i == 0) {
            for (k = 0; k < kDomeColumns; k++) {
                low->a = 0;
                low->u = (s32)(4096.0f * (atU + *shift));
                shift++;
                low += 2;
            }
        } else if (i == kDomeRings - 1) {
            for (k = 0; k < kDomeColumns; k++) {
                high->a = 0;
                high->u = (s32)(4096.0f * (atU + *shift));
                shift++;
                high += 2;
            }
        } else {
            for (k = 0; k < kDomeColumns; k++) {
                low->a = high->a = alpha * ((i + k) % 16) / 16.0f;
                low->u = high->u = (s32)(4096.0f * (atU + *shift));
                shift++;
                high += 2;
                low += 2;
            }
        }
    }
    {
        Matrix flat = kIdentity;
        Matrix view;
        Matrix camera;

        flat.mRow[2].z = 0.1f;
        view = gChannels[kChannelMain].mView;
        view.mRow[3] = lbl_7F493220;
        camera = gChannels[kChannelMain].mCamera;
        size = self->mSizes;
        angle = self->mAngles;
        spin = self->mSpins;
        place = self->mPlaces;
        speed = self->mSpeeds;
        matrix = self->mMatrices;
        for (i = 0; i < kLayers; i++, size++, place++, speed++, angle++, spin++, matrix++) {
            Matrix turn;

            PSVEC4Add(place, speed, place);
            speed->y -= kGravity / 2.0f * i / 2.0f;
            place->w = 1.0f;
            PSVEC4Scale(speed, speed, 0.94f);
            angle->x += spin->x;
            WRAP_ANGLE(angle->x);
            angle->y += spin->y;
            WRAP_ANGLE(angle->y);
            turn = kIdentity;
            turn.mRow[0].x *= *size;
            turn.mRow[1].y *= *size;
            turn.mRow[2].z *= *size;
            MatrixTurnX(&turn, &turn, angle->x);
            MatrixTurnY(&turn, &turn, angle->y);
            PSMTX44Concat(&turn, &view, &turn);
            PSMTX44Concat(&turn, &flat, matrix);
            camera.mRow[3] = *place;
            PSMTX44Concat(matrix, &camera, matrix);
        }
    }
    self->mTime += self->mGrowth / self->mFirstGrowth + 0.1f;
    if (self->mTime > self->mTimeWhole) {
        self->mTime = 0.0f;
    }
    if (self->mMore > 0 && self->mTimer > 0) {
        self->mTimer--;
        if (self->mTimer <= 0) {
            u32 gray, color;
            s32 which;
            Vec4 at;

            self->mMore--;
            gray = RandomNext(&gDomeRandom) >> 8 & 0xFF;
            color = (s32)self->mAlpha | (gray << 24 | gray << 16 | gray << 8);
            which = RandomNext(&gDomeRandom) >> 8 & 1;
            place = &self->mPlaces[which];
            speed = &self->mSpeeds[which];
            at = *place;
            at.y += self->mNextSize;
            NewDome(&at, speed, self->mNextSize, 0.15f * RandomNext01(&gDomeRandom) + 0.15f, self->mDrag - 0.01f, color,
                    self->mMore);
        }
    }
}

static void DomeEnd(Dome* self) {
    self->mPrims[1] = fn_7F1C6BB4(self->mPrims[1]);
    self->mPrims[0] = fn_7F1C6BB4(self->mPrims[0]);
}

static void DomeMakeVertices(Dome* self, Prim* prim, Texture* texture) {
    PrimVertex* low;
    PrimVertex* vertex2;
    PrimVertex* high;
    f32 step;
    s32 i;
    u8 r = self->mColor >> 24;
    s32 k;
    PrimVertex* low2;
    f32 shiftMost;
    s32 n, m;
    PrimVertex* vertex;
    f32 moveMost;
    PrimVertex* high2;
    f32* shift;
    u8 g = self->mColor >> 16;
    u8 b = self->mColor >> 8;

    self->mU = texture->mU;
    self->mWidthU = 0.5f * texture->mScaleU;
    vertex = prim->mVertices[0];
    vertex2 = prim->mVertices[1];
    for (n = 0; n < kDomeStrips; n++) {
        for (m = 0; m < kStripPoints; m++) {
            vertex2->q = vertex->q = 0x1000;
            vertex2->mFlags = vertex->mFlags = m == 0 ? 0x8FFF : 0xFFF;
            vertex2->r = vertex->r = r;
            vertex2->g = vertex->g = g;
            vertex2->b = vertex->b = b;
            vertex2->a = vertex->a = 0;
            vertex++;
            vertex2++;
        }
    }
    low = prim->mVertices[0];
    high = low + 1;
    shiftMost = 0.5f * texture->mScaleU / 8.0f;
    low2 = prim->mVertices[1];
    step = texture->mScaleV / 15.0f;
    high2 = low2 + 1;
    moveMost = 0.5f * texture->mScaleV / 16.0f;
    shift = &self->mShifts[0][0];
    for (i = 0; i < kDomeRings; i++) {
        if (i == 0) {
            for (k = 0; k < kDomeColumns; k++) {
                low->v = low2->v = (s32)(4096.0f * (texture->mV + k * step + moveMost * RandomNextBothWays(&gDomeRandom)));
                low += 2;
                low2 += 2;
                *shift++ = shiftMost * RandomNext01(&gDomeRandom);
            }
        } else if (i == kDomeRings - 1) {
            for (k = 0; k < kDomeColumns; k++) {
                high->v = high2->v = (s32)(4096.0f * (texture->mV + k * step + moveMost * RandomNext01(&gDomeRandom)));
                high += 2;
                high2 += 2;
                *shift++ = shiftMost * RandomNext01(&gDomeRandom);
            }
        } else {
            for (k = 0; k < kDomeColumns; k++) {
                low->v = high->v = low2->v = high2->v =
                    (s32)(4096.0f * (texture->mV + k * step + moveMost * RandomNext01(&gDomeRandom)));
                low += 2;
                high += 2;
                low2 += 2;
                high2 += 2;
                *shift++ = shiftMost * RandomNext01(&gDomeRandom);
            }
        }
    }
}

static s32 DomeInit(Dome* self, const Vec4* at, const Vec4* speed, f32 growth) {
    Texture* texture = NULL;
    Vec4* place;
    Vec4* out;
    s32 k;
    Prim* other;
    Prim* prim;
    Vec4* angle;
    Vec4* spin;
    s32 i;
    f32* size;

    self->mAlpha = (s32)(self->mColor & 0xFF) * (0.25f * RandomNext01(&gDomeRandom) + 0.75f);
    self->mTimeWhole = 32.0f * ((2 - self->mMore) / 2.0f) * RandomNext01(&gDomeRandom) + 48.0f;
    self->mTimer = ((u32)RandomNext(&gDomeRandom) >> 8) % 10 + 15;
    self->mNextSize = self->mSize * (0.5f * RandomNext01(&gDomeRandom) + 0.5f);
    self->mLastGrowth = self->mSize * (0.03f * RandomNext01(&gDomeRandom) + 0.02f);
    self->mGrowth = self->mFirstGrowth = self->mSize * growth;
    self->mTime = 0.0f;
    angle = self->mAngles;
    spin = self->mSpins;
    place = self->mPlaces;
    out = self->mSpeeds;
    size = self->mSizes;
    for (i = 0; i < kLayers; i++, place++, out++, angle++, spin++, size++) {
        f32 pitch, part, yaw;
        Vec4 way;
        f32 radius, across;
        f32 turn;

        turn = Atan2F(speed->x, speed->z);
        angle->x = PI / 2.0f * RandomNext01(&gDomeRandom) + turn;
        turn = Atan2F(speed->y, sqrtf(speed->x * speed->x + speed->z * speed->z));
        angle->y = PI / 2.0f * RandomNext01(&gDomeRandom) + turn;
        angle->z = 0.0f;
        spin->x = 0.001f * PI * RandomNext01(&gDomeRandom);
        spin->y = 0.001f * PI * RandomNext01(&gDomeRandom);
        spin->z = 0.0f;
        pitch = PI / 2.0f * RandomNext01(&gDomeRandom);
        yaw = 2.0f * PI * RandomNext01(&gDomeRandom);
        radius = self->mSize * (0.1f * RandomNext01(&gDomeRandom) + 0.1f);
        across = radius * cosf(pitch);
        way.x = across * sinf(yaw);
        way.y = radius * sinf(pitch);
        way.z = across * cosf(yaw);
        part = RandomNext01(&gDomeRandom);
        PSVEC4Add(at, &way, place);
        PSVEC4Add(speed, &way, out);
        PSVEC4Scale(out, out, 0.5f + 0.25f * part);
        *size = self->mSize * (0.75f + 0.25f * part);
    }
    switch (((u32)RandomNext(&gDomeRandom) >> 8) % 3) {
    case 0:
        texture = TextureFind(0x4A1A0D);
        break;
    case 1:
        texture = TextureFind(0x6A1A0D);
        break;
    case 2:
        texture = TextureFind(0x7A1A0D);
        break;
    }
    prim = self->mPrims[0] = PrimNew(kPrimNoBuffers | 0xB0002, kDomeStrips, kStripPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mPoints[0] = &gDomePoints[0][0][0];
    prim->mPoints[1] = &gDomePoints[0][0][0];
    prim->mVertices[0] = self->mVertices[0];
    prim->mVertices[1] = self->mVertices[1];
    {
        PrimVertex* vertices;
        Vec4* points;
        s32 n;
        PrimPiece* piece;
        s32 m;

        for (n = 0; n < 2; n++) {
            piece = prim->mPieces[n];
            points = prim->mPoints[n];
            vertices = prim->mVertices[n];
            for (m = 0; m < kDomeStrips; m++) {
                piece->mPrim = prim;
                piece->mKind = prim->mKind;
                piece->mFlags = prim->mFlags;
                piece->mCount = kStripPoints;
                piece->mPoints = points;
                piece->mVertices = vertices;
                piece++;
                points += kStripPoints;
                vertices += kStripPoints;
            }
        }
    }
    DomeMakeVertices(self, prim, texture);
    PrimSetTexture(prim, texture);
    prim->mPriority = 0;
    prim->mAlpha = 0x44;
    prim->mParent = &self->mMatrices[0];
    prim->mFlags |= 0x3000;
    for (k = 0; k < 1; k++) {
        other = self->mPrims[k + 1] = PrimNew(kPrimNoBuffers | 0xB0002, kDomeStrips, kStripPoints, 0);
        if (other == NULL) {
            return -1;
        }
        PrimSetBuffers(other, &gDomePoints[0][0][0], &gDomePoints[0][0][0], prim->mVertices[0], prim->mVertices[1]);
        PrimSetTexture(other, texture);
        other->mAlpha = 0x44;
        other->mPriority = 0;
        other->mParent = &self->mMatrices[k + 1];
        other->mFlags |= 0x3000;
    }
    return 0;
}

void* NewDome(const Vec4* at, const Vec4* speed, f32 radius, f32 growth, f32 drag, u32 color, s32 more) {
    Dome* self = ActorNew(9, 0x2000, sizeof(Dome), 1);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DomeUpdate, (ActorFunc)DomeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mSize = radius;
        self->mColor = color;
        self->mDrag = drag;
        self->mMore = more;
        if (DomeInit(self, at, speed, growth) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
