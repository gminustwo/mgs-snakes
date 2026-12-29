#include "Engine/ObjectFlags.h"
#include "Engine/Script.h"

/* Setting the flags of whole objects. */

enum { kObjectMarked = 0x400000, kMeshMarked = 0x1000 };        /* drawn in a way of their own (a guess) */

void ObjectAddFlags(Object* object, s32 flags, s32 meshFlags) {
    ObjectPart* part = object->mParts;
    s32 i;
    s32 k;
    ObjectMesh* mesh;

    object->mFlags |= flags;
    for (i = 0; i < object->mPartCount; i++) {
        part->mFlags |= flags;
        mesh = part->mMeshes;
        for (k = 0; k < part->mMeshCount; k++) {
            mesh->mFlags |= meshFlags;
            mesh++;
        }
        part++;
    }
}

void ObjectMarkPart(Object* object, s32 name) {
    s32 k;
    s32 i;
    ObjectPart* part = object->mParts;
    ObjectMesh* mesh;

    for (i = 0; i < object->mPartCount; i++) {
        if (part->mModel->mName == name) {
            object->mFlags |= kObjectMarked;
            part->mFlags |= kObjectMarked;
            mesh = part->mMeshes;
            for (k = 0; k < part->mMeshCount; k++) {
                mesh->mFlags |= kMeshMarked;
                mesh++;
            }
        }
        part++;
    }
}

void ObjectMarkParts(Object* object) {
    s32 i;
    s32 k;
    ObjectPart* part = object->mParts;
    ObjectMesh* mesh;

    for (i = 0; i < object->mPartCount; i++) {
        mesh = part->mMeshes;
        for (k = 0; k < part->mMeshCount; k++) {
            if (mesh->mFlags & kMeshMarked) {
                part->mFlags |= kObjectMarked;
            }
            mesh++;
        }
        part++;
    }
}

/* The first of part, all and passes that isn't -1 says what is done. */
s32 ChannelMarkObjects(Channel* channel, u32 resource, s32 part, s32 all, s32 passes) {
    DrawList* list = channel->mLists;
    s32 count = 0;
    void** item;
    s32 i;
    Object* object;

    if (list != NULL) {
        item = list->mItems;
        for (i = 0; i < list->mCount; i++, item++) {
            object = *item;
            if (object->mModel->mResource == resource) {
                if (part != -1) {
                    ObjectMarkPart(object, part);
                } else if (all != -1) {
                    ObjectAddFlags(object, kObjectMarked, kMeshMarked);
                } else if (passes != -1) {
                    object->x14c_ |= passes;
                }
                count++;
            }
        }
    }
    return count;
}

void ObjectSetKind(Object* object, s32 kind) {
    ObjectPart* part = object->mParts;
    s32 i;
    s32 k;
    ObjectMesh* mesh;

    object->mLights.mMode = kind;
    for (i = 0; i < object->mPartCount; i++) {
        mesh = part->mMeshes;
        for (k = 0; k < part->mMeshCount; k++) {
            mesh->mKind = kind;
            mesh++;
        }
        part++;
    }
}

/* k model [m part] [f passes], for every object with that model */
void ObjectMarkCommand(char* at) {
    u32 model;
    s32 part = -1;
    s32 passes = -1;

    if (ScriptFind('k') == NULL) {
        return;
    }
    model = ScriptNextNumber();
    if (ScriptFind('m') != NULL) {
        part = ScriptNextNumber();
    }
    if (ScriptFind('f') != NULL) {
        passes = ScriptNextNumber();
    }
    if (part != -1) {
        ChannelMarkObjects(gChannels, model, part, 0, -1);
    } else if (passes != -1) {
        ChannelMarkObjects(gChannels, model, -1, -1, passes);
    } else {
        ChannelMarkObjects(gChannels, model, -1, 1, -1);
    }
}

/* k model: the flag 0x20000000 for the first object with it. There has to be one. */
void ObjectFlagCommand(char* at) {
    if (ScriptFind('k') != NULL) {
        ChannelFindObject(gChannels, ScriptNextNumber())->mFlags |= 0x20000000;
    }
}
