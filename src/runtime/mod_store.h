// Mods from the mods site (gminustwo.github.io/mods/mgs-snakes) and of the same kind made by hand: folders in the mods
// folder (user/mods/<id>/) with a mod.ini that says what they are (mod_store.cpp). Other folders there are plain file mods
// (file_mods.h). Which are on: the setting mods_off, for both.
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace rt::modstore {

// What a mod's "feature" can switch on in the program (the rest of a mod is data)
enum class Feature { BigHeads, OneHit, Southpaw, Count };
bool feature(Feature f);

struct Mod {
    std::string id, name, author, kind, version, about;
    std::vector<std::string> text;     // what it does, in paragraphs
    std::string holds;                 // what is in it, in words ("12 textures, codes")
    std::vector<std::string> notWith;  // ids of mods it cannot be on together with
    uint64_t size = 0;                 // of the download, 0 if the site does not have it
    std::string newVersion;            // the site's, when that is newer than the one here
    bool here = false, on = false;
    bool removable = false;            // it came from the site: remove() may delete its folder
    bool discFiles = false;            // it replaces files of the disc: switched from the next start on
    bool character = false;            // it is a character to play as (chars::find("mod:" + id)), and nothing else
    int percent = -1;                  // on its way: 0 - 100
};

void init();        // at start, after the settings: what is in the mods folder
void codesReady();  // the disc's release is known: the codes of the mods that are on
void refresh();     // the folder looked at again (the menu; a stage loaded with a mod's character: at most every 2 s)
void poll();        // the game's thread, often: what was downloaded goes into its place
void applyLook();   // the look of the mod that is on, for Aurora (once it is up; display settings applied)

std::vector<Mod> list();  // by name
void setOn(const std::string& id, bool on);
void remove(const std::string& id);

// The site is asked only by look(): when the menu's MODS page opens. Nothing is sent but the requests.
void look();
bool looking();
bool looked();          // its list came
std::string problem();  // why the list or the last download did not come, "" if nothing is wrong
void get(const std::string& id);  // downloads it (or its newer version), installs it and switches it on
const char* page();     // the site's page for this game

// A mod's picture as an ImGui texture (0: none yet); the game's thread
uint64_t picture(const std::string& id);

// For file_mods.cpp: the id in a folder's mod.ini, "" if it has none
std::string idOf(const std::filesystem::path& dir);

// For mods.cpp: the folders with textures of the mods that are on
std::vector<std::string> textureFolders();

}  // namespace rt::modstore
