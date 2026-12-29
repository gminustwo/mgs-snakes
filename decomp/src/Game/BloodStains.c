#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Blood.h"
#include "Game/InBoxes.h"
#include "Game/JeepSnake.h"
#include "Game/MarkList.h"
#include "Game/Spots.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Stains of blood on the ground, in five pictures. There are 80 for everybody: the next one takes the place of the oldest. They fade in their
   last second. Guards find some of them. */

enum { kPictures = 5, kPictureStains = 16, kStains = kPictures * kPictureStains };

/* The stains with the same picture. */
typedef struct StainGroup {
    Prim* mPrim;                    /* 0x000 */
    s32 mLeft[kPictureStains];      /* 0x004  frames, 0: there is none */
    s32 mFrames[kPictureStains];    /* 0x044  what mLeft began with */
    Vec4 mCorners[kPictureStains][4];   /* 0x084 */
} StainGroup;
CHECK_SIZEOF(StainGroup, 0x484);

/* What guards see of them. */
typedef struct StainSpots {
    SpotList mList;                 /* 0x000 */
    Spot mSpots[kStains];           /* 0x018 */
    s32 mIsThere[kStains];          /* 0xA18 */
    s32 mIsOn;                      /* 0xB58  mList is on the list of lists */
    s32 xb5c_;
} StainSpots;
CHECK_SIZEOF(StainSpots, 0xB60);

typedef struct BloodStains {
    Actor mActor;                   /* 0x0000 */
    s32 x30_;
    s32 mCheck;                     /* 0x0034  frames in which stains inside the boxes of Game/MarkList.c are taken away */
    s32 mNext;                      /* 0x0038  the next one's number: its picture is that % 5 */
    s32 mAfterNext;                 /* 0x003C */
    StainSpots mSpots;              /* 0x0040 */
    StainGroup mGroups[kPictures];  /* 0x0BA0 */
} BloodStains;
CHECK_SIZEOF(BloodStains, 0x2234);

static s32 sWait;                   /* 8057EFB8  counts down from 10 after a stain; nobody looks at it */
static f32 sGrowth;                 /* 8057EFBC  stains that fall close together become larger, up to twice the size */
static BloodStains* sStains;        /* 8057EFC0 */

/* Given to the list of marks. */
static void BloodStainsCheck(void* data) {
    BloodStains* self = data;

    if (!GameStatus(0x10000000)) {
        self->mCheck = 2;
    }
}

static void BloodStainsClean(BloodStains* self, s32 buffer) {
    s32 i, k;
    s32 isInside;
    Vec4* first;
    Vec4* point;

    self->mCheck--;
    for (i = 0; i < kPictures; i++) {
        point = self->mGroups[i].mPrim->mPoints[buffer];
        for (k = 0; k < kPictureStains; k++) {
            first = point;
            isInside = 0;
            if (MarkBoxAt(point++) >= 0) {
                isInside = 1;
            }
            if (MarkBoxAt(point++) >= 0) {
                isInside = 1;
            }
            if (MarkBoxAt(point++) >= 0) {
                isInside = 1;
            }
            if (MarkBoxAt(point++) >= 0) {
                isInside = 1;
            }
            if (isInside) {
                Vec4 at = *first;

                first[1] = at;
                first[2] = at;
                first[3] = at;
            }
        }
    }
}

/* In the jeep the road moves, not Snake. */
static void BloodStainsMove(BloodStains* self, s32 buffer) {
    s32 n;
    Vec4* point;
    Angles* step;
    s32 i;
    s32 k;
    s32* left;

    if (JeepSnakeIsThere()) {
        step = JeepRoadStep();
        for (i = 0; i < kPictures; i++) {
            point = self->mGroups[i].mPrim->mPoints[buffer];
            left = self->mGroups[i].mLeft;
            for (k = 0; k < kPictureStains; k++, left++) {
                if (*left > 0) {
                    for (n = 0; n < 4; n++) {
                        point->x += step->x;
                        point->y += step->y;
                        point->z += step->z;
                        point++;
                    }
                } else {
                    point += 4;
                }
            }
        }
    }
}

static void BloodStainsHideSpots(BloodStains* self) {
    if (self->mSpots.mIsOn) {
        SpotListRemove(&self->mSpots.mList);
        self->mSpots.mIsOn = 0;
    }
}

static void BloodStainsShowSpots(BloodStains* self) {
    if (!self->mSpots.mIsOn) {
        SpotListInit(&self->mSpots.mList, 10);
        SpotListAdd(&self->mSpots.mList);
        self->mSpots.mIsOn = 1;
    }
}

static void BloodStainsForget(BloodStains* self, s32 number) {
    s32* isThere = &self->mSpots.mIsThere[number];

    if (*isThere && self->mSpots.mIsOn) {
        SpotRemove(&self->mSpots.mList, &self->mSpots.mSpots[number]);
        *isThere = 0;
    }
}

static void BloodStainsAddSpot(BloodStains* self, Vec4* at, s32 place, s32 number) {
    s32* isThere;
    s32 value;

    if (SnakeStatus(0x20000000000000, 0)) {
        return;
    }
    value = 0;
    if (SnakeStatus(2, 0)) {
        value |= 0x400;
    }
    if (SnakeStatus(0x80, 0)) {
        value |= 0x800;
    }
    isThere = &self->mSpots.mIsThere[number];
    if (!*isThere && self->mSpots.mIsOn) {
        SpotInit(&self->mSpots.mSpots[number], at, place, value);
        SpotAdd(&self->mSpots.mList, &self->mSpots.mSpots[number]);
        *isThere = 1;
    }
}

static void BloodStainsUpdate(BloodStains* self) {
    s32 i, k;
    Vec4* point;
    Vec4* from;
    PrimVertex* vertex;
    s32* left;
    s32* frames;
    StainGroup* group;
    s32 isShown;
    s32 buffer;
    s32 alpha;

    JeepRoadStep();
    group = self->mGroups;
    buffer = 1 - group->mPrim->mBuffer;
    BloodStainsMove(self, buffer);
    if (self->mCheck) {
        BloodStainsClean(self, 1 - buffer);
    }
    for (i = 0; i < kPictures; i++) {
        isShown = 0;
        group->mPrim->mBuffer ^= 1;
        PrimUseTexture(group->mPrim, gTextureSet);
        vertex = group->mPrim->mVertices[buffer];
        point = group->mPrim->mPoints[buffer];
        left = group->mLeft;
        frames = group->mFrames;
        from = group->mCorners[0];
        for (k = 0; k < kPictureStains; left++, frames++, k++) {
            if (*left > 0) {
                if (*frames - *left < 2) {
                    *point++ = *from++;
                    *point++ = *from++;
                    *point++ = *from++;
                    *point++ = *from++;
                } else {
                    point += 4;
                    from += 4;
                }
                (*left)--;
                if (*left < 60) {
                    alpha = *left * 100 / 60;
                } else {
                    alpha = 100;
                }
                isShown = 1;
            } else {
                BloodStainsForget(self, i + k * kPictures);
                alpha = 0;
                point += 4;
                from += 4;
            }
            vertex[0].a = alpha;
            vertex[1].a = alpha;
            vertex[2].a = alpha;
            vertex[3].a = alpha;
            vertex += 4;
        }
        if (!isShown) {
            group->mPrim->mFlags |= 0x3000;
        } else {
            group->mPrim->mFlags &= ~0x3000;
        }
        group++;
    }
    if (sWait > 0) {
        sWait--;
    }
}

static void BloodStainsEnd(BloodStains* self) {
    s32 i;

    MarkRemove(self);
    BloodStainsHideSpots(self);
    for (i = 0; i < kPictures; i++) {
        self->mGroups[i].mPrim = fn_7F1C6BB4(self->mGroups[i].mPrim);
    }
    sStains = NULL;
}

#define VERTEX(n, tu, tv, flags) \
    vertex[n].u = tu;            \
    vertex[n].v = tv;            \
    vertex[n].q = 0x1000;        \
    vertex[n].mFlags = flags;    \
    vertex[n].r = 32;            \
    vertex[n].g = 12;            \
    vertex[n].b = 12;            \
    vertex[n].a = 100

static s32 BloodStainsMakePrim(BloodStains* self, Prim* prim, Texture* texture) {
    PrimVertex* vertex;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    prim->mPriority = -60000;
    vertex = prim->mVertices[0];
    memset(prim->mPoints[0], 0, 2 * 32 * 2 * sizeof(Vec4));
    memset(prim->mPoints[1], 0, 2 * 32 * 2 * sizeof(Vec4));
    for (i = 0; i < 2; i++) {
        for (k = 0; k < 16; k++) {
            VERTEX(0, 0, 0, 0x8FFF);
            VERTEX(1, 0x1000, 0, 0x8FFF);
            VERTEX(2, 0, 0x1000, 0xFFF);
            VERTEX(3, 0x1000, 0x1000, 0xFFF);
            vertex += 4;
        }
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], 2 * 32 * sizeof(PrimVertex));
    return 1;
}

static s32 BloodStainsInit(BloodStains* self) {
    Texture* textures[kPictures];
    Prim* prim;
    s32 i, k;

    textures[0] = TextureFind(0xA76C93);
    textures[1] = TextureFind(0xB76C93);
    textures[2] = TextureFind(0xC76C93);
    textures[3] = TextureFind(0xD76C93);
    textures[4] = TextureFind(0xE76C93);
    for (i = 0; i < kPictures; i++) {
        prim = self->mGroups[i].mPrim = PrimNew(0x10B0002, 2, 32, 0);
        if (prim == NULL) {
            return -1;
        }
        BloodStainsMakePrim(self, prim, textures[i]);
        for (k = 0; k < kPictureStains; k++) {
            self->mGroups[i].mLeft[k] = 0;
            self->mGroups[i].mFrames[k] = 1;
        }
    }
    self->mNext = 0;
    self->mAfterNext = self->mNext + 1;
    self->mSpots.mIsOn = 0;
    MarkAdd(BloodStainsCheck, self);
    return 0;
}

static void BloodStainsPlace(Vec4* corners, Vec4* at, Angles* angles, f32 size) {
    Vec4 flat[4];
    Angles turn;
    f32 off;

    turn.x = 0;
    turn.y = 0;
    turn.z = Random() & 0xFFF;
    if (angles->x > 0x800) {
        off = 16.0f;
    } else {
        off = -16.0f;
    }
    flat[0].x = -size;
    flat[0].y = size;
    flat[0].z = off;
    flat[1].x = size;
    flat[1].y = size;
    flat[1].z = off;
    flat[2].x = -size;
    flat[2].y = -size;
    flat[2].z = off;
    flat[3].x = size;
    flat[3].y = -size;
    flat[3].z = off;
    TransformMake(&lbl_7F493220, &turn);
    TransformPoints(flat, corners, 4);
    TransformMake(at, angles);
    TransformPoints(corners, corners, 4);
}

void fn_7F1E6358(Vec4* at, Angles* angles, s32 frames, f32 size, s32 place) {
    Vec4 way;
    s32 row, picture;
    BloodStains* self;
    Vec4* before;
    f32 distance;
    f32 scale;

    if (frames <= 0) {
        frames = 1;
    }
    if (sStains == NULL) {
        if (fn_7F1E65EC(0, 0) == NULL) {
            return;
        }
    }
    self = sStains;
    if (place != -1) {
        BloodStainsShowSpots(self);
        BloodStainsForget(self, self->mNext);
        BloodStainsAddSpot(self, at, place, self->mNext);
    }
    before = self->mGroups[self->mNext % kPictures].mCorners[self->mNext / kPictures];
    way = *before;
    self->mNext++;
    if (self->mNext >= kStains) {
        self->mNext = 0;
    }
    self->mAfterNext = self->mNext + 1;
    if (self->mAfterNext >= kStains) {
        self->mAfterNext = 0;
    }
    PSVEC4Subtract(&way, at, &way);
    distance = VecLength(&way);
    picture = self->mNext % kPictures;
    row = self->mNext / kPictures;
    if (fn_7F1F849C(at)) {
        frames /= 4;
    }
    self->mGroups[picture].mLeft[row] = frames;
    self->mGroups[picture].mFrames[row] = frames;
    if (distance < 3.0f * size) {
        sGrowth *= 1.05f;
        if (sGrowth > 2.0f) {
            sGrowth = 2.0f;
        }
        scale = sGrowth * Random01();
    } else {
        scale = sGrowth = 1.0f;
    }
    BloodStainsPlace(self->mGroups[picture].mCorners[row], at, angles, 0.75f * (size * scale));
    if (sWait <= 0) {
        sWait = 10;
    }
}

void* fn_7F1E65EC(s32 name, s32 script) {
    BloodStains* self = ActorNew(6, kActorNoLowMemory, sizeof(BloodStains), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodStainsUpdate, (ActorFunc)BloodStainsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BloodStainsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sStains = self;
    }
    return self;
}
