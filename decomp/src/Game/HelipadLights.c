#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Scratchpad.h"
#include "Engine/Texture.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HelipadLights.h"
#include "Game/Map.h"
#include "Game/SnakeActor.h"
#include "Game/SquadMembers.h"
#include "Game/Status.h"
#include "Game/Watcher.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The two searchlights of the helipad. Their spots go to and fro, or after Snake, or to places near him; when one falls on him the guards
   know where he is. */

enum { kLights = 2 };

enum {                              /* mState */
    kLightIsOn = 1,
    kLightShines = 2                /* it lights up what is around */
};

enum {                              /* mMode */
    kModeSweep = 0,                 /* to and fro on x */
    kModeFollow = 1,                /* after Snake */
    kModeSearch = 2,                /* to places near Snake */
    kModeReturn = 3                 /* back to the line of the sweep */
};

typedef struct HelipadLights {
    Actor mActor;                   /* 0x00 */
    Prim* mPrims[kLights];          /* 0x30  the beam; its object has the spot's picture on it */
    Vec mEyes[kLights];             /* 0x38  mLamps again */
    Vec4 mLamps[kLights];           /* 0x50 */
    Vec4 mSpots[kLights];           /* 0x70 */
    s32 mMinX[kLights];             /* 0x90 */
    s32 mMaxX[kLights];             /* 0x98 */
    s32 mSpeedX[kLights];           /* 0xA0 */
    s32 mSpeedZ[kLights];           /* 0xA8 */
    s32 mGoalX[kLights];            /* 0xB0 */
    s32 mGoalZ[kLights];            /* 0xB8 */
    s32 mSearchWait;                /* 0xC0  frames at a goal */
    s32 mTurnWait[kLights];         /* 0xC4  frames at an end of the sweep */
    s32 mName;                      /* 0xCC */
    s32 mState[kLights];            /* 0xD0 */
    s32 mMode;                      /* 0xD8 */
    s32 mCanSee;                    /* 0xDC */
    WatcherSquad* mSquad;           /* 0xE0 */
} HelipadLights;
CHECK_SIZEOF(HelipadLights, 0xE4);

#define SWEEP_Z 5000.0f

Vec4 lbl_7F47F4D8[kLights] = {{0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}};
static Vec sUp = {0.0f, 1.0f, 0.0f};
static Vec4 sGlows[kLights] = {{-4825.0f, 5000.0f, -6400.0f, 0.0f}, {4400.0f, 5000.0f, -6400.0f, 0.0f}};
static Vec4 sLamps[kLights] = {{-6000.0f, 6625.0f, -15000.0f, 0.0f}, {6000.0f, 6625.0f, -15000.0f, 0.0f}};
static Vec sUpAtStart = {0.0f, 1.0f, 0.0f};

static s32 HelipadLightsCanSee(HelipadLights* self) {
    return self->mCanSee;
}

/* 1: a part of Snake is in a spot. toPicture: a light's texture coordinates */
static s32 HelipadLightsHit(Mtx toPicture, Matrix* part) {
    Vec4 at;
    f32 x, y;
    s32 isHit = 0;

    MatrixPlaceCopy(part, &at);
    PSMTXMultVec(toPicture, (Vec*)&at, (Vec*)&at);
    at.x /= at.z;
    at.y /= at.z;
    at.x -= 0.5f;
    at.y -= 0.5f;
    x = at.x * at.x;
    y = at.y * at.y;
    if (x + y < 0.1f) {
        isHit = 1;
    }
    return isHit;
}

#define CLAMP_X(x)                 \
    if (x >= self->mMaxX[i]) {     \
        x = self->mMaxX[i];        \
    } else if (x <= self->mMinX[i]) { \
        x = self->mMinX[i];        \
    }

/* The next goals: on the line from each lamp to Snake, further out or in, and a little to the side. */
static void HelipadLightsChooseGoals(HelipadLights* self) {
    s32 i, x;

    for (i = 0; i < kLights; i++) {
        if (self->mState[i] & kLightIsOn) {
            if (gSnakePosition.z >= 7000.0f) {
                self->mGoalZ[i] = 7000.0f + ((u32)Random() & 0x1FFF);
            } else {
                self->mGoalZ[i] = 7000.0f - ((u32)Random() & 0x1FFF);
            }
            x = self->mLamps[i].x + (self->mGoalZ[i] - self->mLamps[i].z)
                * ((gSnakePosition.x - self->mLamps[i].x) / (gSnakePosition.z - self->mLamps[i].z));
            CLAMP_X(x);
            if (i & 1) {
                self->mGoalX[i] = x - 500 - (Random() & 0x3FF);
            } else {
                self->mGoalX[i] = x + 500 + (Random() & 0x3FF);
            }
            CLAMP_X(self->mGoalX[i]);
        }
    }
}

static void HelipadLightsUpdate(HelipadLights* self) {
    Message* message;
    s32 seen[kLights];
    s32 i, count, isThere, speed;
    Prim* prim;

    for (count = MessagesFor(self->mName, &message); --count >= 0; message++) {
        switch (message->mWords[0]) {
        case 0:
            self->mState[0] &= ~kLightIsOn;
            break;
        case 1:
            self->mState[1] &= ~kLightIsOn;
            break;
        case 2:
            self->mCanSee = 1;
            break;
        case 3:
            self->mCanSee = 0;
            break;
        case 4:
            self->mState[0] &= ~kLightShines;
            break;
        case 5:
            self->mState[1] &= ~kLightShines;
            break;
        }
    }
    if (!(self->mState[0] & kLightIsOn) && !(self->mState[1] & kLightIsOn)) {
        ActorEnd(self);
    }
    switch (gState->x13e_) {
    case 0:
        if (self->mMode == kModeSearch) {
            speed = -20;
            for (i = 0; i < kLights; i++) {
                if (self->mSpots[i].z > SWEEP_Z) {
                    self->mSpeedZ[i] = -40;
                } else {
                    self->mSpeedZ[i] = 40;
                }
                self->mSpeedX[i] = speed;
                speed = -speed;
            }
            self->mMode = kModeReturn;
        } else if (self->mMode != kModeReturn) {
            self->mMode = kModeSweep;
        }
        break;
    case 1:
        self->mMode = kModeFollow;
        break;
    case 2:
        if (self->mMode == kModeFollow) {
            HelipadLightsChooseGoals(self);
            self->mSearchWait = 20;
        }
        self->mMode = kModeSearch;
        break;
    case 3:
        if (self->mMode == kModeSearch) {
            speed = -20;
            for (i = 0; i < kLights; i++) {
                if (self->mSpots[i].z > SWEEP_Z) {
                    self->mSpeedZ[i] = -40;
                } else {
                    self->mSpeedZ[i] = 40;
                }
                self->mSpeedX[i] = speed;
                speed = -speed;
            }
            self->mMode = kModeReturn;
        }
        break;
    }
    if (((self->mState[0] & kLightIsOn) || (self->mState[1] & kLightIsOn)) && gPause == 0) {
        switch (self->mMode) {
        case kModeSweep:
            for (i = 0; i < kLights; i++) {
                if (self->mState[i] & kLightIsOn) {
                    self->mSpots[i].x += self->mSpeedX[i];
                    if (self->mSpots[i].x >= self->mMaxX[i]) {
                        self->mTurnWait[i]--;
                        if (self->mTurnWait[i] <= 0) {
                            self->mSpeedX[i] = -self->mSpeedX[i];
                            self->mTurnWait[i] = 30;
                        }
                        self->mSpots[i].x = self->mMaxX[i];
                    } else if (self->mSpots[i].x <= self->mMinX[i]) {
                        self->mTurnWait[i]--;
                        if (self->mTurnWait[i] <= 0) {
                            self->mSpeedX[i] = -self->mSpeedX[i];
                            self->mTurnWait[i] = 30;
                        }
                        self->mSpots[i].x = self->mMinX[i];
                    }
                }
            }
            break;
        case kModeFollow:
            for (i = 0; i < kLights; i++) {
                if (self->mState[i] & kLightIsOn) {
                    s32 way, x;

                    way = self->mSpots[i].z - gSnakePosition.z;
                    if (way > 0) {
                        if (way < 1000) {
                            if (way < 100) {
                                self->mSpots[i].z = gSnakePosition.z;
                            } else {
                                self->mSpots[i].z -= 100.0f;
                            }
                        } else {
                            self->mSpots[i].z -= 250.0f;
                        }
                        if (self->mSpots[i].z < -1192.0f) {
                            self->mSpots[i].z = -1192.0f;
                        }
                    } else if (way < 0) {
                        if (way > -1000) {
                            if (way > -100) {
                                self->mSpots[i].z = gSnakePosition.z;
                            } else {
                                self->mSpots[i].z += 100.0f;
                            }
                        } else {
                            self->mSpots[i].z += 250.0f;
                        }
                        if (self->mSpots[i].z > 15192.0f) {
                            self->mSpots[i].z = 15192.0f;
                        }
                    }
                    x = self->mLamps[i].x + (self->mSpots[i].z - self->mLamps[i].z)
                        * ((gSnakePosition.x - self->mLamps[i].x) / (gSnakePosition.z - self->mLamps[i].z));
                    CLAMP_X(x);
                    way = self->mSpots[i].x - x;
                    if (way > 0) {
                        if (way < 1000) {
                            if (way < 100) {
                                self->mSpots[i].x = x;
                            } else {
                                self->mSpots[i].x -= 100.0f;
                            }
                        } else {
                            self->mSpots[i].x -= 250.0f;
                        }
                    } else if (way < 0) {
                        if (way > -1000) {
                            if (way > -100) {
                                self->mSpots[i].x = x;
                            } else {
                                self->mSpots[i].x += 100.0f;
                            }
                        } else {
                            self->mSpots[i].x += 250.0f;
                        }
                    }
                }
            }
            break;
        case kModeSearch:
            isThere = 1;
            for (i = 0; i < kLights; i++) {
                if (self->mState[i] & kLightIsOn) {
                    s32 way;

                    way = self->mSpots[i].z - self->mGoalZ[i];
                    if (way > 0) {
                        if (way < 30) {
                            self->mSpots[i].z = self->mGoalZ[i];
                        } else {
                            self->mSpots[i].z -= 30.0f;
                        }
                        isThere = 0;
                    } else if (way < 0) {
                        if (way > -30) {
                            self->mSpots[i].z = self->mGoalZ[i];
                        } else {
                            self->mSpots[i].z += 30.0f;
                        }
                        isThere = 0;
                    }
                    way = self->mSpots[i].x - self->mGoalX[i];
                    if (way > 0) {
                        if (way < 30) {
                            self->mSpots[i].x = self->mGoalX[i];
                        } else {
                            self->mSpots[i].x -= 30.0f;
                        }
                        isThere = 0;
                    } else if (way < 0) {
                        if (way > -30) {
                            self->mSpots[i].x = self->mGoalX[i];
                        } else {
                            self->mSpots[i].x += 30.0f;
                        }
                        isThere = 0;
                    }
                }
            }
            if (isThere == 1) {
                self->mSearchWait--;
                if (self->mSearchWait == 0) {
                    HelipadLightsChooseGoals(self);
                    self->mSearchWait = 20;
                }
            }
            break;
        case kModeReturn:
            isThere = 1;
            for (i = 0; i < kLights; i++) {
                if (self->mState[i] & kLightIsOn) {
                    self->mSpots[i].z += self->mSpeedZ[i];
                    if (AbsF(self->mSpots[i].z - SWEEP_Z) <= 40.0f) {
                        self->mSpots[i].z = SWEEP_Z;
                    } else {
                        isThere = 0;
                    }
                    self->mSpots[i].x += self->mSpeedX[i];
                    if (self->mSpots[i].x <= self->mMinX[i]) {
                        self->mSpots[i].x = self->mMinX[i];
                    } else if (self->mSpots[i].x >= self->mMaxX[i]) {
                        self->mSpots[i].x = self->mMaxX[i];
                    } else {
                        isThere = 0;
                    }
                }
            }
            if (isThere == 1) {
                self->mMode = kModeSweep;
                speed = 20;
                for (i = 0; i < kLights; i++) {
                    self->mSpeedX[i] = speed;
                    speed = -speed;
                    self->mTurnWait[i] = 30;
                }
            }
            break;
        }
    }
    for (i = 0; i < kLights; i++) {
        prim = self->mPrims[i];
        if (self->mState[i] & kLightIsOn) {
            PrimUseTexture(prim, gTextureSet);
            prim->mBuffer ^= 1;
        }
        seen[i] = 0;
    }
    if (gPause == 0) {
        Mtx before[kLights];        /* never read */

        for (i = 0; i < kLights; i++) {
            prim = self->mPrims[i];
            if (self->mState[i] & kLightIsOn) {
                Mtx look;
                Vec at;
                s32 isSeen;

                prim->mHidden &= ~0x3000;
                if (self->mState[i] & kLightShines) {
                    Vec4 way;

                    PSVEC4Subtract(&self->mSpots[i], &self->mLamps[i], &way);
                    LightAddSpot(&self->mLamps[i], &way, VecLength(&way) / 2.0f, 0.9675f, 0.9675f, 0xFFF799FF, kLightObjects);
                    LightAddSpot(&sGlows[i], &way, 15000.0f, 0.9675f, 0.9075f, 0xFFFFFFFF, kLightShadows);
                }
                at.x = self->mSpots[i].x;
                at.y = self->mSpots[i].y;
                at.z = self->mSpots[i].z;
                PSMTXCopy(prim->mObjectMatrix, before[i]);
                C_MTXLookAt(look, &self->mEyes[i], &sUp, &at);
                C_MTXLightPerspective(prim->mObjectMatrix, 57.29578f * acosf(0.9675f), 1.0f, 0.5f, 0.5f, 0.5f, 0.5f);
                PSMTXConcat(prim->mObjectMatrix, look, prim->mObjectMatrix);
                isSeen = !(gSnakeStatus & 0x4000000000000000LL) && HelipadLightsCanSee(self)
                    && (HelipadLightsHit(prim->mObjectMatrix, &lbl_80580B64->mBody.mObject->mParts[15].mMatrix)
                        || HelipadLightsHit(prim->mObjectMatrix, &lbl_80580B64->mBody.mObject->mParts[19].mMatrix)
                        || HelipadLightsHit(prim->mObjectMatrix, &lbl_80580B64->mBody.mObject->mParts[12].mMatrix));
                seen[i] = isSeen;
                if (SnakeStatus(0x4000, 0) && !SnakeStatus(0x400000000000000LL, 0)) {
                    seen[i] = 0;
                }
            } else {
                prim->mHidden |= 0x3000;
            }
        }
        if (!(self->mSquad->mFlags & 0x800000) && (seen[0] == 1 || seen[1] == 1)) {
            if (!(fn_7F16E37C() & 1)) {
                fn_7F171C94();
            }
            fn_7F16E364(1);
            fn_7F1701E4(0x400);
            fn_7F1701B4(&lbl_80580A90, MapsGrounds(lbl_80580AA8));
            if (gState->mFlags & 0x800) {
                gPlayStopWait = 1;
            }
        }
    }
    for (i = 0; i < kLights; i++) {
        prim = self->mPrims[i];
        if (self->mState[i] & kLightIsOn) {
            memcpy(prim->mPoints[prim->mBuffer], prim->mPoints[1 - prim->mBuffer], 4 * sizeof(Vec4));
            if (gPause == 0) {
                ((Vec4*)gScratchpad)[1] = self->mSpots[i];
            }
        }
    }
    lbl_7F47F4D8[0] = self->mSpots[0];
    lbl_7F47F4D8[1] = self->mSpots[1];
}

static void HelipadLightsEnd(HelipadLights* self) {
    s32 i;

    for (i = 0; i < kLights; i++) {
        GV_FreeMemory(self->mPrims[i]->mObjectMatrix);
    }
    ObjectFree(self->mPrims[0]->mObject);
    self->mPrims[0] = fn_7F1C6BB4(self->mPrims[0]);
    self->mPrims[1] = fn_7F1C6BB4(self->mPrims[1]);
}

#define VERTEX(n, tu, tv, flags) \
    vertices[n].u = tu;          \
    vertices[n].v = tv;          \
    vertices[n].q = 0x1000;      \
    vertices[n].mFlags = flags;  \
    vertices[n].r = 0x80;        \
    vertices[n].g = 0x80;        \
    vertices[n].b = 0x80;        \
    vertices[n].a = 0x40

/* Only two of the four points are set. */
static void HelipadLightsMakeBeam(Prim* prim, Texture* texture, Vec4* lamp, Vec4* spot) {
    Vec4* points = prim->mPoints[0];
    PrimVertex* vertices;
    PrimVertex* vertices2;

    points[0] = *lamp;
    points[1] = *spot;
    vertices = prim->mVertices[0];
    vertices2 = prim->mVertices[1];
    VERTEX(0, 0, 0, 0x8FFF);
    VERTEX(1, 0x1000, 0, 0x8FFF);
    VERTEX(2, 0, 0x1000, 0xFFF);
    VERTEX(3, 0x1000, 0x1000, 0xFFF);
    memcpy(vertices2, vertices, 4 * sizeof(PrimVertex));
}

static s32 HelipadLightsInit(HelipadLights* self) {
    Vec4 spots[kLights] = {{-4750.0f, 1010.0f, 5000.0f, 1.0f}, {4750.0f, 1010.0f, 5000.0f, 1.0f}};
    Mtx look;
    Vec at;
    Object* object;
    Texture* texture;
    s32 speed = 20;
    s32 i;
    Prim* prim;

    object = ObjectNew(ResourceGet(ResourceId(NameHash("area02a_helipad"), 'k')), 0x19, 0);
    texture = TextureFind(0xBF1DED);
    self->mSquad = fn_7F1701F4();
    for (i = 0; i < kLights; i++) {
        self->mState[i] = kLightIsOn | kLightShines;
        self->mEyes[i].x = sLamps[i].x;
        self->mEyes[i].y = sLamps[i].y;
        self->mEyes[i].z = sLamps[i].z;
        self->mLamps[i] = sLamps[i];
        self->mSpots[i] = spots[i];
        self->mSpeedX[i] = speed;
        if (i & 1) {
            self->mMinX[i] = -750;
            self->mMaxX[i] = 4750;
        } else {
            self->mMinX[i] = -4750;
            self->mMaxX[i] = 750;
        }
        self->mTurnWait[i] = 30;
        speed = -speed;
        prim = self->mPrims[i] = PrimNew(0xB0082, 1, 4, 0);
        if (prim == NULL) {
            return -1;
        }
        PrimSetTexture(prim, texture);
        prim->mAlpha = 0x48;
        HelipadLightsMakeBeam(prim, texture, &sLamps[i], &spots[i]);
        prim->mObject = object;
        at.x = self->mSpots[i].x;
        at.y = self->mSpots[i].y;
        at.z = self->mSpots[i].z;
        C_MTXLookAt(look, &self->mEyes[i], &sUpAtStart, &at);
        prim->mObjectMatrix = GV_AllocMemory(sizeof(Mtx));
        C_MTXLightPerspective(prim->mObjectMatrix, 12.17717f, 1.0f, 0.5f, 0.5f, 0.5f, 0.5f);
        PSMTXConcat(prim->mObjectMatrix, look, prim->mObjectMatrix);
    }
    self->mMode = kModeSweep;
    self->mCanSee = 0;
    return 0;
}

void* NewHelipadLights(s32 name) {
    HelipadLights* self = ActorNew(4, kActorNoLowMemory, sizeof(HelipadLights), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HelipadLightsUpdate, (ActorFunc)HelipadLightsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (HelipadLightsInit(self) < 0) {
            ActorEnd(self);
            self = NULL;
        }
    }
    return self;
}
