#pragma once
// The Twin Snakes' two discs as one. The game's data does not need the change of discs, only the
// console's 1.46 GB did: every stage is on one disc or the same on both, the sounds of one disc
// have other names than the other's, and shared/ is the same on both. OneDisc is a disc image made
// of the player's two, put together as it is read (nothing is copied or written):
//   - disc 1's header, main.dol and files, and the files only disc 2 has;
//   - stage.dat: one list of the stages of both discs, each stage's data from its own disc;
//   - demo.dat (the cutscenes, which stages name by their sector in it): disc 1's, then disc 2's.
//     A place in disc 2's file is demoShift() sectors further on here: the runtime adds that for the
//     stages only disc 2 has (hle_game.cpp hle_DataFilePlace). The stages on both discs name places
//     in the files' common beginning only.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "disc_image.h"

namespace disc {

class OneDisc : public Image {
public:
    bool both() const override { return true; }
    virtual uint32_t demoShift() const = 0;                              // sectors
    virtual const std::vector<std::string>& secondStages() const = 0;    // the stages only disc 2 has
    virtual const std::string& summary() const = 0;                      // for the log
};

// A plain file as an image (a mod's stage.dat); nullptr and a message if it cannot be opened.
std::unique_ptr<Image> openPlain(const std::string& path, std::string& error);

// first, second: discs 1 and 2 of one release, taken over (also when it fails: nullptr and a message).
// A mod's stage.dat has its stages used in place of the discs'; a mod's demo.dat stands in for the
// disc's it was made from (told by its length, else by its contents). Either may be null.
std::unique_ptr<OneDisc> joinDiscs(std::unique_ptr<Image> first, std::unique_ptr<Image> second, std::unique_ptr<Image> modStages,
                                   std::unique_ptr<Image> modDemos, std::string& error);

}  // namespace disc
