#include "Engine/Matrix.h"
#include "Game/Body.h"
#include "Game/SceneTasks.h"

#define PI 3.1415937f

/* Turns two parts of somebody's model to a point that the scene moves, as far as their joints let them: the eyes (a guess: the last two
   parts of a face, which turn a little to the sides and less up and down). */

typedef struct SceneEyes {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30  its place is what they look at */
    Vec4 mMost1;                    /* 0x70  radians: x up and down, y to the sides */
    Vec4 mLeast1;                   /* 0x80 */
    Vec4 mMost2;                    /* 0x90 */
    Vec4 mLeast2;                   /* 0xA0 */
    BodyShadow* mShadow;            /* 0xB0  not used */
    Body* mBody;                    /* 0xB4 */
} SceneEyes;
CHECK_SIZEOF(SceneEyes, 0xB8);

enum { kPartEye1 = 26, kPartEye2 = 27 };

/* The turn that makes z of a matrix point there. */
static void TurnTo(Matrix* to, const Matrix* from, Vec4* goal, Vec4* most, Vec4* least) {
    Matrix inverse;
    Vec4 at, angles, cosines, sines;

    MatrixInvert(from, &inverse);
    goal->w = 1.0f;
    MatrixApply(&inverse, goal, &at);
    cosines.x = SqrtAbs(at.x * at.x + at.z * at.z);
    sines.x = -at.y;
    cosines.y = at.z;
    sines.y = at.x;
    cosines.z = 1.0f;
    sines.z = 0.0f;
    fn_7F10F6E8(&angles, &sines, &cosines);
    angles.x = angles.x < most->x ? angles.x : most->x;
    angles.y = angles.y < most->y ? angles.y : most->y;
    angles.x = angles.x > least->x ? angles.x : least->x;
    angles.y = angles.y > least->y ? angles.y : least->y;
    PSMTX44Identity(to);
    MatrixTurnX(to, to, angles.x);
    MatrixTurnY(to, to, angles.y);
}

static void SceneEyesUpdate(SceneEyes* self) {
    if (self->mBody->mObject != NULL) {
        Object* object = self->mBody->mObject;
        Matrix parent, turn;
        Vec4 origin, back;
        ModelPart* model;

        origin.w = 1.0f;
        parent = object->mParts[object->mParts[kPartEye1].mParent].mMatrix;
        model = self->mBody->mObject->mParts[object->mParts[kPartEye1].mParent].mModel;
        back.x = -model->mOrigin.x;
        back.y = -model->mOrigin.y;
        back.z = -model->mOrigin.z;
        back.w = 1.0f;
        MatrixApply(&parent, &back, &parent.mRow[3]);
        model = object->mParts[kPartEye1].mModel;
        origin.x = model->mOrigin.x;
        origin.y = model->mOrigin.y;
        origin.z = model->mOrigin.z;
        MatrixApply(&parent, &origin, &parent.mRow[3]);
        TurnTo(&turn, &parent, &self->mMatrix.mRow[3], &self->mMost1, &self->mLeast1);
        PSMTX44Concat(&turn, &parent, &turn);
        self->mBody->mObject->mParts[kPartEye1].mMatrix = turn;
        parent = self->mBody->mObject->mParts[object->mParts[kPartEye2].mParent].mMatrix;
        model = self->mBody->mObject->mParts[object->mParts[kPartEye2].mParent].mModel;
        back.x = -model->mOrigin.x;
        back.y = -model->mOrigin.y;
        back.z = -model->mOrigin.z;
        back.w = 1.0f;
        MatrixApply(&parent, &back, &parent.mRow[3]);
        model = object->mParts[kPartEye2].mModel;
        origin.x = model->mOrigin.x;
        origin.y = model->mOrigin.y;
        origin.z = model->mOrigin.z;
        MatrixApply(&parent, &origin, &parent.mRow[3]);
        TurnTo(&turn, &parent, &self->mMatrix.mRow[3], &self->mMost2, &self->mLeast2);
        PSMTX44Concat(&turn, &parent, &turn);
        self->mBody->mObject->mParts[kPartEye2].mMatrix = turn;
    }
}

static void SceneEyesEnd(SceneEyes* self) {
    self->mShadow = NULL;
    self->mBody = NULL;
}

static s32 SceneEyesMessage(SceneEyes* self, s32 message, s32 value) {
    switch (message) {
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static void* EyesNew(Body* body, const Matrix* at, Vec4* most2, Vec4* least2, Vec4* most1, Vec4* least1) {
    SceneEyes* self = ActorNew(8, 0x2000, sizeof(SceneEyes), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneEyesUpdate, (ActorFunc)SceneEyesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mShadow = body->mShadow;
        self->mBody = body;
        self->mMatrix = *at;
        self->mMost1 = *most1;
        self->mLeast1 = *least1;
        self->mMost2 = *most2;
        self->mLeast2 = *least2;
        ActorSetMessage(self, (ActorMessageFunc)SceneEyesMessage);
    }
    return self;
}

INLINE void SetDegrees(Vec4* to, f32 x, f32 y, f32 z, f32 w);

/* least, most: up and down; out, in: to the sides, the other way round for the other eye. Degrees. */
void* NewSceneEyes(void* body, const Matrix* at, s32 kind, f32 least, f32 most, f32 out, f32 in) {
    Vec4 most2, least2, most1, least1;
    struct { f32 mLeast, mMost, mOut, mIn; } kinds[1] = {{-10.0f, 10.0f, 20.0f, -15.0f}};

    if (kind >= 0) {
        SetDegrees(&most2, kinds[kind].mMost, kinds[kind].mOut, 0.0f, 0.0f);
        SetDegrees(&least2, kinds[kind].mLeast, kinds[kind].mIn, 0.0f, 0.0f);
        SetDegrees(&most1, kinds[kind].mMost, -1.0f * kinds[kind].mIn, 0.0f, 0.0f);
        SetDegrees(&least1, kinds[kind].mLeast, -1.0f * kinds[kind].mOut, 0.0f, 0.0f);
    } else {
        SetDegrees(&most2, most, out, 0.0f, 0.0f);
        SetDegrees(&least2, least, in, 0.0f, 0.0f);
        SetDegrees(&most1, most, -1.0f * in, 0.0f, 0.0f);
        SetDegrees(&least1, least, -1.0f * out, 0.0f, 0.0f);
    }
    return EyesNew(body, at, &most2, &least2, &most1, &least1);
}

INLINE void SetDegrees(Vec4* to, f32 x, f32 y, f32 z, f32 w) {
    to->x = PI * x / 180.0f;
    to->y = PI * y / 180.0f;
    to->z = PI * z / 180.0f;
    to->w = PI * w / 180.0f;
}
