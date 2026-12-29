#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Game/Effects.h"
#include "Game/Gear.h"
#include "Game/GunSling.h"

/* What hangs on the guards of Game/Watcher.h and Game/Guard.h: their guns' slings, and pouches and grenades, by the kind of guard. The kinds
   are models' names: 0x26E012 "out_cold" and 0xDC0276 "out_cold2" (snow), 0x23E574 "in_door", 0x112BEC "in_gus" (gas masks), 0x914575
   "hev_grd" (body armor), 0x1030A2 "mrl_dis" (Meryl in a guard's clothes); 0x656E74 has "gbs", as those without a sling of their own. */

/* The sling of the usual guard. */
void fn_7F13062C(void* owner, Body* body, Body* gun, Lighting* lighting) {
    Vec4 upper[8];
    Vec4 lower[4];

    upper[0].x = -89.28f;
    upper[0].y = 308.22f;
    upper[0].z = 11.59f;
    upper[1].x = -112.58f;
    upper[1].y = 282.1f;
    upper[1].z = 11.59f;
    upper[2].x = 205.86f;
    upper[2].y = 44.79f;
    upper[2].z = 59.88f;
    upper[3].x = 182.56f;
    upper[3].y = 18.67f;
    upper[3].z = 59.88f;
    upper[4].x = -89.0f;
    upper[4].y = 308.0f;
    upper[4].z = -47.0f;
    upper[5].x = -112.0f;
    upper[5].y = 282.0f;
    upper[5].z = -47.0f;
    upper[6].x = 205.0f;
    upper[6].y = 44.0f;
    upper[6].z = 0.0f;
    upper[7].x = 182.0f;
    upper[7].y = 18.0f;
    upper[7].z = 0.0f;
    lower[0].x = 39.5f;
    lower[0].y = -55.5f;
    lower[0].z = 72.6f;
    lower[1].x = 39.5f;
    lower[1].y = -55.5f;
    lower[1].z = 37.6f;
    lower[2].x = 20.0f;
    lower[2].y = -354.0f;
    lower[2].z = 142.4f;
    lower[3].x = 20.0f;
    lower[3].y = -354.0f;
    lower[3].z = 98.9f;

    ActorLink(owner, NewGunSling(body, gun, upper, lower, lighting, NameHash("gbs_sling")));
}

/* And of the others: only the points at the shoulder differ. */
void fn_7F13089C(void* owner, Body* body, Body* gun, Lighting* lighting, s32 model) {
    Vec4 upper[8];
    Vec4 lower[4];
    s32 name;

    switch (model) {
    case 0x26E012:
        upper[0].x = -151.1f;
        upper[0].y = 280.6f;
        upper[0].z = 71.1f;
        upper[1].x = -111.4f;
        upper[1].y = 294.8f;
        upper[1].z = 71.1f;
        upper[2].x = 177.8f;
        upper[2].y = -54.7f;
        upper[2].z = 94.0f;
        upper[3].x = 202.8f;
        upper[3].y = -26.7f;
        upper[3].z = 94.0f;
        break;
    case 0xDC0276:
        upper[0].x = -151.3f;
        upper[0].y = 195.2f;
        upper[0].z = 121.2f;
        upper[1].x = -114.2f;
        upper[1].y = 209.3f;
        upper[1].z = 121.2f;
        upper[2].x = 180.7f;
        upper[2].y = -56.7f;
        upper[2].z = 93.9f;
        upper[3].x = 202.8f;
        upper[3].y = -9.6f;
        upper[3].z = 93.9f;
        break;
    case 0x1030A2:
        upper[0].x = -95.09f;
        upper[0].y = 259.64f;
        upper[0].z = 21.04f;
        upper[1].x = -125.97f;
        upper[1].y = 243.49f;
        upper[1].z = 21.04f;
        upper[2].x = 146.15f;
        upper[2].y = 44.79f;
        upper[2].z = 59.88f;
        upper[3].x = 145.75f;
        upper[3].y = 18.68f;
        upper[3].z = 59.88f;
        break;
    case 0x23E574:
        upper[0].x = -101.28f;
        upper[0].y = 244.38f;
        upper[0].z = 74.39f;
        upper[1].x = -135.89f;
        upper[1].y = 240.14f;
        upper[1].z = 77.46f;
        upper[2].x = 205.87f;
        upper[2].y = 44.79f;
        upper[2].z = 69.99f;
        upper[3].x = 182.56f;
        upper[3].y = 18.68f;
        upper[3].z = 69.99f;
        break;
    case 0x914575:
        upper[0].x = -70.16f;
        upper[0].y = 237.21f;
        upper[0].z = 130.85f;
        upper[1].x = -99.81f;
        upper[1].y = 224.46f;
        upper[1].z = 134.62f;
        upper[2].x = 181.75f;
        upper[2].y = 53.58f;
        upper[2].z = 109.61f;
        upper[3].x = 174.86f;
        upper[3].y = 15.92f;
        upper[3].z = 105.73f;
        break;
    case 0x112BEC:
        upper[0].x = -96.51f;
        upper[0].y = 290.0f;
        upper[0].z = 35.81f;
        upper[1].x = -131.15f;
        upper[1].y = 283.68f;
        upper[1].z = 35.81f;
        upper[2].x = 205.87f;
        upper[2].y = 44.79f;
        upper[2].z = 59.88f;
        upper[3].x = 182.56f;
        upper[3].y = 18.68f;
        upper[3].z = 59.88f;
        break;
    }
    upper[4].x = -89.0f;
    upper[4].y = 308.0f;
    upper[4].z = -47.0f;
    upper[5].x = -112.0f;
    upper[5].y = 282.0f;
    upper[5].z = -47.0f;
    upper[6].x = 205.0f;
    upper[6].y = 44.0f;
    upper[6].z = 0.0f;
    upper[7].x = 182.0f;
    upper[7].y = 18.0f;
    upper[7].z = 0.0f;
    lower[0].x = 29.9f;
    lower[0].y = -33.3f;
    lower[0].z = 125.0f;
    lower[1].x = 29.9f;
    lower[1].y = -39.5f;
    lower[1].z = 171.4f;
    lower[2].x = 29.9f;
    lower[2].y = -353.9f;
    lower[2].z = 144.3f;
    lower[3].x = 29.9f;
    lower[3].y = -353.9f;
    lower[3].z = 97.9f;
    switch (model) {
    case 0x23E574:
        name = NameHash("in_door_sling");
        break;
    case 0x26E012:
        name = NameHash("out_cold_sling");
        break;
    case 0xDC0276:
        name = NameHash("out_cold2_sling");
        break;
    case 0x112BEC:
        name = NameHash("in_gus_sling");
        break;
    case 0x914575:
        name = NameHash("hev_grd_sling");
        break;
    case 0x1030A2:
        name = NameHash("mrl_dis_sling");
        break;
    default:
        name = NameHash("gbs_sling");
        break;
    }
    ActorLink(owner, NewGunSling(body, gun, upper, lower, lighting, name));
}

static const Vec4 kHazmatPlace1 = {39.109f, -27.405f, -116.48f, 0.0f};
static const Vec4 kHazmatPlace2 = {-40.139f, -27.405f, -116.48f, 0.0f};
static const Vec4 kHazmatPlace3 = {131.77f, -107.802f, -73.116f, 0.0f};
static const Vec4 kHazmatPlace4 = {-133.894f, -108.904f, -83.224f, 0.0f};
static const Angles kHazmatAngles1 = {0x7C7, 0, 0x800, 0};
static const Angles kHazmatAngles2 = {0x7C7, 0x239, 0x800, 0};
static const Angles kHazmatAngles3 = {0x799, 0xDC7, 0x800, 0};
static Vec4 sHazmatFrom1 = {-89.0f, -26.0f, -152.0f, 0.0f};
static Vec4 sHazmatFrom2 = {90.0f, -26.0f, -152.0f, 0.0f};
static Vec4 sHazmatFrom3 = {50.0f, -106.0f, -135.0f, 0.0f};
static Vec4 sHazmatFrom4 = {-19.795f, -110.573f, -119.651f, 0.0f};
static const GearFixed kHazmatGear[4] = {
    {0xB12CDE, 0, &kHazmatAngles1, 0, &kHazmatPlace1, 17, &sHazmatFrom1},
    {0xB12CDE, 0, &kHazmatAngles1, 0, &kHazmatPlace2, 13, &sHazmatFrom2},
    {0x845C91, 0, &kHazmatAngles2, 0, &kHazmatPlace3, 17, &sHazmatFrom3},
    {0x845C91, 0, &kHazmatAngles3, 0, &kHazmatPlace4, 13, &sHazmatFrom4}
};

/* One actor each, linked to the owner. */
void* HazmatGear(void* owner, Body* body) {
    void* gear = fn_7F2F8060(body, 0, 0, kHazmatGear, 4, NULL, 0);

    ActorLink(owner, gear);
    return gear;
}

static const Vec4 kIndoorPlace1 = {96.205f, -21.447f, 151.525f, 0.0f};
static const Vec4 kIndoorPlace2 = {131.842f, -34.335f, -59.448f, 0.0f};
static const Vec4 kIndoorPlace3 = {-135.664f, -36.461f, -55.345f, 0.0f};
static const Vec4 kIndoorPlace4 = {97.66f, 0.394f, 154.33f, 0.0f};
static const Angles kIndoorAngles1 = {0xF7A, 0x230, 0xF9A, 0};
static const Angles kIndoorAngles2 = {0xF47, 0x602, 0xFEB, 0};
static const Angles kIndoorAngles3 = {0xF8C, 0xA0C, 0xFEB, 0};
static const Angles kIndoorAngles4 = {0x29, 0xE0, 0x79, 0};
static Vec4 sIndoorFrom1 = {-12.923f, 56.15f, 42.425f, 0.0f};
static Vec4 sIndoorFrom2 = {24.113f, -0.168f, -120.725f, 0.0f};
static Vec4 sIndoorFrom3 = {-24.933f, 19.661f, -105.59f, 0.0f};
static Vec4 sIndoorFrom4 = {-8.448f, 18.006f, 90.608f, 0.0f};
static const GearFixed kIndoorGear[4] = {
    {0xB130DE, 0, &kIndoorAngles1, 0, &kIndoorPlace1, 17, &sIndoorFrom1},
    {0xB12CDE, 0, &kIndoorAngles2, 0, &kIndoorPlace2, 17, &sIndoorFrom2},
    {0xB12CDE, 0, &kIndoorAngles3, 0, &kIndoorPlace3, 13, &sIndoorFrom3},
    {0xB12CDE, 0, &kIndoorAngles4, 2, &kIndoorPlace4, 17, &sIndoorFrom4}
};

/* for 0x23E574 */
void* fn_7F130FA0(void* owner, Body* body) {
    void* gear = fn_7F2F8060(body, 0, 0, kIndoorGear, 4, NULL, 0);

    ActorLink(owner, gear);
    return gear;
}

static const Vec4 kMerylPlace1 = {77.608f, -16.54f, 101.754f, 0.0f};
static const Vec4 kMerylPlace2 = {123.366f, -35.833f, -59.347f, 0.0f};
static const Vec4 kMerylPlace3 = {-131.63f, -36.598f, -58.819f, 0.0f};
static const Vec4 kMerylPlace4 = {78.295f, -5.879f, 135.072f, 0.0f};
static const Angles kMerylAngles1 = {0, 0xDD, 0xFA0, 0};
static const Angles kMerylAngles2 = {0x744, 0x270, 0x7C0, 0};
static const Angles kMerylAngles3 = {0x743, 0xD96, 0x841, 0};
static const Angles kMerylAngles4 = {0x1D, 0x13A, 0xFD2, 0};
static Vec4 sMerylFrom1 = {-12.923f, 56.15f, 42.425f, 0.0f};
static Vec4 sMerylFrom2 = {24.113f, -0.168f, -120.725f, 0.0f};
static Vec4 sMerylFrom3 = {-24.933f, 19.661f, -105.59f, 0.0f};
static Vec4 sMerylFrom4 = {-8.448f, 18.006f, 90.608f, 0.0f};
static const GearFixed kMerylGear[4] = {
    {0xB130DE, 0, &kMerylAngles1, 0, &kMerylPlace1, 17, &sMerylFrom1},
    {0xB12CDE, 0, &kMerylAngles2, 0, &kMerylPlace2, 17, &sMerylFrom2},
    {0xB12CDE, 0, &kMerylAngles3, 0, &kMerylPlace3, 13, &sMerylFrom3},
    {0xB12CDE, 0, &kMerylAngles4, 2, &kMerylPlace4, 17, &sMerylFrom4}
};

/* for 0x1030A2 */
void* fn_7F131004(void* owner, Body* body) {
    void* gear = fn_7F2F8060(body, 0, 0, kMerylGear, 4, NULL, 0);

    ActorLink(owner, gear);
    return gear;
}

static const Vec4 kArmorPlace1 = {101.309f, -12.714f, 149.252f, 0.0f};
static const Vec4 kArmorPlace2 = {155.979f, -25.977f, 88.381f, 0.0f};
static const Vec4 kArmorPlace3 = {129.285f, -44.128f, 144.271f, 0.0f};
static const Vec4 kArmorPlace4 = {167.391f, -29.29f, 40.583f, 0.0f};
static const Angles kArmorAngles1 = {0xFDD, 0x186, 0xF70, 0};
static const Angles kArmorAngles2 = {0xFC9, 0x313, 0xF38, 0};
static const Angles kArmorAngles3 = {0x66, 0x1F7, 0x9F, 0};
static const Angles kArmorAngles4 = {0x2A9, 0x3A1, 0x28C, 0};
static Vec4 sArmorFrom1 = {5.949f, 64.914f, -145.829f, 0.0f};
static Vec4 sArmorFrom2 = {-13.813f, -27.23f, 148.965f, 0.0f};
static Vec4 sArmorFrom3 = {15.281f, -23.544f, 155.561f, 0.0f};
static Vec4 sArmorFrom4 = {15.281f, -23.544f, 155.561f, 0.0f};
static const GearFixed kArmorGear[4] = {
    {0xB12CDE, 0, &kArmorAngles1, 2, &kArmorPlace1, 17, &sArmorFrom1},
    {0xB12CDE, 0, &kArmorAngles2, 2, &kArmorPlace2, 17, &sArmorFrom2},
    {0xB130DE, 0, &kArmorAngles3, 0, &kArmorPlace3, 17, &sArmorFrom3},
    {0xB130DE, 0, &kArmorAngles4, 0, &kArmorPlace4, 17, &sArmorFrom4}
};

void* ArmorGear(void* owner, Body* body) {
    void* gear = fn_7F2F8060(body, 0, 0, kArmorGear, 4, NULL, 0);

    ActorLink(owner, gear);
    return gear;
}

static const Vec4 kArcticPlace1 = {119.32f, 0.172f, -94.754f, 0.0f};
static const Vec4 kArcticPlace2 = {102.609f, -7.429f, 153.536f, 0.0f};
static const Vec4 kArcticPlace3 = {-99.215f, -19.986f, 155.229f, 0.0f};
static const Angles kArcticAngles1 = {0x787, 0x11B, 0x7EA, 0};
static const Angles kArcticAngles2 = {0, 0x11C, 0xC8, 0};
static const Angles kArcticAngles3 = {0, 0xED8, 0xE74, 0};
static Vec4 sArcticFrom1 = {5.949f, 64.914f, -145.829f, 0.0f};
static Vec4 sArcticFrom2 = {-13.813f, -27.23f, 148.965f, 0.0f};
static Vec4 sArcticFrom3 = {15.281f, -23.544f, 155.561f, 0.0f};
static const GearFixed kArcticGear[3] = {
    {0xB12CDD, 0, &kArcticAngles1, 0, &kArcticPlace1, 17, &sArcticFrom1},
    {0xB12CDD, 0, &kArcticAngles2, 0, &kArcticPlace2, 17, &sArcticFrom2},
    {0xB130DD, 0, &kArcticAngles3, 0, &kArcticPlace3, 13, &sArcticFrom3}
};

void* ArcticGear(void* owner, Body* body) {
    void* gear = fn_7F2F8060(body, 0, 0, kArcticGear, 3, NULL, 0);

    ActorLink(owner, gear);
    return gear;
}
