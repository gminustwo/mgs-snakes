#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/PairMath.h"
#include "Game/SceneThings.h"
#include "Game/StreakMath.h"
#include "Runtime/String.h"

/* A flame in a cutscene: two times 32 sprites that fly along its matrix's z, the second ones half as fast, grow and turn. Their pictures
 * are the 32 of one texture, one after the other. */

enum { kPuffs = 32, kPictures = 30 };

/* SceneFlame.mFades */
enum { kFades = 1, kGlowFades = 2 };

typedef struct SceneFlame {
    Actor mActor;                   /* 0x000 */
    f32 mSize;                      /* 0x030 */
    const Matrix* mFrom;            /* 0x034  where it was at the start */
    s8 mIsOn;                       /* 0x038 */
    s8 mEnds;                       /* 0x039  no new puffs: it is off when all are gone */
    s8 mPicture[kPuffs];            /* 0x03A */
    s8 mGlowPicture[kPuffs];        /* 0x05A */
    u8 mFades[kPuffs];              /* 0x07A  kFades ... */
    s16 mTurn[kPuffs];              /* 0x09A */
    s16 mSpin[kPuffs];              /* 0x0DA */
    f32 mTime;                      /* 0x11C */
    f32 mNext;                      /* 0x120  until the next pictures */
    f32 mStep;                      /* 0x124  this frame's length */
    f32 mWidth[kPuffs];             /* 0x128 */
    f32 mAlpha[kPuffs];             /* 0x1A8 */
    f32 mGlowAlpha[kPuffs];         /* 0x228 */
    f32 mFollows;                   /* 0x2A8  how much the puffs go where it goes, 0 to 1 */
    f32 mRate;                      /* 0x2AC */
    f32 mFaster;                    /* 0x2B0 */
    Matrix mAt;                     /* 0x2B4 */
    Matrix mBefore;                 /* 0x2F4  a frame ago */
    Prim* mPrim;                    /* 0x334 */
    Prim* mGlow;                    /* 0x338  the second ones */
    f32 mFirstAlpha;                /* 0x33C  these four only used at the start */
    f32 mAlphaStep;                 /* 0x340 */
    f32 mFirstGlowAlpha;            /* 0x344 */
    f32 mGlowAlphaStep;             /* 0x348 */
} SceneFlame;
CHECK_OFFSETOF(SceneFlame, mTime, 0x11C);
CHECK_OFFSETOF(SceneFlame, mAt, 0x2B4);
CHECK_SIZEOF(SceneFlame, 0x34C);

static s8 sIsReady;                 /* sCorners is made */
static s16 sCorners[kPuffs][4];     /* each picture's u0, v0, u1, v1 */

static void SceneFlameSet(SceneFlame* self, s32 r, s32 g, s32 b, f32 size, f32 light) {
    s32 angle, red, green, blue;
    s16* turn;
    s32 i;
    f32* width;
    PrimSprite* sprite;
    PrimSprite* glow;
    f32 reach, glowWidth;

    self->mSize = 0.01f * size;
    light = 0.01f * light;
    self->mTime = 0.0f;
    self->mNext = 0.0f;
    red = r * light;
    green = g * light;
    blue = b * light;
    reach = 0.1f * self->mSize;
    if (self->mSize < 0.0f) {
        self->mSize = 0.0f;
    }
    sprite = self->mPrim->mVertices[0];
    glow = self->mGlow->mVertices[0];
    width = self->mWidth;
    turn = self->mTurn;
    for (i = 0; i < kPuffs; i++) {
        sprite->r = glow->r = red;
        sprite->g = glow->g = green;
        sprite->b = glow->b = blue;
        *width = RandomTimes(300, 600, reach);
        sprite->mWidth = *width * fn_7F22F6C4(*turn);
        sprite->mHeight = *width * fn_7F22F6C4(*turn + 0x400);
        glowWidth = RandomTimes(500, 600, reach);
        angle = RandomWhole(0, 0x1000);
        glow->mWidth = glowWidth * fn_7F22F6C4(angle);
        glow->mHeight = glowWidth * fn_7F22F6C4(angle + 0x400);
        sprite++;
        glow++;
        width++;
        turn++;
    }
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], kPuffs * sizeof(PrimSprite));
    memcpy(self->mGlow->mVertices[1], self->mGlow->mVertices[0], kPuffs * sizeof(PrimSprite));
}

/* The texture has eight pictures in a row, and four rows. */
static void SceneFlamePicture(f32* u0, f32* v0, f32* u1, f32* v1, s8 number) {
    u8 column, row;

    if (number > 31 || number < 0) {
        return;
    }
    if (number > 7) {
        row = number >> 3;
        column = number % 8;
    } else {
        column = number;
        row = 0;
    }
    *u0 = 0.125f * column;
    *v0 = 0.25f * row;
    *u1 = 0.125f + *u0;
    *v1 = 0.25f + *v0;
}

static void SceneFlameUpdate(SceneFlame* self) {
    Vec4 moved, way, slow;
    s8* picture;
    s8* glowPicture;
    u8* fades;
    s16* turn;
    s32 gone;
    f32* alpha;
    f32* glowAlpha;
    f32* width;
    Vec4* points;
    Vec4* old;
    Vec4* glows;
    Vec4* oldGlows;
    PrimSprite* sprite;
    PrimSprite* oldSprite;
    PrimSprite* glow;
    PrimSprite* oldGlow;
    s16* spin;
    s32 i;
    s32 buffer;
    s16* corner;
    f32 change, size, appear, fade, grow, speed;

    if (!self->mIsOn) {
        return;
    }
    self->mStep = self->mFaster * (lbl_7F47E5D0 * self->mRate);
    self->mPrim->mBuffer ^= 1;
    self->mGlow->mBuffer ^= 1;
    buffer = self->mGlow->mBuffer;
    PairSubtract(&moved, &self->mAt.mRow[3], &self->mBefore.mRow[3]);
    moved.w = 0.0f;
    PSVECScale(&moved, &moved, self->mFollows);
    VecNormalize(&self->mAt.mRow[2], &way);
    speed = self->mStep * self->mSize;
    slow = way;
    PSVECScale(&way, &way, 2.0f * speed);
    PSVECScale(&slow, &slow, speed);
    way.w = 0.0f;
    slow.w = 0.0f;
    size = 0.1f * self->mSize;
    appear = 16.0f * self->mStep;
    change = 2.0f * self->mStep;
    fade = 2.5f * self->mStep;
    grow = 0.2f * speed;
    points = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    old = self->mPrim->mPoints[1 - buffer];
    oldSprite = self->mPrim->mVertices[1 - buffer];
    glows = self->mGlow->mPoints[buffer];
    glow = self->mGlow->mVertices[buffer];
    oldGlows = self->mGlow->mPoints[1 - buffer];
    oldGlow = self->mGlow->mVertices[1 - buffer];
    self->mNext -= self->mStep;
    gone = 0;
    fades = self->mFades;
    alpha = self->mAlpha;
    glowAlpha = self->mGlowAlpha;
    width = self->mWidth;
    turn = self->mTurn;
    spin = self->mSpin;
    picture = self->mPicture;
    glowPicture = self->mGlowPicture;
    for (i = 0; i < kPuffs; i++) {
        PairAdd(points, old, &way);
        PairAdd(glows, oldGlows, &slow);
        PairAdd(points, points, &moved);
        PairAdd(glows, glows, &moved);
        points->w = 1.0f;
        glows->w = 1.0f;
        if (!(*fades & kFades)) {
            *alpha += appear;
            if (*alpha > 128.0f) {
                *alpha = 128.0f;
                *fades |= kFades;
            }
        } else {
            *alpha -= fade;
            if (*alpha < 0.0f) {
                if (!self->mEnds) {
                    *alpha = RandomTimes(0, 40, 0.1f);
                    *width = RandomTimes(300, 600, size);
                    *points = self->mAt.mRow[3];
                    points->w = 1.0f;
                    *old = *points;
                    *fades &= ~kFades;
                } else {
                    *alpha = 0.0f;
                    gone++;
                    *width = 0.0f;
                }
            }
        }
        if (!(*fades & kGlowFades)) {
            *glowAlpha += change;
            if (*glowAlpha > 32.0f) {
                *glowAlpha = 32.0f;
                *fades |= kGlowFades;
            }
        } else {
            *glowAlpha -= change;
            if (*glowAlpha < 0.0f) {
                if (!self->mEnds) {
                    *glowAlpha = RandomTimes(0, 40, 0.1f);
                    *glows = self->mAt.mRow[3];
                    glows->w = 1.0f;
                    *oldGlows = *glows;
                    *fades &= 0xFF & ~kGlowFades;
                } else {
                    *glowAlpha = 0.0f;
                    gone++;
                }
            }
        }
        sprite->a = *alpha;
        *width += grow;
        *turn += (s32)(*spin * self->mStep);
        *turn &= 0xFFF;
        sprite->mWidth = *width * fn_7F22F6C4(*turn);
        sprite->mHeight = *width * fn_7F22F6C4(*turn + 0x400);
        glow->a = *glowAlpha;
        if (self->mNext < 0.0f) {
            (*picture)++;
            (*glowPicture)++;
            if (*picture > kPictures - 1) {
                *picture -= kPictures;
            }
            if (*glowPicture > kPictures - 1) {
                *glowPicture -= kPictures;
            }
            corner = sCorners[*picture];
            sprite->u0 = corner[0];
            sprite->v0 = corner[1];
            sprite->u1 = corner[2];
            sprite->v1 = corner[3];
            corner = sCorners[*glowPicture];
            glow->u0 = corner[0];
            glow->v0 = corner[1];
            glow->u1 = corner[2];
            glow->v1 = corner[3];
        } else {
            sprite->u0 = oldSprite->u0;
            sprite->v0 = oldSprite->v0;
            sprite->u1 = oldSprite->u1;
            sprite->v1 = oldSprite->v1;
            glow->u0 = oldGlow->u0;
            glow->v0 = oldGlow->v0;
            glow->u1 = oldGlow->u1;
            glow->v1 = oldGlow->v1;
        }
        points++;
        old++;
        sprite++;
        oldSprite++;
        glows++;
        oldGlows++;
        glow++;
        oldGlow++;
        fades++;
        alpha++;
        glowAlpha++;
        width++;
        turn++;
        spin++;
        picture++;
        glowPicture++;
    }
    if (self->mNext < 0.0f) {
        self->mNext = 1.0f;
    }
    self->mTime += self->mStep;
    PSMTX44Copy(&self->mAt, &self->mBefore);
    if (gone >= 2 * kPuffs) {
        self->mIsOn = 0;
        self->mEnds = 0;
    }
}

static void SceneFlameEnd(SceneFlame* self) {
    PrimDelete(self->mPrim);
    PrimDelete(self->mGlow);
}

static s32 SceneFlameMessage(SceneFlame* self, s32 message, s32* value) {
    u8* fades;
    f32* alpha;
    f32* glowAlpha;
    Vec4* point;
    Vec4* glow;
    s32 i;

    switch (message) {
    case 0:
        self->mPrim->mHidden &= ~(3 * kPrimHidden);
        self->mGlow->mHidden &= ~(3 * kPrimHidden);
        break;
    case 1:
        self->mPrim->mHidden |= 3 * kPrimHidden;
        self->mGlow->mHidden |= 3 * kPrimHidden;
        break;
    case 2:
        SceneFlameSet(self, value[3], value[4], value[5], value[1], value[2]);
        self->mFollows = 0.01f * value[6];
        self->mRate = 0.01f * value[7];
        if (self->mFollows < 0.0f) {
            self->mFollows = 0.0f;
        } else if (self->mFollows > 1.0f) {
            self->mFollows = 1.0f;
        }
        if (self->mRate < 0.0f) {
            self->mRate = 0.0f;
        }
        break;
    case 3:
        if (!self->mIsOn) {
            fades = self->mFades;
            alpha = self->mAlpha;
            glowAlpha = self->mGlowAlpha;
            point = self->mPrim->mPoints[0];
            glow = self->mGlow->mPoints[0];
            self->mFirstAlpha = 0.0f;
            self->mAlphaStep = 4.0f;
            self->mFirstGlowAlpha = 0.0f;
            self->mGlowAlphaStep = 1.0f;
            PSMTX44Copy(&self->mAt, &self->mBefore);
            for (i = 0; i < kPuffs; i++) {
                *fades++ = kFades | kGlowFades;
                *alpha++ = self->mFirstAlpha;
                *glowAlpha++ = self->mFirstGlowAlpha;
                *point = self->mAt.mRow[3];
                *glow = *point;
                point++;
                glow++;
                self->mFirstAlpha += self->mAlphaStep;
                self->mFirstGlowAlpha += self->mGlowAlphaStep;
            }
            memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], kPuffs * sizeof(Vec4));
            memcpy(self->mGlow->mPoints[1], self->mGlow->mPoints[0], kPuffs * sizeof(Vec4));
            self->mTime = 0.0f;
            self->mNext = 0.0f;
            self->mIsOn = 1;
        }
        break;
    case 4:
        if ((self->mIsOn & 0xFF) == 1) {
            self->mEnds = 1;
        }
        break;
    case 0x8000:
        PSMTX44Copy((Matrix*)value, &self->mAt);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)value);
    }
    return 0;
}

static s32 SceneFlameInit(SceneFlame* self, const Matrix* at) {
    Texture* texture;
    s32 i;
    Vec4* point;
    Vec4* point2;
    Prim* prim;
    Prim* prim2;
    PrimSprite* sprite;
    PrimSprite* glow;
    s32 angle;
    f32 width;

    if (at == NULL) {
        return -1;
    }
    self->mFrom = at;
    PSMTX44Copy(at, &self->mAt);
    PSMTX44Copy(at, &self->mBefore);
    self->mTime = 0.0f;
    self->mNext = 0.0f;
    self->mSize = 6.5f;
    self->mIsOn = 0;
    self->mEnds = 0;
    self->mFollows = 0.4f;
    texture = TextureFind(0xB0D778);
    prim = self->mPrim = PrimNew(0xA0005, 1, kPuffs, 0);
    prim2 = self->mGlow = PrimNew(0xA0005, 1, kPuffs, 0);
    if (prim == NULL || prim2 == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    PrimSetTexture(prim2, texture);
    prim2->mAlpha = 0x48;
    self->mFaster = 1.0f;
    self->mRate = 1.5f;
    self->mStep = self->mFaster * (lbl_7F47E5D0 * self->mRate);
    {
        f32 u0, v0, u1, v1;

        u0 = v0 = u1 = v1 = 0.0f;

        if (!sIsReady) {
            for (i = 0; i < kPuffs; i++) {
                SceneFlamePicture(&u0, &v0, &u1, &v1, i);
                sCorners[i][0] = 4096.0f * u0;
                sCorners[i][1] = 4096.0f * v0;
                sCorners[i][2] = 4096.0f * u1;
                sCorners[i][3] = 4096.0f * v1;
            }
            sIsReady = 1;
        }
    }
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    point2 = prim2->mPoints[0];
    glow = prim2->mVertices[0];
    for (i = 0; i < kPuffs; i++) {
        self->mFades[i] = kFades | kGlowFades;
        self->mPicture[i] = RandomWhole(0, 29);
        self->mGlowPicture[i] = RandomWhole(0, 29);
        self->mAlpha[i] = RandomTimes(0, 1280, 0.1f);
        self->mGlowAlpha[i] = RandomTimes(0, 320, 0.1f);
        self->mWidth[i] = self->mSize * RandomTimes(300, 600, 0.1f);
        width = self->mSize * RandomTimes(500, 600, 0.1f);
        *point++ = lbl_7F493220;
        *point2++ = lbl_7F493220;
        sprite->u0 = sCorners[self->mPicture[i]][0];
        sprite->v0 = sCorners[self->mPicture[i]][1];
        sprite->u1 = sCorners[self->mPicture[i]][2];
        sprite->v1 = sCorners[self->mPicture[i]][3];
        sprite->r = 180;
        sprite->g = 72;
        sprite->b = 16;
        sprite->a = 0;
        self->mTurn[i] = RandomWhole(0, 0x1000);
        self->mSpin[i] = RandomWhole(-15, 15);
        sprite->mWidth = self->mWidth[i] * fn_7F22F6C4(self->mTurn[i]);
        sprite->mHeight = self->mWidth[i] * fn_7F22F6C4(self->mTurn[i] + 0x400);
        sprite++;
        glow->u0 = sCorners[self->mGlowPicture[i]][0];
        glow->v0 = sCorners[self->mGlowPicture[i]][1];
        glow->u1 = sCorners[self->mGlowPicture[i]][2];
        glow->v1 = sCorners[self->mGlowPicture[i]][3];
        glow->r = 180;
        glow->g = 72;
        glow->b = 16;
        glow->a = 0;
        angle = RandomWhole(0, 0x1000);
        glow->mWidth = width * fn_7F22F6C4(angle);
        glow->mHeight = width * fn_7F22F6C4(angle + 0x400);
        glow++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    memcpy(prim2->mPoints[1], prim2->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim2->mVertices[1], prim2->mVertices[0], kPuffs * sizeof(PrimSprite));
    self->mPrim->mHidden |= 3 * kPrimHidden;
    self->mGlow->mHidden |= 3 * kPrimHidden;
    ActorSetMessage(self, (ActorMessageFunc)SceneFlameMessage);
    return 1;
}

void* NewSceneFlame(const Matrix* at) {
    SceneFlame* self = ActorNew(9, kActorNoLowMemory, sizeof(SceneFlame), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneFlameUpdate, (ActorFunc)SceneFlameEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneFlameInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
