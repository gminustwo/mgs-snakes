// Mods with a mod.ini, by hand or from the mods site (mod_store.h).
//
//   user/mods/<id>/mod.ini
//     [mod]   id, name, author, version, kind (look, gameplay, controls, textures, codes, character), about (a line), text (a paragraph,
//             as often as needed), feature (something the program can do: FEATURES), not_with (ids it cannot be on with)
//     [look]  the whole picture's look, drawn as it is shown (AuroraSetPictureLook; the menu stays as it is):
//             lines (240: as few lines as that), colors (steps of red, green and blue; 32: 15-bit color), dither, scanlines, grain,
//             vignette, curve (0 to 1), saturation, contrast, brightness (1: as it is), tint (RRGGBB: what white becomes)
//     [character]  a character to play as: model (the .glb or .vrm file in the folder; the only one there if left out), name,
//             scale (1: as long in the legs as Snake), turn (degrees), hands (closed, open); src/common/cast_gltf.h
//     [bones]  only if the names of its bones do not say it: hips, chest, hand_left ... = the bone's name in the file
//   textures/...            replacement textures with Dolphin's names (.dds, .png), before those of texture packs
//   codes.ini               Gecko codes, Action Replay codes and patches in Dolphin's format for the USA release; for the
//   codes_<game ID>.ini     others (codes_GGSPA4.ini, codes_GGSJA4.ini)
//   files/...               files in place of the disc's (file_mods.cpp; from the next start on)
//
// A mod has no code of the computer's: what comes from the site is data, or switches on what the program can do anyway.
// Several can be on at once; only one look, and none together with one that it names in not_with.
//
// The site (github.com/gminustwo/mods) has a list, catalog.json, and a .zip and a picture for each. What is downloaded has to have
// the size and the SHA-256 that the list gives for it, and only such files as above are unpacked from it. A folder that came from there
// has a file .from-site in it: only those are ever deleted here.
//
// Tests: R2_MODS_LIST=<address of a catalog.json> (automated runs ask no site without it), R2_MODS_DIR (file_mods.cpp).
#include "mod_store.h"

#include <aurora/imgui.h>
#include <dolphin/gx/GXAurora.h>
#include <png.h>
#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <nlohmann/json.hpp>
#include <optional>
#include <thread>

#include "characters.h"
#include "file_mods.h"
#include "http.h"
#include "mods.h"
#include "recomp_saves_client.h"  // (readFile, writeFileAtomic, sha256Hex)
#include "runtime.h"
#include "settings.h"
#include "update.h"

namespace rt::modstore {
namespace {

namespace fs = std::filesystem;

constexpr const char* kSite = "https://gminustwo.github.io/mods/mgs-snakes/";
constexpr u64 kMostList = 4u << 20, kMostPicture = 2u << 20, kMostZip = 100u << 20;  // bytes
constexpr u64 kMostInside = u64(1) << 30;
constexpr size_t kMostFiles = 20000, kMostMods = 500;
constexpr const char* kFromSite = ".from-site";

constexpr const char* kFeatures[] = {"big_heads", "one_hit", "southpaw"};
static_assert(std::size(kFeatures) == size_t(Feature::Count));

struct Entry {
    Mod m;
    // here:
    fs::path dir;
    std::string version;  // of the one here
    int feature = -1;
    std::optional<AuroraPictureLook> look;
    size_t textures = 0;
    bool codes = false, removable = false;
    std::optional<chars::ModCharacter> character;
    std::string model;  // (its file's name)
    // on the site:
    bool listed = false;
    std::string siteVersion, siteAbout, url, sha, thumb;
    u64 size = 0;
};

std::mutex s_mutex;  // all of this
std::map<std::string, Entry> s_mods;
bool s_looking = false, s_looked = false;
std::string s_problem;
u64 s_askedAt = 0;  // (the last time the site was asked)
std::vector<std::string> s_queue;  // to download, the first one on its way
bool s_getting = false;
struct Ready {
    std::string id;
    fs::path dir;
    int tries = 0;
};
std::vector<Ready> s_ready;             // unpacked, to be put in its place by the game's thread
std::atomic<bool> s_anyReady{false};

std::atomic<u32> s_features{0};
// the game's thread only
std::vector<std::string> s_textureFolders;
std::optional<AuroraPictureLook> s_look;
bool s_drawn = false;  // Aurora is up (applyLook)
bool s_codesReady = false;
std::string s_codesFor;  // the codes given to codes.cpp last, as text
std::string s_leftOut;   // the mod that is being replaced: nothing of it is used meanwhile
struct Picture {
    ImTextureID texture{};
    bool tried = false;
};
std::map<std::string, Picture> s_pictures;  // by file

fs::path path8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string str(const fs::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}
std::string lower(std::string s) {
    for (char& c : s) c = char(tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string trimmed(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}
bool automated() { return envFlag("R2_BACKGROUND") || envFlag("R2_HEADLESS") || getenv("R2_INPUT"); }

bool isId(const std::string& s) {
    if (s.empty() || s.size() > 40 || s[0] == '-') return false;
    return std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; });
}
bool isVersion(const std::string& s) {  // (a part of a file's name, too)
    return !s.empty() && s.size() <= 12 && std::all_of(s.begin(), s.end(), [](char c) { return isalnum(static_cast<unsigned char>(c)) || c == '.'; });
}
bool newer(const std::string& a, const std::string& b) {
    int x[3] = {}, y[3] = {};
    sscanf(a.c_str(), "%d.%d.%d", &x[0], &x[1], &x[2]);
    sscanf(b.c_str(), "%d.%d.%d", &y[0], &y[1], &y[2]);
    return std::lexicographical_compare(y, y + 3, x, x + 3);
}
// words for the screen: one line, no more than n letters
std::string words(const std::string& s, size_t n) {
    std::string out;
    size_t letters = 0;
    for (const char c : s) {
        const auto b = static_cast<unsigned char>(c);
        if (b < 0x20 || b == 0x7F) continue;
        if ((b & 0xC0) != 0x80 && letters++ == n) break;
        out += c;
    }
    return out;
}

fs::path modsFolder() { return path8(filemods::modsDir()); }
fs::path cacheFolder() {
    if (const char* d = getenv("R2_MODS_DIR"); d && *d) return modsFolder() / ".cache";
    return path8(mods::userDir()) / "cache" / "mods";
}
fs::path pictureFile(const std::string& id, const std::string& version) { return cacheFolder() / (id + "-" + version + ".png"); }

// ---- mod.ini ----
bool parseIni(const std::string& text, Entry& e, std::string& why) {
    enum { kNone, kMod, kLook, kCharacter, kBones } section = kNone;
    bool seen = false;
    size_t at = text.rfind("\xEF\xBB\xBF", 0) == 0 ? 3 : 0;
    while (at < text.size()) {
        const size_t end = std::min(text.find('\n', at), text.size());
        const std::string line = trimmed(text.substr(at, end - at));
        at = end + 1;
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            const std::string s = lower(line);
            section = s == "[mod]" ? kMod : s == "[look]" ? kLook : s == "[character]" ? kCharacter : s == "[bones]" ? kBones : kNone;
            if ((section == kCharacter || section == kBones) && !e.character) e.character.emplace();
            seen |= section == kMod;
            if (section == kLook && !e.look) {
                e.look.emplace(AuroraPictureLook{});
                e.look->saturation = e.look->contrast = e.look->brightness = 1.f;
                std::fill_n(e.look->tint, 3, 1.f);
            }
            continue;
        }
        const size_t q = line.find('=');
        if (q == std::string::npos) continue;
        const std::string key = lower(trimmed(line.substr(0, q))), v = trimmed(line.substr(q + 1));
        if (section == kMod) {
            if (key == "id") e.m.id = v;
            else if (key == "name") e.m.name = words(v, 40);
            else if (key == "author") e.m.author = words(v, 40);
            else if (key == "version") e.version = v;
            else if (key == "kind") e.m.kind = lower(words(v, 16));
            else if (key == "about") e.m.about = words(v, 90);
            else if (key == "text" && e.m.text.size() < 12) e.m.text.push_back(words(v, 900));
            else if (key == "not_with") {
                for (size_t a = 0; a < v.size();) {
                    const size_t b = std::min(v.find(',', a), v.size());
                    if (const std::string id = trimmed(v.substr(a, b - a)); isId(id)) e.m.notWith.push_back(id);
                    a = b + 1;
                }
            } else if (key == "feature") {
                for (size_t i = 0; i < std::size(kFeatures); i++)
                    if (v == kFeatures[i]) e.feature = int(i);
                if (e.feature < 0) return (why = "it needs a newer version of Twin Snakes Decomp"), false;
            }
        } else if (section == kCharacter) {
            chars::ModCharacter& ch = *e.character;
            ch.look += key + "=" + v + ";";
            if (key == "model") e.model = v;
            else if (key == "name") ch.name = words(v, 32);
            else if (key == "scale") ch.how.scale = std::clamp(float(atof(v.c_str())), 0.5f, 2.f);
            else if (key == "turn") ch.how.turn = float(atof(v.c_str()));
            else if (key == "hands") ch.how.openHands = lower(v) == "open";
        } else if (section == kBones) {
            e.character->look += key + "=" + v + ";";
            if (e.character->how.bones.size() < 32) e.character->how.bones.emplace_back(key, v);
        } else if (section == kLook) {
            AuroraPictureLook& l = *e.look;
            if (key == "tint") {
                unsigned rgb = 0xFFFFFF;
                sscanf(v.c_str(), "%*[#]%x", &rgb) == 1 || sscanf(v.c_str(), "%x", &rgb) == 1;
                for (int i = 0; i < 3; i++) l.tint[i] = float(rgb >> (16 - 8 * i) & 0xFF) / 255.f;
                continue;
            }
            const struct { const char* key; float* to; } values[] = {
                {"lines", &l.lines}, {"colors", &l.levels}, {"dither", &l.dither}, {"scanlines", &l.scanlines}, {"saturation", &l.saturation},
                {"contrast", &l.contrast}, {"brightness", &l.brightness}, {"grain", &l.grain}, {"vignette", &l.vignette}, {"curve", &l.curve}};
            for (const auto& x : values)
                if (key == x.key) *x.to = float(atof(v.c_str()));
        }
    }
    if (!seen) return (why = "its mod.ini has no [mod]"), false;
    if (e.m.kind == "character" && !e.character) e.character.emplace();
    if (!isId(e.m.id)) return (why = "its mod.ini has no id of small letters, digits and hyphens"), false;
    if (e.m.name.empty()) e.m.name = e.m.id;
    if (!isVersion(e.version)) e.version = "1.0";
    return true;
}

bool isModel(const std::string& name) {
    const std::string l = lower(name);
    return l.size() > 4 && (!l.compare(l.size() - 4, 4, ".glb") || !l.compare(l.size() - 4, 4, ".vrm"));
}
// The character's model in the mod's folder
bool findModel(const fs::path& dir, Entry& e, std::string& why) {
    chars::ModCharacter& ch = *e.character;
    std::error_code ec;
    if (e.model.empty())
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
            if (const std::string n = str(it->path().filename()); isModel(n) && (e.model.empty() || n < e.model)) e.model = n;
    if (e.model.empty()) return (why = "there is no model in it (a .glb or .vrm file)"), false;
    if (!isModel(e.model) || e.model.find_first_of("/\\:") != std::string::npos) return (why = "its model has to be a .glb or .vrm file in its folder"), false;
    const fs::path file = dir / path8(e.model);
    const auto size = fs::file_size(file, ec);
    if (ec) return (why = "its model " + e.model + " is not there"), false;
    ch.id = e.m.id, ch.by = e.m.author, ch.file = str(file);
    ch.stamp = u64(size) * 1099511628211ull ^ u64(fs::last_write_time(file, ec).time_since_epoch().count());
    if (ch.name.empty()) ch.name = words(e.m.name, 32);
    return true;
}

// how many textures a folder has (counted again only once it changed)
size_t countTextures(const fs::path& dir) {
    static std::map<std::string, std::pair<fs::file_time_type, size_t>> known;
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) return 0;
    auto& k = known[str(dir)];
    const auto time = fs::last_write_time(dir, ec);
    if (k.second && k.first == time) return k.second;
    size_t n = 0;
    for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string ext = lower(str(it->path().extension()));
        n += ext == ".dds" || ext == ".png";
    }
    k = {time, n};
    return n;
}

fs::path codesFile(const fs::path& dir, const std::string& release) { return dir / (release == "GGSEA4" ? "codes.ini" : "codes_" + release + ".ini"); }

std::optional<Entry> readFolder(const fs::path& dir, std::string& why) {
    std::string text;
    if (!recomp_saves::readFile(str(dir / "mod.ini"), text)) return why.clear(), std::nullopt;
    if (text.size() > 65536) return (why = "its mod.ini is too long"), std::nullopt;
    Entry e;
    if (!parseIni(text, e, why)) return std::nullopt;
    std::error_code ec;
    e.dir = dir;
    e.textures = countTextures(dir / "textures");
    for (const char* release : {"GGSEA4", "GGSPA4", "GGSJA4"}) e.codes |= fs::exists(codesFile(dir, release), ec);
    e.m.discFiles = fs::is_directory(dir / "files", ec);
    e.removable = fs::exists(dir / kFromSite, ec);
    if (e.character && !findModel(dir, e, why)) return std::nullopt;
    e.m.character = e.character && !e.look && e.feature < 0 && !e.textures && !e.codes && !e.m.discFiles;
    if (!e.character && !e.look && e.feature < 0 && !e.textures && !e.codes && !e.m.discFiles) return (why = "there is nothing in it"), std::nullopt;
    return e;
}

// What the folder's mod.ini says, into the list's entry, which keeps what the site has
void take(Entry& to, Entry&& from) {
    from.listed = to.listed;
    from.siteVersion = to.siteVersion, from.siteAbout = to.siteAbout, from.url = to.url, from.sha = to.sha, from.thumb = to.thumb, from.size = to.size;
    from.m.percent = to.m.percent;
    from.m.here = true;
    if (from.m.about.empty()) from.m.about = to.siteAbout;
    to = std::move(from);
}

// (s_mutex held) what is in the mods folder; true: something changed
bool scan() {
    static std::string before;
    static std::map<std::string, std::string> told;
    std::string now;
    std::map<std::string, Entry> found;
    std::error_code ec;
    for (fs::directory_iterator it(modsFolder(), fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = str(it->path().filename());
        std::error_code e2;
        if (name.empty() || name[0] == '.' || !it->is_directory(e2)) continue;
        std::string why;
        std::optional<Entry> e = readFolder(it->path(), why);
        if (e && found.count(e->m.id)) why = "there is another mod " + e->m.id, e.reset();
        if (!why.empty() && told[name] != why) logf("mods", "the mod %s cannot be used: %s", name.c_str(), why.c_str());
        told[name] = why;
        if (!e) continue;
        now += name + "/" + e->m.id + "/" + e->version + "/" + std::to_string(e->textures) + "/" + std::to_string(e->codes) + "/" + std::to_string(e->character ? e->character->stamp : 0) + "/" +
               std::to_string(static_cast<long long>(fs::last_write_time(it->path() / "mod.ini", e2).time_since_epoch().count())) + ";";
        found.emplace(e->m.id, std::move(*e));
    }
    if (now == before) return false;
    before = now;
    for (auto it = s_mods.begin(); it != s_mods.end();) {
        Entry& e = it->second;
        if (!found.count(it->first)) {
            if (!e.listed) {
                it = s_mods.erase(it);
                continue;
            }
            if (e.m.here) {  // (only on the site now)
                Mod m;
                m.id = e.m.id, m.name = e.m.name, m.author = e.m.author, m.kind = e.m.kind, m.about = e.siteAbout, m.percent = e.m.percent;
                Entry site;
                site.m = m, site.listed = true, site.siteVersion = e.siteVersion, site.siteAbout = e.siteAbout, site.url = e.url, site.sha = e.sha;
                site.thumb = e.thumb, site.size = e.size;
                e = std::move(site);
            }
        }
        ++it;
    }
    for (auto& [id, e] : found) take(s_mods[id], std::move(e));
    return true;
}

bool isOn(const Entry& e) { return e.m.here && e.m.id != s_leftOut && !mods::modOff(e.m.id); }

bool against(const Entry& a, const Entry& b) {
    const auto names = [](const Entry& x, const Entry& y) { return std::find(x.m.notWith.begin(), x.m.notWith.end(), y.m.id) != x.m.notWith.end(); };
    return (a.look && b.look) || names(a, b) || names(b, a);
}

// What the mods that are on do, from now on (the game's thread)
void apply() {
    std::vector<std::string> folders;
    std::vector<mods::Code> codes;
    std::string codesText;
    std::optional<AuroraPictureLook> look;
    u32 features = 0;
    std::vector<chars::ModCharacter> cast;
    {
        std::lock_guard lk(s_mutex);
        for (const auto& [id, e] : s_mods) {
            if (!isOn(e)) continue;
            if (e.feature >= 0) features |= 1u << e.feature;
            if (e.look && !look) look = e.look;
            if (e.character) cast.push_back(*e.character);
            if (e.textures) folders.push_back(str(e.dir / "textures"));
            std::string text;
            if (s_codesReady && e.codes && recomp_saves::readFile(str(codesFile(e.dir, currentGameId())), text)) {
                std::vector<mods::Code> own;
                mods::parseCodeIni(text, own);
                for (mods::Code& c : own) {
                    c.enabled = true;
                    c.name = e.m.name + ": " + c.name;
                    if (!c.supported) logf("mods", "code '%s' cannot run here: %s", c.name.c_str(), c.why.c_str());
                    codes.push_back(std::move(c));
                }
                codesText += id + "\n" + text + "\n";
            } else if (s_codesReady && e.codes) {
                logf("mods", "mod %s has no codes for this release of the game (%s)", id.c_str(), currentGameId().c_str());
            }
        }
    }
    if (const u32 was = s_features.exchange(features); was != features)
        for (size_t i = 0; i < std::size(kFeatures); i++)
            if ((was ^ features) >> i & 1) logf("mods", "%s %s", kFeatures[i], features >> i & 1 ? "on" : "off");
    chars::setMods(std::move(cast));
    s_look = look;
    if (s_drawn) applyLook();
    if (codesText != s_codesFor) {
        s_codesFor = codesText;
        logf("mods", "%zu codes of mods", codes.size());
        mods::setModCodes(std::move(codes));
    }
    if (folders != s_textureFolders) {
        s_textureFolders = folders;
        mods::reloadTextures();
    }
}

void trouble(const std::string& why) {
    if (!why.empty()) logf("mods", "%s", why.c_str());
    std::lock_guard lk(s_mutex);
    s_problem = why;
}

// ---- the site ----
std::string listAddress() {
    const char* t = getenv("R2_MODS_LIST");
    return t && *t ? std::string(t) : std::string(kSite) + "catalog.json";
}
// an address in the list: beside the list, or a whole one ("": none that is asked)
std::string address(const std::string& to) {
    if (to.empty() || to.size() > 300 || to.find("..") != std::string::npos) return {};
    if (to.rfind("https://", 0) == 0) return to;
    if (to.find(':') != std::string::npos || to[0] == '/') return {};
    const std::string list = listAddress();
    return list.substr(0, list.rfind('/') + 1) + to;
}

bool fetch(const std::string& url, u64 most, std::string& body, const std::function<void(u64)>& progress = {}) {
    http::Request r;
    r.url = url;
    r.userAgent = std::string("TwinSnakesDecomp-mods/") + update::version();
    r.timeoutSeconds = most > kMostList ? 0 : 30;
    bool tooLarge = false;
    r.progress = [&](u64 got, u64) {
        if (progress) progress(got);
        tooLarge = got > most;
        return !tooLarge;
    };
    http::Response a = http::fetch(r);
    if (!a.ok || a.status != 200 || tooLarge || a.body.size() > most) {
        logf("mods", "%s: %s", url.c_str(), tooLarge ? "too large" : a.ok ? ("status " + std::to_string(a.status)).c_str() : "no answer");
        return false;
    }
    body = std::move(a.body);
    return true;
}

bool isPng(const std::string& s) { return s.size() > 32 && !memcmp(s.data(), "\x89PNG\r\n\x1a\n", 8); }

void lookWorker() {
    std::string body;
    size_t n = 0;
    if (fetch(listAddress(), kMostList, body)) {
        const nlohmann::json j = nlohmann::json::parse(body, nullptr, false);
        const auto text = [](const nlohmann::json& o, const char* key) {
            const auto it = o.find(key);
            return it != o.end() && it->is_string() ? it->get<std::string>() : std::string();
        };
        if (j.is_object() && j.contains("mods") && j["mods"].is_array()) {
            std::lock_guard lk(s_mutex);
            for (const auto& o : j["mods"]) {
                if (!o.is_object() || n >= kMostMods) continue;
                const std::string id = text(o, "id"), name = words(text(o, "name"), 40), version = text(o, "version"), sha = lower(text(o, "sha256"));
                const std::string url = address(text(o, "url"));
                const auto size = o.find("size");
                const u64 bytes = size != o.end() && size->is_number_unsigned() ? size->get<u64>() : 0;
                if (!isId(id) || name.empty() || !isVersion(version) || sha.size() != 64 || url.empty() || !bytes || bytes > kMostZip) continue;
                Entry& e = s_mods[id];
                e.listed = true;
                e.siteVersion = version, e.siteAbout = words(text(o, "about"), 90), e.url = url, e.sha = sha, e.size = bytes;
                e.thumb = address(text(o, "thumb"));
                if (!e.m.here) {
                    e.m.id = id, e.m.name = name, e.m.about = e.siteAbout;
                    e.m.author = words(text(o, "author"), 40), e.m.kind = lower(words(text(o, "kind"), 16));
                }
                n++;
            }
        }
        if (n) logf("mods", "%zu mods on the site", n);
        else logf("mods", "the site's list has no mods");
    }
    {
        std::lock_guard lk(s_mutex);
        s_looking = false;
        s_looked = n > 0;
        s_problem = n ? "" : "The mods site cannot be reached just now.";
    }
    // the pictures that are not here yet
    std::vector<std::pair<std::string, fs::path>> wanted;
    {
        std::lock_guard lk(s_mutex);
        for (const auto& [id, e] : s_mods)
            if (e.listed && !e.thumb.empty()) wanted.emplace_back(e.thumb, pictureFile(id, e.siteVersion));
    }
    std::error_code ec;
    fs::create_directories(cacheFolder(), ec);
    for (const auto& [url, file] : wanted)
        if (!fs::exists(file, ec) && fetch(url, kMostPicture, body) && isPng(body)) recomp_saves::writeFileAtomic(str(file), body);
}

// ---- unpacking ----
u16 le16(const std::string& d, size_t p) { return u16(static_cast<unsigned char>(d[p]) | static_cast<unsigned char>(d[p + 1]) << 8); }
u32 le32(const std::string& d, size_t p) { return u32(le16(d, p)) | u32(le16(d, p + 2)) << 16; }

// a file's place in the mod, "" if nothing of a mod's has such a name
std::string placeOf(const std::string& name) {
    if (name.empty() || name.size() > 200 || name[0] == '/') return {};
    for (const char c : name)
        if (!isalnum(static_cast<unsigned char>(c)) && !strchr("/._-+ ()$,&'!@#=", c)) return {};
    for (size_t a = 0; a <= name.size();) {  // (no part that leaves the folder, hides, or that Windows would change)
        const size_t b = std::min(name.find('/', a), name.size());
        const std::string part = name.substr(a, b - a);
        if (part.empty() || part[0] == '.' || part.back() == '.' || part.back() == ' ') return {};
        const std::string stem = lower(part.substr(0, part.find('.')));
        for (const char* device : {"con", "prn", "aux", "nul"})
            if (stem == device) return {};
        if (stem.size() == 4 && (stem.rfind("com", 0) == 0 || stem.rfind("lpt", 0) == 0) && isdigit(static_cast<unsigned char>(stem[3]))) return {};
        a = b + 1;
    }
    const std::string l = lower(name), ext = l.substr(std::min(l.rfind('.'), l.size()));
    if (l.rfind("files/", 0) == 0) return name;
    return ext == ".ini" || ext == ".txt" || ext == ".md" || ext == ".dds" || ext == ".png" || ext == ".glb" || ext == ".vrm" ? name : std::string();
}

bool inflateTo(const std::string& zip, size_t at, u32 packed, u32 size, int method, std::string& out) {
    if (method == 0) return packed == size && (out = zip.substr(at, size), true);
    if (method != 8) return false;
    out.resize(size);
    z_stream z{};
    if (inflateInit2(&z, -15) != Z_OK) return false;
    z.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(zip.data() + at));
    z.avail_in = packed;
    Bytef none;  // (an empty file)
    z.next_out = size ? reinterpret_cast<Bytef*>(out.data()) : &none;
    z.avail_out = size ? size : 1;
    const int r = inflate(&z, Z_FINISH);
    const bool ok = r == Z_STREAM_END && z.total_out == size;
    inflateEnd(&z);
    return ok;
}

bool unpack(const std::string& zip, const fs::path& to, std::string& why) {
    size_t end = std::string::npos;
    for (size_t i = zip.size() < 22 ? 0 : zip.size() - 22, n = 0; zip.size() >= 22 && n <= 65536; i--, n++) {
        if (le32(zip, i) == 0x06054b50) {
            end = i;
            break;
        }
        if (!i) break;
    }
    if (end == std::string::npos) return (why = "the download is not a .zip"), false;
    const size_t count = le16(zip, end + 10);
    size_t p = le32(zip, end + 16);
    struct File {
        std::string name;
        int method;
        u32 crc, packed, size, at;
    };
    std::vector<File> files;
    u64 total = 0;
    for (size_t i = 0; i < count; i++) {
        if (p + 46 > end || le32(zip, p) != 0x02014b50) return (why = "the .zip is damaged"), false;
        File f{"", le16(zip, p + 10), le32(zip, p + 16), le32(zip, p + 20), le32(zip, p + 24), le32(zip, p + 42)};
        const size_t name = le16(zip, p + 28);
        if (p + 46 + name > end || (le16(zip, p + 8) & 1)) return (why = "the .zip cannot be read"), false;
        f.name = zip.substr(p + 46, name);
        std::replace(f.name.begin(), f.name.end(), '\\', '/');
        p += 46 + name + le16(zip, p + 30) + le16(zip, p + 32);
        if (f.name.empty() || f.name.back() == '/') continue;
        total += f.size;
        files.push_back(std::move(f));
    }
    if (files.empty() || files.size() > kMostFiles || total > kMostInside) return (why = "the .zip is empty or too large"), false;
    // (all in one folder: without it)
    std::string top = files[0].name.substr(0, files[0].name.find('/') + 1);
    bool inTop = !top.empty() && std::any_of(files.begin(), files.end(), [&](const File& f) { return f.name == top + "mod.ini"; });
    for (const File& f : files) inTop &= f.name.rfind(top, 0) == 0;
    std::error_code ec;
    for (File& f : files) {
        if (inTop) f.name.erase(0, top.size());
        const std::string place = placeOf(f.name);
        if (place.empty()) return (why = "the .zip has a file that does not belong in a mod: " + words(f.name, 80)), false;
        if (u64(f.at) + 30 > zip.size() || le32(zip, f.at) != 0x04034b50) return (why = "the .zip is damaged"), false;
        const size_t at = size_t(f.at) + 30 + le16(zip, f.at + 26) + le16(zip, f.at + 28);
        std::string data;
        if (u64(at) + f.packed > zip.size() || !inflateTo(zip, at, f.packed, f.size, f.method, data) ||
            crc32(0, reinterpret_cast<const Bytef*>(data.data()), uInt(data.size())) != f.crc)
            return (why = "the .zip is damaged"), false;
        const fs::path file = to / path8(place);
        fs::create_directories(file.parent_path(), ec);
        if (!recomp_saves::writeFileAtomic(str(file), data)) return (why = "the mods folder cannot be written to"), false;
    }
    return true;
}

void getWorker() {
    for (;;) {
        std::string id, url, sha, name;
        u64 size = 0;
        {
            std::lock_guard lk(s_mutex);
            if (s_queue.empty()) {
                s_getting = false;
                return;
            }
            id = s_queue.front();
            const Entry& e = s_mods[id];
            url = e.url, sha = e.sha, size = e.size, name = e.m.name;
        }
        std::string zip, why;
        fs::path dir = modsFolder() / (".new-" + id);
        std::error_code ec;
        fs::remove_all(dir, ec);
        bool ok = fetch(url, size, zip, [&](u64 got) {
            std::lock_guard lk(s_mutex);
            s_mods[id].m.percent = int(std::min<u64>(got * 100 / std::max<u64>(size, 1), 100));
        });
        if (!ok) why = "it could not be downloaded";
        else if (zip.size() != size || recomp_saves::sha256Hex(zip) != sha) ok = false, why = "the download is not what the site's list says";
        if (ok) ok = unpack(zip, dir, why);
        if (ok) {
            const std::optional<Entry> e = readFolder(dir, why);
            ok = e && e->m.id == id;
            if (!ok && why.empty()) why = "its mod.ini is missing, or of another mod";
        }
        if (ok) ok = recomp_saves::writeFileAtomic(str(dir / kFromSite), "Twin Snakes Decomp installed this mod and may delete its folder.\n");
        if (!ok) fs::remove_all(dir, ec);
        trouble(ok ? "" : name + ": " + why + ".");
        std::lock_guard lk(s_mutex);
        s_queue.erase(s_queue.begin());
        if (ok) s_ready.push_back({id, dir}), s_anyReady = true;
        else s_mods[id].m.percent = -1;
    }
}

// (the game's thread) Takes a mod's folder out of the way: nothing of it is used any more. False: something still has it open
bool takeAway(const fs::path& dir, const std::string& id) {
    s_leftOut = id;
    apply();
    std::error_code ec;
    if (!fs::exists(dir, ec)) return true;
    const fs::path old = modsFolder() / (".old-" + id);
    fs::remove_all(old, ec);
    fs::rename(dir, old, ec);
    return !ec;
}
void clearAway(const std::string& id) {
    std::error_code ec;
    fs::remove_all(modsFolder() / (".old-" + id), ec);
    s_leftOut.clear();
}

std::vector<Ready> s_going;  // (removals that had to wait: the folder was in use)

}  // namespace

const char* page() { return kSite; }

bool feature(Feature f) { return s_features.load(std::memory_order_relaxed) >> int(f) & 1; }

void applyLook() {
    s_drawn = true;
    AuroraSetPictureLook(s_look ? &*s_look : nullptr);
}

std::vector<std::string> textureFolders() { return s_textureFolders; }

std::string idOf(const fs::path& dir) {
    std::string text, why;
    Entry e;
    return recomp_saves::readFile(str(dir / "mod.ini"), text) && parseIni(text, e, why) ? e.m.id : std::string();
}

void init() {
    std::error_code ec;
    std::vector<fs::path> left;  // (an install that was cut off)
    for (fs::directory_iterator it(modsFolder(), ec), end; !ec && it != end; it.increment(ec)) {
        const std::string n = str(it->path().filename());
        if (n.rfind(".new-", 0) == 0 || n.rfind(".old-", 0) == 0) left.push_back(it->path());
    }
    for (const fs::path& p : left) fs::remove_all(p, ec);
    {
        std::lock_guard lk(s_mutex);
        scan();
        for (const auto& [id, e] : s_mods) logf("mods", "mod %s %s: %s", id.c_str(), e.version.c_str(), isOn(e) ? "on" : "off");
    }
    // (two that cannot be on together, both put there by hand: the first one is)
    std::vector<std::string> ids;
    for (const Mod& m : list())
        if (m.on) ids.push_back(m.id);
    for (size_t i = 0; i < ids.size(); i++) {
        std::lock_guard lk(s_mutex);
        for (size_t k = 0; k < i; k++)
            if (isOn(s_mods[ids[k]]) && isOn(s_mods[ids[i]]) && against(s_mods[ids[k]], s_mods[ids[i]])) mods::setModOff(ids[i], true);
    }
    apply();
}

void codesReady() {
    s_codesReady = true;
    apply();
}

void refresh() {
    static u64 last = 0;
    const u64 now = tbNow();
    if (last && now - last < 2 * kTbClock) return;
    last = now;
    bool changed;
    {
        std::lock_guard lk(s_mutex);
        changed = scan();
    }
    if (changed) apply();
}

std::vector<Mod> list() {
    std::lock_guard lk(s_mutex);
    std::vector<Mod> out;
    for (const auto& [id, e] : s_mods) {
        if (!e.m.here && !e.listed) continue;
        Mod m = e.m;
        m.on = isOn(e);
        m.version = e.m.here ? e.version : e.siteVersion;
        m.size = e.size;
        if (e.m.here && e.listed && newer(e.siteVersion, e.version)) m.newVersion = e.siteVersion;
        m.removable = e.removable;
        if (e.textures) m.holds = std::to_string(e.textures) + (e.textures == 1 ? " texture" : " textures");
        if (e.character && !m.character) m.holds += m.holds.empty() ? "a character" : ", a character";
        if (e.codes) m.holds += m.holds.empty() ? "codes" : ", codes";
        out.push_back(std::move(m));
    }
    std::sort(out.begin(), out.end(), [](const Mod& a, const Mod& b) { return lower(a.name) < lower(b.name); });
    return out;
}

void setOn(const std::string& id, bool on) {
    std::vector<std::pair<std::string, bool>> files;  // (mods with files of the disc)
    {
        std::lock_guard lk(s_mutex);
        const auto it = s_mods.find(id);
        if (it == s_mods.end() || !it->second.m.here) return;
        if (on)
            for (const auto& [other, e] : s_mods)
                if (other != id && isOn(e) && against(it->second, e)) {
                    mods::setModOff(other, true);
                    logf("mods", "mod %s off: it cannot be on with %s", other.c_str(), id.c_str());
                    if (e.m.discFiles) files.emplace_back(other, false);
                }
        mods::setModOff(id, !on);
        if (it->second.m.discFiles) files.emplace_back(id, on);
    }
    logf("mods", "mod %s switched %s", id.c_str(), on ? "on" : "off");
    settings::save();
    for (const auto& [name, v] : files) filemods::setOn(name, v);
    apply();
}

void remove(const std::string& id) {
    fs::path dir;
    bool files = false;
    {
        std::lock_guard lk(s_mutex);
        const auto it = s_mods.find(id);
        if (it == s_mods.end() || !it->second.m.here || !it->second.removable) return;
        dir = it->second.dir;
        files = it->second.m.discFiles;
    }
    if (files && filemods::started()) return trouble("Its files are in use while the game runs: remove it in the launcher.");
    if (files) filemods::setOn(id, false);
    s_going.push_back({id, dir});
    s_anyReady = true;
}

void poll() {
    if (!s_anyReady) return;
    std::vector<Ready> ready;
    {
        std::lock_guard lk(s_mutex);
        ready.swap(s_ready);
        s_anyReady = false;
    }
    constexpr int kTries = 180;  // (a texture that is just being read: some frames)
    std::vector<Ready> again;
    for (Ready& r : ready) {
        fs::path old = modsFolder() / r.id;
        std::string name;
        bool isNew;
        {
            std::lock_guard lk(s_mutex);
            const Entry& e = s_mods[r.id];
            isNew = !e.m.here;
            if (e.m.here) old = e.dir;
            name = e.m.name;
        }
        std::error_code ec;
        if (fs::exists(old, ec) && !fs::exists(old / kFromSite, ec)) {  // (the player's own: never touched)
            fs::remove_all(r.dir, ec);
            trouble(name + ": there is a folder " + str(old.filename()) + " in the mods folder that was not installed here. Move it away first.");
            std::lock_guard lk(s_mutex);
            s_mods[r.id].m.percent = -1;
            continue;
        }
        if (!takeAway(old, r.id)) ec = std::make_error_code(std::errc::device_or_resource_busy);
        else fs::rename(r.dir, modsFolder() / r.id, ec);
        if (ec && ++r.tries < kTries) {
            again.push_back(r);
            continue;
        }
        if (ec) {
            if (!fs::exists(old, ec)) fs::rename(modsFolder() / (".old-" + r.id), old, ec);
            fs::remove_all(r.dir, ec);
            trouble(name + ": its folder is in use. Try again after the next start.");
        }
        clearAway(r.id);
        {
            std::lock_guard lk(s_mutex);
            s_mods[r.id].m.percent = -1;
            scan();
            isNew &= s_mods[r.id].character.has_value();
        }
        if (r.tries < kTries) {
            logf("mods", "mod %s installed", r.id.c_str());
            filemods::refresh();
            if (isNew) settings::get().playAs = chars::find("mod:" + r.id);  // (who gets a character wants to play it; setOn saves)
            setOn(r.id, true);
            gfx::toast(name + " INSTALLED");
        } else {
            apply();
        }
    }
    std::vector<Ready> going;
    going.swap(s_going);
    for (Ready& r : going) {
        if (!takeAway(r.dir, r.id)) {
            if (++r.tries < kTries) s_going.push_back(r);
            else s_leftOut.clear(), trouble("The mod's folder is in use: remove it after the next start."), apply();
            continue;
        }
        clearAway(r.id);
        mods::setModOff(r.id, false);
        settings::save();
        {
            std::lock_guard lk(s_mutex);
            scan();
        }
        logf("mods", "mod %s removed", r.id.c_str());
        apply();
    }
    std::lock_guard lk(s_mutex);
    s_ready.insert(s_ready.end(), again.begin(), again.end());
    if (!s_ready.empty() || !s_going.empty()) s_anyReady = true;
}

void look() {
    if (automated() && !getenv("R2_MODS_LIST")) return;
    {
        std::lock_guard lk(s_mutex);
        if (s_looking || s_looked || (s_askedAt && tbNow() - s_askedAt < 30 * u64(kTbClock))) return;
        s_looking = true;
        s_askedAt = tbNow();
    }
    std::thread(lookWorker).detach();
}

bool looking() {
    std::lock_guard lk(s_mutex);
    return s_looking;
}
bool looked() {
    std::lock_guard lk(s_mutex);
    return s_looked;
}
std::string problem() {
    std::lock_guard lk(s_mutex);
    return s_problem;
}

void get(const std::string& id) {
    {
        std::lock_guard lk(s_mutex);
        const auto it = s_mods.find(id);
        if (it == s_mods.end() || !it->second.listed || it->second.m.percent >= 0) return;
        if (it->second.m.here && it->second.m.discFiles && filemods::started()) {
            s_problem = "Its files are in use while the game runs: update it in the launcher.";
            return;
        }
        it->second.m.percent = 0;
        s_problem.clear();
        s_queue.push_back(id);
        if (s_getting) return;
        s_getting = true;
    }
    std::thread(getWorker).detach();
}

uint64_t picture(const std::string& id) {
    fs::path files[2];
    {
        std::lock_guard lk(s_mutex);
        const auto it = s_mods.find(id);
        if (it == s_mods.end()) return 0;
        const Entry& e = it->second;
        if (e.listed) files[0] = pictureFile(id, e.siteVersion);
        if (e.m.here) files[1] = pictureFile(id, e.version);
    }
    for (const fs::path& f : files) {
        if (f.empty()) continue;
        Picture& p = s_pictures[str(f)];
        std::string data;
        if (!p.texture && !p.tried && recomp_saves::readFile(str(f), data)) {
            p.tried = true;
            png_image i{};
            i.version = PNG_IMAGE_VERSION;
            if (png_image_begin_read_from_memory(&i, data.data(), data.size())) {
                i.format = PNG_FORMAT_RGBA;
                std::vector<u8> pixels;
                if (i.width <= 2048 && i.height <= 2048) pixels.resize(PNG_IMAGE_SIZE(i));
                if (!pixels.empty() && png_image_finish_read(&i, nullptr, pixels.data(), 0, nullptr)) p.texture = aurora_imgui_add_texture(i.width, i.height, pixels.data());
                png_image_free(&i);
            }
        }
        if (p.texture) return uint64_t(p.texture);
    }
    return 0;
}

}  // namespace rt::modstore
