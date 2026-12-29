#include "Engine/Shadow.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/ObjectPass.h"
#include "Engine/Scratchpad.h"
#include "Engine/gcn_dgd.h"
#include "Engine/View.h"
#include "Engine/ViewClear.h"
#include "Game/CastShadows.h"
#include "Runtime/String.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"


/* An object that has to do with shadows. */
typedef struct ShadowEntry {
    Object* mObject;                /* 0x00 */
    s32 mFlags;                     /* 0x04 */
    s32 mGroup;                     /* 0x08  mShadowGroup */
    s32 x60_;                       /* 0x0C */
    s32 mMaps;                      /* 0x10  its mGroups */
    s32 x14_;
} ShadowEntry;
CHECK_SIZEOF(ShadowEntry, 0x18);

/* What the passes keep in the scratchpad. */
typedef struct ShadowPad {
    s32 x0_;
    s32 mChannel;                   /* 0x004 */
    Matrix mWorldToScreen;          /* 0x008 */
    Matrix mWorldTo4096;            /* 0x048 */
    Matrix mView;                   /* 0x088 */
    Matrix mLight;                  /* 0x0C8  the shadow's */
    Mtx mToScreen;                  /* 0x108 */
    Matrix mProjection;             /* 0x138  the light's */
    Matrix mProjection4096;         /* 0x178 */
    u8 x1b8_[0x40];
    Matrix mWorldToPicture;         /* 0x1F8 */
    Matrix mWorldToPicture4096;     /* 0x238 */
    Vec4 mDirection;                /* 0x278 */
    f32 mColor[4];                  /* 0x288  128 */
    Matrix mWorldToNear;            /* 0x298 */
    Matrix mWorldToNear4096;        /* 0x2D8 */
    Matrix mPlace;                  /* 0x318  the object's */
    Matrix mMatrix;                 /* 0x358 */
    u8 x398_[0x10];
    f32 mWidth, mHeight;            /* 0x3A8  of the picture, 256 */
    u8 x3b0_[0xF8];
    s32 mSeen;                      /* 0x4A8  2: the object is out of the picture */
    f32 mFogStart, mFogEnd;         /* 0x4AC  0 and 255 (guesses) */
    f32 mDepth;                     /* 0x4B4 */
    s32 mNotIn;                     /* 0x4B8  kObjectNotIn << mChannel */
    u8 x4bc_[4];
    s32 mCount;                     /* 0x4C0 */
    ShadowEntry mEntries[133];      /* 0x4C4  as many as fit */
    u8 x113c_[8];
    Matrix x1144_;                  /* 0x1144 */
    u8 x1184_[0x48];
    s32 x11cc_;                     /* 0x11CC */
} ShadowPad;
CHECK_OFFSETOF(ShadowPad, mWorldToNear, 0x298);
CHECK_OFFSETOF(ShadowPad, mSeen, 0x4A8);
CHECK_OFFSETOF(ShadowPad, x1144_, 0x1144);
CHECK_OFFSETOF(ShadowPad, x11cc_, 0x11CC);

extern f32 gShadowFar, gShadowNearer;       /* 1 and 0.000075: the ground is drawn this much nearer, over itself */
extern GXTexObj gShadowTexture;

/* others' */
void LeftOutDraw(void);

static void ShadowDrawObject(Object* object, s32 ground, s32 width, s32 height, s32 x, s32 y, s32 buffer, s32 number);
static void ShadowDrawLists(Object* owner, Object* object, Object* view, Mtx matrix, Mtx light, s32 kind, s32 r9, s32 lit, s32 r11,
                            s32 notIn);
static void ShadowClear(s32 width, s32 height, s32 x, s32 y);
static void ShadowClearAlpha(s32 width, s32 height, s32 x, s32 y);
static void ShadowSetPicture(s32 width, s32 height, s32 x, s32 y);
static void ShadowSetGround(s32 width, s32 height, s32 x, s32 y, s8 strength);

/* 0: in the picture. The PlayStation 2 looked where the box is; here all are taken to be. */
static s32 ShadowSeesBox(Matrix* matrix, Vec4* box, s32 whole) {
    ShadowPad* pad = (ShadowPad*)gScratchpad;

    pad->mWidth = 256.0f;
    pad->mHeight = 256.0f;
    return 0;
}

/* Into the picture: its simpler model, which is its own if it has none. */
static void ShadowDrawCaster(Object* object, s32 width, s32 height, s32 x, s32 y, s32 buffer, s32 number) {
    ShadowPad* pad = (ShadowPad*)gScratchpad;
    Object* shadow;

    MemClear(&pad->x1144_, sizeof(Matrix));
    if (object->mShadow != NULL) {
        object = object->mShadow;
    } else {
        shadow = ObjectNew(object->mModel, 0x20, 0);
        fn_7F3ADA9C(shadow);
        ObjectSetShadow(object, shadow);
        if (object->mShadow != shadow) {
            ObjectFree(shadow);
        } else {
            object = object->mShadow;
        }
    }
    ShadowDrawObject(object, 0, width, height, x, y, buffer, number);
}

static void ShadowDrawGround(Object* object, s32 width, s32 height, s32 x, s32 y, s32 buffer, s32 number) {
    ShadowDrawObject(object, 1, width, height, x, y, buffer, number);
}

/* The light's projections. */
static void ShadowSetLight(Shadow* shadow) {
    ShadowPad* pad = (ShadowPad*)gScratchpad;
    f32 zoom = shadow->mZoom;

    pad->mColor[0] = 128.0f;
    pad->mColor[1] = 128.0f;
    pad->mColor[2] = 128.0f;
    pad->mColor[3] = 128.0f;
    pad->mDirection = shadow->mMatrix.mRow[2];
    pad->mDepth = 2.0f * shadow->mReach - 100.0f;
    pad->x11cc_ = 0;
    MakeProjection(&pad->mProjection, zoom, 1.0f, 1.0f, 0.0f, 0.0f, -1.0f, 1.0f, 100.0f, 2.0f * shadow->mReach);
    MakeProjection(&pad->mProjection4096, 128.0f * zoom, 1.0f, 1.0f, 2048.0f, 2048.0f, 4096.0f, 16773120.0f, 100.0f, 2.0f * shadow->mReach);
    MatrixInvert(&shadow->mMatrix, &pad->mMatrix);
    PSMTX44Concat(&pad->mMatrix, &pad->mProjection, &pad->mWorldToPicture);
    PSMTX44Concat(&pad->mMatrix, &pad->mProjection4096, &pad->mWorldToPicture4096);
}

/* The PlayStation 2's way, or what is left of it: caster by caster, and the ground right after. */
void ShadowPassOld(Channel* channel, s32 buffer) {
    s32 groups;
    ShadowPad* pad = (ShadowPad*)gScratchpad;
    Shadow* shadow;
    Object* object;
    void** item;
    s32 maps;
    s32 k;
    Shadow** shadows;
    s32 i;
    ShadowEntry* entry;
    DrawList* list;
    s32 found;
    s32 group;

    if (gShadowKind != 2) {
        return;
    }
    list = channel->mLists;
    if (list == NULL) {
        return;
    }
    groups = gShownGroups;
    pad->mNotIn = kObjectNotIn << channel->mNumber;
    pad->x0_ = 0;
    pad->mWorldToScreen = channel->mWorldToScreen;
    pad->mWorldTo4096 = channel->mWorldTo4096;
    pad->mWorldToNear = channel->mWorldToNear;
    pad->mWorldToNear4096 = channel->mWorldToNear4096;
    pad->mFogStart = 0.0f;
    pad->mFogEnd = 255.0f;
    pad->mChannel = channel->mNumber;
    pad->mCount = 0;
    entry = pad->mEntries;
    item = list[kDrawListObjects].mItems;
    for (k = list[kDrawListObjects].mCount; k > 0; k--) {
        object = *item;
        if (object->mFlags & (kObjectCastsShadow | kObjectShadowOnly) && (object->mGroups == 0 || object->mGroups & groups)) {
            entry->mObject = object;
            entry->mFlags = object->mFlags;
            entry->mGroup = object->mShadowGroup;
            entry->x60_ = object->x60_;
            entry->mMaps = object->mGroups;
            entry++;
            pad->mCount++;
        }
        item++;
    }
    shadows = (Shadow**)list[kDrawListShadows].mItems;
    for (i = list[kDrawListShadows].mCount; i > 0; i--, shadows++) {
        shadow = *shadows;
        if (shadow->mFlags & 0x3000) {
            continue;
        }
        group = shadow->mGroups[0];
        found = 0;
        maps = 0;
        entry = pad->mEntries;
        for (k = pad->mCount; k > 0; k--, entry++) {
            if (entry->mFlags & kObjectShadowOnly && !(entry->mFlags & pad->mNotIn) && entry->mGroup == group && entry->x60_ != 2) {
                found = 1;
                maps |= entry->mMaps;
            }
        }
        if (!found) {
            continue;
        }
        ShadowSetLight(shadow);
        entry = pad->mEntries;
        for (k = pad->mCount; k > 0; k--, entry++) {
            if (entry->mFlags & kObjectShadowOnly && entry->mGroup == group) {
                object = entry->mObject;
                pad->mPlace = object->mMatrix;
                if (entry->mFlags & kObjectCentered) {
                    pad->mPlace.mRow[3].x += object->mModel->mCenter.x;
                    pad->mPlace.mRow[3].y += object->mModel->mCenter.y;
                    pad->mPlace.mRow[3].z += object->mModel->mCenter.z;
                }
                PSMTX44Concat(&pad->mPlace, &pad->mWorldToPicture, &pad->mMatrix);
                if ((pad->mSeen = ShadowSeesBox(&pad->mMatrix, &object->mMin, 0)) != 2) {
                    ShadowDrawCaster(object, channel->mWidth / 2, channel->mHeight / 2, channel->mX, channel->mY, buffer, 0);
                }
            }
        }
        entry = pad->mEntries;
        for (k = pad->mCount; k > 0; k--, entry++) {
            if (entry->mFlags & kObjectCastsShadow && entry->mMaps & maps) {
                object = entry->mObject;
                pad->mPlace = object->mMatrix;
                if (entry->mFlags & kObjectCentered) {
                    pad->mPlace.mRow[3].x += object->mModel->mCenter.x;
                    pad->mPlace.mRow[3].y += object->mModel->mCenter.y;
                    pad->mPlace.mRow[3].z += object->mModel->mCenter.z;
                }
                PSMTX44Concat(&pad->mPlace, &pad->mWorldToPicture, &pad->mMatrix);
                if ((pad->mSeen = ShadowSeesBox(&pad->mMatrix, &object->mMin, 1)) != 2) {
                    while (object != NULL) {
                        ShadowDrawCaster(object, channel->mWidth / 2, channel->mHeight / 2, channel->mX, channel->mY, buffer, 0);
                        object = object->mNext;
                        pad->mSeen = 1;
                    }
                }
            }
        }
        pad->mWorldToNear = channel->mWorldToNear;
        pad->mWorldToNear4096 = channel->mWorldToNear4096;
        entry = pad->mEntries;
        for (k = pad->mCount; k > 0; k--, entry++) {
            if (entry->mFlags & kObjectShadowOnly && entry->mGroup == group) {
                ShadowDrawGround(entry->mObject, channel->mWidth / 2, channel->mHeight / 2, channel->mX, channel->mY, buffer, 0);
            }
        }
    }
}

/* ground 0: as the light sees it. 1: as the camera does, with the picture of this number on it, which is width x height */
static void ShadowDrawObject(Object* object, s32 ground, s32 width, s32 height, s32 x, s32 y, s32 buffer, s32 number) {
    ShadowPad* pad = (ShadowPad*)gScratchpad;
    Mtx light;
    Mtx view;
    Mtx place;
    Mtx toRamp;
    Mtx toPicture;
    GXTexObj* ramp = ShadowRamp();
    s32 i;

    if (ground == 1) {
        void* picture = fn_8004C6F0() + number * kShadowPictureSize;

        MatrixToMtx(&pad->mView, view);
        GXInitTexObj(&gShadowTexture, picture, width, height, 3, 0, 0, 0);
        GXInitTexObjLOD(&gShadowTexture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
        GXLoadTexObj(ramp, 0);
        GXLoadTexObj(&gShadowTexture, 1);
        MatrixToMtx(&pad->mLight, light);
        MatrixToMtx(&object->mMatrix, place);
        PSMTXConcat(gShadowRampMatrix, light, toRamp);
        PSMTXConcat(pad->mToScreen, light, toPicture);
        PSMTXConcat(toPicture, place, toPicture);
        PSMTXConcat(toRamp, place, toRamp);
        GXLoadTexMtxImm(toRamp, 30, 0);
        GXLoadTexMtxImm(toPicture, 33, 0);
    } else if (ground == 0) {
        MatrixToMtx(&pad->mLight, view);
        object->mSkinBuffer = -1;
    }
    ObjectMakeSkin(object, pad->mChannel);
    for (i = 0; i < gStageModelCount; i++) {
        if (object->mModel->mResource == gStageModels[i]) {
            ObjectSetSkin(object, buffer, pad->mChannel);
            if (ObjectSkin(object, view, buffer, pad->mChannel)) {
                ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, pad->mChannel);
            }
            if (ground == 0) {
                ObjectDrawLists(gStageModelOwners[i], object, object, view, kListsShadow, 0, 0, 0, pad->mNotIn, pad->mChannel, 0);
            } else {
                ShadowDrawLists(gStageModelOwners[i], object, object, view, light, kListsShadow, 0, 0, 0, pad->mNotIn);
            }
            break;
        }
    }
    if (i >= gStageModelCount && gStageModelCount < kStageModels) {
        GXSetArray(9, object->mModel->mPositions, 6);
        GXSetArray(25, object->mModel->mNormals, 3);
        gStageModelOwners[gStageModelCount] = ObjectMakeLists(object, object, kListsShadow, 0, 0, 0, 0);
        gStageModels[gStageModelCount] = object->mModel->mResource;
        gStageModelCount++;
        ObjectSetSkin(object, buffer, pad->mChannel);
        if (ObjectSkin(object, view, buffer, pad->mChannel)) {
            ObjectFlushSkin(object, object->mModel->mWeightCount, buffer, pad->mChannel);
        }
        ObjectDrawLists(gStageModelOwners[gStageModelCount - 1], object, object, view, kListsShadow, 0, 0, 0, pad->mNotIn, pad->mChannel,
                        0);
    }
    if (ground == 0) {
        object->mSkinBuffer = -1;
    }
}

/* Like ObjectDrawLists, with each part's own way into the picture and the ramp. */
static void ShadowDrawLists(Object* owner, Object* object, Object* view, Mtx matrix, Mtx light, s32 kind, s32 r9, s32 lit, s32 r11,
                            s32 notIn) {
    ShadowPad* pad = (ShadowPad*)gScratchpad;
    Mtx lightMatrix;
    Mtx toRamp;
    Mtx toPicture;
    Mtx place;
    Matrix partMatrix;
    Vec4 origin;
    PartList* list;
    PartList* last;
    s32 i;
    s32 part;
    s32 flags;
    s32 hasColors;
    s32 which;
    ObjectPart* at;

    if (owner->mFlags & kObjectBlends) {
        object->mFlags |= kObjectBlends;
    }
    if (kind == kListsBlended) {
        list = owner->mLists.mKinds[kListsBlended].mFirst;
        last = owner->mLists.mKinds[kListsBlended].mLast;
    } else if (kind == kListsShadow) {
        list = owner->mLists.mKinds[kListsShadow].mFirst;
        last = owner->mLists.mKinds[kListsShadow].mLast;
    } else {
        list = owner->mLists.mKinds[kListsPlain].mFirst;
        last = owner->mLists.mKinds[kListsPlain].mLast;
    }
    if (kind != kListsBlended && owner->mLevels[0] != NULL) {
        for (i = 0; i < kObjectLevels; i++) {
            ObjectDrawLists(owner->mLevels[i], object->mLevels[i], view, matrix, kind, r9, lit, r11, notIn, pad->mChannel, 0);
        }
    }
    if (kind != kListsShadow && object->mFlags & kObjectTexturesReplaced) {
        while (fn_8004C5F4() > 0) {
        }
        fn_8004C388();
        gVBlanks = 0;
        ObjectMakeLists(object, view, kind, 1, 1, 1, 0);
        object->mFlags &= ~kObjectTexturesReplaced;
    }
    GXSetArray(9, object->mModel->mPositions, 6);
    GXSetArray(25, object->mModel->mNormals, 3);
    for (; list != NULL && list <= last; list++) {
        part = list->mPart;
        hasColors = 0;
        flags = object->mParts[part].mFlags;
        if (part != -1) {
            if (object->mParts[part].xf0_ != NULL) {
                hasColors = 1;
            }
            which = part;
            if (object->mParts[part].mModel->x42_ != -1) {
                which = object->mParts[part].mModel->x42_;
            }
            at = &object->mParts[part];
            origin.x = -at->mModel->mOrigin.x;
            origin.y = -at->mModel->mOrigin.y;
            origin.z = -at->mModel->mOrigin.z;
            origin.w = 1.0f;
            memcpy(&partMatrix, &object->mParts[which].mMatrix, 0x30);
            MatrixApply(&object->mParts[which].mMatrix, &origin, &partMatrix.mRow[3]);
            MatrixToMtx(&partMatrix, place);
            MatrixToMtx(&pad->mLight, lightMatrix);
            PSMTXConcat(gShadowRampMatrix, lightMatrix, toRamp);
            PSMTXConcat(pad->mToScreen, lightMatrix, toPicture);
            PSMTXConcat(toRamp, place, toRamp);
            PSMTXConcat(toPicture, place, toPicture);
            GXLoadTexMtxImm(toRamp, 30, 0);
            GXLoadTexMtxImm(toPicture, 33, 0);
            if (lit) {
                LightingUse(&object->mLights, matrix, object->mParts[part].mLight, hasColors, pad->mChannel);
            }
            if (view->mLevels[0] == NULL && part != -1 && object->mParts[part].mModel->x42_ != -1) {
                flags = object->mParts[object->mParts[part].mModel->x42_].mFlags;
            }
        }
        if (view->mLevels[0] != NULL || !(flags & notIn)) {
            GXCallDisplayList(list->mList, list->mSize);
        } else {
            GXSetTevColor(1, (GXColor){0, 0, 0, 0});
            GXSetZMode(1, 3, 0);
            GXCallDisplayList(list->mList, list->mSize);
            GXSetTevColor(1, object->mColor);
        }
    }
}

/* The depth, as far away as can be. The part of the screen is set already: what it is given isn't used, here and below. */
static void ShadowClear(s32 width, s32 height, s32 x, s32 y) {
    fn_7F2EAFE0();
    fn_7F2EA8C0();
    fn_7F2EA944();
    GXSetBlendMode(1, 4, 5, 0);
    GXSetColorUpdate(0);
    GXSetAlphaUpdate(0);
    GXSetZMode(1, 7, 1);
    GXSetDither(1);
    GXSetTevColor(1, (GXColor){0, 0, 0, 255});
    GXBegin(kGXQuads, 3, 4);
    GXPosition3s16(0, 0, -0x7FFF);
    GXTexCoord2u16(0, 0);
    GXPosition3s16(0x2000, 0, -0x7FFF);
    GXTexCoord2u16(0, 0);
    GXPosition3s16(0x2000, 0x1C00, -0x7FFF);
    GXTexCoord2u16(0, 0);
    GXPosition3s16(0, 0x1C00, -0x7FFF);
    GXTexCoord2u16(0, 0);
    GXEnd();
    GXSetZMode(1, 3, 1);
}

static void ShadowClearAlpha(s32 width, s32 height, s32 x, s32 y) {
    fn_7F2EAFE0();
    fn_7F2EA944();
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    GXSetAlphaUpdate(1);
    GXSetColorUpdate(0);
    GXSetZMode(1, 7, 0);
    GXSetBlendMode(1, 4, 5, 0);
    fn_7F2EAEA0(0, 0, 0x2000, 0x1C00, (GXColor){0, 0, 0, 0});
    GXSetZMode(1, 7, 1);
}

/* For the picture: only depth. */
static void ShadowSetPicture(s32 width, s32 height, s32 x, s32 y) {
    ShadowSettings(1, width, height, x, y);
    GXSetChanMatColor(4, (GXColor){0, 0, 0, 0});
    GXSetTevColor(1, (GXColor){128, 128, 128, 128});
    GXSetColorUpdate(0);
    GXSetAlphaUpdate(0);
    DrawSetCull(1, 0);
    GXSetNumChans(1);
    GXSetChanCtrl(4, 0, 0, 0, 0, 2, 2);
    GXSetNumTevStages(1);
    GXSetTevOp(0, 4);
    GXSetTevOrder(0, 255, 255, 4);
    GXSetNumTexGens(0);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    GXSetZCompLoc(1);
}

/* For the ground. Stages: the ramp (how far the light has to go to this place) minus the picture (how far it gets); how much less that
   is becomes the darkness, but not where the ground turns away from the light. */
static void ShadowSetGround(s32 width, s32 height, s32 x, s32 y, s8 strength) {
    DrawSetCull(2, 0);
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(0);
    if (strength != 0) {
        strength = strength * 2 - 1;
    }
    GXSetChanMatColor(4, (GXColor){1, 1, 1, 0});
    GXSetTevColor(1, (GXColor){1, 1, 1, strength});
    GXSetTevColor(2, (GXColor){1, 1, 1, strength});
    GXSetViewport(x, y, width, height, 0.0f, gShadowFar * (1.0f - gShadowNearer));
    GXInvalidateVtxCache();
    GXClearVtxDesc();
    GXSetVtxDesc(0, 1);
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(10, 3);
    GXSetNumChans(1);
    GXSetChanCtrl(4, 1, 0, 0, 1, 2, 2);
    GXSetChanAmbColor(4, (GXColor){0, 0, 0, 255});
    GXSetChanMatColor(4, (GXColor){255, 255, 255, 255});
    GXSetNumTevStages(3);
    GXSetNumIndStages(0);
    GXSetTevDirect(0);
    GXSetTevDirect(1);
    GXSetTevDirect(2);
    GXSetTevSwapModeTable(1, 0, 3, 2, 3);
    GXSetTevSwapModeTable(2, 3, 1, 2, 3);
    GXSetTevSwapModeTable(3, 0, 1, 2, 0);
    GXSetTevOrder(0, 0, 0, 255);
    GXSetTevColorIn(0, 15, 15, 15, 8);
    GXSetTevColorOp(0, 0, 0, 0, 1, 0);
    GXSetTevAlphaIn(0, 7, 7, 7, 1);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    GXSetTevSwapMode(0, 0, 1);
    GXSetTevOrder(1, 1, 1, 255);
    GXSetTevColorIn(1, 0, 8, 12, 15);
    GXSetTevColorOp(1, 10, 0, 0, 0, 0);
    GXSetTevAlphaIn(1, 0, 4, 2, 7);
    GXSetTevAlphaOp(1, 10, 0, 0, 0, 0);
    GXSetTevSwapMode(1, 0, 2);
    GXSetTevOrder(2, 255, 255, 4);
    GXSetTevColorIn(2, 15, 2, 0, 15);
    GXSetTevColorOp(2, 0, 0, 0, 1, 0);
    GXSetTevAlphaIn(2, 7, 5, 0, 7);
    GXSetTevAlphaOp(2, 0, 0, 1, 1, 0);
    GXSetTevSwapMode(2, 3, 0);
    GXSetBlendMode(1, 4, 5, 3);
    GXSetNumTexGens(2);
    GXSetTexCoordGen(0, 0, 0, kGXTexMtx0);
    GXSetTexCoordGen(1, 0, 0, 33);
    GXSetZMode(1, 3, 0);
    GXSetAlphaCompare(4, 0, 0, 7, 0);
    GXSetZCompLoc(0);
}

void ShadowPassPictures(Channel* channel, s32 buffer) {
    Shadow** shadows;
    s32 maps;
    Matrix projection;
    s32 m;
    Shadow* shadow;
    DrawList* list;
    s32 k;
    void** item;
    Mtx toScreen;
    Object* object;
    s32 i;
    s32 number;
    ShadowEntry* entry;
    s32 found;
    ShadowPad* pad = (ShadowPad*)gScratchpad;
    Mtx view;
    s32 groups;
    void* picture;
    s32* fallsOn;

number = 0;
    if (ShadowRamp() == NULL) {
        return;
    }
    if (gShadowKind != 1) {
        return;
    }
    if (lbl_8059F24C & 1) {
        return;
    }
    list = channel->mLists;
    if (list == NULL) {
        return;
    }
    groups = gShownGroups;
    fn_7F3A911C(NULL, 1);
    lbl_80561AB4.xc_ = 0;
    pad->mNotIn = kObjectNotIn << channel->mNumber;
    pad->x0_ = 0;
    pad->mWorldToScreen = channel->mWorldToScreen;
    pad->mWorldTo4096 = channel->mWorldTo4096;
    pad->mWorldToNear = channel->mWorldToNear;
    pad->mWorldToNear4096 = channel->mWorldToNear4096;
    pad->mFogStart = 0.0f;
    pad->mFogEnd = 255.0f;
    pad->mView = channel->mView;
    MatrixToMtx(&pad->mView, view);
    pad->mChannel = channel->mNumber;
    MTX44Transpose(&channel->mProjection, &projection);
    pad->mCount = 0;
    entry = pad->mEntries;
    item = list[kDrawListObjects].mItems;
    for (k = list[kDrawListObjects].mCount; k > 0; k--) {
        object = *item;
        if (object->mFlags & (kObjectCastsShadow | kObjectShadowOnly | kObjectShadowToo)
            && (object->mGroups == 0 || object->mGroups & groups)) {
            entry->mObject = object;
            entry->mFlags = object->mFlags;
            entry->mGroup = object->mShadowGroup;
            entry->x60_ = object->x60_;
            entry->mMaps = object->mGroups;
            entry++;
            pad->mCount++;
        }
        item++;
    }
    C_MTXLightPerspective(toScreen, 45.0f, 1.0f, 0.5f, -0.5f, 0.5f, 0.5f);
    toScreen[0][0] = channel->mProjection.mRow[0].x / 2.0f;
    toScreen[1][1] = -(channel->mProjection.mRow[1].y / 2.0f);
    memcpy(pad->mToScreen, toScreen, sizeof(Mtx));
    shadows = (Shadow**)list[kDrawListShadows].mItems;
    for (i = 0; i < list[kDrawListShadows].mCount; i++, shadows++) {
        fn_8004D778(channel->mWidth, channel->mHeight, channel->mX, channel->mY);
        ShadowClearAlpha(channel->mWidth, channel->mHeight, channel->mX, channel->mY);
        ShadowClear(channel->mWidth, channel->mHeight, channel->mX, channel->mY);
        GXSetProjection((f32(*)[4])&projection, 0);
        shadow = *shadows;
        if (shadow->mFlags & 0x3000) {
            continue;
        }
        shadow->mNumber = -1;
        if (number == kShadowPictures) {
            continue;
        }
        fallsOn = shadow->mGroups;
        found = 0;
        maps = 0;
        entry = pad->mEntries;
        for (k = pad->mCount; k > 0; k--, entry++) {
            if (entry->mFlags & (kObjectShadowOnly | kObjectShadowToo) && !(entry->mFlags & pad->mNotIn)) {
                for (m = 0; m < kShadowGroups; m++) {
                    if (entry->mGroup == fallsOn[m] && entry->x60_ != 2) {
                        found = 1;
                        maps |= entry->mMaps;
                    }
                }
            }
        }
        if (!found) {
            continue;
        }
        pad->mLight = shadow->mMatrix;
        object = shadow->mObject;
        if (object == NULL) {
            continue;
        }
        picture = fn_8004C6F0() + number * kShadowPictureSize;
        ShadowSetPicture(channel->mWidth / 2 - 4, channel->mHeight / 2 - 4, channel->mX + 2, channel->mY + 2);
        if (object->mFlags & 0x3000) {
            continue;
        }
        if (object->mFlags & kObjectCastsShadow) {
            pad->mPlace = object->mMatrix;
            if (object->mFlags & kObjectCentered) {
                pad->mPlace.mRow[3].x += object->mModel->mCenter.x;
                pad->mPlace.mRow[3].y += object->mModel->mCenter.y;
                pad->mPlace.mRow[3].z += object->mModel->mCenter.z;
            }
            PSMTX44Concat(&pad->mPlace, &pad->mWorldToPicture, &pad->mMatrix);
            if ((pad->mSeen = ShadowSeesBox(&pad->mMatrix, &object->mMin, 1)) != 2) {
                while (object != NULL) {
                    ShadowDrawCaster(object, 0, 0, 0, 0, buffer, number);
                    object = object->mNext;
                    pad->mSeen = 1;
                }
                for (maps = 0; maps < kShadowMore; maps++) { /* the game's variable too: it has no other use for its maps */
                    if (shadow->mMore[maps] != NULL) {
                        ShadowDrawCaster(shadow->mMore[maps], 0, 0, 0, 0, buffer, number);
                        pad->mSeen = 1;
                    }
                }
            }
            shadow->mNumber = number;
            number++;
        }
        GXSetTexCopySrc(channel->mX, channel->mY, channel->mWidth / 2, channel->mHeight / 2);
        GXSetTexCopyDst(channel->mWidth / 2, channel->mHeight / 2, 0x13, 0);
        GXSetAlphaUpdate(1);
        GXSetColorUpdate(1);
        fn_8004B784(number, 5);
        GXCopyTex(picture, 1);
        GXPixModeSync();
    }
    GXSetColorUpdate(1);
    GXSetDither(1);
    lbl_80561AB4.xc_ = 1;
    fn_8004D778(channel->mWidth, channel->mHeight, channel->mX, channel->mY);
}

void ShadowPassGround(Channel* channel, s32 buffer) {
    void** item;
    Shadow* shadow;
    DrawList* list;
    s32 i;
    ShadowEntry* entry;
    s32 maps;
    s32 groups;
    Matrix projection;
    Object* object;
    s32* fallsOn;
    ShadowPad* pad = (ShadowPad*)gScratchpad;
    Mtx toScreen;
    s32 m;
    s32 k;
    Vec direction;
    Shadow** shadows;
    s8 strength;
    s32 found;
    GXLightObj light;

    if (ShadowRamp() == NULL) {
        return;
    }
    if (gShadowKind != 1) {
        return;
    }
    if (lbl_8059F24C & 1) {
        return;
    }
    list = channel->mLists;
    if (list == NULL) {
        return;
    }
    fn_7F3A911C(NULL, 1);
    lbl_80561AB4.xc_ = 0;
    groups = gShownGroups;
    pad->mNotIn = kObjectNotIn << channel->mNumber;
    pad->x0_ = 0;
    pad->mWorldToScreen = channel->mWorldToScreen;
    pad->mWorldTo4096 = channel->mWorldTo4096;
    pad->mWorldToNear = channel->mWorldToNear;
    pad->mWorldToNear4096 = channel->mWorldToNear4096;
    pad->mFogStart = 0.0f;
    pad->mFogEnd = 255.0f;
    pad->mView = channel->mView;
    pad->mChannel = channel->mNumber;
    LeftOutDraw();
    MTX44Transpose(&channel->mProjection, &projection);
    pad->mCount = 0;
    entry = pad->mEntries;
    item = list[kDrawListObjects].mItems;
    for (k = list[kDrawListObjects].mCount; k > 0; k--) {
        object = *item;
        if (object->mFlags & (kObjectCastsShadow | kObjectShadowOnly | kObjectShadowToo)
            && (object->mGroups == 0 || object->mGroups & groups)) {
            entry->mObject = object;
            entry->mFlags = object->mFlags;
            entry->mGroup = object->mShadowGroup;
            entry->x60_ = object->x60_;
            entry->mMaps = object->mGroups;
            entry++;
            pad->mCount++;
        }
        item++;
    }
    C_MTXLightPerspective(toScreen, 45.0f, 1.0f, 0.5f, -0.5f, 0.5f, 0.5f);
    toScreen[0][0] = channel->mProjection.mRow[0].x / 2.0f;
    toScreen[1][1] = -(channel->mProjection.mRow[1].y / 2.0f);
    memcpy(pad->mToScreen, toScreen, sizeof(Mtx));
    shadows = (Shadow**)list[kDrawListShadows].mItems;
    ShadowSetGround(channel->mWidth, channel->mHeight, channel->mX, channel->mY, -1);
    GXInitLightColor(&light, (GXColor){255, 0, 0, 255});
    GXInitLightAttn(&light, 10000.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    for (i = 0; i < list[kDrawListShadows].mCount; i++, shadows++) {
        GXSetProjection((f32(*)[4])&projection, 0);
        shadow = *shadows;
        if (shadow->mFlags & 0x3000) {
            continue;
        }
        fallsOn = shadow->mGroups;
        found = 0;
        maps = 0;
        entry = pad->mEntries;
        for (k = pad->mCount; k > 0; k--, entry++) {
            if (!(entry->mFlags & pad->mNotIn) && entry->mFlags & (kObjectShadowOnly | kObjectShadowToo)) {
                for (m = 0; m < kShadowGroups; m++) {
                    if (entry->mGroup == fallsOn[m] && entry->x60_ != 2) {
                        found = 1;
                        maps |= entry->mMaps;
                    }
                }
            }
        }
        if (!found) {
            continue;
        }
        pad->mLight = shadow->mMatrix;
        GXSetDither(1);
        pad->mView = channel->mView;
        object = shadow->mObject;
        strength = shadow->mColor >> 24;
        entry = pad->mEntries;
        direction.x = shadow->mDirection.x;
        direction.y = shadow->mDirection.y;
        direction.z = shadow->mDirection.z;
        PSMTXMultVec((f32(*)[4])&channel->mViewTurned, &direction, &direction);
        GXInitLightPos(&light, direction.x, direction.y, direction.z);
        GXLoadLightObjImm(&light, 1);
        if (object->mFlags & 0x3000) {
            continue;
        }
        if (shadow->mNumber == -1) {
            continue;
        }
        if (strength != 0) {
            strength = strength * 2 - 1;
        }
        GXSetTevColor(1, (GXColor){1, 1, 1, strength});
        GXSetTevColor(2, (GXColor){1, 1, 1, strength});
        for (k = pad->mCount; k > 0; k--, entry++) {
            if (entry->mGroup != 0 && !(entry->mFlags & 0x3000) && entry->mFlags & (kObjectShadowOnly | kObjectShadowToo)) {
                for (maps = 0; maps < kShadowGroups; maps++) { /* as above */
                    if (entry->mGroup == fallsOn[maps] && fallsOn[maps] != 0) {
                        object = entry->mObject;
                        pad->mPlace = object->mMatrix;
                        if (entry->mFlags & kObjectCentered) {
                            pad->mPlace.mRow[3].x += object->mModel->mCenter.x;
                            pad->mPlace.mRow[3].y += object->mModel->mCenter.y;
                            pad->mPlace.mRow[3].z += object->mModel->mCenter.z;
                        }
                        pad->mSeen = object->x60_;
                        if (object != shadow->mObject) {
                            ShadowDrawGround(entry->mObject, channel->mWidth / 2, channel->mHeight / 2, channel->mX, channel->mY, buffer,
                                             shadow->mNumber);
                        }
                    }
                }
            }
        }
    }
    GXSetTevSwapModeTable(1, 0, 0, 0, 3);
    GXSetTevSwapModeTable(2, 1, 1, 1, 3);
    GXSetTevSwapModeTable(3, 2, 2, 2, 3);
    GXSetTevSwapMode(0, 0, 0);
    GXSetTevSwapMode(1, 0, 0);
    GXSetTevSwapMode(2, 0, 0);
    GXSetColorUpdate(1);
    GXSetDither(1);
    GXSetZMode(1, 3, 1);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    GXSetZCompLoc(1);
    GXSetViewport(channel->mX, channel->mY, channel->mWidth, channel->mHeight, 0.0f, 1.0f);
    lbl_80561AB4.xc_ = 1;
}
