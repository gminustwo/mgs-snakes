#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/EffectTools.h"
#include "Game/Effects.h"
#include "Game/GroundPrints.h"
#include "Game/Situation.h"
#include "Game/Spots.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Prints on the ground where it takes them (snow, dust): one after the other wherever a foot comes down, up to 127, that fade after a while.
   Guards find them: each one is a spot on a list (Game/Spots.h). Game/Footprints.c has a trail of its own, there from the start. */

enum { kPrints = 128, kPieces = 8 };

/* What *mSteps says: bits, set by the walker, cleared here. The last two are alone. */
enum {
    kStepRight = 1, kStepLeft = 2,
    kStepNoSpot = 4,                /* guards don't find it */
    kStepNoMore = 8,                /* a guess: his feet are dry or clean again */
    kStepBody = 0x10,               /* a whole body lies there */
    kStepBodyBack = 0x20            /* the same, by another part */
};

/* The ground's kinds, -1: any other. A guess: 0 is wet or hard, on 1 and 2 (snow) prints stay. */
enum { kGroundNone = -1, kGroundClean = 0, kGroundSoft = 1, kGroundSoft2 = 2 };

struct GroundPrints {
    Actor mActor;                   /* 0x0000 */
    u8 x30_[4];
    Body* mBody;                    /* 0x0034 */
    Control* mControl;              /* 0x0038  with its BoxWatch: a ControlZones */
    s32* mSteps;                    /* 0x003C */
    s32 mNext;                      /* 0x0040  the print that is made next */
    s32 mIsShown;                   /* 0x0044  0: all have faded */
    s32 mLife;                      /* 0x0048  how long a print stays as it is */
    s32 mFades;                     /* 0x004C */
    Prim* mPrim;                    /* 0x0050 */
    Vec4 mOffset;                   /* 0x0054  of a print, from the foot */
    SpotList mSpots;                /* 0x0064 */
    Spot mSpot[kPrints];            /* 0x007C */
    s32 mHasSpots;                  /* 0x107C  mSpots is on the list of lists */
    s32 mIsSpot[kPrints];           /* 0x1080 */
    s32 mWait;                      /* 0x1280  steps without a print */
    s32 mGround;                    /* 0x1284 */
    s32 mGroundBefore;              /* 0x1288 */
    s32 mLeft;                      /* 0x128C  how many prints he still makes (a guess); the stronger they are */
    s32 mAlways;                    /* 0x1290  whatever the ground is */
    s32 mIsTimed;                   /* 0x1294  a print fades only after its own time */
    s32 mTime;                      /* 0x1298 */
    s32 mFrame;                     /* 0x129C */
    s32 mIsTimed2;                  /* 0x12A0  set with mIsTimed; here: whatever the ground is */
    s32 mIsLeft;                    /* 0x12A4  its owner is gone: no new prints */
    s32 mHidden;                    /* 0x12A8  frames after gSnakeStatus' bit 52 */
};
CHECK_SIZEOF(GroundPrints, 0x12AC);

static void GroundPrintsDropSpots(GroundPrints* self) {
    if (self->mHasSpots) {
        SpotListRemove(&self->mSpots);
        self->mHasSpots = 0;
    }
}

static void GroundPrintsAddSpots(GroundPrints* self) {
    if (!self->mHasSpots) {
        SpotListInit(&self->mSpots, 0x12);
        SpotListAdd(&self->mSpots);
        self->mHasSpots = 1;
    }
}

static void GroundPrintsRemoveSpot(GroundPrints* self) {
    s32* isSpot = &self->mIsSpot[self->mNext];

    if (*isSpot && self->mHasSpots) {
        SpotRemove(&self->mSpots, &self->mSpot[self->mNext]);
        *isSpot = 0;
    }
}

static void GroundPrintsMakeSpot(GroundPrints* self, Vec4* at, s32 place) {
    s32* isSpot = &self->mIsSpot[self->mNext];

    if (!*isSpot && self->mHasSpots) {
        SpotInit(&self->mSpot[self->mNext], at, place, 0x100);
        SpotAdd(&self->mSpots, &self->mSpot[self->mNext]);
        *isSpot = 1;
    }
}

static Vec4 sRight[4] = {{84.0f, 180.0f, 0.0f, 1.0f}, {-84.0f, 180.0f, 0.0f, 1.0f}, {84.0f, -180.0f, 0.0f, 1.0f}, {-84.0f, -180.0f, 0.0f, 1.0f}};
static Vec4 sLeft[4] = {{-84.0f, 180.0f, 0.0f, 1.0f}, {84.0f, 180.0f, 0.0f, 1.0f}, {-84.0f, -180.0f, 0.0f, 1.0f}, {84.0f, -180.0f, 0.0f, 1.0f}};
static Vec4 sWhole[4] = {{-396.00003f, 300.0f, 0.0f, 1.0f}, {396.00003f, 300.0f, 0.0f, 1.0f},
                         {-396.00003f, -300.0f, 0.0f, 1.0f}, {396.00003f, -300.0f, 0.0f, 1.0f}};

/* The four points of a print. Their w is free: the first one's is how long it stays, the second one's how strong it is, the third one's its
   own time (mIsTimed). foot: 1: the right one, 16: a whole body. */
static void GroundPrintsPlace(GroundPrints* self, Vec4* corners, Vec4* at, Angles* angles, s32 yaw, s32 foot) {
    Angles turn;

    turn.x = 0;
    turn.y = 0;
    turn.z = yaw + (0xFFF - angles->y) % 0xFFF;
    TransformMake(&self->mOffset, &turn);
    if (foot == 16) {
        TransformPoints(sWhole, corners, 4);
    } else if (foot == 1) {
        TransformPoints(sRight, corners, 4);
    } else {
        TransformPoints(sLeft, corners, 4);
    }
    TransformMake(at, angles);
    TransformPoints(corners, corners, 4);
    corners[0].w = self->mLife;
    corners[1].w = self->mLeft * 223 / self->mLife + 32;
    if (self->mIsTimed) {
        corners[2].w = self->mFrame;
    }
}

/* 1: some are left */
static s32 GroundPrintsFade(GroundPrints* self, s32 buffer) {
    Vec4* points;
    Vec4* pointsBefore;
    PrimVertex* vertices;
    PrimVertex* verticesBefore;
    Vec4* life;
    PrimVertex* vertex;
    s32 i, gone, alpha;
    Vec4* strength;
    Vec4* time;

    points = self->mPrim->mPoints[buffer];
    pointsBefore = self->mPrim->mPoints[1 - buffer];
    vertices = self->mPrim->mVertices[buffer];
    buffer = 1 - buffer;
    verticesBefore = self->mPrim->mVertices[buffer];
    memcpy(points, pointsBefore, kPrints * 4 * sizeof(Vec4));
    memcpy(vertices, verticesBefore, kPrints * 4 * sizeof(PrimVertex));
    life = points;
    vertex = vertices;
    strength = &points[1];
    time = &points[2];
    gone = 0;
    for (i = 0; i < kPrints - 1; i++) {
        if (self->mIsTimed && self->mTime > 0) {
            if (i == 0) {
                self->mTime--;
            }
            alpha = strength->w;
        } else if (life->w > self->mFades) {
            life->w -= 1.0f;
            alpha = strength->w;
        } else {
            if (self->mIsSpot[i] && strength->w <= 90.0f) {
                SpotRemove(&self->mSpots, &self->mSpot[i]);
                self->mIsSpot[i] = 0;
            }
            if (strength->w > 0.0f) {
                if (self->mIsTimed && time->w > 0.0) {
                    time->w -= 1.0f;
                    alpha = strength->w;
                } else {
                    strength->w -= 0.25f;
                    alpha = strength->w;
                }
            } else {
                strength->w = 0.0f;
                alpha = 0;
                gone++;
            }
        }
        vertex[0].a = alpha;
        vertex[1].a = alpha;
        vertex[2].a = alpha;
        vertex[3].a = alpha;
        life += 4;
        strength += 4;
        time += 4;
        vertex += 4;
    }
    if (gone == kPrints - 1) {
        return 0;
    }
    return 1;
}

/* Where a part points, seen from above: its x axis, 0 to 4095. */
static s32 PartYaw(Matrix* part) {
    Vec4 way;
    f32 yaw;

    way.x = 1.0f;
    way.y = 0.0f;
    way.z = 0.0f;
    way.w = 1.0f;
    TransformSet(part);
    TransformDirections(&way, &way, 1);
    yaw = Atan2F(way.x, way.z);
    return (s32)(0.5f + (2048.0f * yaw / 3.1415937f - 1024.0f)) & 0xFFF;
}

static s32 GroundPrintsGround(GroundPrints* self, Control* control) {
    ControlZones* zones = (ControlZones*)control;
    s32 count = zones->mCount;
    u32* name = zones->mNames;

    if (gSnakeStatus & 0x10000000000000LL) {
        self->mHidden = 2;
        return kGroundNone;
    }
    self->mHidden = self->mHidden > 0 ? self->mHidden - 1 : 0;
    while (--count >= 0) {
        if ((*name & 0xFFFFFF) == 0x839ECC) {
            return kGroundClean;
        }
        if ((*name & 0xFFFFFF) == 0x3B4657 || (*name & 0xFFFFFF) == 0x763CDE) {
            return kGroundSoft;
        }
        if ((*name & 0xFFFFFF) == 0x97CB18) {
            return kGroundSoft2;
        }
        name++;
    }
    return kGroundNone;
}

extern s32 lbl_8057F410;            /* 1: floors are taken to have four corners (nobody sets it here) */

static s32 sFeet[2] = {16, 20};     /* the parts that make prints */

enum { kPartBody = 15, kPartBodyBack = 3 };

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

static void GroundPrintsUpdate(GroundPrints* self) {
    ObjectPart* part;
    s32 i, buffer, steps;
    Vec4* last;
    Vec4 at;

    self->mFrame++;
    if (!self->mIsLeft && (*self->mSteps & kStepNoMore)) {
        *self->mSteps = 0;
        self->mLeft = 0;
    }
    self->mLeft--;
    if (self->mLeft < 0) {
        self->mLeft = 0;
    }
    if (self->mIsTimed2 || self->mAlways) {
        self->mGround = kGroundSoft;
    } else if (!self->mIsLeft) {
        self->mGround = GroundPrintsGround(self, self->mControl);
    }
    if (self->mGroundBefore != self->mGround) {
        if (self->mHidden && self->mGround == kGroundSoft) {
            self->mWait = 0;
        } else {
            self->mWait = 2;
        }
        if (self->mGround == kGroundNone) {
            if (self->mGroundBefore == kGroundClean) {
                self->mLeft = self->mLife;
            } else if (self->mGroundBefore == kGroundSoft) {
                self->mLeft = 0;
            } else if (self->mGroundBefore == kGroundSoft2) {
                self->mLeft = self->mLife;
            }
        }
        self->mGroundBefore = self->mGround;
    }
    if (self->mGround == kGroundClean) {
        self->mLeft = 0;
    } else if (self->mGround == kGroundSoft) {
        self->mLeft = self->mLife;
    } else if (self->mGround == kGroundSoft2) {
        self->mLeft = self->mLife;
    }
    if (!self->mIsLeft && *self->mSteps && self->mLeft > 0) {
        self->mIsShown = 1;
    }
    if (!self->mIsShown) {
        self->mPrim->mFlags |= 0x3000;
        return;
    }
    self->mPrim->mFlags &= ~0x3000;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mIsShown = GroundPrintsFade(self, buffer);
    if (self->mLeft > 0 && !self->mIsLeft) {
        steps = *self->mSteps;
        for (i = 0; i < 2; i++) {
            if ((steps & (i + 1)) || steps == kStepBody || steps == kStepBodyBack) {
                s32 number;

                if (self->mWait > 0) {
                    self->mWait--;
                    break;
                }
                number = sFeet[i];
                if (steps == kStepBody) {
                    number = kPartBody;
                }
                if (steps == kStepBodyBack) {
                    number = kPartBodyBack;
                }
                part = &self->mBody->mObject->mParts[number];
                at = part->mMatrix.mRow[3];
                at.y += 100.0f;
                if (fn_7F106A30(self->mControl->mMap, &at, 1, 0x44) & 1) {
                    ControlWall floors[2];
                    Angles angles;
                    s32 kinds[2];
                    f32 height;
                s32 lowest;

                    fn_7F106DDC(floors, kinds);
                    self->mIsShown = 1;
                    FloorAngles(floors, &angles);
                    height = fn_7F106FDC();
                    lowest = lbl_80556DEC;
                if (gState->x15b0_ == 10) {
                    lowest = -1;
                }
                if (height > lowest) {
                        s32 corners[2];
                        f32 lowX, lowZ, highX, highZ;

                        at.y = 5.0f + height;
                        fn_7F106F54(corners);
                        lowX = MIN(floors[0].x0, floors[0].x1);
                        lowX = MIN(lowX, floors[0].x2);
                        if (lbl_8057F410 || corners[0] == 4) {
                            lowX = MIN(lowX, floors[0].x3);
                        }
                        lowZ = MIN(floors[0].z0, floors[0].z1);
                        lowZ = MIN(lowZ, floors[0].z2);
                        if (lbl_8057F410 || corners[0] == 4) {
                            lowZ = MIN(lowZ, floors[0].z3);
                        }
                        highX = MAX(floors[0].x0, floors[0].x1);
                        highX = MAX(highX, floors[0].x2);
                        if (lbl_8057F410 || corners[0] == 4) {
                            highX = MAX(highX, floors[0].x3);
                        }
                        highZ = MAX(floors[0].z0, floors[0].z1);
                        highZ = MAX(highZ, floors[0].z2);
                        if (lbl_8057F410 || corners[0] == 4) {
                            highZ = MAX(highZ, floors[0].z3);
                        }
                        if (MIN(highX - lowX, highZ - lowZ) < 300.0f) {
                            if (highX - lowX > highZ - lowZ) {
                                at.z = 0.5f * (highZ + lowZ);
                            } else {
                                at.x = 0.5f * (highX + lowX);
                            }
                        } else {
                            if (at.x > highX - 150.0f) {
                                at.x = highX - 150.0f;
                            } else if (at.x < 150.0f + lowX) {
                                at.x = 150.0f + lowX;
                            }
                            if (at.z > highZ - 150.0f) {
                                at.z = highZ - 150.0f;
                            } else if (at.z < 150.0f + lowZ) {
                                at.z = 150.0f + lowZ;
                            }
                        }
                        if (steps != kStepBody && steps != kStepBodyBack) {
                            GroundPrintsPlace(self, &self->mPrim->mPoints[buffer][self->mNext * 4], &at, &angles, PartYaw(&part->mMatrix), i + 1);
                            if (!(steps & kStepNoSpot)) {
                                GroundPrintsAddSpots(self);
                                GroundPrintsRemoveSpot(self);
                                GroundPrintsMakeSpot(self, &at, self->mControl->mPlace);
                            }
                        } else {
                            GroundPrintsPlace(self, &self->mPrim->mPoints[buffer][self->mNext * 4], &at, &angles, PartYaw(&part->mMatrix), 16);
                        }
                        self->mNext++;
                        if (self->mNext >= kPrints - 1) {
                            self->mNext = 0;
                        }
                    }
                }
                if (steps == kStepBody || steps == kStepBodyBack) {
                    *self->mSteps = 0;
                    break;
                }
            }
        }
        *self->mSteps &= ~3;
        /* The last print of all lies far behind the camera, whatever for. */
        PSVEC4Scale(&gChannels[0].mView.mRow[2], &at, 80000.0f);
        last = &self->mPrim->mPoints[buffer][(kPrints - 1) * 4];
        last[0] = at;
        last[1] = at;
        last[2] = at;
        last[3] = at;
        last = &self->mPrim->mPoints[1 - buffer][(kPrints - 1) * 4];
        last[0] = at;
        last[1] = at;
        last[2] = at;
        last[3] = at;
    }
}

static void GroundPrintsEnd(GroundPrints* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    GroundPrintsDropSpots(self);
}

static void PrintColor(PrimVertex* vertex);

static s32 GroundPrintsMakePrim(GroundPrints* self, Prim* prim, Texture* texture) {
    Vec4* points;
    PrimVertex* vertices;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    points = prim->mPoints[0];
    vertices = prim->mVertices[0];
    for (i = 0; i < kPieces; i++) {
        for (k = 0; k < kPrints / kPieces; k++) {
            points[0] = lbl_7F493220;
            points[1] = lbl_7F493220;
            points[2] = lbl_7F493220;
            points[3] = lbl_7F493220;
            points += 4;
            vertices[0].u = 0;
            vertices[0].v = 0x1000;
            vertices[0].q = 0x1000;
            vertices[0].mFlags = 0x8FFF;
            PrintColor(&vertices[0]);
            vertices[1].u = 0x1000;
            vertices[1].v = 0x1000;
            vertices[1].q = 0x1000;
            vertices[1].mFlags = 0x8FFF;
            PrintColor(&vertices[1]);
            vertices[2].u = 0;
            vertices[2].v = 0;
            vertices[2].q = 0x1000;
            vertices[2].mFlags = 0xFFF;
            PrintColor(&vertices[2]);
            vertices[3].u = 0x1000;
            vertices[3].v = 0;
            vertices[3].q = 0x1000;
            vertices[3].mFlags = 0xFFF;
            PrintColor(&vertices[3]);
            vertices += 4;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPrints * 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPrints * 4 * sizeof(PrimVertex));
    return 1;
}

static u8 sRed = 10, sGreen = 10, sBlue = 10;
extern u8 lbl_8057F414;             /* its alpha at the start, 0 */
extern s32 lbl_8057F418;            /* 1: with fog; nobody sets it here */

static void PrintColor(PrimVertex* vertex) {
    vertex->r = sRed;
    vertex->g = sGreen;
    vertex->b = sBlue;
    vertex->a = lbl_8057F414;
}

static s32 GroundPrintsInit(GroundPrints* self) {
    Prim* prim;
    Texture* texture;

    texture = TextureFind(0x45CB2E);
    if (*self->mSteps == kStepBody || *self->mSteps == kStepBodyBack) {
        texture = TextureFind(0x5F2C18);
        *self->mSteps = 0;
    }
    if (lbl_8057F418) {
        prim = self->mPrim = PrimNew(kPrimStrip | kPrimTextured | kPrimFog | kPrimBlended | 0x10000, kPieces, kPrints / kPieces * 4, 0);
    } else {
        prim = self->mPrim = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended | 0x10000, kPieces, kPrints / kPieces * 4, 0);
    }
    if (prim == NULL) {
        return -1;
    }
    GroundPrintsMakePrim(self, prim, texture);
    self->mWait = 0;
    self->mNext = 0;
    self->mIsShown = 0;
    self->mGroundBefore = kGroundNone;
    self->mAlways = 0;
    self->mOffset = lbl_7F493220;
    self->mIsTimed = 0;
    self->mTime = 0;
    self->mFrame = 0;
    self->mIsTimed2 = 0;
    self->mIsLeft = 0;
    return 0;
}

void fn_7F1F541C(GroundPrints* self, Vec4* offset) {
    self->mOffset = *offset;
}

void fn_7F1F5440(GroundPrints* self, s32 always) {
    self->mAlways = always;
}

/* r6: mLife. */
void* fn_7F1F5448(Body* body, Control* control, s32* foot, s32 r6) {
    GroundPrints* self = ActorNew(6, kActorNoLowMemory, sizeof(GroundPrints), 0);

    if (self != NULL) {
        s32 i;

        ActorSetFuncs(self, (ActorFunc)GroundPrintsUpdate, (ActorFunc)GroundPrintsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mHasSpots = 0;
        for (i = 0; i < kPrints; i++) {
            self->mIsSpot[i] = 0;
        }
        self->mBody = body;
        self->mControl = control;
        self->mSteps = foot;
        self->mLife = r6;
        if (self->mLife <= 0) {
            self->mLife = 1;
        }
        self->mFades = self->mLife;
        if (GroundPrintsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* From now on every print stays for so many frames, whatever the ground is. */
void fn_7F1F5544(void* dust, s32 kind) {
    GroundPrints* self = dust;

    self->mIsTimed = 1;
    self->mTime = kind;
    self->mIsTimed2 = 1;
}

/* Its owner goes; the prints stay until they have faded. */
void fn_7F1F5558(void* dust) {
    GroundPrints* self = dust;

    if (self == NULL) {
        return;
    }
    self->mBody = NULL;
    self->mControl = NULL;
    self->mSteps = NULL;
    self->mIsLeft = 1;
}
