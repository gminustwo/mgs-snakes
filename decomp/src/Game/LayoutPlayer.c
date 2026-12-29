#include "Engine/Actor.h"
#include "Engine/Resource.h"
#include "Game/LayoutShapes.h"

/* The player of the layouts: it holds up to 32 of them and runs one movement in each. A movement has a track for every shape that takes
   part; a track is a program of words that say when its shape goes to which state. (The names are guesses.) */

enum {
    kLayouts = 32,
    kLayoutNoPlayer = -1,
    kLayoutMissing = -2,
    kLayoutBadNumber = -4,
    kLayoutNoMove = -5
};

enum { kNameMask = 0xFFFFFF, kTicksPerFrame = 5 };

/* The top four bits of a track's words. */
enum {
    kWordKind = 0xF0000000,
    kWordEnd = 0,
    kWordEvent = 0x10000000,        /* tells of an event, the low 24 bits; the word behind it goes with it */
    kWordWait = 0x40000000,         /* so long, the low 16 bits */
    kWordShow = 0x80000000,         /* shows the state with this name */
    kWordGo = 0xC0000000            /* goes to the state whose name is in the next word, in the time of the low 16 bits */
};

typedef struct LayoutPlayer {
    Actor mActor;                                           /* 0x000 */
    LayoutData* mLayouts[kLayouts];                         /* 0x030 */
    LayoutMove* mMoves[kLayouts];                           /* 0x0B0  the movement that runs, or NULL */
    void (*mOnEvent[kLayouts])(void* data, s32 event, s32 value);           /* 0x130 */
    void* mEventData[kLayouts];                             /* 0x1B0 */
    void (*mOnStep[kLayouts])(void* data, s32 move);        /* 0x230  after every step of a track */
    void* mStepData[kLayouts];                              /* 0x2B0 */
    s32 mPauseMasks[kLayouts];                              /* 0x330  it stands still while gPause has one of these bits */
    s8 mStands[kLayouts];                                   /* 0x3B0 */
    s32 mSpeeds[kLayouts];                                  /* 0x3D0 */
    s8 mAllStand;                                           /* 0x450 */
} LayoutPlayer;
CHECK_SIZEOF(LayoutPlayer, 0x454);

static LayoutPlayer* sPlayer;

static s32 TrackNext(LayoutPlayer* self, s32 number, LayoutTrack* track, s32 words);

s32 fn_7F2E4900(LayoutFile* file, s32 kind, s32 order, s32 flags, s32 pauseMask) {
    s32 i;
    LayoutData* layout;

    if (sPlayer == NULL) {
        return kLayoutNoPlayer;
    }
    for (i = 0; i < kLayouts; i++) {
        if (sPlayer->mLayouts[i] == NULL) {
            break;
        }
    }
    if (i >= kLayouts) {
        return kLayoutMoves;
    }
    layout = fn_7F2E75B8(file, kind, order, flags);
    sPlayer->mLayouts[i] = layout;
    if (layout == NULL) {
        return kLayoutMissing;
    }
    sPlayer->mStands[i] = 0;
    sPlayer->mPauseMasks[i] = pauseMask;
    sPlayer->mOnEvent[i] = NULL;
    sPlayer->mEventData[i] = NULL;
    sPlayer->mOnStep[i] = NULL;
    sPlayer->mStepData[i] = NULL;
    sPlayer->mSpeeds[i] = 1;
    return i;
}

s32 fn_7F2E4A0C(s32 layout, s32 flags) {
    return (s32)fn_7F2E7510(sPlayer->mLayouts[layout], flags);
}

s32 fn_7F2E4A44(s32 layout, s32 flags) {
    return (s32)fn_7F2E7560(sPlayer->mLayouts[layout], flags);
}

s32 fn_7F2E4A7C(s32 name, s32 kind, s32 order, s32 flags, s32 pauseMask) {
    LayoutFile* file = ResourceGet(ResourceId(name & kNameMask, 'o'));

    if (file == NULL) {
        return kLayoutMissing;
    }
    return fn_7F2E4900(file, kind, order, flags, pauseMask);
}

s32 fn_7F2E4AE4(s32 name, s32 kind, s32 order, s32 flags) {
    return fn_7F2E4A7C(name, kind, order, flags, 2);
}

s32 fn_7F2E4B08(s32 layout, void* data, void (*each)(void* data, s32 event, s32 value)) {
    if (sPlayer == NULL) {
        return kLayoutNoPlayer;
    }
    if (layout < 0 || layout >= kLayouts) {
        return kLayoutBadNumber;
    }
    if (sPlayer->mLayouts[layout] == NULL) {
        return kLayoutMissing;
    }
    sPlayer->mOnEvent[layout] = each;
    sPlayer->mEventData[layout] = data;
    return 0;
}

s32 fn_7F2E4B6C(s32 layout, void* data, void (*each)(void* data, s32 move)) {
    if (sPlayer == NULL) {
        return kLayoutNoPlayer;
    }
    if (layout < 0 || layout >= kLayouts) {
        return kLayoutBadNumber;
    }
    if (sPlayer->mLayouts[layout] == NULL) {
        return kLayoutMissing;
    }
    sPlayer->mOnStep[layout] = each;
    sPlayer->mStepData[layout] = data;
    return 0;
}

s32 fn_7F2E4BD0(s32 layout) {
    if (sPlayer == NULL) {
        return kLayoutNoPlayer;
    }
    if (layout < 0 || layout >= kLayouts) {
        return kLayoutBadNumber;
    }
    if (sPlayer->mLayouts[layout] == NULL) {
        return kLayoutMissing;
    }
    return sPlayer->mLayouts[layout]->mMoveCount;
}

s32 fn_7F2E4C28(s32 layout) {
    if (sPlayer == NULL) {
        return kLayoutNoPlayer;
    }
    if (layout < 0 || layout >= kLayouts) {
        return kLayoutBadNumber;
    }
    if (sPlayer->mLayouts[layout] == NULL) {
        return kLayoutMissing;
    }
    if (sPlayer->mMoves[layout] == NULL) {
        return 0;
    }
    sPlayer->mMoves[layout] = NULL;
    return 0;
}

s32 fn_7F2E4C98(s32 layout, s32 name) {
    s32 i;

    if (sPlayer == NULL) {
        return kLayoutNoPlayer;
    }
    if (layout < 0 || layout >= kLayouts) {
        return kLayoutBadNumber;
    }
    if (sPlayer->mLayouts[layout] == NULL) {
        return kLayoutMissing;
    }
    if (sPlayer->mMoves[layout] != NULL) {
        return kLayoutMoves;
    }
    name &= kNameMask;
    for (i = 0; i < sPlayer->mLayouts[layout]->mMoveCount; i++) {
        if (name == (sPlayer->mLayouts[layout]->mMoves[i].mName & kNameMask)) {
            LayoutMove* move = &sPlayer->mLayouts[layout]->mMoves[i];
            s32 j;

            sPlayer->mMoves[layout] = move;
            move->mDone = 0;
            for (j = 0; j < move->mTrackCount; j++) {
                LayoutTrack* track = &move->mTracks[j];

                track->mAt = 0;
                track->mWord = -1;
                track->mFrom = track->mShape->mState;
                track->mTo = -1;
                track->mLength = 0;
                track->mTime = 0;
                TrackNext(sPlayer, layout, track, 0);
            }
            return 0;
        }
    }
    return kLayoutNoMove;
}

s32 fn_7F2E4DE4(s32 layout, s32 number) {
    LayoutMove* move;
    s32 i;

    if (sPlayer == NULL) {
        return kLayoutNoPlayer;
    }
    if (layout < 0 || layout >= kLayouts) {
        return kLayoutBadNumber;
    }
    if (sPlayer->mLayouts[layout] == NULL) {
        return kLayoutMissing;
    }
    if (sPlayer->mMoves[layout] != NULL) {
        return kLayoutMoves;
    }
    if (number < 0 || number >= sPlayer->mLayouts[layout]->mMoveCount) {
        return kLayoutNoMove;
    }
    move = sPlayer->mMoves[layout] = &sPlayer->mLayouts[layout]->mMoves[number];
    move->mDone = 0;
    for (i = 0; i < move->mTrackCount; i++) {
        LayoutTrack* track = &move->mTracks[i];

        track->mAt = 0;
        track->mWord = -1;
        track->mFrom = track->mShape->mState;
        track->mTo = -1;
        track->mLength = 0;
        track->mTime = 0;
        TrackNext(sPlayer, layout, track, 0);
    }
    return 0;
}

s32 fn_7F2E4F04(s32 layout) {
    if (sPlayer == NULL) {
        return kLayoutNoPlayer;
    }
    if (layout < 0 || layout >= kLayouts) {
        return kLayoutBadNumber;
    }
    if (sPlayer->mLayouts[layout] != NULL) {
        fn_7F2E76B8(sPlayer->mLayouts[layout]);
    }
    sPlayer->mLayouts[layout] = NULL;
    sPlayer->mMoves[layout] = NULL;
    sPlayer->mOnStep[layout] = NULL;
    sPlayer->mStepData[layout] = NULL;
    return 0;
}

MantisPicture* fn_7F2E4FB0(s32 layout, s32 name) {
    if (sPlayer == NULL) {
        return NULL;
    }
    if (layout < 0) {
        return NULL;
    }
    if (layout >= kLayouts) {
        return NULL;
    }
    if (sPlayer->mLayouts[layout] == NULL) {
        return NULL;
    }
    return fn_7F2E781C(sPlayer->mLayouts[layout], name);
}

LayoutShape* fn_7F2E5028(s32 layout, s32 name) {
    if (sPlayer == NULL) {
        return NULL;
    }
    if (layout < 0) {
        return NULL;
    }
    if (layout >= kLayouts) {
        return NULL;
    }
    if (sPlayer->mLayouts[layout] == NULL) {
        return NULL;
    }
    return fn_7F2E77DC(sPlayer->mLayouts[layout], name);
}

s32 fn_7F2E50A0(s32 layout) {
    if (sPlayer == NULL) {
        return kLayoutNoPlayer;
    }
    if (layout < 0 || layout >= kLayouts) {
        return kLayoutBadNumber;
    }
    if (sPlayer->mLayouts[layout] == NULL) {
        return kLayoutMissing;
    }
    return sPlayer->mMoves[layout] != NULL ? kLayoutMoves : 0;
}

static s32 ShapeFindState(LayoutShape* shape, s32 name);

s32 fn_7F2E5104(void* data, s32 from, s32 to, f32 part) {
    LayoutShape* shape = data;
    s32 first, second;

    first = ShapeFindState(shape, from);
    second = ShapeFindState(shape, to);
    if ((s32)first >= 0 && (s32)second >= 0) {
        shape->mShow(shape, first, second, part);
    }
    return 0;
}

static s32 ShapeShowState(LayoutShape* shape, s32 state) {
    return shape->mShow(shape, state, state, 1.0f);
}

static s32 ShapeFindState(LayoutShape* shape, s32 name) {
    s32 i;

    for (i = 0; i < shape->mStateCount; i++) {
        if (name == shape->mStates[i].mName) {
            return i;
        }
    }
    return -1;
}

/* Goes on by so many words and gets the track ready for the one that is there. -1: its end. */
static s32 TrackNext(LayoutPlayer* self, s32 number, LayoutTrack* track, s32 words) {
    s32 word;
    s32 result = 0;
    LayoutShape* shape = track->mShape;
    LayoutMove* move;
    s32 name;

    track->mAt += words;
    move = self->mMoves[number];
    word = track->mStart[track->mAt];
    switch (word & kWordKind) {
    case kWordEnd:
        result = -1;
        move->mDone++;
        break;
    case kWordWait:
        track->mTime -= track->mLength;
        track->mLength = word & 0xFFFF;
        break;
    case kWordShow:
        track->mTime -= track->mLength;
        track->mLength = 0;
        track->mTo = ShapeFindState(shape, word & kNameMask);
        break;
    case kWordGo:
        name = track->mStart[track->mAt + 1];
        track->mTime -= track->mLength;
        track->mLength = word & 0xFFFF;
        track->mTo = ShapeFindState(shape, name & kNameMask);
        track->mTurnsFar = (word >> 16) & 1;
        break;
    case kWordEvent:
        track->mTime -= track->mLength;
        track->mLength = 0;
        track->mTo = track->mStart[track->mAt + 1];
        break;
    }
    return result;
}

/* One frame of a track. -1: it is at its end. */
static s32 TrackStep(LayoutPlayer* self, s32 number, LayoutTrack* track) {
    LayoutShape* shape = track->mShape;
    s32 words;
    s32 goesOn = 1;
    s32 result = 0;
    s32 time = self->mSpeeds[number] * kTicksPerFrame;

    while (goesOn) {
        s32 word = track->mStart[track->mAt];

        words = 0;
        track->mWord = word;
        switch (word & kWordKind) {
        case kWordEnd:
            goesOn = 0;
            result = -1;
            break;
        case kWordWait:
            if (track->mTime >= track->mLength) {
                words = 1;
            } else {
                track->mTime += time;
                goesOn = 0;
            }
            break;
        case kWordShow:
            ShapeShowState(shape, track->mTo);
            words = 1;
            track->mFrom = track->mTo;
            track->mShape->mState = track->mFrom;
            break;
        case kWordGo:
            if (track->mTime >= track->mLength) {
                ShapeShowState(shape, track->mTo);
                words = 2;
                track->mFrom = track->mTo;
                track->mShape->mState = track->mFrom;
            } else {
                f32 part;

                track->mTime += time;
                shape->mTurnsFar = track->mTurnsFar;
                part = (f32)track->mTime / (f32)track->mLength;
                if (part > 1.0f) {
                    part = 1.0f;
                }
                shape->mShow(shape, track->mFrom, track->mTo, part);
                goesOn = 0;
            }
            break;
        case kWordEvent: {
            s32 event = word & kNameMask;
            s32 value = track->mTo;

            if (self->mOnEvent[number] != NULL) {
                self->mOnEvent[number](self->mEventData[number], event, value);
            }
            words = 2;
            break;
        }
        }
        if (words != 0) {
            TrackNext(self, number, track, words);
        }
    }
    if (self->mOnStep[number] != NULL) {
        self->mOnStep[number](self->mStepData[number], self->mMoves[number]->mName);
    }
    return result;
}

static void LayoutPlayerUpdate(LayoutPlayer* self) {
    s32 i;

    if (self->mAllStand) {
        return;
    }
    for (i = 0; i < kLayouts; i++) {
        if (!(gPause & self->mPauseMasks[i]) && !self->mStands[i] && self->mMoves[i] != NULL) {
            s32 j;

            for (j = 0; j < self->mMoves[i]->mTrackCount; j++) {
                TrackStep(self, i, &self->mMoves[i]->mTracks[j]);
            }
            if (self->mMoves[i]->mDone == self->mMoves[i]->mTrackCount) {
                self->mMoves[i] = NULL;
            }
        }
    }
}

static void LayoutPlayerEnd(LayoutPlayer* self) {
    s32 i;

    for (i = 0; i < kLayouts; i++) {
        self->mMoves[i] = NULL;
        if (self->mLayouts[i] != NULL) {
            fn_7F2E4F04(i);
        }
        self->mLayouts[i] = NULL;
    }
    if (self == sPlayer) {
        sPlayer = NULL;
    }
}

static s32 LayoutPlayerInit(LayoutPlayer* self, s32 name, s32 map) {
    s32 i;

    if (sPlayer != NULL) {
        return -1;
    }
    for (i = 0; i < kLayouts; i++) {
        self->mLayouts[i] = NULL;
        self->mMoves[i] = NULL;
    }
    sPlayer = self;
    return 0;
}

static s32 StagePlayerInit(LayoutPlayer* self) {
    s32 i;

    if (sPlayer != NULL) {
        return -1;
    }
    for (i = 0; i < kLayouts; i++) {
        self->mLayouts[i] = NULL;
        self->mMoves[i] = NULL;
    }
    sPlayer = self;
    return 0;
}

void fn_7F2E57A0(s32 layout, s32 isShown) {
    MantisPicture* root = fn_7F2E4FB0(layout, 0x2A4634);

    if (isShown) {
        root->mFlags &= ~kPictureUnseen;
    } else {
        root->mFlags |= kPictureUnseen;
    }
}

s32 fn_7F2E57F8(s32 layout) {
    return fn_7F2E4C98(layout, 0x8A3FB);
}

/* Made by the scripts (the table at 7F46EEE4). */
void* NewLayoutPlayer(s32 name, s32 map) {
    LayoutPlayer* self = ActorNew(1, 0x2000, sizeof(LayoutPlayer), 0xF0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)LayoutPlayerUpdate, (ActorFunc)LayoutPlayerEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (LayoutPlayerInit(self, name, map) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}

/* The one that every stage has. */
void* fn_7F2E58D8(void) {
    LayoutPlayer* self = ActorNew(1, 0x2000, sizeof(LayoutPlayer), 0xF0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)LayoutPlayerUpdate, (ActorFunc)LayoutPlayerEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (StagePlayerInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    sPlayer = self;
    return self;
}
