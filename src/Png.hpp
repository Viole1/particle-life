#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace gt {
// RGBA8 -> PNG (uncompressed, but dependency-free)
bool writePng(const std::string& path, int w, int h, const std::vector<uint8_t>& rgba);
}  // namespace gt
