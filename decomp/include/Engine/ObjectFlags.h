#ifndef ENGINE_OBJECTFLAGS_H
#define ENGINE_OBJECTFLAGS_H

#include "Engine/Channel.h"

/* Setting the flags of whole objects: all parts, all meshes. */

void ObjectAddFlags(Object* object, s32 flags, s32 meshFlags);  /* flags: of the object and its parts */
void ObjectMarkPart(Object* object, s32 name);                  /* kObjectMarked for the part, 0x1000 for its meshes */
void ObjectMarkParts(Object* object);                           /* kObjectMarked for the parts that have such a mesh */
s32 ChannelMarkObjects(Channel* channel, u32 resource, s32 part, s32 all, s32 passes);  /* all objects with that model; how many */
void ObjectSetKind(Object* object, s32 kind);                   /* 3: see LightSources.mMode */

/* script commands */
void ObjectMarkCommand(char* at);
void ObjectFlagCommand(char* at);

#endif
