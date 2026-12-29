#ifndef GAME_AIMTARGET_H
#define GAME_AIMTARGET_H

#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Target.h"

/* What Snake's aim jumps to: every enemy has one of these on a list. */

enum {                              /* AimTarget.mFlags, guesses */
    kAimTargetNotNearest = 1,       /* AimTargetNearest leaves it out */
    kAimTargetOff = 9               /* AimTargetNext does with any of these */
};

typedef struct AimTarget {
    Matrix* mMatrix;                /* 0x00  where to aim */
    Body* mBody;                    /* 0x04  or NULL */
    s32* mMap;                      /* 0x08 */
    s32 mFlags;                     /* 0x0C */
    Control* mControl;              /* 0x10 */
    Target* mTarget;                /* 0x14 */
    struct AimTarget* mPrev;        /* 0x18 */
    struct AimTarget* mNext;        /* 0x1C */
} AimTarget;
CHECK_SIZEOF(AimTarget, 0x20);

void AimTargetsInit(void);                              /* 7F01D400 */
void AimTargetSet(AimTarget* target, Matrix* matrix, Body* body, s32* map, Control* control, s32 flags);       /* 7F01D42C */
void AimTargetsSetRange(f32 range);                     /* 7F01D44C  6000 at first */
void AimTargetsSetMode(s32 mode);                       /* 7F01D45C  1: the angle decides alone, 0: the distance as well */
void AimTargetSetTarget(AimTarget* aim, Target* target);        /* 7F01D46C */
void AimTargetAdd(AimTarget* target);                   /* 7F01D474 */
AimTarget* AimTargetFirst(void);                        /* 7F01D4CC */
void AimTargetRemove(AimTarget* target);                /* 7F01D540  if it is on the list */

/* The nearest one in a direction, up to a range (and 100 mm more) and an angle to both sides. grounds: whose walls count, 0: none */
AimTarget* AimTargetNearest(const Vec4* from, s32 yaw, s32 range, s32 angle, u32 grounds);              /* 7F01D5A4 */
/* The next one after "now" (or NULL), way 0: to the left, 1: to the right (a guess), -1: any. limits: x and y, 0 or less: none */
AimTarget* AimTargetNext(const Vec4* from, const Angles* look, const Angles* limits, AimTarget* now, s32 way, u32 grounds);     /* 7F01D68C */
s32 AimTargetIsInView(AimTarget* target, const Vec4* from, const Angles* look, const Angles* limits, s32 grounds);     /* 7F01D9C8 */

/* Quaternions made from angles. */
void AnglesToTurn(const Angles* angles, Vec4* turn);        /* 7F01DA98 */
void AnglesToTurnPitch(const Angles* angles, Vec4* turn);   /* 7F01DAE0  about the side axis of a body turned by angles->y */

/* Turning a head or a gun towards something. Angles are relative to the body's yaw; limits: right, left, up, down. */
void AimAngles(const Vec4* from, s32 yaw, const Vec4* to, Angles* angles);              /* 7F01DB9C */
void AimEase(const Vec4* from, s32 yaw, const Vec4* to, Angles* angles);                /* 7F01DC10 */
void AimEaseLimited(const Vec4* from, s32 yaw, const Vec4* to, Angles* angles);         /* 7F01DC58 */
/* before: what the body's yaw was; frames: 0: by an eighth, step: if not 0 at most so far */
void AimEaseTo(const Vec4* from, s32 yaw, s32 before, const Vec4* to, Angles* angles, s32 frames, s32 step, const s16* limits);     /* 7F01DCF0 */
void AimEaseToYaw(const Vec4* from, s32 yaw, s32 before, s32 to, Angles* angles, s32 frames, s32 step, const s16* limits);         /* 7F01DE64 */

/* Turn a body's bones. angles->w: how far its middle is turned. */
void BodyTurnWaist(Body* body, Angles* angles, s32 yaw, s32 flags);                     /* 7F01DFA8 */
void BodyTurnUpper(Body* body, Angles* angles, s32 yaw, s32 flags, s32 frames);         /* 7F01E094 */
void BodyTurnBone(Body* body, const Angles* angles, s32 bone);                          /* 7F01E454 */

#endif
