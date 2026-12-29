// The other games' files: a PlayStation 2 disc image (ISO 9660), Metal Gear Solid 2's and 3's archive of stages on it
// (STAGE.DAT), and the Master Collection's folder. Our own code, from looking at the files.
#include "cast_files.h"

#include <algorithm>
#include <cstring>
#include <filesystem>

#include <zlib.h>

namespace cast {

namespace fs = std::filesystem;

namespace {
FILE* openFile(const fs::path& path) {
#ifdef _WIN32
    return _wfopen(path.c_str(), L"rb");
#else
    return fopen(path.c_str(), "rb");
#endif
}
bool seekFile(FILE* f, uint64_t at) {
#ifdef _WIN32
    return _fseeki64(f, int64_t(at), SEEK_SET) == 0;
#else
    return fseeko(f, off_t(at), SEEK_SET) == 0;
#endif
}
uint32_t le32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }

// The archive's cipher: every word xor a key that goes on by itself
void decode(Bytes& b, uint32_t key, uint32_t add) {
    for (size_t i = 0; i + 4 <= b.size(); i += 4) {
        const uint32_t w = le32(&b[i]) ^ key;
        b[i] = uint8_t(w), b[i + 1] = uint8_t(w >> 8), b[i + 2] = uint8_t(w >> 16), b[i + 3] = uint8_t(w >> 24);
        key = key * 0x02E90EDDu + add;
    }
}
}  // namespace

// ---- the disc ----
class Ps2Disc {
public:
    ~Ps2Disc() {
        if (f_) fclose(f_);
    }
    bool open(const std::string& path, std::string& err) {
        f_ = openFile(fs::u8path(path));
        if (!f_) return (err = "the file cannot be opened"), false;
        uint8_t head[4] = {};
        if (fread(head, 1, 4, f_) != 4) return (err = "the file cannot be read"), false;
        if (!memcmp(head, "CISO", 4) || !memcmp(head, "ZISO", 4)) return (err = "a compressed image (.cso, .zso): unpack it to .iso first"), false;
        if (!memcmp(head, "MCom", 4)) return (err = "a compressed image (.chd): unpack it to .iso first"), false;
        if (!memcmp(head, "7z\xBC\xAF", 4) || !memcmp(head, "PK\3\4", 4) || !memcmp(head, "Rar!", 4)) return (err = "a packed file: unpack it to .iso first"), false;
        uint8_t id[6];
        for (auto [sector, skip] : {std::pair{2048, 0}, std::pair{2352, 24}, std::pair{2352, 16}}) {
            sector_ = sector, skip_ = skip;
            if (read(16 * 2048ull, id, 6) && !memcmp(id, "\1CD001", 6)) return true;
        }
        return (err = "not a disc image"), false;
    }
    bool read(uint64_t at, void* to, size_t n) {
        if (sector_ == 2048) return seekFile(f_, at) && fread(to, 1, n, f_) == n;
        uint8_t* p = static_cast<uint8_t*>(to);
        while (n) {
            const uint64_t s = at / 2048;
            const size_t in = size_t(at % 2048), now = std::min(n, 2048 - in);
            if (!seekFile(f_, s * sector_ + skip_ + in) || fread(p, 1, now, f_) != now) return false;
            p += now, at += now, n -= now;
        }
        return true;
    }
    // "MGS2/STAGE.DAT"
    bool find(const std::string& path, uint64_t& at, uint64_t& size) {
        uint8_t root[2048];
        if (!read(16 * 2048ull, root, sizeof root)) return false;
        uint64_t lba = le32(root + 156 + 2), len = le32(root + 156 + 10);
        for (size_t from = 0; from <= path.size();) {
            const size_t to = std::min(path.find('/', from), path.size());
            const std::string name = path.substr(from, to - from);
            if (len > 1 << 20) return false;
            Bytes d(size_t((len + 2047) & ~2047ull));
            if (!read(lba * 2048, d.data(), d.size())) return false;
            bool found = false;
            for (size_t p = 0; p + 33 < d.size();) {
                const size_t n = d[p];
                if (!n) {
                    p = (p / 2048 + 1) * 2048;
                    continue;
                }
                if (p + n > d.size()) break;
                std::string e(reinterpret_cast<const char*>(&d[p + 33]), std::min<size_t>(d[p + 32], n - 33));
                e = e.substr(0, e.find(';'));
                if (e == name) {
                    lba = le32(&d[p + 2]), len = le32(&d[p + 10]), found = true;
                    break;
                }
                p += n;
            }
            if (!found) return false;
            from = to + 1;
        }
        at = lba * 2048, size = len;
        return true;
    }

private:
    FILE* f_ = nullptr;
    int sector_ = 2048, skip_ = 0;
};

// ---- STAGE.DAT ----
// Its first word is the key of the list of stages after it: 12 bytes each, a name of up to eight letters and the sector it
// begins at. A stage begins with a table of (id, value) pairs, under a key made of its name: 0x7F0000tt a page of kind tt
// (value: its size), 0x7Ennnnnn that it is packed into n bytes at `value`, then its files (id, offset), 0x7F000000 its end.
// The pages follow from the next 2 KiB on, each a zlib stream under a key made of its first two bytes.
StageArchive::~StageArchive() = default;

bool StageArchive::open(const std::string& path, std::string& err) {
    disc_ = std::make_unique<Ps2Disc>();
    if (!disc_->open(path, err)) return false;
    where_ = path;
    for (const auto& [name, g] : {std::pair{"MGS2/STAGE.DAT", Game::kMgs2}, std::pair{"MGS/STAGE.DAT", Game::kMgs3}})
        if (game_ == Game::kNone && disc_->find(name, base_, size_)) game_ = g;
    if (game_ == Game::kNone) return (err = "not a PlayStation 2 disc of Metal Gear Solid 2 or 3"), false;
    Bytes head(0x4000);
    if (size_ < head.size() || !disc_->read(base_, head.data(), head.size())) return (err = "the image is damaged or cut short"), false;
    const uint32_t key = le32(head.data());
    head.erase(head.begin(), head.begin() + 4);
    decode(head, key, key ^ 0xF0F0);
    const uint32_t count = le16(&head[4]);
    if (!count || 12 + 12 * size_t(count) > head.size()) return (err = "its archive of stages is of a kind this program does not know"), false;
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t* e = &head[12 + 12 * i];
        Stage s;
        s.name.assign(reinterpret_cast<const char*>(e), strnlen(reinterpret_cast<const char*>(e), 8));
        s.at = uint64_t(le32(e + 8)) * 0x800;
        if (s.at + 0x800 > size_) return (err = "its archive of stages is of a kind this program does not know"), false;
        stages_.push_back(std::move(s));
    }
    for (size_t n = 0; n < stages_.size(); n++) {
        Stage& s = stages_[n];
        Bytes t(size_t(std::min<uint64_t>(0x8000, size_ - s.at)));
        if (!disc_->read(base_ + s.at, t.data(), t.size())) return (err = "the image is damaged or cut short"), false;
        const uint32_t h = nameHash(s.name.c_str()) * 129;
        decode(t, h + key + 0xA78925D9u, h + 0x7A88FB59u);
        const uint32_t entries = le32(t.data()) & 0xFFFF;
        if (4 + 8 * size_t(entries) > t.size()) continue;
        s.data = s.at + ((4 + 8 * uint64_t(entries) + 0x7FF) & ~0x7FFull);
        StagePage p;
        bool in = false;
        for (uint32_t i = 0; i < entries; i++) {
            const uint32_t id = le32(&t[4 + 8 * i]), v = le32(&t[8 + 8 * i]);
            if (id == 0x7F000000) {
                if (in) s.pages.push_back(p);
                p = StagePage(), in = false;
            } else if (id >> 24 == 0x7F) {
                p = StagePage(), p.kind = id & 0xFFFF, p.size = v, in = true;
            } else if (id >> 24 == 0x7E) {
                p.packedSize = id & 0xFFFFFF, p.packedOff = v;
            } else if (in) {
                p.files.push_back({id, v});
            }
        }
        for (size_t i = 0; i < s.pages.size(); i++)
            if (s.pages[i].packedSize)
                for (const auto& f : s.pages[i].files)
                    if (f.first >> 24 != 0x7D) index_.emplace(f.first, std::pair(int(n), int(i)));
    }
    return index_.empty() ? (err = "its archive of stages is of a kind this program does not know", false) : true;
}

bool StageArchive::unpack(const Stage& s, const StagePage& p, Bytes& out) {
    if (p.size > 64u << 20 || s.data + p.packedOff + p.packedSize > size_) return false;
    Bytes b((size_t(p.packedSize) + 3) & ~size_t(3));
    if (!disc_->read(base_ + s.data + p.packedOff, b.data(), p.packedSize)) return false;
    const uint32_t k = (le16(b.data()) ^ 0x9385) & 0xFFFF;
    decode(b, k | ((k ^ 0x6576) << 16), k * 0x116);
    b[0] = 0x78, b[1] = 0x9C;
    out.assign(p.size, 0);
    uLongf n = p.size;
    const int r = uncompress(out.data(), &n, b.data(), uLong(p.packedSize));
    return (r == Z_OK || r == Z_BUF_ERROR) && n > 0;
}

bool StageArchive::readId(uint32_t id, Bytes& out) {
    std::pair<int, int> at{-1, -1};
    if (first_ >= 0)
        for (size_t i = 0; i < stages_[first_].pages.size() && at.first < 0; i++)
            if (stages_[first_].pages[i].packedSize)
                for (const auto& f : stages_[first_].pages[i].files)
                    if (f.first == id) at = {first_, int(i)};
    if (at.first < 0) {
        const auto it = index_.find(id);
        if (it == index_.end()) return false;
        at = it->second;
    }
    const Stage& s = stages_[at.first];
    const StagePage& p = s.pages[at.second];
    if (lastPage_ != at) {
        lastPage_ = {-1, -1};
        if (!unpack(s, p, last_)) return false;
        lastPage_ = at;
    }
    for (size_t i = 0; i < p.files.size(); i++)
        if (p.files[i].first == id) {
            uint32_t to = p.size;
            for (size_t k = i + 1; k < p.files.size(); k++)
                if (p.files[k].second > p.files[i].second) {
                    to = p.files[k].second;
                    break;
                }
            if (to > last_.size()) return false;
            out.assign(last_.begin() + p.files[i].second, last_.begin() + to);
            return true;
        }
    return false;
}

void StageArchive::lookIn(const std::string& stage) {
    first_ = -1;
    for (size_t i = 0; i < stages_.size() && !stage.empty(); i++)
        if (stages_[i].name == stage) first_ = int(i);
}

std::vector<uint32_t> StageArchive::textureSets() {
    std::vector<uint32_t> r;
    if (first_ >= 0)
        for (const StagePage& p : stages_[first_].pages)
            for (const auto& f : p.files)
                if (f.first >> 24 == (game_ == Game::kMgs3 ? 0x03u : 0x13u)) r.push_back(f.first & 0xFFFFFF);
    return r;
}

namespace {
uint32_t idOf(Game g, char kind, uint32_t hash) {
    if (g == Game::kMgs3) return (kind == 'm' ? 0x0D000000u : 0x03000000u) | hash;
    return (kind == 'k' ? 0x0A000000u : kind == 'e' ? 0x04000000u : 0x13000000u) | hash;
}
}  // namespace
bool StageArchive::read(char kind, uint32_t hash, Bytes& out) { return readId(idOf(game_, kind, hash), out); }
bool StageArchive::has(char kind, uint32_t hash) { return index_.count(idOf(game_, kind, hash)) != 0; }

std::unique_ptr<Files> openDisc(const std::string& path, std::string& err) {
    auto a = std::make_unique<StageArchive>();
    if (!a->open(path, err)) return nullptr;
    return a;
}

// ---- the Master Collection ----
namespace {
class MasterCollection final : public Files {
public:
    bool open(const std::string& folder, std::string& err) {
        std::error_code ec;
        root_ = fs::u8path(folder);
        if (!fs::exists(root_ / "assets" / "kms", ec) && fs::exists(root_ / "MGS2" / "assets" / "kms", ec)) root_ /= "MGS2";
        if (!fs::exists(root_ / "assets" / "kms", ec) || !fs::exists(root_ / "assets" / "tri", ec))
            return (err = "not the Master Collection's folder of Metal Gear Solid 2 (it has a folder \"assets\")"), false;
        where_ = folder;
        return true;
    }
    bool has(char kind, uint32_t hash) override { return listed(kind).count(hash) != 0; }
    bool read(char kind, uint32_t hash, Bytes& out) override {
        auto& list = listed(kind);
        const auto it = list.find(hash);
        if (it == list.end()) return false;
        FILE* f = openFile(it->second);
        if (!f) return false;
        std::error_code ec;
        const uint64_t n = fs::file_size(it->second, ec);
        out.resize(ec || n > 64u << 20 ? 0 : size_t(n));
        const bool ok = !out.empty() && fread(out.data(), 1, out.size(), f) == out.size();
        fclose(f);
        return ok;
    }
    Game game() const override { return Game::kMgs2; }
    bool wide() const override { return true; }
    std::string where() const override { return where_; }

private:
    std::map<uint32_t, fs::path>& listed(char kind) {
        auto& list = lists_[kind];
        if (list.empty()) {
            const char* ext = kind == 'k' ? "kms" : kind == 'e' ? "evm" : "tri";
            std::error_code ec;
            // (one folder a language; the characters are the same in all)
            std::vector<fs::path> folders{root_ / "assets" / ext / "us"};
            for (const auto& e : fs::directory_iterator(root_ / "assets" / ext, ec))
                if (e.is_directory(ec) && e.path() != folders[0]) folders.push_back(e.path());
            for (const auto& d : folders)
                for (const auto& e : fs::directory_iterator(d, ec))
                    if (e.path().extension() == std::string(".") + ext) list.emplace(nameHash(e.path().stem().string().c_str()), e.path());
        }
        return list;
    }

    fs::path root_;
    std::string where_;
    std::map<char, std::map<uint32_t, fs::path>> lists_;
};
}  // namespace

std::unique_ptr<Files> openMasterCollection(const std::string& folder, std::string& err) {
    auto m = std::make_unique<MasterCollection>();
    if (!m->open(folder, err)) return nullptr;
    return m;
}

}  // namespace cast
