#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/SoundPlace.h"
#include "Game/WeaponAction.h"

/* The moving parts of weapons after a shot: slides, hammers and bolts, by the action's counter. Part 0 hangs on the hand, the others
 * on their parents. In most models part 1 turns (the hammer, a guess) and part 2 slides back (the slide). */

#define kPi 3.1415937f

enum { kHammer = 1, kSlide = 2 };

/* a part's place in its parent, then in the world */
#define PLACE(part, model)                                      \
    (part)->mMatrix.mRow[3].x = (model)->x20_.x;                \
    (part)->mMatrix.mRow[3].y += (model)->x20_.y;               \
    (part)->mMatrix.mRow[3].z = (model)->x20_.z;                \
    (part)->mMatrix.mRow[3].w = 1.0f

/* The hammer turns, the slide goes back. */
static void PartsPistol(WeaponAction* action) {
    f32 angle, back;
    ObjectPart* part;
    ModelPart* model;
    s32 count = action->mCounter;
    s32 i;

    part = action->mObject->mParts;
    angle = kPi / 48.0f * (count % 5);
    back = 12.5f * count;
    for (i = 0; i < action->mObject->mPartCount; i++, part++) {
        model = part->mModel;
        if (model->mParent >= 0) {
            PSMTX44Identity(&part->mMatrix);
            switch (i) {
            case kHammer:
                if (action->mKind != 2) {
                    if (action->x18_ & 1) {
                        if (count == 0) {
                            MatrixTurnX(&part->mMatrix, &part->mMatrix, 0.0f);
                        } else {
                            action->x18_ &= ~1;
                        }
                    } else {
                        MatrixTurnX(&part->mMatrix, &part->mMatrix, angle);
                    }
                }
                break;
            case kSlide:
                if (count < 0) {
                    part->mMatrix.mRow[3].y = 0.0f;
                } else if (count < 4) {
                    part->mMatrix.mRow[3].y = back;
                } else {
                    part->mMatrix.mRow[3].y = 50.0f;
                }
                break;
            }
            PLACE(part, model);
            PSMTX44Concat(&part->mMatrix, &action->mObject->mParts[model->mParent].mMatrix, &part->mMatrix);
        } else {
            part->mMatrix = *action->mObject->mParent;
        }
    }
}

static void PartsBolt(WeaponAction* action) {
    Object* object = action->mObject;
    ModelPart* model;
    s32 count;

    object->mParts[0].mMatrix = *object->mParent;
    model = object->mParts[1].mModel;
    PSMTX44Identity(&object->mParts[1].mMatrix);
    count = action->mCounter;
    object->mParts[1].mMatrix.mRow[3].x = model->x20_.x;
    object->mParts[1].mMatrix.mRow[3].y = model->x20_.y + 32.0f * (count % 4);
    object->mParts[1].mMatrix.mRow[3].z = model->x20_.z;
    object->mParts[1].mMatrix.mRow[3].w = 1.0f;
    PSMTX44Concat(&object->mParts[1].mMatrix, &action->mObject->mParts[0].mMatrix, &object->mParts[1].mMatrix);
}

static void PartsShortBolt(WeaponAction* action) {
    Object* object = action->mObject;
    ModelPart* model;
    s32 count;

    object->mParts[0].mMatrix = *object->mParent;
    model = object->mParts[1].mModel;
    PSMTX44Identity(&object->mParts[1].mMatrix);
    count = action->mCounter;
    object->mParts[1].mMatrix.mRow[3].x = model->x20_.x;
    object->mParts[1].mMatrix.mRow[3].y = model->x20_.y + 16.0f * (count % 3);
    object->mParts[1].mMatrix.mRow[3].z = model->x20_.z;
    object->mParts[1].mMatrix.mRow[3].w = 1.0f;
    PSMTX44Concat(&object->mParts[1].mMatrix, &action->mObject->mParts[0].mMatrix, &object->mParts[1].mMatrix);
}

/* A watcher's gun: part 1 is pulled out (1) and put back (2); 0: it rests. */
void fn_7F271338(WeaponAction* action, s8 how) {
    Object* object = action->mObject;
    ModelPart* model;
    s32 count;

    object->mParts[0].mMatrix = *object->mParent;
    model = object->mParts[1].mModel;
    PSMTX44Identity(&object->mParts[1].mMatrix);
    count = action->mCounter;
    switch (how) {
    case 0:
        object->mParts[1].mMatrix.mRow[3].x = model->x20_.x;
        object->mParts[1].mMatrix.mRow[3].y = model->x20_.y;
        object->mParts[1].mMatrix.mRow[3].z = model->x20_.z;
        object->mParts[1].mMatrix.mRow[3].w = 1.0f;
        PSMTX44Concat(&object->mParts[1].mMatrix, &action->mObject->mParts[0].mMatrix, &object->mParts[1].mMatrix);
        break;
    case 1:
        object->mParts[1].mMatrix.mRow[3].x = model->x20_.x;
        object->mParts[1].mMatrix.mRow[3].y = model->x20_.y - 50.0f * (count % 16);
        object->mParts[1].mMatrix.mRow[3].z = model->x20_.z;
        object->mParts[1].mMatrix.mRow[3].w = 1.0f;
        if (count % 16 < 15) {
            action->mCounter++;
        }
        PSMTX44Concat(&object->mParts[1].mMatrix, &action->mObject->mParts[0].mMatrix, &object->mParts[1].mMatrix);
        break;
    case 2:
        object->mParts[1].mMatrix.mRow[3].x = model->x20_.x;
        object->mParts[1].mMatrix.mRow[3].y = model->x20_.y - 750.0f + 50.0f * (count % 16);
        object->mParts[1].mMatrix.mRow[3].z = model->x20_.z;
        object->mParts[1].mMatrix.mRow[3].w = 1.0f;
        if (count % 16 < 15) {
            action->mCounter++;
        }
        PSMTX44Concat(&object->mParts[1].mMatrix, &action->mObject->mParts[0].mMatrix, &object->mParts[1].mMatrix);
        break;
    }
}

/* The same for part 2 of another gun; 2 counts back. */
void fn_7F271538(WeaponAction* action, s8 how) {
    Object* object = action->mObject;
    ModelPart* model;
    s32 count;

    object->mParts[0].mMatrix = *object->mParent;
    model = object->mParts[2].mModel;
    PSMTX44Identity(&object->mParts[2].mMatrix);
    count = action->mCounter;
    switch (how) {
    case 0:
        object->mParts[2].mMatrix.mRow[3].x = model->x20_.x;
        object->mParts[2].mMatrix.mRow[3].y = model->x20_.y;
        object->mParts[2].mMatrix.mRow[3].z = model->x20_.z;
        object->mParts[2].mMatrix.mRow[3].w = 1.0f;
        PSMTX44Concat(&object->mParts[2].mMatrix, &action->mObject->mParts[0].mMatrix, &object->mParts[2].mMatrix);
        break;
    case 1:
        object->mParts[2].mMatrix.mRow[3].x = model->x20_.x;
        object->mParts[2].mMatrix.mRow[3].y = model->x20_.y - 8.0f * (count % 14);
        object->mParts[2].mMatrix.mRow[3].z = model->x20_.z;
        object->mParts[2].mMatrix.mRow[3].w = 1.0f;
        if (count % 14 < 13) {
            action->mCounter++;
        }
        PSMTX44Concat(&object->mParts[2].mMatrix, &action->mObject->mParts[0].mMatrix, &object->mParts[2].mMatrix);
        break;
    case 2:
        object->mParts[2].mMatrix.mRow[3].x = model->x20_.x;
        object->mParts[2].mMatrix.mRow[3].y = model->x20_.y - 8.0f * (count % 14);
        object->mParts[2].mMatrix.mRow[3].z = model->x20_.z;
        object->mParts[2].mMatrix.mRow[3].w = 1.0f;
        PSMTX44Concat(&object->mParts[2].mMatrix, &action->mObject->mParts[0].mMatrix, &object->mParts[2].mMatrix);
        if (count % 14 > 0) {
            action->mCounter--;
        }
        break;
    }
}

static void PartsPlacedBolt(WeaponAction* action) {
    Object* object = action->mObject;
    s32 count = action->mCounter;
    ModelPart* model;
    Vec4 place;
    Angles angles;

    object->mParts[0].mMatrix = *object->mParent;
    model = object->mParts[1].mModel;
    place.x = model->x20_.x;
    place.y = model->x20_.y + 20.0f * (count % 4);
    place.z = model->x20_.z;
    place.w = 1.0f;
    angles.x = angles.y = angles.z = 0;
    TransformMake(&place, &angles);
    TransformGet2(&object->mParts[1].mMatrix);
    PSMTX44Concat(&object->mParts[1].mMatrix, &action->mObject->mParts[0].mMatrix, &object->mParts[1].mMatrix);
}

/* Part 2 turns about its y axis until the counter has run out. */
static void PartsLever(WeaponAction* action) {
    f32 angle;
    ObjectPart* part;
    s32 i;
    ModelPart* model;
    s32 count = action->mCounter;

    part = action->mObject->mParts;
    angle = kPi / 60.0f * (10 - count);
    for (i = 0; i < action->mObject->mPartCount; i++, part++) {
        model = part->mModel;
        if (model->mParent >= 0) {
            PSMTX44Identity(&part->mMatrix);
            if (!(action->x18_ & 2)) {
                switch (i) {
                case 2:
                    MatrixTurnY(&part->mMatrix, &part->mMatrix, angle);
                    break;
                }
            }
            part->mMatrix.mRow[3].x = model->x20_.x;
            part->mMatrix.mRow[3].y = model->x20_.y;
            part->mMatrix.mRow[3].z = model->x20_.z;
            part->mMatrix.mRow[3].w = 1.0f;
            PSMTX44Concat(&part->mMatrix, &action->mObject->mParts[model->mParent].mMatrix, &part->mMatrix);
        } else {
            part->mMatrix = *action->mObject->mParent;
        }
    }
}

/* It is cocked by hand: the slide stays back for a while, and the hammer after it. */
static void PartsHandPistol(WeaponAction* action) {
    f32 angle, back, home;
    ObjectPart* part;
    ModelPart* model;
    s32 count = action->mCounter;
    s32 i;

    part = action->mObject->mParts;
    angle = 0.9f * (count - 15);
    back = 3.125f * count;
    home = 25.0f * (24 - count);
    for (i = 0; i < action->mObject->mPartCount; i++, part++) {
        model = part->mModel;
        if (model->mParent >= 0) {
            PSMTX44Identity(&part->mMatrix);
            switch (i) {
            case kHammer:
                if (action->x18_ & 1) {
                    if (count == 0) {
                        MatrixTurnX(&part->mMatrix, &part->mMatrix, 0.9f);
                    } else {
                        action->x18_ &= ~1;
                    }
                } else if (count > 15) {
                    if (count < 20) {
                        MatrixTurnX(&part->mMatrix, &part->mMatrix, angle / 5.0f);
                    } else if (count < 50) {
                        MatrixTurnX(&part->mMatrix, &part->mMatrix, 0.9f);
                    }
                }
                break;
            case kSlide:
                if (count < 0) {
                    part->mMatrix.mRow[3].y = 0.0f;
                } else if (count < 16) {
                    part->mMatrix.mRow[3].y = back;
                } else if (count <= 22) {
                    part->mMatrix.mRow[3].y = 50.0f;
                } else if (count < 24) {
                    part->mMatrix.mRow[3].y = home;
                }
                break;
            }
            PLACE(part, model);
            PSMTX44Concat(&part->mMatrix, &action->mObject->mParts[model->mParent].mMatrix, &part->mMatrix);
        } else {
            part->mMatrix = *action->mObject->mParent;
        }
    }
}

static void PartsPistol2(WeaponAction* action) {
    f32 angle, back;
    ObjectPart* part;
    s32 count = action->mCounter;
    s32 i;
    ModelPart* model;

    part = action->mObject->mParts;
    angle = kPi / 24.0f * (count % 4);
    back = 12.5f * count;
    for (i = 0; i < action->mObject->mPartCount; i++, part++) {
        model = part->mModel;
        if (model->mParent >= 0) {
            PSMTX44Identity(&part->mMatrix);
            switch (i) {
            case kHammer:
                if (action->x18_ & 1) {
                    if (count == 0) {
                        MatrixTurnX(&part->mMatrix, &part->mMatrix, 0.0f);
                    } else {
                        action->x18_ &= ~1;
                    }
                } else {
                    MatrixTurnX(&part->mMatrix, &part->mMatrix, angle);
                }
                break;
            case kSlide:
                if (count < 0) {
                    part->mMatrix.mRow[3].y = 0.0f;
                } else if (count < 4) {
                    part->mMatrix.mRow[3].y = back;
                } else {
                    part->mMatrix.mRow[3].y = 50.0f;
                }
                break;
            }
            PLACE(part, model);
            PSMTX44Concat(&part->mMatrix, &action->mObject->mParts[model->mParent].mMatrix, &part->mMatrix);
        } else {
            part->mMatrix = *action->mObject->mParent;
        }
    }
}

static Vec4 sCartridgeAt = {0.0f, -250.0f, 80.0f, 0.0f};     /* where it flies off, seen from the gun */

/* The other hand (part 10 of who holds it) pulls part 1 along the gun. */
static void PartsPump(WeaponAction* action) {
    Object* object = action->mObject;
    ModelPart* model;
    Matrix matrix;
    Vec4 along;
    Vec4 way;
    Angles angles;
    f32 far;

    object->mParts[0].mMatrix = *object->mParent;
    matrix = *action->mObject->mParent;
    object->mParts[0].mMatrix = matrix;
    model = object->mParts[1].mModel;
    PSMTX44Identity(&object->mParts[1].mMatrix);
    object->mParts[1].mMatrix.mRow[3].x = model->x20_.x;
    object->mParts[1].mMatrix.mRow[3].y = model->x20_.y;
    object->mParts[1].mMatrix.mRow[3].z = model->x20_.z;
    object->mParts[1].mMatrix.mRow[3].w = 1.0f;
    PSMTX44Concat(&object->mParts[1].mMatrix, &action->mObject->mParts[0].mMatrix, &object->mParts[1].mMatrix);
    if (action->x1c_ != 0) {
        along.x = 0.0f;
        along.y = 1.0f;
        along.z = 0.0f;
        along.w = 0.0f;
        TransformSet(&object->mParts[1].mMatrix);
        TransformDirections(&along, &along, 1);
        PSVEC4Subtract(&object->mParts[1].mMatrix.mRow[3], &action->mModel->mObject->mParts[10].mMatrix.mRow[3], &way);
        far = PSVECDotProduct(&way, &along);
        if (action->x24_ == 0) {
            action->x20_ = far;
            SoundPlayAt(0x76, &object->mParts[1].mMatrix.mRow[3], 0);
        } else {
            PSVEC4Scale(&along, &way, far - action->x20_);
            PSVEC4Subtract(&object->mParts[1].mMatrix.mRow[3], &way, &object->mParts[1].mMatrix.mRow[3]);
        }
        action->x24_++;
        if (action->x24_ == 3) {
            fn_7F1C6BF4(&lbl_7F493220, &along, &angles);
            angles.x += 0x400;
            TransformSet(&matrix);
            TransformMove(&sCartridgeAt);
            TransformGet2(&matrix);
            along.x = -1.0f;
            along.y = 0.0f;
            along.z = 0.0f;
            along.w = 0.0f;
            TransformDirections(&along, &along, 1);
            fn_7F26EDA8(&matrix, 0, 0);
        }
        if (action->x24_ > 24) {
            action->x1c_ = 0;
        }
    }
}

WeaponKind gWeaponKinds[11] = {
    {NULL, 0, 0},
    {PartsPistol, 5, 4},
    {PartsPistol, 5, -1},
    {PartsBolt, 4, -1},
    {PartsHandPistol, 50, 6},
    {PartsPistol, 5, 4},
    {PartsPump, 10, 12},
    {PartsPlacedBolt, 3, 4},
    {PartsShortBolt, 2, -1},
    {PartsPistol2, 5, 4},
    {PartsLever, 10, 4}
};
