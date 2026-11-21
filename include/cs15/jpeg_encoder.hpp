#pragma once

#include <cstdint>
#include <vector>

namespace cs15 {

// Zero-dependency pure C++17 Baseline JPEG (JFIF) encoder
// Encodes tightly-packed RGB888 buffer (width * height * 3 bytes) into valid JPEG bytes.
bool encodeJPEG(const uint8_t* rgb, int width, int height, int quality,
                std::vector<uint8_t>& outJpeg);

} // namespace cs15
