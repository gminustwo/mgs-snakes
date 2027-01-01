#pragma once
// Where characters of the other games come from: a player's own PlayStation 2 disc image of Metal Gear Solid 2 or 3, or
// the Steam folder of the Master Collection's Metal Gear Solid 2. Files go by the games' own numbers: the hash of their
// name (cast::nameHash) and their kind.
#include <cstdint>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "cast_model.h"

namespace cast {

enum class Game { kNone, kMgs2, kMgs3, kMod };  // (kMod: no game's, a model file of a mod: cast_gltf.h)

class Files {
public:
    virtual ~Files() = default;
    // kinds: 'k' bodies, 'e' hair and coats, 't' textures (the Master Collection's own folders, the disc's kinds 0x0A, 0x04, 0x13);
    // Metal Gear Solid 3's: 'm' models, 't' textures (0x0D, 0x03)
    virtual bool read(char kind, uint32_t hash, Bytes& out) = 0;
    virtual bool has(char kind, uint32_t hash) = 0;
    // Metal Gear Solid 3 has files of one number that differ from stage to stage: from here on that stage's are read first
    // ("": any stage's). textureSets: the numbers of all of that stage's
    virtual void lookIn(const std::string&) {}
    virtual std::vector<uint32_t> textureSets() { return {}; }
    virtual Game game() const = 0;
    virtual bool wide() const { return false; }  // the PC release's files: 64-bit offsets
    virtual std::string where() const = 0;       // for the log and the menu
};

// A disc image (.iso, or a .bin of raw sectors); nullptr and why
std::unique_ptr<Files> openDisc(const std::string& path, std::string& err);
// The Master Collection's folder of Metal Gear Solid 2 (the one with "assets" in it)
std::unique_ptr<Files> openMasterCollection(const std::string& folder, std::string& err);

// ---- the archives' insides, for cast_mgs3.cpp ----
class Ps2Disc;
struct StagePage {
    uint32_t kind = 0, size = 0, packedSize = 0, packedOff = 0;
    std::vector<std::pair<uint32_t, uint32_t>> files;  // (id, offset in the page)
};
class StageArchive : public Files {
public:
    ~StageArchive() override;
    bool read(char kind, uint32_t hash, Bytes& out) override;
    bool has(char kind, uint32_t hash) override;
    bool readId(uint32_t id, Bytes& out);  // (kind number << 24 | hash)
    void lookIn(const std::string& stage) override;
    std::vector<uint32_t> textureSets() override;
    Game game() const override { return game_; }
    std::string where() const override { return where_; }
    bool open(const std::string& path, std::string& err);

private:
    struct Stage {
        std::string name;
        uint64_t at = 0;
        std::vector<StagePage> pages;
        uint64_t data = 0;
    };
    bool unpack(const Stage& s, const StagePage& p, Bytes& out);
    std::unique_ptr<Ps2Disc> disc_;
    uint64_t base_ = 0, size_ = 0;
    std::vector<Stage> stages_;
    std::map<uint32_t, std::pair<int, int>> index_;  // id: the first stage and page that has it
    std::pair<int, int> lastPage_{-1, -1};
    int first_ = -1;  // lookIn's stage
    Bytes last_;
    Game game_ = Game::kNone;
    std::string where_;
};

}  // namespace cast
