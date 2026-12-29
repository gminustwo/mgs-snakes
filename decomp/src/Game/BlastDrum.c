#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Script.h"
#include "Game/AimTarget.h"
#include "Game/BlastDrum.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/HitEffects.h"
#include "Game/Jeep.h"
#include "Game/JeepSnake.h"
#include "Game/PadVibration.h"
#include "Game/RoadFire.h"
#include "Game/Target.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

/* A drum (a guess) on the road of the jeep chase. The jeep stands still and the road moves, so the drum goes along with it until it is far
 * behind. It blows up when it was hit enough, with fire around it and two pieces that lie there afterwards. */

enum { kPieces = 2 };

typedef struct BlastDrum {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    PlaceControl mDrum;             /* 0x020 */
    PlaceControl mPieces[kPieces];  /* 0x1B0 */
    Body mDrumBody;                 /* 0x4D0 */
    Body mPieceBodies[kPieces];     /* 0x4FC */
    Lighting mDrumLight;            /* 0x554 */
    Lighting mPieceLights[kPieces]; /* 0x5D4 */
    u8 x6d4_[0xC];
    Target mTarget;                 /* 0x6E0 */
    TargetDamage mDamage;           /* 0x7A0 */
    AimTarget mAim;                 /* 0x7C0 */
    Vec4 mSize;                     /* 0x7E0 */
    s32 mDrumModel;                 /* 0x7F0 */
    s32 mPieceModel;                /* 0x7F4 */
    s32 mIsGone;                    /* 0x7F8  from the beginning */
    s32 mScript;                    /* 0x7FC  runs when it blows up */
    s32 mTime;                      /* 0x800  frames of the explosion that are left */
    s32 mWay;                       /* 0x804  how far along the road it is; it ends at 32000 */
    s32 mCanSpeak;                  /* 0x808  mVoice is loaded, */
    s32 mSpeaks;                    /* 0x80C  and was started */
    s32 mIsHit;                     /* 0x810  it blows up as soon as the voice can begin */
    s32 mHitKind;                   /* 0x814  see HitEffect */
    u32 mVoice;                     /* 0x818 */
    s32 x81c_;
} BlastDrum;
CHECK_OFFSETOF(BlastDrum, mTarget, 0x6E0);
CHECK_OFFSETOF(BlastDrum, mSize, 0x7E0);
CHECK_SIZEOF(BlastDrum, 0x820);

#define PI 3.1415927f

u8 gDrumVibration[] = {1, 2, 3, 4, 5, 5, 7, 15, 1, 6, 7, 5, 5, 6, 2, 3, 0, 0};
static Matrix sFire;

static void DrumAim(BlastDrum* self) {
    AimTargetSet(&self->mAim, &self->mDrumBody.mObject->mMatrix, &self->mDrumBody, &self->mDrum.mControl.mMap, &self->mDrum.mControl, 2);
    AimTargetSetTarget(&self->mAim, &self->mTarget);
    AimTargetAdd(&self->mAim);
}

static void DrumBlowUp(BlastDrum* self) {
    PSMTX44Identity(&sFire);
    sFire.mRow[3].x = self->mDrum.mControl.mPosition.x;
    sFire.mRow[3].y = self->mDrum.mControl.mPosition.y;
    sFire.mRow[3].z = self->mDrum.mControl.mPosition.z;
    fn_7F205744(&sFire.mRow[3], 3);
    if (self->mScript != 0) {
        ScriptCall(self->mScript, NULL);
    }
    self->mTime = 35;
    AimTargetRemove(&self->mAim);
}

static void DrumHit(Target* attack, Target* target, void* data) {
    BlastDrum* self = data;
    Matrix matrix;
    Vec4 direction;
    Vec4 way;

    if ((target->mHit & 1) != 0 && (attack->mFlags & 1) != 0) {
        if ((attack->mKind & 0x000800000004801CULL) != 0) {
            PSVECSubtract(&gChannels[kChannelMain].mCamera.mRow[3], &target->x80_, &direction);
            VecNormalize(&direction, &direction);
            PSVECSubtract(&target->x80_, &attack->mPosition, &way);
            if (PSVECSquareMag(&way) != 0.0f) {
                fn_7F22F07C(&matrix, &way, &target->x80_);
                HitEffect(self->mHitKind, &matrix, &direction);
            }
        }
        if (TargetHurt(attack, target) <= 0 && self->mTime == 0 && self->mDrumBody.mObject != NULL && self->mIsHit == 0) {
            self->mIsHit = 1;
            self->mVoice = fn_800501FC(180, 100, NULL, 0, 0, 0, 8, 0, 1, 0);
        }
    }
}

static void DrumUpdate(BlastDrum* self) {
    Control* drum = &self->mDrum.mControl;
    s32 distance;
    s32 i;
    s32 k;

    if (self->mDrumBody.mObject != NULL) {
        LightsAt(&drum->mPosition, &self->mDrumLight, &self->mDrumBody.mObject->mLights);
    }
    for (k = 0; k < kPieces; k++) {
        if (self->mPieceBodies[k].mObject != NULL) {
            LightsAt(&self->mPieces[k].mControl.mPosition, &self->mPieceLights[k], &self->mPieceBodies[k].mObject->mLights);
        }
    }
    if (self->mDrumBody.mObject != NULL) {
        fn_7F023170(&self->mDrum.mControl);
        fn_7F0427FC(&self->mDrumBody);
    }
    for (i = 0; i < kPieces; i++) {
        if (self->mPieceBodies[i].mObject != NULL) {
            if (JeepSnakeIsThere()) {
                Angles* by = JeepRoadStep();

                self->mPieces[i].mControl.mPosition.x += by->x;
                self->mPieces[i].mControl.mPosition.y += by->y;
                self->mPieces[i].mControl.mPosition.z += by->z;
            }
            fn_7F023170(&self->mPieces[i].mControl);
            fn_7F0427FC(&self->mPieceBodies[i]);
        }
    }
    if (self->mDrumBody.mObject != NULL) {
        TargetSetPlace(&self->mTarget, &drum->mPosition, gCurrentMap);
    }
    if (self->mTime > 0) {
        self->mTime--;
        switch (self->mTime) {
        case 34:
            NewPadVibration(gDrumVibration, 0x201);
            /* fall through */
        case 2:
            {
                Vec4 at;

                at.x = 200.0f * RandomBothWays() + self->mDrum.mControl.mPosition.x;
                at.y = 250.0f + self->mDrum.mControl.mPosition.y;
                at.z = 700.0f + self->mDrum.mControl.mPosition.z;
                fn_7F23ADAC(&at, 2, 5000, 7500, 5000, 0, 17, 43);
            }
            break;
        case 28:
            {
                PlaceControl* pieces = self->mPieces;
                s32 i;

                for (i = 0; i < kPieces; i++) {
                    f32 turn = RandomBothWays();
                    f32 angle = PI * turn;
                    Body* body;

                    distance = 600.0f * Random01() + 350.0f;

                    pieces[i].mControl.mPosition.x = distance * cosf(angle) + drum->mPosition.x;
                    pieces[i].mControl.mPosition.y = 6.0f * (i + 1);
                    pieces[i].mControl.mPosition.z = distance * sinf(angle) + drum->mPosition.z;
                    pieces[i].mControl.mPosition.w = drum->mPosition.w;
                    pieces[i].mControl.mRotation.y = 2048.0f * -turn + 512.0f;
                    pieces[i].mControl.mTurn = pieces[i].mControl.mRotation;
                    body = &self->mPieceBodies[i];
                    fn_7F04272C(body, self->mPieceModel, 2);
                    fn_7F042B20(body, &self->mPieceLights[i]);
                    fn_7F023170(&pieces[i].mControl);
                    fn_7F0427FC(body);
                }
                self->mDrumBody.mObject->mFlags |= 0x3000;
            }
            /* fall through */
        case 18:
            {
                Vec4 at;

                at.x = self->mDrum.mControl.mPosition.x;
                at.y = 100.0f * Random01() + self->mDrum.mControl.mPosition.y;
                at.z = self->mDrum.mControl.mPosition.z;
                at.w = 1.0f;
                fn_7F205744(&at, 2);
            }
            /* fall through */
        case 30:
        case 20:
        case 10:
            {
                Matrix fire = self->mDrumBody.mObject->mMatrix;
                s32 away;

                away = (u32)Random() % 384 + 450;
                fire.mRow[3].y -= 180.0f;
                fire.mRow[3].z = Random() & 1 ? fire.mRow[3].z + away : fire.mRow[3].z - away;
                fire.mRow[3].x = Random() & 1 ? fire.mRow[3].x + away : fire.mRow[3].x - away;
                NewRoadFireFor(&fire, (Random() & 127) + 150);
            }
            break;
        case 0:
            {
                Matrix fire = self->mDrumBody.mObject->mMatrix;

                fire.mRow[3].y -= 180.0f;
                NewRoadFireFor(&fire, (Random() & 127) + 200);
                fn_7F023E10(&self->mDrum.mControl);
                fn_7F042AAC(&self->mDrumBody);
            }
            break;
        }
    }
    {
        Vec4 way;
        Angles* step = JeepRoadStep();

        ShortsToPlace(&step->x, &way.x);
        PSVEC4Add(&way, &drum->mPosition, &drum->mPosition);
        self->mWay += step->z;
    }
    if (self->mWay > 32000) {
        ActorEnd(self);
    }
    if (self->mIsHit == 1) {
        if (self->mVoice == 0) {
            self->mVoice = fn_800501FC(180, 100, NULL, 0, 0, 0, 8, 0, 1, 0);
        }
        if (self->mVoice != 0) {
            if (self->mCanSpeak == 0) {
                self->mCanSpeak = fn_80051AA0(self->mVoice);
            } else if (self->mSpeaks == 0) {
                fn_80051A5C(self->mVoice);
                self->mSpeaks = 1;
            } else {
                DrumBlowUp(self);
                self->mIsHit = 0;
                self->mCanSpeak = 0;
                self->mSpeaks = 0;
            }
        }
    }
}

static void DrumEnd(BlastDrum* self) {
    s32 i;

    if (self->mDrumBody.mObject != NULL) {
        fn_7F023E10(&self->mDrum.mControl);
        fn_7F042AAC(&self->mDrumBody);
    }
    AimTargetRemove(&self->mAim);
    TargetEnd(&self->mTarget);
    for (i = 0; i < kPieces; i++) {
        if (self->mPieceBodies[i].mObject != NULL) {
            fn_7F042AAC(&self->mPieceBodies[i]);
        }
        fn_7F023E10(&self->mPieces[i].mControl);
    }
    if (self->mVoice != 0 && self->mSpeaks == 0) {
        fn_80050B54(self->mVoice, 3);
    }
}

static void DrumMakeTarget(BlastDrum* self, s32 map) {
    Vec4 end, middle;

    end.x = self->mDrumBody.mObject->mModel->mMax.x;
    end.y = self->mDrumBody.mObject->mModel->mMax.y;
    end.z = self->mDrumBody.mObject->mModel->mMax.z;
    end.w = 1.0f;
    self->mSize.x = self->mDrumBody.mObject->mModel->mMin.x;
    self->mSize.y = self->mDrumBody.mObject->mModel->mMin.y;
    self->mSize.z = self->mDrumBody.mObject->mModel->mMin.z;
    self->mSize.w = 1.0f;
    middle.x = self->mDrumBody.mObject->mModel->mMin.x;
    middle.y = self->mDrumBody.mObject->mModel->mMin.y;
    middle.z = self->mDrumBody.mObject->mModel->mMin.z;
    middle.w = 1.0f;
    PSVEC4Subtract(&end, &self->mSize, &self->mSize);
    PSVEC4Scale(&self->mSize, &self->mSize, 0.5f);
    PSVEC4Add(&middle, &end, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(&self->mTarget, 0x11, map, 2, &self->mSize, &middle);
    TargetSetDamage(&self->mTarget, &self->mDamage, 1, 30, 0, 0, &lbl_7F493220);
    TargetAdd(&self->mTarget);
    TargetSetFunc(&self->mTarget, DrumHit, self);
    TargetSetPlace(&self->mTarget, &self->mDrum.mControl.mPosition, gCurrentMap);
}

static s32 DrumInit(BlastDrum* self, u32 name, s32 map) {
    Control* piece;
    Control* drum = &self->mDrum.mControl;
    s32 values[4];
    PlaceControl* pieces;
    s32 i;

    if (fn_7F022FB4(drum, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(drum, -1, -2, -1);
    drum->mFlags |= 3;
    drum->x30_ = 0;
    pieces = self->mPieces;
    for (i = 0; i < kPieces; i++) {
        piece = &pieces[i].mControl;
        if (fn_7F022FB4(piece, name, map, 0) < 0) {
            return -1;
        }
        fn_7F023F7C(piece, -1, -2, -1);
        piece->mFlags |= 3;
        piece->x30_ = 0;
    }
    values[3] = 1;
    if (ScriptFind('p') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &drum->mPosition);
        drum->mPosition.x *= 0.5f;
        drum->mPosition.y *= 0.5f;
        drum->mPosition.z *= 0.5f;
        PSVEC4Add(fn_7F09B9D8(), &drum->mPosition, &drum->mPosition);
        self->mWay = drum->mPosition.z;
        if (self->mWay > 0) {
            self->mWay -= 0x10000;
        }
    }
    if (ScriptFind('m') == NULL) {
        return -1;
    }
    self->mDrumModel = ScriptNextNumber();
    self->mPieceModel = ScriptNextNumber();
    self->mScript = ScriptNumber('e', 0);
    self->mIsGone = ScriptNumber('b', 0);
    self->mHitKind = ScriptNumber('N', 0);
    if (!self->mIsGone) {
        fn_7F04272C(&self->mDrumBody, self->mDrumModel, 2);
        fn_7F042B20(&self->mDrumBody, &self->mDrumLight);
    }
    DrumMakeTarget(self, map);
    DrumAim(self);
    self->mIsHit = 0;
    self->mVoice = 0;
    self->mCanSpeak = 0;
    self->mSpeaks = 0;
    return 0;
}

void* NewBlastDrum(s32 name, s32 map) {
    BlastDrum* self = ActorNew(6, 0x2000, sizeof(BlastDrum), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DrumUpdate, (ActorFunc)DrumEnd);
        if (DrumInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
