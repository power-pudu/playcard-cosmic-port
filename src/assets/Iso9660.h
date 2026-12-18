#pragma once
// Reads a file from the root folder of an ISO 9660 CD image (2048-byte
// sectors), so the game can run straight from the original disc image
// (`Pocket Playcard Game #11 - Cosmic.iso`) without unpacking it.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cosmic::assets {

// `name` is matched case-insensitively and without the ";1" version suffix.
std::optional<std::vector<uint8_t>> ReadIsoRootFile(const std::string& isoPath, const std::string& name,
                                                    std::string* error = nullptr);

} // namespace cosmic::assets
