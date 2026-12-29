// Online co-op for two (coop.cpp): the partner's Snake in this player's game, and what the two games share. The link
// between them is coop_net.h's.
#pragma once
#include <string>

#include "ctx.h"

namespace rt::coop {

// The menu's CO-OP page: open a game for a partner, or join one by its code (settings coop_name, coop_listed, coop_direct)
bool host();
bool join(const std::string& code);
void leave();

bool session();  // hosting, joining or linked: no save states, and no menu stops the game
bool together();  // the partner is in the same area, both in play
bool fallen();   // down until the partner's side of the fight is over: the controller does nothing

// On the game's thread
void frame(Ctx& c);              // the start of a game frame (hle_PADClampCircle)
void beforePose(u32 motion, u32 object);  // ObjectPose is about to pose a drawn object: a guard that the partner's game moves
void afterPose(u32 motion, u32 object);   // and has posed one: Snake, for the partner's game
void stateLoaded();              // a save state replaced guest memory

struct Overlay {
    std::string line;            // what goes on, for the top of the screen ("" nothing)
    std::string name;            // the partner's name over his head, "" not in sight
    float x = 0, y = 0;          // where, 0 to 1 of the picture
    float distance = 0;          // meters
    float down = 0;              // seconds until the player gets up again, 0: not down
};
Overlay overlay();

}  // namespace rt::coop
