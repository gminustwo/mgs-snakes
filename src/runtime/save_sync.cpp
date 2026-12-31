// Save sync (save_sync.h): the memory card through the shared recomp-saves engine.
#include "save_sync.h"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <mutex>
#include <vector>

#include "card_image.h"
#include "discord.h"
#include "mods.h"
#include "recomp_saves_sync.h"
#include "runtime.h"
#include "update.h"

namespace rt {
std::string stageName(const char* sym);  // hle_game.cpp: the stage in a slot ("area14a"), "" none
}

namespace rt::savesync {
namespace {
namespace fs = std::filesystem;
namespace rs = recomp_saves;

constexpr const char* kGame = "twinsnakes";  // the server's name for the game
constexpr const char* kRelease = "GGSEA4";   // the release whose card is synced (USA)

bool s_on = false;
std::string s_cardPath;  // the synced card's image file (absolute)
std::string s_cardName;  // its name in the bundle: the image's file name ("GGSEA4_A.raw")
std::mutex s_noteMu;
std::string s_note;  // where Snake was at the last card write ("Tank Hangar"), sent with uploads

std::string utf8(const fs::path& p) {
    const auto s = p.u8string();
    return std::string(s.begin(), s.end());
}
fs::path u8path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

std::string normalized(const std::string& path) {
    std::error_code ec;
    const fs::path p = fs::absolute(u8path(path), ec);
    return ec ? path : utf8(p.lexically_normal());
}

// The card as it is now (the engine reads it between the game's writes)
rs::LocalSave readCard() {
    rs::LocalSave s;
    std::error_code ec;
    const bool there = fs::exists(u8path(s_cardPath), ec);
    if (ec) {
        s.readable = false;
        return s;
    }
    if (!there) return s;  // (no card yet: no save)
    std::string data;
    if (!rs::readFile(s_cardPath, data)) {
        s.readable = false;
        return s;
    }
    if (data.size() > 0x1000000) {
        s.error = s_cardPath + " is too big for a memory card image";
        return s;
    }
    std::vector<std::vector<uint8_t>> gcis;
    std::string err;
    // (no files: a new or freshly formatted card, nothing on it worth keeping)
    s.keep = card::listFiles(std::vector<uint8_t>(data.begin(), data.end()), gcis, err) && !gcis.empty();
    // When it last changed: the image file's time. Not the card's own file times: the game's clock
    // here starts at 2000-01-01 00:00 every time it boots, so they read "2000-01-01 01:16".
    const fs::file_time_type ft = fs::last_write_time(u8path(s_cardPath), ec);
    if (s.keep && !ec) {
        using namespace std::chrono;
        const time_t t = system_clock::to_time_t(
            time_point_cast<system_clock::duration>(ft - fs::file_time_type::clock::now() + system_clock::now()));
        struct tm tm = {};
#ifdef _WIN32
        localtime_s(&tm, &t);
#else
        localtime_r(&t, &tm);
#endif
        char buf[32];
        strftime(buf, sizeof buf, "%Y-%m-%d %H:%M", &tm);
        s.when = buf;
    }
    s.files.push_back({s_cardName, std::move(data)});
    return s;
}

// The server's card in place of this one (the engine has backed this one up). Before boot only,
// with the engine's lock held: no calls into the engine here.
bool installCard(const std::vector<rs::BundleFile>& files, std::string& err) {
    const rs::BundleFile* card = nullptr;
    for (const auto& f : files)
        if (f.name == s_cardName) card = &f;
    if (!card) {
        err = files.size() == 1 ? "the server's save is another memory card (" + files[0].name + ")"
                                : "the server's save has no memory card in it";
        return false;
    }
    bool standard = false;  // a Memory Card 59 to 2043 (hw.cpp cardInit reads those sizes)
    for (size_t bytes = 0x80000; bytes <= 0x1000000; bytes *= 2) standard |= card->data.size() == bytes;
    if (!standard || !card::isFormatted(std::vector<uint8_t>(card->data.begin(), card->data.end()))) {
        err = "the server's memory card is not a card image";
        return false;
    }
    std::error_code ec;
    fs::create_directories(u8path(s_cardPath).parent_path(), ec);
    if (!rs::writeFileAtomic(s_cardPath, card->data)) {
        err = "could not write " + s_cardPath;
        return false;
    }
    logf("sync", "the server's memory card is in place: %s", s_cardPath.c_str());
    return true;
}

}  // namespace

void init() {
    const std::string user = mods::userDir();
    if (user.empty()) return;
    std::error_code ec;
    if (!fs::exists(u8path(user) / "save_server.json", ec)) return;  // (off: the menus show nothing of it)
    const bool test = getenv("R2_BACKGROUND") || getenv("R2_HEADLESS") || getenv("R2_INPUT") || envFlag("R2_NO_CARD");
    const char* cardEnv = getenv("R2_CARD_A");
    if ((test || (cardEnv && *cardEnv)) && !envFlag("R2_SYNC_TEST")) {
        logf("sync", "off for this run (a test run or another card; R2_SYNC_TEST=1 allows it)");
        return;
    }
    s_cardPath = normalized(cardEnv && *cardEnv ? cardEnv : cardImagePathFor(kRelease));
    s_cardName = utf8(u8path(s_cardPath).filename());
    rs::SyncSetup s;
    s.game = kGame;
    s.set = "saves";
    s.userDir = user;
    s.portVersion = std::string("Twin Snakes Decomp ") + update::version();
    s.readLocal = readCard;
    s.install = installCard;
    s.note = [] {
        std::lock_guard lk(s_noteMu);
        return s_note;
    };
    s.log = [](const std::string& line) { logf("sync", "%s", line.c_str()); };
    logf("sync", "memory card %s (the %s release's)", s_cardPath.c_str(), regionName(kRelease));
    s_on = rs::start(s);
}

void beforeBoot() {
    if (!s_on) return;
    if (!coversRunningRelease()) {  // (its own card: the synced one stays as it is, and may still be downloaded)
        logf("sync", "this game is the %s release (%s): save sync covers the %s release's memory card only",
             regionName(regionId()), regionId(), regionName(kRelease));
        return;
    }
    rs::beforeBoot();
}

bool covers(const std::string& cardPath) { return s_on && normalized(cardPath) == s_cardPath; }

void cardWriteBegin() { rs::writeBegin(); }

void cardWriteEnd() {
    rs::writeEnd();
    // where Snake is, for the upload's note (the game's thread: its memory can be read here)
    const std::string stage = stageName("StageSlotA");
    if (stage.rfind("area", 0) == 0) {
        const char* area = discord::areaName(stage);
        std::lock_guard lk(s_noteMu);
        s_note = *area ? area : stage;
    }
}

void cardReplaced() { rs::saveWritten(); }

void finish() {
    if (s_on) rs::finish();
}

bool coversRunningRelease() { return currentGameId() == kRelease || getenv("R2_CARD_A"); }

}  // namespace rt::savesync
