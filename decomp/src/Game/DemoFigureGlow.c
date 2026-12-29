#include "Engine/Actor.h"
#include "Game/DemoEffects.h"
#include "Game/LimbSnow.h"

/* For a cutscene: keeps what NewLimbSnowOn needs and calls it when a message says so. (What that makes around a figure is a guess.) */

typedef struct DemoFigureGlow {
    Actor mActor;                   /* 0x00 */
    struct Control* mControl;       /* 0x30 */
    struct Object* mObject;         /* 0x34 */
    s16 x38_, x3a_, x3c_, x3e_;     /* 0x38 */
    s32 x40_;                       /* 0x40 */
    f32 x44_, x48_;                 /* 0x44 */
    u32 mColor;                     /* 0x4C */
    u32 mColor2;                    /* 0x50 */
    s32 x54_, x58_;                 /* 0x54 */
} DemoFigureGlow;
CHECK_SIZEOF(DemoFigureGlow, 0x5C);


static void DemoFigureGlowUpdate(void* self) {
}

static void DemoFigureGlowEnd(void* self) {
}

static s32 DemoFigureGlowInit(DemoFigureGlow* self) {
    return 0;
}

static s32 DemoFigureGlowMessage(DemoFigureGlow* self, s32 message, s32* words) {
    switch (message) {
    case 0:
        NewLimbSnowOn(0, self->mControl, self->x3c_, self->x3e_, self->x38_, self->x3a_, words[1], self->x44_, self->x48_, self->mColor,
            self->mColor2, self->x54_, self->x58_);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewDemoFigureGlow(struct Object* object, struct Control* control, s16 r5, s16 r6, s16 r7, s16 r8, s32 r9, f32 f1, f32 f2, u32 color,
                        u32 color2, s32 rsc, s32 rs10) {
    DemoFigureGlow* self = ActorNew(8, 0x2000, sizeof(DemoFigureGlow), 0);

    if (self != NULL) {
        ActorSetFuncs(self, DemoFigureGlowUpdate, DemoFigureGlowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mObject = object;
        self->mControl = control;
        self->x38_ = r5;
        self->x3a_ = r6;
        self->x3c_ = r7;
        self->x3e_ = r8;
        self->x40_ = r9;
        self->x44_ = f1;
        self->x48_ = f2;
        self->mColor = color;
        self->mColor2 = color2;
        self->x54_ = rsc;
        self->x58_ = rs10;
        if (DemoFigureGlowInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)DemoFigureGlowMessage);
    }
    return self;
}
