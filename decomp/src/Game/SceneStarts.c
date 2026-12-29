#include "Engine/Matrix.h"
#include "Game/PlacedGlow.h"
#include "Game/RisingPuffs.h"
#include "Game/SceneArgs.h"
#include "Game/ScreenHaze.h"
#include "Game/ShadowWalls.h"
#include "Game/WallShadows.h"

/* Actors that a cut scene makes: small functions between its arguments and the actors' own. Each may have been a file of its own; there are
   no constants that would show it. */

void* fn_7F2D957C(s32 r3, s32 r4, const Matrix* at, const Vec4* r6, s32 r7);    /* an actor: what it does isn't known yet */

void fn_7F1C1228(s32 name, SceneArgs* args) {
    Matrix at;
    s32 rg, rgb;

    PSMTX44Identity(&at);
    MatrixTurnX(&at, &at, args->mVectors[0].x);
    MatrixTurnY(&at, &at, args->mVectors[0].y);
    MatrixTurnZ(&at, &at, args->mVectors[0].z);
    rg = args->mNumbers[0] | args->mNumbers[1] << 8;
    rgb = rg | args->mNumbers[2] << 16;
    NewPlacedGlow(&at, rgb | args->mNumbers[3] << 24, args->mVectors[1].x, args->mNumbers[4], args->mNumbers[5]);
}

void fn_7F1C12C4(s32 name, SceneArgs* args) {
    Matrix at;

    PSMTX44Identity(&at);
    MatrixTurnX(&at, &at, args->mVectors[0].x);
    MatrixTurnY(&at, &at, args->mVectors[0].y);
    MatrixTurnZ(&at, &at, args->mVectors[0].z);
    NewHazeSource(&at);
}

void fn_7F1C132C(s32 name, SceneArgs* args) {
    Matrix at;

    PSMTX44Identity(&at);
    MatrixTurnX(&at, &at, args->mVectors[0].x);
    MatrixTurnY(&at, &at, args->mVectors[0].y);
    MatrixTurnZ(&at, &at, args->mVectors[0].z);
    NewScreenHaze(&at, args->mVectors[1].x, args->mVectors[1].y);
}

void fn_7F1C139C(s32 name, SceneArgs* args) {
    Matrix at;
    void* figure = fn_7F19943C(args->mWhat);

    figure = fn_7F199494(figure);
    PSMTX44Identity(&at);
    MatrixTurnX(&at, &at, args->mVectors[1].x);
    MatrixTurnY(&at, &at, args->mVectors[1].y);
    MatrixTurnZ(&at, &at, args->mVectors[1].z);
    NewWallShadows(figure, &at, args->mNumbers[0], args->mNumbers[1]);
}

void fn_7F1C1420(s32 name, SceneArgs* args) {
    Matrix at;

    PSMTX44Identity(&at);
    MatrixTurnX(&at, &at, args->mVectors[0].x);
    MatrixTurnY(&at, &at, args->mVectors[0].y);
    MatrixTurnZ(&at, &at, args->mVectors[0].z);
    NewShadowWall(&at);
}

void fn_7F1C1488(s32 name, SceneArgs* args) {
    fn_7F403CD8();
}

void fn_7F1C14A8(s32 name, SceneArgs* args) {
    Matrix at;
    s32 what = args->mWhat;

    PSMTX44Identity(&at);
    MatrixTurnX(&at, &at, args->mVectors[0].x);
    MatrixTurnY(&at, &at, args->mVectors[0].y);
    MatrixTurnZ(&at, &at, args->mVectors[0].z);
    fn_7F2D957C(what, 0, &at, &args->mVectors[1], args->mNumbers[0]);
}
