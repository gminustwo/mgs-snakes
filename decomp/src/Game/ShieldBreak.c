#include "Engine/Actor.h"
#include "Engine/Instances.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/EffectTools.h"
#include "Game/ShieldMarks.h"
#include "Game/SmokePuffs.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* A guard's shield (Game/ShieldMarks.c) goes to pieces: 64 splinters that fly forward, fall and jump once or twice, and fade. */

#define PIECES 64
#define FADE_FRAMES 45

typedef struct ShieldBreak {
    Actor mActor;                   /* 0x0000 */
    u8 x30_[0x80];
    s32 mGroundKinds[PIECES];       /* 0x00B0  what fn_7F106A30 found below it at the start; nobody reads it */
    f32 mHeights[PIECES];           /* 0x01B0  of the ground below each */
    f32 mBounds[PIECES][4];         /* 0x02B0  how far that floor goes: the least x and z, the greatest */
    Instances* mInstances;          /* 0x06B0 */
    Vec4 mSpeeds[PIECES];           /* 0x06B4 */
    Vec4 mPlaces[PIECES];           /* 0x0AB4 */
    Angles mTurns[PIECES];          /* 0x0EB4 */
    u8 x10b4_[0x20];
    f32 r, g, b;                    /* 0x10D4  the shield's light, paler */
    u8 x10e0_[4];
    s32 mLife;                      /* 0x10E4 */
    s32 mMaps;                      /* 0x10E8  the shield's */
} ShieldBreak;
CHECK_SIZEOF(ShieldBreak, 0x10EC);

static void ShieldBreakUpdate(ShieldBreak* self) {
    ControlWall floors[2];
    Vec4 next;
    s32 kinds[2];
    f32 found[2];
    Instance* piece;
    f32* bounds;
    Vec4* speed;
    Vec4* place;
    Angles* turn;
    s32 i;
    s32 alpha;
    f32* height;

    self->mInstances->mGroups = (s32)CurrentTexture(gTextureSet);
    if (self->mLife < FADE_FRAMES) {
        alpha = 128.0f * self->mLife / 45.0f;
    } else {
        alpha = 128;
    }
    height = self->mHeights;
    bounds = self->mBounds[0];
    speed = self->mSpeeds;
    place = self->mPlaces;
    turn = self->mTurns;
    piece = self->mInstances->mInstances;
    for (i = 0; i < PIECES; i++) {
        turn->x += 0x80;
        turn->y += 0x80;
        turn->z += 0x80;
        speed->y += kGravity;
        PSVEC4Add(place, speed, &next);
        if (place->x < bounds[0] || place->z < bounds[1] || place->x > bounds[2] || place->z > bounds[3]) {
            if (fn_7F106A30(gTextureSet, place, 5, 0x10) & 1) {
                fn_7F106DDC(floors, kinds);
                fn_7F106FC0(found);
                QuadBounds((Vec4*)floors, bounds);
                *height = found[0];
                if (next.y < *height) {
                    BoundsClear(bounds, found);
                }
            }
        }
        if (next.y < *height) {
            f32 y;

            speed->x *= 0.8f;
            speed->x *= 0.8f;       /* the game's mistake: z was meant */
            speed->x += 0.5f * (speed->y * Random01()) - 0.25f * speed->y;
            speed->z += 0.5f * (speed->y * Random01()) - 0.25f * speed->y;
            if (!(Random() & 3)) {
                speed->y *= -0.9f;
            } else {
                speed->y *= -0.6f;
            }
            y = speed->y > 0.0f ? speed->y : -speed->y;
            if (y < 2.0f * AbsF(kGravity)) {
                place->y = 15.0f + *height;
                turn->x = 0;
                turn->y = 4096.0f * Random01();
                turn->z = 0x400;
            } else {
                turn->x += 0x80;
                turn->y += 0x80;
                turn->z += 0x80;
            }
        } else {
            *place = next;
        }
        TransformMake(place, turn);
        TransformGet2(&piece->mMatrix);
        piece->mAlpha = alpha;
        height++;
        bounds += 4;
        piece++;
        speed++;
        place++;
        turn++;
    }
    self->mLife--;
    if (self->mLife < 0) {
        self->mLife = 0;
        ActorEnd(self);
    }
}

static void ShieldBreakEnd(ShieldBreak* self) {
    InstancesHide(self->mInstances);
    InstancesFree(self->mInstances);
}

static s32 ShieldBreakInit(ShieldBreak* self, Body* shield) {
    ControlWall floors[2];
    Vec4 way;
    Angles turn;
    f32 found[2];
    s32 kinds[2];
    Model* model;
    ModelLevel* level;
    s32 below;
    Vec4* place2;
    s32 i;
    Angles* turns;
    Angles* turns2;
    Vec4* place;
    f32* bounds;
    Vec4* speed;
    Instance* piece;
    f32* height;
    Instances* instances;
    s32* ground;
    f32 middle;

    self->mLife = 180;
    model = ResourceGet(ResourceId(0x2887EF, 'k'));
    level = model->mLevel;
    for (i = 0; i < level->mPartCount; i++) {
        if ((i == 0 && level->mParts[i].mMeshes != NULL) || level->mParts[i].x42_ == 0) {
            instances = self->mInstances = InstancesNew(level->mParts[i].mMeshes, 2, PIECES, 0, model);
            break;
        }
    }
    if (instances == NULL) {
        return -1;
    }
    InstancesShow(instances);
    turn.z = 0;
    way.x = 0.0f;
    way.y = 0.0f;
    speed = self->mSpeeds;
    place = self->mPlaces;
    turns = self->mTurns;
    for (i = 0; i < PIECES; i++) {
        place->x = 2.0f * (90.0f * Random01()) + -90.0f;
        place->y = 2.0f * (400.0f * Random01()) + -400.0f;
        place->z = 2.0f * (250.0f * Random01()) + -250.0f;
        turn.x = (Random() & 0x7FF) + 0x800;
        turn.y = Random() & 0xFFF;
        way.z = 50.0f * Random01();
        TransformMake(&lbl_7F493220, &turn);
        TransformPoints(&way, speed, 1);
        turns->x = Random() & 0xFFF;
        turns->y = Random() & 0xFFF;
        turns->z = Random() & 0xFFF;
        speed++;
        place++;
        turns++;
    }
    TransformSet(&shield->mObject->mMatrix);
    TransformPoints(self->mPlaces, self->mPlaces, PIECES);
    self->r = 0.5f * (shield->mObject->mLight->mColors[0].x + shield->mObject->mLight->mColors[3].x);
    self->g = 0.5f * (shield->mObject->mLight->mColors[0].y + shield->mObject->mLight->mColors[3].y);
    self->b = 0.5f * (shield->mObject->mLight->mColors[0].z + shield->mObject->mLight->mColors[3].z);
    middle = (self->r + self->g + self->b) / 3.0f;
    self->r = 0.5f * (self->r + middle);
    self->g = 0.5f * (self->g + middle);
    self->b = 0.5f * (self->b + middle);
    self->r = 0.5f * (self->r + middle);
    self->g = 0.5f * (self->g + middle);
    self->b = 0.5f * (self->b + middle);
    self->mMaps = shield->mObject->mGroups;
    below = fn_7F106A30(gTextureSet, (Vec4*)&shield->mObject->mMatrix.mRow[3], 1, 0x10);
    if (below & 1) {
        fn_7F106DDC(floors, kinds);
        QuadBounds((Vec4*)floors, (f32*)&way);
        fn_7F106FC0(found);
    } else {
        BoundsClear((f32*)&way, found);
    }
    height = self->mHeights;
    ground = self->mGroundKinds;
    bounds = self->mBounds[0];
    place2 = self->mPlaces;
    turns2 = self->mTurns;
    piece = instances->mInstances;
    for (i = 0; i < PIECES; i++) {
        TransformMake(place2, turns2);
        TransformGet2(&piece->mMatrix);
        piece->r = self->r;
        piece->g = self->g;
        piece->b = self->b;
        piece->mAlpha = 128;
        *ground = below;
        *height = found[0];
        *(Vec4*)bounds = way;
        place2++;
        turns2++;
        piece++;
        ground++;
        height++;
        bounds += 4;
    }
    NewSmoke(&shield->mObject->mMatrix);
    return 0;
}

void* NewShieldBreak(Body* shield) {
    ShieldBreak* self = ActorNew(8, kActorNoLowMemory, sizeof(ShieldBreak), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShieldBreakUpdate, (ActorFunc)ShieldBreakEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ShieldBreakInit(self, shield) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
