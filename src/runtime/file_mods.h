// File mods: folders in the mods folder (user/mods/<name>/, next to the saves) holding files laid
// out like the disc's (audio/stream/..., shared/...; a mod made from an extracted disc may keep
// them under files/), which the game loads instead of the disc's: a sound track, translated text,
// models. Any size; disc 1 and disc 2 both take a file whose path they have. Files the disc does
// not have are left out (and listed in the log). A replaced main.dol is not supported; a replaced
// module (shared/mgso.rel) is: its changed functions run in the interpreter (code_patch.cpp).
#pragma once
#include <string>
#include <vector>

#include "ctx.h"

namespace disc {
class Image;
}

namespace rt::filemods {

struct Mod {
    std::string name;      // the folder's name
    bool on = true;        // settings mods_off: the ones switched off
    bool described = false;  // it has a mod.ini (mod_store.h)
    size_t files = 0;      // files in it
    size_t replacing = 0;  // files it replaces on the disc in the drive (once the game read that disc)
    unsigned long long bytes = 0;
};

std::string modsDir();  // user/mods/
void init();            // at start: the mods there (logged)
std::vector<Mod> list();
void refresh();  // the folder looked at again (at most every 2 s; only before the game starts)
// on / off (settings mods_off): takes effect at the next start of the game (now, in the launcher)
void setOn(const std::string& name, bool on);
bool started();            // the disc as the game got it is made up: its files are in use
bool changedSinceStart();  // a mod switched since the game started (the menu: restart to apply)

// main.cpp discRead, under the drive's lock: the disc's FST with the replaced files pointing past
// the end of the disc, where their data comes from the mods' files; everything else from img
bool read(disc::Image& img, int discNumber, u64 off, void* dst, u32 len);
// a file as the game would load it, if a mod replaces it (the disc in the drive): false if not
bool replacement(int discNumber, const std::string& path, std::string& out);
// boot.cpp discInsertBoth: the file a mod has for a file of the disc ("stage.dat"), "" if none has one
std::string fileOfMods(const std::string& path);
void gameStarted();  // bootDisc: switching mods from now on applies at the next start

}  // namespace rt::filemods
