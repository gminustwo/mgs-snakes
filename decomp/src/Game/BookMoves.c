#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Game/BookObject.h"
#include "Game/Effects.h"
#include "Game/MantisThing.h"
#include "Game/Situation.h"

/* How the book moves that lies on the ground (Game/BookObject.h). */

#define PI 3.14159265f

enum { kSoundLands = 0xDF, kSoundHit = 0xE0, kFloorMask = 0x2000000 };

#define kWidest (15.0f * PI / 16.0f)

INLINE void VectorApplyAgain(Vec4* to, const Matrix* by, Vec4* from) {
    NormalApply(to, by, from);
}

/* The covers as a matrix would place them: half the size of the box around both, and how far it reaches below the matrix' place. */
static f32 BookBodyMiddle(BookBody* self, const Matrix* matrix, Vec4* half) {
    Vec4 at;
    Vec4 min;
    Vec4 max;
    s32 k, i;
    ObjectPart* part;
    ObjectPart* first;

    first = self->mObject->mParts;
    part = first;
    PSMTX44Copy(matrix, &first->mMatrix);
    BookPlaceCovers(self);
    min.x = min.y = min.z = 60000.0f;
    max.x = max.y = max.z = -60000.0f;
    i = 2;
    while (--i >= 0) {
        k = 8;
        while (--k >= 0) {
            at.x = k & 1 ? part->mModel->mMax.x : part->mModel->mMin.x;
            at.y = k & 2 ? part->mModel->mMax.y : part->mModel->mMin.y;
            at.z = k & 4 ? part->mModel->mMax.z : part->mModel->mMin.z;
            VectorApplyAgain(&at, &part->mMatrix, &at);
            BoxExtend(&min, &max, &at);
        }
        part++;
    }
    PSVEC4Subtract(&max, &min, half);
    PSVEC4Scale(half, half, 0.5f);
    return -min.y;
}

#define WRAPPED(x) ((x) > 0x800 ? (x) - 0x1000 : (x))
#define WRAP(x) ((x) -= (x) > 0x800 ? 0x1000 : 0)

/* A frame in the air. pull: how much faster it falls; less than 0: the same, but it goes on through the ground (a guess). 1: it has
   landed. */
static s32 BookFall(BookObject* self, Matrix* matrix, BookMove* move, BookBody* body, f32 pull, s32 looks) {
    Vec4 half = {5.0f, 5.0f, 5.0f, 0.0f};
    Vec4 side;
    f32 heights[2];
    s32 isDown = 0;
    s32 count = 10;
    s32 turn;
    s32 found;

    turn = move->mTurn.x + move->mAngles.x;
    turn += 0x400;
    while (turn / 2 != 0 && --count >= 0) {
        turn /= 2;
    }
    move->mTurn.x -= turn;
    move->mAngles.x = (move->mAngles.x + move->mTurn.x) & 0xFFF;
    move->mAngles.x = WRAPPED(move->mAngles.x);
    move->mAngles.y = (move->mAngles.y + move->mTurn.y) & 0xFFF;
    move->mAngles.y = WRAPPED(move->mAngles.y);
    if (pull > 0.0f) {
        move->mStep.y -= pull;
    } else {
        move->mStep.y += pull;
    }
    MatrixTurnBy(matrix, &kIdentity, &move->mAngles);
    if (body != NULL) {
        BookBodyMiddle(body, matrix, &half);
    } else {
        PSVEC4Scale(&matrix->mRow[0], &side, ((move->mTurn.x + 0x400) & 0x7FF) / 32.0f);
        if (move->mStep.y < 0.0f) {
            side.y = side.y > 0.0f ? -side.y : side.y;
        }
        PSVEC4Add(&move->mStep, &side, &move->mStep);
        PSVEC4Scale(&move->mStep, &move->mStep, 0.5f);
    }
    found = fn_7F106A30(self->mGrounds, &move->mPlace, 0xF, kFloorMask);
    if (found != 0) {
        fn_7F106FC0(heights);
    }
    if (!(found & 1)) {
        heights[0] = -60000.0f;
    }
    if (!(found & 2)) {
        heights[1] = 3000.0f + heights[0];
    }
    heights[0] += half.y;
    heights[1] -= half.y;
    if (pull > 0.0f && move->mPlace.y + move->mStep.y < heights[0]) {
        isDown = 1;
    } else if ((move->mPlace.y > heights[1] && move->mStep.y <= 0.0f) || move->mPlace.y + move->mStep.y < heights[1]) {
        PSVEC4Add(&move->mPlace, &move->mStep, &move->mPlace);
    }
    MatrixMoveBy(matrix, &move->mPlace);
    return isDown;
}

/* A frame on the ground: it tips over until it lies flat. 1: it does. */
static s32 BookFallOver(BookObject* self, Matrix* matrix, BookMove* move, BookBody* body, f32 pull) {
    Vec4 half = {5.0f, 5.0f, 5.0f, 0.0f};
    f32 heights[2];
    s32 isDone;
    s32 next;

    if (body != NULL) {
        move->mAngles.y = (move->mAngles.y + move->mTurn.y) & 0xFFF;
        WRAP(move->mAngles.y);
        move->mTurn.y = (body->mStart.y - move->mAngles.y) & 0xFFF;
        WRAP(move->mTurn.y);
        move->mTurn.y /= 4;
    }
    isDone = 0;
    move->mTurn.x += move->mAngles.x / 0x400 != 0 ? -10 : 10;
    next = move->mAngles.x + move->mTurn.x;
    if ((next / 0x400 == 0 && move->mAngles.x / 0x400 != 0) || (next / 0x400 != 0 && move->mAngles.x / 0x400 == 0)) {
        move->mTurn.x = 0;
        next = 0x400;
        if (move->mTurn.y == 0) {
            isDone = 1;
            move->mAngles.y = body->mStart.y;
        }
    }
    move->mAngles.x = next & 0xFFF;
    WRAP(move->mAngles.x);
    MatrixTurnBy(matrix, &kIdentity, &move->mAngles);
    if (body != NULL) {
        BookBodyMiddle(body, matrix, &half);
    }
    if (fn_7F106A30(self->mGrounds, &move->mPlace, 0xF, kFloorMask) != 0) {
        fn_7F106FC0(heights);
        move->mPlace.y = body->mLift + (heights[0] + half.y);
    }
    MatrixMoveBy(matrix, &move->mPlace);
    return isDone;
}

#define CLAMP(x, low, high) ((x) < (low) ? (low) : (x) > (high) ? ((high) > 0.0f ? (high) : 0.0f) : (x))

void BookPagesMove(BookObject* self) {
    s32 i;
    BookPage* page;
    s32 isBusy = 0;
    f32 most;

    page = self->mPages;
    i = kBookPages;
    while (--i >= 0) {
        if (page->mFrames >= -10) {
            if (page->mFrames == -10) {
                BookPageEnd(page);
            } else if (page->mFrames > 0) {
                if (page->mMorph->mFrames != 0) {
                    MeshMorphUpdate(page->mMorph);
                }
                if (page->mFrames == 5) {
                    page->mMorph->mGoals[0] = 1.0f;
                    page->mMorph->mGoals[1] = 0.0f;
                    page->mMorph->mFrames = 1 - (s32)(PI / 12.0f / page->mBody->mOpenStep);
                    page->mMorph->mFrames = page->mMorph->mFrames > 4 ? 4 : page->mMorph->mFrames;
                } else if (page->mFrames == 1) {
                    page->mObject->mFlags |= 0x3000;
                } else if (page->mFrames > 5) {
                    if (page->mBody->mOpen >= PI / 6.0f && page->mBody->mOpen + page->mBody->mOpenStep < PI / 6.0f) {
                        page->mMorph->mGoals[0] = 1.0f;
                        page->mMorph->mGoals[1] = 0.0f;
                        page->mMorph->mFrames = 1 - (s32)(PI / 12.0f / page->mBody->mOpenStep);
                    } else if (page->mBody->mOpen < PI / 6.0f && page->mBody->mOpen + page->mBody->mOpenStep >= PI / 6.0f) {
                        page->mMorph->mGoals[0] = 0.0f;
                        page->mMorph->mGoals[1] = 1.0f;
                        page->mMorph->mFrames = 3;
                    }
                }
                page->mAngle += page->mStep = (page->mBody->mOpen - page->mAngle) / page->mFrames;
                most = page->mBody->mOpen - PI / 18.0f;
                page->mAngle = CLAMP(page->mAngle, PI / 36.0f, most);
                MatrixTurnY(&kIdentity, &page->mObject->mMatrix, page->mAngle - 0.5f * page->mBody->mOpen);
                PSMTX44Concat(&page->mObject->mMatrix, &page->mBody->mObject->mMatrix, &page->mObject->mMatrix);
            }
            page->mFrames--;
            isBusy = 1;
        }
        page++;
    }
    if (!isBusy) {
        self->mFlags |= 0x8000000;
    }
}

/* One more page turns from the first cover to the other. */
static void BookTurnPage(BookObject* self, BookBody* body, s32 frames) {
    BookPage* page;
    s32 n;

    n = kBookPages;
    page = self->mPages;
    while (page->mFrames > 0 && --n > 0) {
        page++;
    }
    if (page->mObject == NULL) {
        if ((page->mObject = ObjectNew(self->mPageModel, 0x12, 0)) != NULL) {
            if ((page->mMorph = NewMeshMorph(page->mObject->mParts, &self->mPageShapes->mShapes[0].mShape, 3, self->mPageShapes->mCount,
                                             page->mObject->mModel, page->mObject)) != NULL) {
                ObjectSetLighting(page->mObject, &body->mLighting);
                ObjectShow(page->mObject);
                n = self->mPageShapes->mCount;
                while (--n >= 0) {
                    page->mMorph->mShapes[n] = &self->mPageShapes->mShapes[n].mShape;
                    page->mMorph->mGoals[n] = 0.0f;
                }
            } else {
                ObjectFree(page->mObject);
                page->mObject = NULL;
            }
        }
    }
    if (page->mObject != NULL) {
        self->mFlags &= ~0x8000000;
        page->mObject->mFlags &= ~0x3000;
        page->mAngle = 0.0f;
        page->mStep = body->mOpen / frames;
        page->mBody = body;
        page->mFrames = frames;
        page->mMorph->mGoals[0] = 1.0f;
        page->mMorph->mGoals[1] = 0.0f;
        page->mMorph->mFrames = 0;
        MeshMorphUpdate(page->mMorph);
        if (body->mOpen >= PI / 6.0f) {
            page->mMorph->mGoals[0] = 0.0f;
            page->mMorph->mGoals[1] = 1.0f;
            page->mMorph->mFrames = 3;
        }
    }
}

void BookPlaceCovers(BookBody* self) {
    ObjectPart* parts = self->mObject->mParts;

    MatrixTurnY(&kIdentity, &parts[0].mMatrix, 0.5f * -self->mOpen);
    PSMTX44Concat(&parts[0].mMatrix, &self->mObject->mMatrix, &parts[0].mMatrix);
    MatrixTurnY(&kIdentity, &parts[1].mMatrix, 0.5f * self->mOpen);
    PSMTX44Concat(&parts[1].mMatrix, &self->mObject->mMatrix, &parts[1].mMatrix);
}

void BookBodyMove(BookObject* self) {
    BookBody* body = &self->mBody;

    switch (self->mBody.mState) {
    default:
        BookFall(self, &body->mObject->mMatrix, &body->mMove, body, -6.0f, 0);
        body->mState--;
        body->mSounds = 6;
        break;
    case kBookFalls:
        if (BookFall(self, &body->mObject->mMatrix, &body->mMove, body, 6.0f, 1) == 1) {
            SoundPlaySpaced(kSoundLands, &body->mMove.mPlace, 1, 10);
            body->mSounds = 1;
            body->mState = kBookFallsOver;
        }
        if ((body->mOpen += body->mOpenStep) > PI / 6.0f && (gState->x108_ & 7) == 0) {
            BookTurnPage(self, body, kBookPageFrames);
        }
        if (body->mOpen > kWidest) {
            body->mOpenStep *= -0.8f;
            body->mOpen = kWidest;
        } else if (body->mOpen < PI / 12.0f) {
            body->mOpenStep *= -0.8f;
            body->mOpen = PI / 12.0f;
        }
        if ((self->mStartY > lbl_80556DEC && body->mMove.mPlace.y < lbl_80556DEC - 1000.0f) || body->mMove.mPlace.y < -60000.0f) {
            ActorSendToOwner(body->mOwner, 1, 0);
        }
        break;
    case kBookFallsOver:
        if (body->mStart.x / 700 != 0 && body->mSounds != 0) {
            body->mSounds = 0;
            SoundPlaySpaced(kSoundLands, &body->mMove.mPlace, 1, 10);
        }
        if (BookFallOver(self, &body->mObject->mMatrix, &body->mMove, body, 6.0f) != 0) {
            body->mState = kBookOpens;
            ActorSendToOwner(body->mOwner, 2, 0);
            if (self->mGoes != 0) {
                ActorSendToOwner(body->mOwner, 1, 0);
                self->mBlinks = 1;
            }
        }
        /* and it opens at the same time */
    case kBookOpens:
        body->mOpen += body->mOpenStep = 0.125f * (kWidest - body->mOpen);
        if ((s32)(body->mOpenStep / (PI / 1800.0f)) == 0) {
            body->mState = body->mState == kBookOpens ? 0 : 2;
        }
        break;
    }
    BookPlaceCovers(body);
    LightsAt(&body->mMove.mPlace, &body->mLighting, &body->mObject->mLights);
    TargetSetMatrix(&body->mTargets[0], &body->mObject->mParts[0], self->mMap);
    TargetSetMatrix(&body->mTargets[1], &body->mObject->mParts[1], self->mMap);
}

/* It flies up and claps shut. */
static void BookThrow(BookBody* self) {
    fn_7F228CE4((Control*)self);                /* only a place is looked at */
    SoundPlaySpaced(kSoundHit, &self->mMove.mPlace, 1, 10);
    self->mMove.mStep.y = 80.0f;
    self->mMove.mTurn.x = (Random() & 0xE0) - 0x80;
    self->mMove.mTurn.y = (Random() & 0xE0) - 0x80;
    self->mOpenStep = -PI / 9.0f;
    self->mState = kBookThrown;
}

/* Attacks of the first kinds count only if the book is within their box and 3 m of its middle. */
void BookHit(Target* attack, Target* target, void* data) {
    BookBody* self = data;
    Vec4 way;

    if (target->mHit & 1) {
        TargetForget(target);
        if (((BookObject*)self->mOwner)->mWait != 0) {
            return;
        }
        if (attack->mKind & 0x2100020BE0LL) {
            PSVEC4Subtract(&target->mPosition, &attack->mPosition, &way);
            if ((s32)(way.x / attack->mSize.x) != 0 || (s32)(way.y / attack->mSize.y) != 0 || (s32)(way.z / attack->mSize.z) != 0 ||
                (s32)(way.x / 3000.0f) != 0 || (s32)(way.y / 3000.0f) != 0 || (s32)(way.z / 3000.0f) != 0) {
                return;
            }
        } else if (!(attack->mKind & 0x800000004801ELL)) {
            return;
        }
        ActorSendToOwner(self->mOwner, 0, 0);
        BookThrow(self);
    }
}
