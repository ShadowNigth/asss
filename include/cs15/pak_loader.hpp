#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs15 {

struct PakEntry {
    std::string name;
    uint32_t offset = 0;
    uint32_t size = 0;
};

class PakArchive {
public:
    bool load(const std::string& path);
    bool hasFile(const std::string& name) const;
    bool readFile(const std::string& name, std::vector<uint8_t>& out) const;
    const std::vector<PakEntry>& entries() const { return entries_; }

private:
    std::string path_;
    std::vector<PakEntry> entries_;
    std::unordered_map<std::string, size_t> index_;
};

} // namespace cs15
