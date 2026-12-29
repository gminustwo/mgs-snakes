#ifndef GAME_MESHSTAIN_H
#define GAME_MESHSTAIN_H

#include "Engine/Object.h"

/* An object whose skin gets darker, for good, around the places where something is done to it. */

struct MeshStain;

void MeshStainAdd(struct MeshStain* self, s32 part, Vec4* at, f32 radius);      /* at: seen from the world, where the part is now */
void MeshStainSetObject(struct MeshStain* self, Object* object);                /* another object of the same model takes its place */
struct MeshStain* NewMeshStain(Object* object, s32 name);                       /* name: of the file with the places of its points */

#endif
