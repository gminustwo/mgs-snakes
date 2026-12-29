#include "Game/Cartridges.h"
#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Game/Cases.h"
#include "Game/ChamberSmoke.h"

/* What leaves a gun's breech when it is fired: the empty case, thrown out to the side, and a little smoke. A function for each gun, with the
 * breech's place in the hand that holds the gun, how the case flies and how much smoke there is. Speeds are in mm a frame. holder and by, his
 * place, are handed on, but nobody uses them. The order of what is random must stay: all of it comes from the game's one number. */

void fn_7F26DE64(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 8.0f;
    at.y = -119.0f;
    at.z = 73.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    at.x = 20.0f * Random01() + -15.0f;
    at.y = 15.0f * Random01() + 5.0f;
    at.z = 15.0f * Random01() + 20.0f;
    TransformDirections(&at, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase0(&place, &way, &turn, holder, by);

    at.x = 17.5f;
    at.y = -130.0f;
    at.z = 60.5f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    at.x = -3.0f - 3.0f * Random01();
    at.y = 0.0f;
    at.z = 5.0f * Random01();
    TransformDirections(&at, &way, 1);
    NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
}

void fn_7F26E0E4(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26DE64(hand, holder, by);
}

void fn_7F26E104(Matrix* hand, Body* holder, const Vec4* by) {
    Vec4 at, place, way;
    Angles turn;

    at.x = 17.5f;
    at.y = -130.0f;
    at.z = 70.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    place.w = 1.0f;
    at.x = 10.0f * Random01() + -20.0f;
    at.y = 10.0f * Random01() + 30.0f;
    at.z = 10.0f * Random01() + 20.0f;
    TransformDirections(&at, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase0(&place, &way, &turn, holder, by);

    at.x = 17.5f;
    at.y = -130.0f;
    at.z = 60.5f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    at.x = -3.0f - 3.0f * Random01();
    at.y = 0.0f;
    at.z = 5.0f * Random01();
    TransformDirections(&at, &way, 1);
    NewChamberSmoke(&place, &way, 1, 10.0f);
}

void fn_7F26E308(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26E104(hand, holder, by);
}

void fn_7F26E328(Matrix* hand, Body* holder, const Vec4* by) {
    Vec4 at, place, way;
    Angles turn;

    at.x = 17.5f;
    at.y = -102.0f;
    at.z = 78.7f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    place.w = 1.0f;
    at.x = -20.0f * Random01() - 15.0f;
    at.y = 15.0f * Random01() + 5.0f;
    at.z = 15.0f * Random01() + 20.0f;
    TransformDirections(&at, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase2(&place, &way, &turn, holder, by);

    at.x = 17.5f;
    at.y = -130.0f;
    at.z = 60.5f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    at.x = -3.0f - 3.0f * Random01();
    at.y = 0.0f;
    at.z = 5.0f * Random01();
    TransformDirections(&at, &way, 1);
    NewChamberSmoke(&place, &way, 1, 10.0f);
}

void fn_7F26E52C(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26E328(hand, holder, by);
}

void fn_7F26E54C(Matrix* hand, Body* holder, const Vec4* by) {
    Vec4 at, place, way;
    Angles turn;

    at.x = 20.0f;
    at.y = -123.0f;
    at.z = 54.5f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    place.w = 1.0f;
    at.x = 10.0f * Random01() + -20.0f;
    at.y = 10.0f * Random01() + 30.0f;
    at.z = 10.0f * Random01() + 20.0f;
    TransformDirections(&at, &way, 1);
    turn.x = Random() & 0x7F;
    turn.y = Random() & 0x7F;
    turn.z = (Random() & 0x7F) + 0x80;
    ThrowCase0(&place, &way, &turn, holder, by);

    at.x = 20.0f;
    at.y = -123.0f;
    at.z = 54.5f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    at.x = -3.0f - 3.0f * Random01();
    at.y = 0.0f;
    at.z = 5.0f * Random01();
    TransformDirections(&at, &way, 1);
    NewChamberSmoke(&place, &way, 1, 10.0f);
}

void fn_7F26E730(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26E54C(hand, holder, by);
}

void fn_7F26E750(Matrix* hand, Body* holder, const Vec4* by) {
    Vec4 at, place, way;
    Angles turn;

    at.x = 20.0f;
    at.y = 33.0f;
    at.z = 102.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    place.w = 1.0f;
    at.x = 10.0f * Random01() + -20.0f;
    at.y = 10.0f * Random01() + 30.0f;
    at.z = 10.0f * Random01() + 20.0f;
    TransformDirections(&at, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase3(&place, &way, &turn, holder, by);

    at.x = 17.5f;
    at.y = -130.0f;
    at.z = 60.5f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    at.x = -3.0f - 3.0f * Random01();
    at.y = 0.0f;
    at.z = 5.0f * Random01();
    TransformDirections(&at, &way, 1);
    NewChamberSmoke(&place, &way, 1, 10.0f);
}

static Vec4 sBreech = {30.0f, 0.0f, 0.0f, 1.0f};

/* hand: the breech itself. kind 0: only the smoke */
void fn_7F26E954(Matrix* hand, s32 kind) {
    Vec4 place;
    Vec4 speed = {0.0f, 0.0f, 0.0f, 1.0f};
    Vec4 back, way;
    Angles turn;

    TransformSet(hand);
    TransformPoints(&lbl_7F493220, &place, 1);
    TransformMove(&lbl_7F493220);
    place.w = 1.0f;
    speed.x = 10.0f * Random01() + -23.0f;
    speed.y = 10.0f * Random01() + -2.0f;
    speed.z = 10.0f * Random01() + 14.0f;
    TransformDirections(&speed, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    if (kind != 0) {
        turn.x += (Random() & 0x7F) - 0x40;
        turn.y += (Random() & 0x7F) - 0x40;
        turn.z = Random() & 0xFFF;
        ThrowCase13(&place, &way, &turn);
    }

    TransformSet(hand);
    TransformPoints(&sBreech, &place, 1);
    TransformMove(&sBreech);
    back.x = 3.0f - 3.0f * Random01();
    back.y = 0.0f;
    back.z = 5.0f * Random01();
    back.w = 1.0f;
    TransformDirections(&back, &way, 1);
    NewChamberSmoke(&place, &way, 1, 20.0f);
}

void fn_7F26EB38(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26E750(hand, holder, by);
}

void fn_7F26EB58(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 20.0f;
    at.y = -242.0f;
    at.z = 85.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    at.x = 8.0f * Random01() + -40.0f;
    at.y = 10.0f * Random01() + 20.0f;
    at.z = 8.0f * Random01() + 15.0f;
    TransformDirections(&at, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase7(&place, &way, &turn, holder, by);

    at.x = 20.0f;
    at.y = -242.0f;
    at.z = 85.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    at.x = -3.0f - 3.0f * Random01();
    at.y = 0.0f;
    at.z = 5.0f * Random01();
    TransformDirections(&at, &way, 1);
    if ((u32)Random() % 10 < 4) {
        NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
    }
}

void fn_7F26ED88(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26EB58(hand, holder, by);
}

void fn_7F26EDA8(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 20.0f;
    at.y = -242.0f;
    at.z = 85.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    place.w = 1.0f;
    at.x = 8.0f * Random01() + -40.0f;
    at.y = 10.0f * Random01() + 20.0f;
    at.z = 8.0f * Random01() + 15.0f;
    TransformDirections(&at, &way, 1);
    turn.x = Random() & 0x7F;
    turn.y = Random() & 0x7F;
    turn.z = (Random() & 0x7F) + 0x80;
    ThrowCase9(&place, &way, &turn, holder, by);

    at.x = 20.0f;
    at.y = -242.0f;
    at.z = 85.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    at.x = -3.0f - 3.0f * Random01();
    at.y = 0.0f;
    at.z = 5.0f * Random01();
    TransformDirections(&at, &way, 1);
    NewChamberSmokes(&matrix, &way, 20, 20.0f, 20.0f);
}

void fn_7F26EF98(Matrix* hand, Body* holder, const Vec4* by) {
    Vec4 at, place, way;
    Angles turn;

    at.x = 17.5f;
    at.y = 40.0f;
    at.z = -20.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    place.w = 1.0f;
    way.x = 10.0f * RandomBothWays();
    way.y = 10.0f * RandomBothWays();
    way.z = 5.0f * -Random01();
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase4(&place, &way, &turn, holder, by);
}

void fn_7F26F128(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26EF98(hand, holder, by);
}

void fn_7F26F148(Matrix* hand, Body* holder, const Vec4* by) {
    Vec4 at, place, way;
    Angles turn;

    at.x = 17.0f;
    at.y = 20.0f;
    at.z = -35.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    place.w = 1.0f;
    way.x = 10.0f * RandomBothWays();
    way.y = 10.0f * RandomBothWays();
    way.z = 5.0f * -Random01();
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase4(&place, &way, &turn, holder, by);
}

void fn_7F26F280(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26F148(hand, holder, by);
}

void fn_7F26F2A0(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 4.0f;
    at.y = -205.0f;
    at.z = 92.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 20.0f * -Random01() - 25.0f;
    way.y = 50.0f * Random01();
    way.z = 30.0f * Random01() + 10.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase5(&place, &way, &turn, holder, by);

    way.x = 0.0f;
    way.y = 2.0f * Random01();
    way.z = 5.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    if ((u32)Random() % 10 < 5) {
        NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
    }
}

void fn_7F26F494(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26F2A0(hand, holder, by);
}

void fn_7F26F4B4(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 20.0f;
    at.y = -225.0f;
    at.z = 82.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 20.0f * -Random01() - 25.0f;
    way.y = 50.0f * Random01();
    way.z = 30.0f * Random01() + 10.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase5(&place, &way, &turn, holder, by);

    way.x = 0.0f;
    way.y = 2.0f * Random01();
    way.z = 5.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    if ((u32)Random() % 10 < 5) {
        NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
    }
}

void fn_7F26F6A8(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26F4B4(hand, holder, by);
}

void fn_7F26F6C8(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 20.0f;
    at.y = -227.0f;
    at.z = 80.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 20.0f * -Random01() - 25.0f;
    way.y = 50.0f * Random01();
    way.z = 30.0f * Random01() + 10.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase5(&place, &way, &turn, holder, by);

    way.x = 0.0f;
    way.y = 2.0f * Random01();
    way.z = 5.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    if ((u32)Random() % 10 < 5) {
        NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
    }
}

void fn_7F26F8BC(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26F6C8(hand, holder, by);
}

void fn_7F26F8DC(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 0.0f;
    at.y = -241.0f;
    at.z = 77.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 20.0f * -Random01() - 10.0f;
    way.y = 50.0f * Random01();
    way.z = 30.0f * Random01() + 10.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase6(&place, &way, &turn, holder, by);

    way.x = 0.0f;
    way.y = 2.0f * Random01();
    way.z = 5.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
}

void fn_7F26FAB4(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 5.0f;
    at.y = -227.0f;
    at.z = 89.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 20.0f * -Random01() - 20.0f;
    way.y = 50.0f * Random01();
    way.z = 30.0f * Random01() + 10.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase7(&place, &way, &turn, holder, by);

    way.x = 0.0f;
    way.y = 2.0f * Random01();
    way.z = 5.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    if ((u32)Random() % 10 < 3) {
        NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
    }
}

void fn_7F26FCA0(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26FAB4(hand, holder, by);
}

void fn_7F26FCC0(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 20.0f;
    at.y = -204.0f;
    at.z = 44.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 10.0f * RandomBothWays();
    way.y = 10.0f * -Random01();
    way.z = 0.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase12(&place, &way, &turn, holder, by);

    way.x = 0.0f;
    way.y = 0.0f;
    way.z = 3.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    NewChamberSmokes(&matrix, &way, 30, 50.0f, 70.0f);
    way.x = 0.0f;
    way.y = 0.0f;
    way.z = 2.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    NewChamberSmokes(&matrix, &way, 20, 20.0f, 50.0f);
}

void fn_7F26FED8(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26FCC0(hand, holder, by);
}

void fn_7F26FEF8(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 4.0f;
    at.y = -205.0f;
    at.z = 92.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 20.0f * -Random01() - 10.0f;
    way.y = 50.0f * Random01();
    way.z = 30.0f * Random01() + 10.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase11(&place, &way, &turn, holder, by);

    way.x = 0.0f;
    way.y = 2.0f * Random01();
    way.z = 5.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    if ((u32)Random() % 10 < 4) {
        NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
    }
}

void fn_7F2700EC(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F26FEF8(hand, holder, by);
}

void fn_7F27010C(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 5.0f;
    at.y = -86.0f;
    at.z = 99.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 20.0f * -Random01() - 10.0f;
    way.y = 50.0f * Random01();
    way.z = 30.0f * Random01() + 10.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase11(&place, &way, &turn, holder, by);

    way.x = 0.0f;
    way.y = 2.0f * Random01();
    way.z = 5.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    if ((u32)Random() % 10 < 4) {
        NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
    }
}

void fn_7F270300(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F27010C(hand, holder, by);
}

void fn_7F270320(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = -10.0f;
    at.y = -226.0f;
    at.z = 79.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 20.0f * -Random01() - 10.0f;
    way.y = 50.0f * Random01();
    way.z = 30.0f * Random01() + 10.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase11(&place, &way, &turn, holder, by);

    way.x = 0.0f;
    way.y = 2.0f * Random01();
    way.z = 5.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    if ((u32)Random() % 10 < 4) {
        NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
    }
}

void fn_7F270514(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F270320(hand, holder, by);
}

void fn_7F270534(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 20.0f;
    at.y = -347.0f;
    at.z = 24.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 10.0f * RandomBothWays();
    way.y = 10.0f * -Random01();
    way.z = 0.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase12(&place, &way, &turn, holder, by);

    way.x = 0.0f;
    way.y = 0.0f;
    way.z = 3.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    NewChamberSmokes(&matrix, &way, 30, 50.0f, 40.0f);
    way.x = 0.0f;
    way.y = 0.0f;
    way.z = 2.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    NewChamberSmokes(&matrix, &way, 20, 20.0f, 20.0f);
}

void fn_7F270748(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F270534(hand, holder, by);
}

void fn_7F270768(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 20.0f;
    at.y = -347.0f;
    at.z = 24.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 10.0f * RandomBothWays();
    way.y = 10.0f * -Random01();
    way.z = 0.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase14(&place, &way, &turn, holder, by);

    way.x = 0.0f;
    way.y = 0.0f;
    way.z = 3.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    NewChamberSmokes(&matrix, &way, 30, 50.0f, 40.0f);
    way.x = 0.0f;
    way.y = 0.0f;
    way.z = 2.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    NewChamberSmokes(&matrix, &way, 20, 20.0f, 20.0f);
}

void fn_7F27097C(Matrix* hand) {
    Matrix matrix;
    Vec4 at, place, way;

    at.x = 22.0f;
    at.y = -144.0f;
    at.z = 56.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 0.0f;
    way.y = 2.0f * Random01();
    way.z = 5.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
}

void fn_7F270A70(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F27097C(hand);
}

void fn_7F270A90(Matrix* hand) {
    Matrix matrix;
    Vec4 at, place, way;

    at.x = -22.0f;
    at.y = -144.0f;
    at.z = 56.0f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 0.0f;
    way.y = 2.0f * Random01();
    way.z = 5.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
}

void fn_7F270B84(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F270A90(hand);
}

void fn_7F270BA4(Matrix* hand, Body* holder, const Vec4* by) {
    Matrix matrix;
    Vec4 at, place, way;
    Angles turn;

    at.x = 17.5f;
    at.y = -267.0f;
    at.z = 89.7f;
    at.w = 1.0f;
    TransformSet(hand);
    TransformPoints(&at, &place, 1);
    TransformMove(&at);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 20.0f * -Random01() - 20.0f;
    way.y = 50.0f * Random01();
    way.z = 30.0f * Random01() + 10.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase8(&place, &way, &turn, holder, by);

    way.x = 0.0f;
    way.y = 2.0f * Random01();
    way.z = 5.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    if ((u32)Random() % 10 < 3) {
        NewChamberSmokes(&matrix, &way, 22, 26.0f, 18.0f);
    }
}

void fn_7F270D90(Matrix* hand, Body* holder, const Vec4* by) {
    fn_7F270BA4(hand, holder, by);
}

/* offset: the breech */
void fn_7F270DB0(Matrix* hand, const Vec4* offset) {
    Matrix matrix;
    Vec4 place, way;
    Angles turn;

    TransformSet(hand);
    TransformPoints((Vec4*)offset, &place, 1);
    TransformMove((Vec4*)offset);
    TransformGet2(&matrix);
    place.w = 1.0f;
    way.x = 8.0f * Random01() + -40.0f;
    way.y = 10.0f * Random01() + 20.0f;
    way.z = 8.0f * Random01() + 15.0f;
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    fn_7F22F628(&turn, &hand->mRow[2]);
    turn.x += (Random() & 0x7F) - 0x40;
    turn.y += (Random() & 0x7F) - 0x40;
    turn.z = Random() & 0xFFF;
    ThrowCase10(&place, &way, &turn, NULL, NULL);

    way.x = 0.0f;
    way.y = 0.0f;
    way.z = 3.0f * Random01();
    way.w = 1.0f;
    TransformDirections(&way, &way, 1);
    NewChamberSmokes(&matrix, &way, 20, 100.0f, 6.0f);
}

void fn_7F270F48(Matrix* hand, const Vec4* offset) {
    fn_7F270DB0(hand, offset);
}
