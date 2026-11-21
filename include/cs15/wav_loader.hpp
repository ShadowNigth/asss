#pragma once

#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace cs15 {

struct WavSound {
    uint16_t channels = 1;
    uint32_t sampleRate = 22050;
    uint16_t bitsPerSample = 16;
    std::vector<int16_t> samples;

    bool load(const std::string& path) {
        samples.clear();
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (!f.is_open()) return false;
        auto sz = f.tellg();
        if (sz < 44) return false;
        f.seekg(0, std::ios::beg);
        std::vector<uint8_t> buf(static_cast<size_t>(sz));
        f.read(reinterpret_cast<char*>(buf.data()), sz);
        if (!f) return false;
        if (std::memcmp(buf.data(), "RIFF", 4) != 0 || std::memcmp(buf.data() + 8, "WAVE", 4) != 0)
            return false;

        size_t pos = 12;
        bool gotFmt = false;
        while (pos + 8 <= buf.size()) {
            char id[4];
            uint32_t chunkSize = 0;
            std::memcpy(id, buf.data() + pos, 4);
            std::memcpy(&chunkSize, buf.data() + pos + 4, 4);
            pos += 8;
            if (pos + chunkSize > buf.size()) break;

            if (std::memcmp(id, "fmt ", 4) == 0 && chunkSize >= 16) {
                uint16_t fmtTag = 0;
                std::memcpy(&fmtTag, buf.data() + pos, 2);
                if (fmtTag != 1) return false; // PCM only
                std::memcpy(&channels, buf.data() + pos + 2, 2);
                std::memcpy(&sampleRate, buf.data() + pos + 4, 4);
                std::memcpy(&bitsPerSample, buf.data() + pos + 14, 2);
                gotFmt = true;
            } else if (std::memcmp(id, "data", 4) == 0 && gotFmt) {
                if (bitsPerSample == 16) {
                    size_t n = chunkSize / 2;
                    samples.resize(n);
                    std::memcpy(samples.data(), buf.data() + pos, n * 2);
                    return true;
                } else if (bitsPerSample == 8) {
                    samples.resize(chunkSize);
                    for (size_t i = 0; i < chunkSize; ++i) {
                        samples[i] = int16_t((int(buf[pos + i]) - 128) * 256);
                    }
                    return true;
                }
            }
            pos += chunkSize + (chunkSize & 1u);
        }
        return false;
    }
};

} // namespace cs15
