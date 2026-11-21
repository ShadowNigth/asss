#include "cs15/pak_loader.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>

namespace cs15 {

static std::string normalizeAssetPath(std::string s) {
    for (char& c : s) {
        if (c == '\\') c = '/';
        c = char(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

bool PakArchive::load(const std::string& path) {
    path_ = path;
    entries_.clear();
    index_.clear();

    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return false;

    char magic[4]{};
    uint32_t dirOffset = 0, dirLen = 0;
    f.read(magic, 4);
    f.read(reinterpret_cast<char*>(&dirOffset), 4);
    f.read(reinterpret_cast<char*>(&dirLen), 4);
    if (!f || std::memcmp(magic, "PACK", 4) != 0) return false;

    if (dirLen % 64 != 0) return false;
    uint32_t count = dirLen / 64;
    if (count > 65536) return false;

    f.seekg(dirOffset, std::ios::beg);
    entries_.reserve(count);

    for (uint32_t i = 0; i < count; ++i) {
        char nameBuf[56]{};
        uint32_t off = 0, sz = 0;
        f.read(nameBuf, 56);
        f.read(reinterpret_cast<char*>(&off), 4);
        f.read(reinterpret_cast<char*>(&sz), 4);
        if (!f) return false;

        nameBuf[55] = '\0';
        PakEntry e;
        e.name = normalizeAssetPath(std::string(nameBuf));
        e.offset = off;
        e.size = sz;
        index_[e.name] = entries_.size();
        entries_.push_back(std::move(e));
    }
    return true;
}

bool PakArchive::hasFile(const std::string& name) const {
    return index_.count(normalizeAssetPath(name)) > 0;
}

bool PakArchive::readFile(const std::string& name, std::vector<uint8_t>& out) const {
    auto it = index_.find(normalizeAssetPath(name));
    if (it == index_.end()) return false;
    const PakEntry& e = entries_[it->second];

    std::ifstream f(path_, std::ios::binary);
    if (!f.is_open()) return false;
    f.seekg(e.offset, std::ios::beg);
    out.resize(e.size);
    if (e.size > 0) {
        f.read(reinterpret_cast<char*>(out.data()), e.size);
    }
    return bool(f);
}

} // namespace cs15
