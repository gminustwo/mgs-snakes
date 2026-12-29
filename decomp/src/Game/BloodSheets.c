#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Game/BloodSheet.h"

/* What makes the sheets of Game/BloodSheet.c. */

typedef struct BloodSheets {
    Actor mActor;                   /* 0x00 */
    Matrix mPlace;                  /* 0x30 */
    f32 x70_, x74_, x78_;           /* 0x70  0 */
    u8 x7c_[4];
    f32 x80_, x84_, x88_;           /* 0x80  0, 0, 100: never read here */
    u8 x8c_[4];
    s32 mCountdown;                 /* 0x90  0, never below it */
    u32 mColor;                     /* 0x94 */
} BloodSheets;
CHECK_SIZEOF(BloodSheets, 0x98);

static void BloodSheetsUpdate(BloodSheets* self) {
    if (self->mCountdown < 0) {
        self->mCountdown = 0;
    }
}

static void BloodSheetsEnd(BloodSheets* self) {
    self->mCountdown = 0;
}

static void BloodSheetsInit(BloodSheets* self, const Matrix* place, u32 color) {
    self->mPlace = *place;
    self->x70_ = 0.0f;
    self->x74_ = 0.0f;
    self->x78_ = 0.0f;
    self->x80_ = 0.0f;
    self->x84_ = 0.0f;
    self->x88_ = 100.0f;
    self->mCountdown = 0;
    self->mColor = color;
}

static s32 BloodSheetsMessage(void* actor, s32 message, s32 value) {
    BloodSheets* self = actor;
    s32 i;
    f32 size;
    void* sheet;

    switch (message) {
        case 0x8000:
            self->mPlace = *(Matrix*)value;
            break;
        case 0:
            size = ((s32*)value)[1] / 100.0f;
            for (i = 0; i < 3; i++) {
                sheet = NewBloodSheet(&self->mPlace, 0, self->mColor, size);
                ActorLink(self, sheet);
                sheet = NewBloodSheet(&self->mPlace, 1, self->mColor, size);
                ActorLink(self, sheet);
                sheet = NewBloodSheet(&self->mPlace, 2, self->mColor, size);
                ActorLink(self, sheet);
                sheet = NewBloodSheet(&self->mPlace, 3, self->mColor, size);
                ActorLink(self, sheet);
            }
            break;
        default:
            return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewBloodSheets(const Matrix* place, u32 color) {
    BloodSheets* self;

    if (gState->mFlags & 8) {
        return NULL;
    }
    if (place == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(BloodSheets), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodSheetsUpdate, (ActorFunc)BloodSheetsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        BloodSheetsInit(self, place, color);
        ActorSetMessage(self, (ActorMessageFunc)BloodSheetsMessage);
    }
    return self;
}
