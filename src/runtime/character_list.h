// Play as another character (setting play_as; character_swap.cpp): the characters, each one of the
// game's own gameplay models (21 bones, as Snake's: his moves fit them) and the stage.dat group it is
// read from. The model's own header names its texture archive, which is read from the same group. After them those of Metal
// Gear Solid 2 and 3, read from the player's own copy of those games (characters.cpp) and made into the same two files.
#pragma once
#include <cstdint>

#include "../common/cast_mgs2.h"

namespace rt::chars {

// Hair, coat tails: models of their own that the game hangs on a body and swings (its hair actor, HairNew).
// The values are the ones the game's own code makes each character's with.
struct Part {
    uint32_t model;      // its file id's 24 bits (a model in the character's group); 0: none
    uint32_t collision;  // the body's shape it swings against, another model of the group
    uint32_t name;       // the actor's name (messages)
    int kind;            // which of the game's tables of strands and bones it moves by
    float f;             // (its sixth argument, f1)
};

struct Character {
    const char* key;    // settings.ini (play_as=)
    const char* label;  // the menu
    const char* group;  // stage.dat's group holding the model and its textures
    uint32_t model;     // the model's file id ('k' << 24 | its name's hash), 0: Snake as he is
    Part parts[3] = {};
    // Pouches, grenades: small models fixed to a bone. The game's function that hangs the character's on a body
    // (config/<ID>/symbols.txt), whether it takes (parent actor, body) and links them itself or (body) and returns
    // an actor to link, and the models it uses (of the same group)
    const char* gear = nullptr;
    bool gearLinks = false;
    uint32_t gearModels[2] = {};
    // another game's (kNone: this one's): what it is put together from there
    cast::Game from = cast::Game::kNone;
    cast::Wear wear[6] = {};
};

// (Disc 1's groups where there is a choice, as disc 1 is always there; area05a, area07a, area09a and area11a
// are on disc 1 only, read from its image when disc 2 is in the drive. Not offered: the indoor soldier (in_door, 0x0A23E574) breaks the game's drawing
// as the stealth camouflage comes off; the tuxedo (r_tux) has the very ids of Snake's own files. Wolf's parka is also there
// bloodstained, 0x0A5292DF: the game's for her after the fight.)
inline constexpr cast::Game kMgs2 = cast::Game::kMgs2;
inline constexpr cast::Game kMgs3 = cast::Game::kMgs3;
inline constexpr Character kList[] = {
    {"snake", "SOLID SNAKE", "", 0},
    {"meryl", "MERYL SILVERBURGH", "mrl_def", 0x0AF13930, {{0x79F80D, 0xF6172D, 0x03BF8E, 0x0E, 1.5f}}, "MerylGear", false, {0x595CEA}},
    {"otacon", "OTACON", "area11a", 0x0A6139B4, {{0x29275E, 0xD61834, 0xFBF96F, 0x0A, 1.6f}}},
    {"liquid", "LIQUID SNAKE", "area26a", 0x0AF39FE5, {{0x290CBA, 0x5E05F4, 0x4328C8, 0x11, 1.0f}}},
    {"ocelot", "REVOLVER OCELOT", "area06b", 0x0A938C32, {{0xEF0941, 0x3ABD31, 0xC72CB4, 0x04, 1.3f}}},
    {"wolf", "SNIPER WOLF", "area15a", 0x0A313AA9, {{0x2945F8, 0x761A1E, 0xD67916, 0x0F, 1.0f}}, "WolfGear", false, {0xA9B906, 0xA9B907}},
    {"wolf_parka", "SNIPER WOLF (PARKA)", "area20a", 0x0AD38CEA, {{0x738E2C, 0xBABEA1, 0xD67916, 0x0F, 1.0f}}, "WolfParkaGear", false, {0xB12CDD, 0xB130DD}},
    {"mantis", "PSYCHO MANTIS", "area13a", 0x0AC139F3},
    {"raven", "VULCAN RAVEN", "area23a", 0x0A418366},
    {"ninja", "NINJA", "nja_def", 0x0A65729F},
    {"baker", "KENNETH BAKER", "area06b", 0x0A313635,
     {{0xC01FCF, 0x761136, 0xD8C45F, 0x05, 1.2f}, {0x201FD0, 0x761136, 0xD8F45F, 0x06, 1.2f}, {0x59B903, 0x761136, 0xF5F8EA, 0x13, 1.2f}}},
    {"darpa", "DARPA CHIEF", "area05a", 0x0A4136EC, {{0x41776B, 0x9612A4, 0xC6FC73, 0x0D, 1.2f}}},
    {"soldier", "GENOME SOLDIER (ARCTIC)", "area01a", 0x0A26E012, {}, "ArcticGear", true, {0xB12CDD, 0xB130DD}},
    {"soldier_parka", "GENOME SOLDIER (PARKA)", "area08a", 0x0ADC0276},
    {"soldier_armor", "GENOME SOLDIER (HEAVY ARMOR)", "area07a", 0x0A914575, {}, "ArmorGear", true, {0xB12CDE, 0xB130DE}},
    {"soldier_hazmat", "GENOME SOLDIER (HAZMAT)", "area09a", 0x0A112BEC, {}, "HazmatGear", true, {0xB12CDE, 0x845C91}},
    // Metal Gear Solid 2: the bodies of play where there is one, else those of its cutscenes ('e')
    {.key = "mgs2_raiden", .label = "RAIDEN", .from = kMgs2, .wear = {{"rai_def_sh_mt"}, {"rai_hair_mh_mt", 'e'}}},
    {.key = "mgs2_raiden_uniform", .label = "RAIDEN (GURLUKOVICH UNIFORM)", .from = kMgs2, .wear = {{"rai_gbs_sh_mt"}, {"rai_hair_mh_mt", 'e'}}},
    {.key = "mgs2_raiden_ninja", .label = "RAIDEN (NINJA)", .from = kMgs2, .wear = {{"rai_nin_sh_mt"}, {"rai_nin_face_close"}}},
    {.key = "mgs2_snake", .label = "SOLID SNAKE", .from = kMgs2, .wear = {{"sna_def_sh"}}},
    {.key = "mgs2_snake_raincoat", .label = "SOLID SNAKE (RAINCOAT)", .from = kMgs2, .wear = {{"sna_coat_mh_mt", 'e'}}},
    {.key = "mgs2_snake_tuxedo", .label = "SOLID SNAKE (TUXEDO)", .from = kMgs2,
     .wear = {{"sna_txd_sh_mt"}, {"txd_oss_nin_sh_mt_stage_r_plt6_r", 't'}}},
    {.key = "mgs2_snake_mgs1", .label = "SOLID SNAKE (1998)", .from = kMgs2, .wear = {{"sna_mgs1"}}},
    {.key = "mgs2_pliskin", .label = "IROQUOIS PLISKIN", .from = kMgs2, .wear = {{"iro_def_sh_mt"}}},
    {.key = "mgs2_otacon", .label = "OTACON", .from = kMgs2, .wear = {{"otc_def_sh_mt"}, {"otc_hair_mh", 'e'}, {"otc_glasses_mt"}}},
    {.key = "mgs2_olga", .label = "OLGA GURLUKOVICH", .from = kMgs2, .wear = {{"org_def_sh_mt"}}},
    {.key = "mgs2_olga_plant", .label = "OLGA GURLUKOVICH (BIG SHELL)", .from = kMgs2, .wear = {{"org_plant_sh_mt"}, {"org_plant_hair_mh", 'e'}}},
    {.key = "mgs2_mr_x", .label = "MR. X", .from = kMgs2, .wear = {{"org_tng_sh_mt"}, {"org_tng_sld_mt"}}},
    {.key = "mgs2_solidus", .label = "SOLIDUS SNAKE", .from = kMgs2, .wear = {{"sol_def_sh_mt"}, {"sol_mh_mt", 't'}}},
    {.key = "mgs2_fortune", .label = "FORTUNE", .from = kMgs2, .wear = {{"for_def_sh_mt"}, {"for_hair_def_mh", 'e'}}},
    {.key = "mgs2_fortune_coat", .label = "FORTUNE (COAT)", .from = kMgs2,
     .wear = {{"for_coat_mh_mt", 'e'}, {"for_parts_coat_mh", 'e'}, {"for_parts_lsode_mh", 'e'}, {"for_parts_rsode_mh", 'e'}, {"for_hair_coat_mh", 'e'}}},
    {.key = "mgs2_vamp", .label = "VAMP", .from = kMgs2, .wear = {{"vmp_naked_sh"}}},
    {.key = "mgs2_vamp_coat", .label = "VAMP (COAT)", .from = kMgs2,
     .wear = {{"vmp_coat_mh_mt", 'e'}, {"vmp_parts_coat_mh", 'e'}, {"vmp_hair_coat_mh_mt", 'e'}, {"vmp_hair_naked_mh_mt", 't'}}},
    {.key = "mgs2_fatman", .label = "FATMAN", .from = kMgs2, .wear = {{"fat_def_sh_mt"}}},
    {.key = "mgs2_ocelot", .label = "REVOLVER OCELOT", .from = kMgs2, .wear = {{"rev_plant_sh_mt"}}},
    {.key = "mgs2_ocelot_tanker", .label = "REVOLVER OCELOT (TANKER)", .from = kMgs2, .wear = {{"rev_def_mh_mt", 'e'}}},
    {.key = "mgs2_emma", .label = "EMMA EMMERICH", .from = kMgs2, .wear = {{"ema_def_sh_mt"}, {"ema_hair_mh", 'e'}, {"ema_glasses_sh_mt"}}},
    {.key = "mgs2_rose", .label = "ROSEMARY", .from = kMgs2, .wear = {{"ros_def_mh_mt", 'e'}, {"ros_hair_b_mh_mt", 'e'}, {"ros_hair_fd_mh_mt", 'e'}}},
    {.key = "mgs2_stillman", .label = "PETER STILLMAN", .from = kMgs2, .wear = {{"ptr_def_mh_mt", 'e'}}},
    {.key = "mgs2_president", .label = "PRESIDENT JOHNSON", .from = kMgs2, .wear = {{"jam_def_sh_mt"}}},
    {.key = "mgs2_ames", .label = "RICHARD AMES", .from = kMgs2, .wear = {{"ric_def_sh"}}},
    {.key = "mgs2_dolph", .label = "SCOTT DOLPH", .from = kMgs2, .wear = {{"sco_def_light"}}},
    {.key = "mgs2_sergei", .label = "SERGEI GURLUKOVICH", .from = kMgs2, .wear = {{"crg_def_mh_mt", 'e'}}},
    {.key = "mgs2_meryl", .label = "MERYL SILVERBURGH", .from = kMgs2, .wear = {{"mrl_def_sh_mt"}, {"mrl_def_hair_mh", 'e'}}},
    {.key = "mgs2_gurlukovich", .label = "GURLUKOVICH SOLDIER", .from = kMgs2, .wear = {{"gbs_def_mt"}}},
    {.key = "mgs2_gurlukovich_tanker", .label = "GURLUKOVICH SOLDIER (TANKER)", .from = kMgs2, .wear = {{"gps_def_mt"}}},
    {.key = "mgs2_tengu", .label = "ARSENAL TENGU", .from = kMgs2, .wear = {{"tng_high"}}},
    {.key = "mgs2_heavy", .label = "HIGH-TECH SOLDIER", .from = kMgs2, .wear = {{"htc_def_mt"}}},
    {.key = "mgs2_seal", .label = "NAVY SEAL", .from = kMgs2, .wear = {{"sel_def"}}},
    {.key = "mgs2_marine", .label = "MARINE", .from = kMgs2, .wear = {{"us_def_1"}}},
    {.key = "mgs2_genome", .label = "GENOME SOLDIER (VR)", .from = kMgs2, .wear = {{"gno_def"}}},
    // Metal Gear Solid 3 (its disc knows them by numbers only: "<a stage with them>:<the model's number>")
    {.key = "mgs3_snake", .label = "NAKED SNAKE", .from = kMgs3, .wear = {{"v005a_2:2678CC", 'm'}}},
    {.key = "mgs3_snake_eyepatch", .label = "NAKED SNAKE (EYE PATCH)", .from = kMgs3, .wear = {{"s161a_2:F49119", 'm'}}},
    {.key = "mgs3_snake_tiger", .label = "NAKED SNAKE (TIGER STRIPE)", .from = kMgs3, .wear = {{"s221a_0:BF83E7", 'm'}}},
    {.key = "mgs3_snake_halo", .label = "NAKED SNAKE (HALO JUMP)", .from = kMgs3, .wear = {{"v001a_0:A3B272", 'm'}}},
    {.key = "mgs3_snake_bandaged", .label = "NAKED SNAKE (BANDAGED)", .from = kMgs3, .wear = {{"v007a_0:618308", 'm'}}},
    {.key = "mgs3_snake_raikov", .label = "NAKED SNAKE (AS RAIKOV)", .from = kMgs3, .wear = {{"s111a_0:D47128", 'm'}}},
    {.key = "mgs3_big_boss", .label = "BIG BOSS", .from = kMgs3, .wear = {{"s223a_0:F40F6C", 'm'}}},
    {.key = "mgs3_boss", .label = "THE BOSS", .from = kMgs3, .wear = {{"s004a_0:13CEC9", 'm'}}},
    {.key = "mgs3_boss_fatigues", .label = "THE BOSS (VIRTUOUS MISSION)", .from = kMgs3, .wear = {{"v005a_1:03CECF", 'm'}}},
    {.key = "mgs3_eva", .label = "EVA", .from = kMgs3, .wear = {{"s191a:6151E0", 'm'}, {"s191a:78D852", 'm'}}},
    {.key = "mgs3_eva_jacket", .label = "EVA (LEATHER JACKET)", .from = kMgs3, .wear = {{"s221a_0:DEEC45", 'm'}, {"s221a_0:78D852", 'm'}}},
    {.key = "mgs3_eva_tatyana", .label = "EVA (TATYANA)", .from = kMgs3, .wear = {{"v008a_0:89357A", 'm'}, {"v008a_0:78D852", 'm'}}},
    {.key = "mgs3_ocelot", .label = "OCELOT", .from = kMgs3, .wear = {{"v006a_0:5931A8", 'm'}}},
    {.key = "mgs3_ocelot_bare", .label = "OCELOT (NO BERET)", .from = kMgs3, .wear = {{"s131a_0:33705E", 'm'}}},
    {.key = "mgs3_volgin", .label = "VOLGIN", .from = kMgs3, .wear = {{"s121a_1:9A5762", 'm'}}},
    {.key = "mgs3_volgin_coat", .label = "VOLGIN (COAT)", .from = kMgs3, .wear = {{"s043a_0:738E47", 'm'}}},
    {.key = "mgs3_pain", .label = "THE PAIN", .from = kMgs3, .wear = {{"s032b_0:1D31AC", 'm'}}},
    {.key = "mgs3_fear", .label = "THE FEAR", .from = kMgs3, .wear = {{"v005a_1:953184", 'm'}, {"v005a_1:78DFC2", 'm'}}},
    {.key = "mgs3_end", .label = "THE END", .from = kMgs3, .wear = {{"s063a_0:B83181", 'm'}}},
    {.key = "mgs3_fury", .label = "THE FURY", .from = kMgs3, .wear = {{"s081a_0:A63186", 'm'}}},
    {.key = "mgs3_sorrow", .label = "THE SORROW", .from = kMgs3, .wear = {{"s004a_0:9BE003", 'm'}}},
    {.key = "mgs3_raikov", .label = "RAIKOV", .from = kMgs3, .wear = {{"s101a_0:C23192", 'm'}}},
    {.key = "mgs3_sokolov", .label = "SOKOLOV", .from = kMgs3, .wear = {{"v005a_1:338DE2", 'm'}}},
    {.key = "mgs3_granin", .label = "GRANIN", .from = kMgs3, .wear = {{"s054a_0:35318A", 'm'}}},
    {.key = "mgs3_zero", .label = "MAJOR ZERO", .from = kMgs3, .wear = {{"v000a_1:4331D6", 'm'}}},
    {.key = "mgs3_paramedic", .label = "PARA-MEDIC", .from = kMgs3, .wear = {{"v000a_1:9831A0", 'm'}}},
    {.key = "mgs3_sigint", .label = "SIGINT", .from = kMgs3, .wear = {{"s223a_0:1B31B9", 'm'}}},
    {.key = "mgs3_kgb", .label = "KGB SOLDIER", .from = kMgs3, .wear = {{"v004a_0:815364", 'm'}}},
    {.key = "mgs3_gru", .label = "GRU SOLDIER", .from = kMgs3, .wear = {{"s112a:41D03E", 'm'}}},
    {.key = "mgs3_ocelot_unit", .label = "OCELOT UNIT SOLDIER", .from = kMgs3, .wear = {{"s006b:817487", 'm'}}},
    {.key = "mgs3_mountain", .label = "MOUNTAIN SOLDIER", .from = kMgs3, .wear = {{"s163b:BEA717", 'm'}}},
    {.key = "mgs3_flame", .label = "FLAMETHROWER SOLDIER", .from = kMgs3, .wear = {{"s073b:001C0A", 'm'}}},
    {.key = "mgs3_officer", .label = "GRONYJ GRAD OFFICER", .from = kMgs3, .wear = {{"s053a:814C46", 'm'}}},
    {.key = "mgs3_scientist", .label = "SCIENTIST", .from = kMgs3, .wear = {{"s053a:1C7C86", 'm'}}},
    {.key = "mgs3_maintenance", .label = "MAINTENANCE CREW", .from = kMgs3, .wear = {{"s121a_1:713929", 'm'}}},
    {.key = "mgs3_pilot", .label = "PILOT", .from = kMgs3, .wear = {{"v008a_0:81408A", 'm'}}},
};
inline constexpr int kCount = int(sizeof kList / sizeof kList[0]);  // (after them come those of mods: characters.h)

}  // namespace rt::chars
