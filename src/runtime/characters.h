// The characters to play as (character_list.h) as the menu shows them, and those of Metal Gear Solid 2 and 3, read from
// the player's own copy of those games and made into files of The Twin Snakes' for character_swap.cpp.
#pragma once
#include <cstdint>
#include <string>

#include "../common/cast_files.h"
#include "../common/cast_model.h"
#include "character_list.h"
#include "../common/disc_image.h"
#include "ctx.h"

namespace rt::chars {

// ---- the other games ----
struct GameState {
    bool looking = false;  // still being looked for
    bool found = false;
    bool collection = false;  // the Master Collection's folder, not a disc
    std::string where;        // the file or folder
    std::string problem;      // why the one chosen before cannot be used
};
GameState gameState(cast::Game g);
// Looks for them, on a thread of its own: the ones chosen (settings mgs2_path, mgs3_path), else the Master Collection in
// Steam's libraries, else disc images in the user folder's "characters" folder or next to the game's own disc
void lookForGames();
// The player's choice, a disc image or the Master Collection's folder (or a file in it); false: err says why not
bool chooseGame(cast::Game g, const std::string& path, std::string& err);
void forgetGame(cast::Game g);  // back to looking for it
bool isCollection(const std::string& folder);
// What a disc image is (kNone: neither game); what: the same in words
void identify(const std::string& path, cast::Game& g, std::string& what);

// Can it be played as? (another game's: that game is there and has it)
bool available(int who);
// The id of its body's file ('k' << 24 | its name's hash), 0: Snake as he is
uint32_t modelId(int who);
// Changes with every other copy of a game chosen
uint32_t generation();
// Another game's character as The Twin Snakes' files (waits for the search)
bool guestFiles(int who, cast::GameFiles& out, std::string& where, std::string& err);

// ---- the partner's body in online co-op (character_swap.cpp, on the game's thread) ----
// Its files into this stage (again after each change of the stage); the name to make the body by, 0: not possible
u32 loadPartner(Ctx& c, int who);
// Its hair and gear, children of `actor`
void hangPartnerParts(Ctx& c, int who, u32 actor, u32 body);

// ---- the menu's picture of a character ----
// This game's own, from an image of its disc (character_swap.cpp): the body and its hair
bool readOwn(disc::Image& img, int who, cast::Body& out, std::string& err);
void previewDiscs(const std::string& first, const std::string& second);
struct Preview {
    void* texture = nullptr;  // nullptr: nothing to show yet
    bool loading = false;
    std::string problem;
};
// Asked for every frame the picture is on screen; drawn on a thread of its own, as fast as that goes
Preview preview(int who, int w, int h, float yaw);

}  // namespace rt::chars
