#include "Engine/Actor.h"

/* The small functions that set and read what an actor's header holds. */

void ActorSetFree(void* actor, ActorFunc fn) {
    ((Actor*)actor)->mFree = fn;
}

void ActorSetGroups(void* actor, s32 groups) {
    ((Actor*)actor)->mGroups = groups;
}

void ActorSetFlags(void* actor, s32 flags) {
    ((Actor*)actor)->mFlags = flags;
}

void ActorAdd(s32 list, void* actor, ActorFunc free) {
    ActorAppend(list, actor);
    ActorSetFree(actor, free);
}

void PauseSet(s32 reasons) {
    gPause |= reasons;
}

void PauseClear(s32 reasons) {
    gPause &= ~reasons;
}

void ActorSetMessage(void* actor, ActorMessageFunc fn) {
    ((Actor*)actor)->mMessage = fn;
}

void ActorAddFlags(void* actor, s32 flags) {
    ((Actor*)actor)->mFlags |= flags;
}

void ActorClearFlags(void* actor, s32 flags) {
    ((Actor*)actor)->mFlags = (u32)((Actor*)actor)->mFlags & ~flags;
}

void ActorWait(void* actor, s32 name) {
    if (gPause == 0) {
        ((Actor*)actor)->mWait = name;
        ((Actor*)actor)->mFlags |= kActorWaits;
    }
}

void ActorEndOn(void* actor, s32 name) {
    ((Actor*)actor)->mWait = name;
    ((Actor*)actor)->mFlags |= kActorEndsOn;
}

s32 ActorIsEndedByOthers(void* actor) {
    return ((Actor*)actor)->mFlags & (kActorEndedByOwner | kActorEndedByLevel);
}

s32 ActorIsEndedByLevel(void* actor) {
    return ((Actor*)actor)->mFlags & kActorEndedByLevel;
}

s32 ActorSend(void* actor, s32 message, s32 value) {
    return ((Actor*)actor)->mMessage(actor, message, value);
}

void ActorSetUpdate(void* actor, ActorFunc update) {
    ((Actor*)actor)->mUpdate = update;
}
