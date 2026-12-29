// Online co-op's link between two players' games (coop_net.cpp). What goes through it is coop.cpp's.
#pragma once
#include <string>
#include <vector>

#include "ctx.h"

namespace rt::coopnet {

// How the two find each other: the gminustwo ports' room service gives the host a six-character code, and the one
// who joins types it (or picks the game from the list of open ones). No address, no port to open.
struct Link {
    bool host = false;
    std::string code;     // joining: the host's code (cleanCode); hosting: none, the service gives one
    bool direct = false;  // a direct connection where one works (faster), else only through the relay
    bool listed = false;  // hosting: in the list of open games, under `name`
    std::string name;
    std::string about;    // hosting: a few words for the list (the area)
};
struct Room {
    std::string code, name, about;
    int players = 1, max = 2;
    bool same = true;     // the same co-op as this one's: another version of the port or release of the game cannot join
};

// Both sides need the same: raised with any change to what coop.cpp sends
constexpr int kVersion = 1;

// The link runs on a thread of its own, so a game that loads or is paused keeps its partner. All of these return
// at once.
bool available();                                // built with the libraries (tools/build_netdeps.ps1 / .sh)
std::string cleanCode(const std::string& typed);  // the code in it (upper case, no spaces), or ""
bool open(const Link& link);
void close();                                    // tells the partner
bool active();                                   // hosting, joining or linked
bool hosting();
bool linked();                                   // a partner is there (heard in the last seconds)
unsigned partner();                              // counts the partners so far: a new number is a new one
std::string code();                              // hosting: the room's code once the service gave it, else ""
std::string status();                            // in words, for the menu
bool failed();                                   // it stopped trying (the status says why)
int roundTripMs();                               // -1: not known
std::vector<Room> rooms();                       // the open games (refreshed while this keeps being asked)
void setAbout(const std::string& about);         // hosting: the list's words change (a new area)

void sendState(const void* data, int size);      // only the newest matters: may get lost, out of order
bool receiveState(std::string& data);
void say(const std::string& message);            // arrives, once and in order
bool hear(std::string& message);

}  // namespace rt::coopnet
