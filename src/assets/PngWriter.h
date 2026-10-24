#pragma once
// Dependency-free PNG encoder (stored/uncompressed deflate) used by cosmic-extract.
#include <cstdint>
#include <string>
#include <vector>

namespace cosmic::assets {

// rgba: width*height pixels, bytes in R,G,B,A order.
std::vector<uint8_t> EncodePng(int width, int height, const std::vector<uint32_t>& rgba);
bool WriteFile(const std::string& path, const std::vector<uint8_t>& bytes);

} // namespace cosmic::assets
