#include "Engine/Actor.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GuardTools.h"
#include "Game/Gull.h"
#include "Game/Hanging.h"
#include "Game/PointTools.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* What the sea gulls show: a GullMove for each action (mAction) that chooses among their motions. The motions, as far as it is
 * known: 0 it stands, 1, 14, 24 and 25 for a change; 2 to 7 it flies, 8 and 9 it takes off; 11 to 15 where it has a perch. */

enum { kGullPerchFirst = 11, kGullPerchLast = 15 };

/* An angle along the nearer one of the two walls beside it. */
s32 GullYawAlongWall(Gull* gull) {
    Vec4 ways[2];
    s32 turn;
    s32 first;
    s32 second;

    if (fn_7F1081A8(gull->mGrounds, &gull->mPosition, 800, 0xF, 0, 500) > 0) {
        fn_7F1086D8(ways);
        first = VecYaw(&ways[0]);
        second = VecYaw(&ways[1]);
        turn = AngleBetween(second, gull->mRotation.y);
        if (AngleBetween(first, gull->mRotation.y) < turn) {
            second = first;
        }
        if (AngleWay(second, gull->mRotation.y) >= 0) {
            return (second + 0x400) & 0xFFF;
        }
        return (second - 0x400) & 0xFFF;
    }
    return gull->mRotation.y;
}

/* Something sticks in it where it was hit. */
static void fn_7F3672B4(Gull* gull, Vec4* at, s32 model) {
    Vec4 place;
    Vec4 way;
    Angles turn;

    FindNearestVertex(&place, &way, gull->mBody.mObject, 0, at);
    fn_7F174234(&way, &turn);
    turn.x -= 0x400;
    fn_7F2F7610(model, NULL, &turn, &gull->mBody, 0, &place, 0x200, 4);
}

static void fn_7F367334(Body* body) {
    fn_7F2F720C(body, 0, 0, 0);
}

void GullHitFunc(Target* attack, Target* target, void* data) {
    Gull* gull = data;
    s32 kind = target->mKind;

    if ((gull->mHits & kGullDead) || (gull->mHits & kGullHurt)) {
        return;
    }
    gull->mHitWay = attack->mDamage->x00_;
    if (target->mHit & 1) {
        if (kind & 0x30100000000LL) {
            ActorLink(gull, fn_7F1E50F0(&gull->mMatrix, &target->x80_, &gull->mHitWay, 0, 0));
        } else if ((kind & 2LL) || (kind & 0x80000LL)) {
            fn_7F3672B4(gull, &target->x80_, 0x26585C);
        } else if (!(kind & 0x4000LL) && !(kind & 0x800LL) && !(kind & 0x400000000000LL) && !(kind & 0x1000000000000LL)
                   && !(kind & 0x80000000000LL) && kind != 0) {
            ActorLink(gull, fn_7F1E50F0(&gull->mMatrix, &target->x80_, &gull->mHitWay, 0, 0));
        }
    }
}

static void GullLean(Gull* gull) {
    s32 lean = AngleWay(gull->mTurn.y, gull->mRotation.y) * 4;

    if (lean > 900) {
        lean = 900;
    } else if (lean < -900) {
        lean = -900;
    }
    gull->mTurn.z = lean;
}

static Motion* fn_7F36756C(Gull* gull) {
    MotionPoses* poses = gull->mPlayer.mMotions;

    if (gull->mFlock != NULL && poses != NULL) {
        return poses->mBodies[gull->mPlayer.mMotion].mMotion;
    }
    return gull->mBody.mMotion;
}

f32 GullMotionPart(Gull* gull) {
    MotionPoses* poses = gull->mPlayer.mMotions;
    Motion* motion = fn_7F36756C(gull);

    if (gull->mFlock != NULL) {
        u16 frames = poses->mFrames[gull->mPlayer.mMotion];

        if (frames != 0) {
            return gull->mPlayer.mFrame / frames;
        }
        return 0.0f;
    }
    return motion->mLayers->mTime / motion->mLayers->mLength;
}

s32 PosePlayerIsDone(PosePlay* player, s32 unused) {
    return PosePlayIsLast(player);
}

/* r6 and bones are left over from fn_7F042C94, which bodies use. */
static void GullBeginMotion(Gull* gull, s32 layer, s32 motion, s32 r6, u64 bones, s32 blend, f32 speed) {
    s32 before = gull->mMotion;

    if (layer == 0) {
        gull->mMotion = motion;
    }
    gull->x154_ = gNoAngles;
    PosePlayStart(&gull->mPlayer, motion, blend);
    PosePlaySetSpeed(&gull->mPlayer, speed);
    if (before >= kGullPerchFirst && before <= kGullPerchLast) {
        gull->mGround = gull->mGoal.y - 128.0f;
    } else {
        gull->mGround = gull->mNext.y - 128.0f;
    }
}

void GullPlay(Gull* gull, s32 layer, s32 motion) {
    gull->mMotionStep = lbl_7F493220;
    GullBeginMotion(gull, layer, motion, 0, 0xFFFF, 0, 1.0f);
}

/* Most moves end with this: when the state wants another action the next move is chosen. */
#define CHOOSE_MOVE(gull)                                                      \
    if (gull->mAction != gull->mLastAction && !gull->mChooseMove(gull)) {      \
        GullSetMove(gull, fn_7F36777C);                                        \
    }

void fn_7F36777C(Gull* gull, s32 time) {
    if (time == 0) {
        GullPlay(gull, 0, 0);
    }
    GullShowPlain(gull, 1);
    if (!gull->mTakeHits(gull)) {
        if (gull->mChooseMove(gull)) {
            return;
        }
    }
}

void GullStand(Gull* gull, s32 time) {
    GullFlock* flock = gull->mFlock;

    if (time == 0) {
        gull->x1f8_ = GullRandomBetween(flock, 30, 60);
        GullPlay(gull, 0, 0);
        gull->x154_.x = GullRandomBetween(flock, -0x200, 0x200);
        gull->x154_.y = GullRandomBetween(flock, -0x200, 0x200);
        gull->x154_.z = 0;
    }
    GullShowPlain(gull, 1);
    if (!gull->mTakeHits(gull)) {
        if (gull->mMotion == 0) {
            if (gull->x1f8_-- <= 0) {
                gull->x1f8_ = GullRandomBetween(flock, 120, 180);
                if (rand() % 100 < 20) {
                    GullPlay(gull, 0, 14);
                } else if (rand() % 100 < 30) {
                    GullPlay(gull, 0, 24);
                } else if (rand() % 100 < 30) {
                    GullPlay(gull, 0, 25);
                } else if (rand() % 100 < 50) {
                    GullPlay(gull, 0, 1);
                } else {
                    GullPlay(gull, 0, 0);
                }
            }
        } else if (PosePlayerIsDone(&gull->mPlayer, 0)) {
            gull->x1f8_ = GullRandomBetween(flock, 120, 180);
            GullPlay(gull, 0, 0);
        }
        CHOOSE_MOVE(gull)
    }
}

void GullSetMove(Gull* gull, GullMove move) {
    gull->mMove = move;
    gull->mMoveTime = 0;
}

void GullWalk(Gull* gull, s32 time) {
    GullFlock* flock = gull->mFlock;
    s32 chance;

    if (time == 0) {
        gull->x1f8_ = GullRandomBetween(flock, 120, 180);
        GullPlay(gull, 0, 0);
        gull->x15c_ = GullRandomBetween(flock, 2, 4);
    }
    if (!gull->mTakeHits(gull)) {
        if (gull->mMotion == 0) {
            if (gull->x1f8_-- <= 0) {
                chance = rand() % 100;
                gull->x1f8_ = GullRandomBetween(flock, 120, 180);
                if (chance < 20) {
                    GullPlay(gull, 0, 14);
                } else if (chance < 30) {
                    GullPlay(gull, 0, 1);
                } else if (chance < 40) {
                    GullPlay(gull, 0, 1);
                } else if (chance < 55) {
                    if (FloorDistance(&gull->mGoal, &gull->mPosition) < 1000.0f) {
                        GullPlay(gull, 0, 11);
                    } else {
                        GullPlay(gull, 0, 0);
                    }
                } else {
                    GullPlay(gull, 0, 0);
                }
            }
        } else if (gull->mMotion == 11) {
            if (PosePlayerIsDone(&gull->mPlayer, 0)) {
                if (rand() % 100 < 20) {
                    GullPlay(gull, 0, 13);
                } else {
                    GullPlay(gull, 0, 13);
                }
                gull->x15c_ = GullRandomBetween(flock, 2, 4);
            }
        } else if (gull->mMotion == 13 || gull->mMotion == 13) {
            if (PosePlayerIsDone(&gull->mPlayer, 0)) {
                gull->x15c_--;
                if (gull->x15c_ == 0) {
                    GullPlay(gull, 0, 12);
                }
            }
        } else if (PosePlayerIsDone(&gull->mPlayer, 0)) {
            gull->x1f8_ = GullRandomBetween(flock, 120, 180);
            GullPlay(gull, 0, 0);
        }
        CHOOSE_MOVE(gull)
    }
}

/* Several branches are never reached, as in the game: motion 4 is asked for three times, 2 twice. */
void GullFly(Gull* gull, s32 time) {
    GullFlock* flock = gull->mFlock;

    if (time == 0) {
        if (gull->mMotion == 8) {
            GullPlay(gull, 0, 3);
        } else if (gull->mMotion == 16 || gull->mMotion == 17) {
            GullPlay(gull, 0, 2);
        } else if (gull->mMotion != 3 && gull->mMotion != 6) {
            GullPlay(gull, 0, 8);
        }
        gull->x15c_ = GullRandom(flock, 3);
    }
    if (!gull->mTakeHits(gull)) {
        GullLean(gull);
        if (gull->mMotion == 8) {
            if (PosePlayerIsDone(&gull->mPlayer, 0)) {
                GullPlay(gull, 0, 2);
                gull->x15c_ = GullRandomBetween(flock, 2, 3);
            }
        } else if (gull->mMotion == 2) {
            if (PosePlayerIsDone(&gull->mPlayer, 0)) {
                GullPlay(gull, 0, 3);
            }
        } else if (gull->mMotion == 3) {
            if (flock->x3c_ == 0 && PosePlayerIsDone(&gull->mPlayer, 0) && gull->mPlayer.mTurns >= gull->x15c_) {
                if (__abs(AngleBetween(gull->mTurn.z, gull->mRotation.z)) > 0x40) {
                    GullPlay(gull, 0, 4);
                }
            }
        } else if (gull->mMotion == 4) {
            if (PosePlayerIsDone(&gull->mPlayer, 0)) {
                GullPlay(gull, 0, 6);
                gull->x15c_ = GullRandomBetween(flock, 2, 4);
            }
        } else if (gull->mMotion == 4) {
            if (flock->x3c_ == 0 && PosePlayerIsDone(&gull->mPlayer, 0) && gull->mPlayer.mTurns >= gull->x15c_) {
                if (__abs(AngleBetween(gull->mTurn.z, gull->mRotation.z)) > 0x40) {
                    if (GullRandom(flock, 2) == 0) {
                        GullPlay(gull, 0, 6);
                    } else {
                        GullPlay(gull, 0, 7);
                    }
                    gull->x15c_ = GullRandomBetween(flock, 2, 3);
                }
            }
        } else if (gull->mMotion == 2) {
            if (PosePlayerIsDone(&gull->mPlayer, 0)) {
                GullPlay(gull, 0, 5);
            }
        } else if (gull->mMotion == 5) {
            if (flock->x3c_ == 0 && PosePlayerIsDone(&gull->mPlayer, 0) && gull->mPlayer.mTurns >= gull->x15c_) {
                GullPlay(gull, 0, 4);
            }
        } else if (gull->mMotion == 4) {
            if (PosePlayerIsDone(&gull->mPlayer, 0)) {
                if (__abs(AngleBetween(gull->mTurn.z, gull->mRotation.z)) > 0x40) {
                    if (GullRandom(flock, 2) == 0) {
                        GullPlay(gull, 0, 6);
                    } else {
                        GullPlay(gull, 0, 7);
                    }
                    gull->x15c_ = GullRandomBetween(flock, 1, 3);
                } else {
                    if (GullRandom(flock, 2) == 0) {
                        GullPlay(gull, 0, 2);
                    } else {
                        GullPlay(gull, 0, 2);
                    }
                    gull->x15c_ = GullRandomBetween(flock, 2, 3);
                }
            }
        } else if (gull->mMotion == 6) {
            if (PosePlayerIsDone(&gull->mPlayer, 0) && gull->mPlayer.mTurns >= gull->x15c_) {
                if (__abs(gull->mTurn.z) < 10) {
                    if (GullRandom(flock, 2) == 0) {
                        GullPlay(gull, 0, 2);
                    } else {
                        GullPlay(gull, 0, 2);
                    }
                    gull->x15c_ = GullRandomBetween(flock, 2, 3);
                } else {
                    if (GullRandom(flock, 2) == 0) {
                        GullPlay(gull, 0, 2);
                    } else {
                        GullPlay(gull, 0, 2);
                    }
                    gull->x15c_ = GullRandomBetween(flock, 2, 3);
                }
            }
            GullShowPlain(gull, 2);
        } else if (gull->mMotion == 7) {
            if (PosePlayerIsDone(&gull->mPlayer, 0) && gull->mPlayer.mTurns >= gull->x15c_) {
                if (__abs(gull->mTurn.z) < 10) {
                    if (GullRandom(flock, 100) < 80) {
                        GullPlay(gull, 0, 2);
                    } else {
                        GullPlay(gull, 0, 2);
                    }
                    gull->x15c_ = GullRandomBetween(flock, 2, 3);
                }
            }
        } else if (gull->mPlayer.mTurns >= 1) {
            GullPlay(gull, 0, 3);
        }
        CHOOSE_MOVE(gull)
    }
}

void fn_7F368290(Gull* gull, s32 time) {
    if (time == 0) {
        GullPlay(gull, 0, 6);
    }
    if (!gull->mTakeHits(gull)) {
        CHOOSE_MOVE(gull)
    }
}

void fn_7F36831C(Gull* gull, s32 time) {
    if (time == 0) {
        if (rand() % 2) {
            GullPlay(gull, 0, 10);
        } else {
            GullPlay(gull, 0, 26);
        }
    }
    if (!gull->mTakeHits(gull) && !gull->mChooseMove(gull)) {
        if (PosePlayerIsDone(&gull->mPlayer, 0)) {
            gull->mMoveDone = 1;
            GullSetMove(gull, fn_7F36777C);
        }
        GullLean(gull);
    }
}

void fn_7F3683EC(Gull* gull, s32 time) {
    GullFlock* flock = gull->mFlock;

    if (time == 0) {
        if (GullRandom(flock, 2) == 0) {
            GullPlay(gull, 0, 3);
        } else {
            GullPlay(gull, 0, 5);
        }
    }
    if (gull->mMotion == 3) {
        if (PosePlayerIsDone(&gull->mPlayer, 0) && gull->mPlayer.mTurns >= gull->x15c_) {
            gull->x15c_ = GullRandomBetween(flock, 2, 4);
            GullPlay(gull, 0, 6);
        }
    } else if (gull->mMotion == 5) {
        if (PosePlayerIsDone(&gull->mPlayer, 0) && gull->mPlayer.mTurns >= gull->x15c_) {
            gull->x15c_ = GullRandomBetween(flock, 2, 4);
            GullPlay(gull, 0, 6);
        }
    } else if (gull->mMotion == 6) {
        if (PosePlayerIsDone(&gull->mPlayer, 0) && gull->mPlayer.mTurns >= gull->x15c_) {
            gull->x15c_ = GullRandomBetween(flock, 2, 4);
            if (GullRandom(flock, 2) == 0) {
                GullPlay(gull, 0, 3);
            } else {
                GullPlay(gull, 0, 5);
            }
        }
    }
    if (!gull->mTakeHits(gull)) {
        CHOOSE_MOVE(gull)
    }
}

void fn_7F3685CC(Gull* gull, s32 time) {
    if (time == 0) {
        GullPlay(gull, 0, 15);
    }
    if (!gull->mTakeHits(gull)) {
        if (gull->mAction != gull->mLastAction) {
            if (!gull->mChooseMove(gull)) {
                GullSetMove(gull, fn_7F36777C);
            }
        } else if (PosePlayerIsDone(&gull->mPlayer, 0)) {
            gull->mMoveDone = 1;
            GullSetMove(gull, GullFly);
        }
    }
}

/* It takes off, and leans into its turns once it is in the air. */
void fn_7F368688(Gull* gull, s32 time) {
    if (time == 0) {
        GullPlay(gull, 0, 9);
    }
    gull->mHits |= kGullHurt;
    if (!gull->mTakeHits(gull) && !gull->mChooseMove(gull)) {
        if (PosePlayerIsDone(&gull->mPlayer, 0)) {
            gull->mMoveDone = 1;
            gull->mAction = 3;
            GullPlay(gull, 0, 3);
            GullSetMove(gull, GullFly);
        }
        if ((gull->mMotion != 9 || !(gull->mPlayer.mFrame < 30.0f)) && (gull->mMotion != 8 || !(gull->mPlayer.mFrame < 69.0f))) {
            GullLean(gull);
        }
    }
}

void fn_7F368788(Gull* gull, s32 time) {
    if (time == 0) {
        if (rand() % 2) {
            GullPlay(gull, 0, 16);
        } else {
            GullPlay(gull, 0, 17);
        }
    }
    if (!gull->mTakeHits(gull)) {
        CHOOSE_MOVE(gull)
    }
}

void fn_7F368844(Gull* gull, s32 time) {
    if (time == 0) {
        GullPlay(gull, 0, gull->mActionMotion);
    }
    gull->mHits |= kGullHurt | kGullHit;
    if (!gull->mTakeHits(gull) && !gull->mChooseMove(gull)) {
        if (PosePlayerIsDone(&gull->mPlayer, 0)) {
            gull->mMoveDone = 1;
            GullSetMove(gull, fn_7F36777C);
        }
    }
}

void fn_7F3688E8(Gull* gull, s32 time) {
    if (time == 0) {
        if (gull->mHitWay.y >= 0.0f) {
            GullPlay(gull, 0, 18);
        } else {
            GullPlay(gull, 0, 18);
        }
    }
    if (gull->mMotion == 18 && PosePlayerIsDone(&gull->mPlayer, 0)) {
        GullPlay(gull, 0, 21);
    }
    if (gull->mMotion == 18 && PosePlayerIsDone(&gull->mPlayer, 0)) {
        GullPlay(gull, 0, 21);
    }
    gull->mHits |= kGullHurt;
    if (!gull->mTakeHits(gull)) {
        CHOOSE_MOVE(gull)
    }
}

void fn_7F368A08(Gull* gull, s32 time) {
    if (time == 0) {
        if (gull->mMotion == 21) {
            GullPlay(gull, 0, 20);
        } else {
            GullPlay(gull, 0, 20);
        }
    }
    gull->mHits |= kGullLies;
    if (!gull->mTakeHits(gull)) {
        if (gull->mMotion == 20 && PosePlayerIsDone(&gull->mPlayer, 0)) {
            GullPlay(gull, 0, 22);
        }
        if (gull->mMotion == 20 && PosePlayerIsDone(&gull->mPlayer, 0)) {
            GullPlay(gull, 0, 22);
        }
        CHOOSE_MOVE(gull)
    }
}

void fn_7F368B1C(Gull* gull, s32 time) {
    if (time == 0) {
        GullPlay(gull, 0, 0);
    }
    if (!gull->mTakeHits(gull)) {
        CHOOSE_MOVE(gull)
    }
}

void fn_7F368BA8(Gull* gull, s32 time) {
    if (time == 0) {
        GullPlay(gull, 0, 18);
    }
    gull->mHits |= kGullLies;
    if (!gull->mTakeHits(gull)) {
        if (gull->mMotion == 18 && PosePlayerIsDone(&gull->mPlayer, 0)) {
            GullPlay(gull, 0, 22);
        }
        CHOOSE_MOVE(gull)
    }
}

/* It gets up, and loses what stuck in it. */
void fn_7F368C70(Gull* gull, s32 time) {
    if (time == 0) {
        if (gull->mMotion == 22) {
            GullPlay(gull, 0, 23);
        } else {
            GullPlay(gull, 0, 23);
        }
        gull->mFall.y = 58.0f + gull->mNext.y;
    }
    gull->mHits |= kGullHurt;
    gull->mNext.y = 0.95f * gull->mNext.y + 0.05f * gull->mFall.y;
    if (!gull->mTakeHits(gull) && !gull->mChooseMove(gull)) {
        if (PosePlayerIsDone(&gull->mPlayer, 0)) {
            gull->mMoveDone = 1;
            GullSetMove(gull, fn_7F36777C);
            fn_7F367334(&gull->mBody);
        }
    }
}

void fn_7F368D70(Gull* gull, s32 time) {
    if (time == 0) {
        GullPlay(gull, 0, 23);
    }
    gull->mHits |= kGullHurt;
    if (!gull->mTakeHits(gull) && !gull->mChooseMove(gull)) {
        if (PosePlayerIsDone(&gull->mPlayer, 0)) {
            gull->mMoveDone = 1;
            GullSetMove(gull, fn_7F36777C);
            fn_7F367334(&gull->mBody);
        }
    }
}
