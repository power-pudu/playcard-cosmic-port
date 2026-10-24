#pragma once
// Minimal, portable reader for the resource section (.rsrc) of a Win32 PE image.
// The original COSMIC.EXE stores every sprite (RT_BITMAP) and sound ("WAVE")
// inside its resource tree, so this is the primary asset source for the port.
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace cosmic::assets {

// Resource type key: either a numeric RT_* id or a named type such as "WAVE".
struct ResType {
    uint32_t id = 0;
    std::string name;
    static ResType Numeric(uint32_t v) { return {v, {}}; }
    static ResType Named(std::string n) { return {0, std::move(n)}; }
    auto operator<=>(const ResType&) const = default;
};

inline constexpr uint32_t RT_BITMAP = 2;
inline constexpr uint32_t RT_ICON = 3;

struct ResEntry {
    ResType type;
    uint32_t id = 0;       // numeric resource id (named ids are not used by Cosmic)
    uint32_t language = 0;
    uint32_t fileOffset = 0;
    uint32_t size = 0;
};

class PeResources {
public:
    // Loads and indexes the whole image. Returns false with an error message on failure.
    bool Open(const std::string& path, std::string* error = nullptr);
    bool OpenMemory(std::vector<uint8_t> image, std::string* error = nullptr);

    const std::vector<ResEntry>& Entries() const { return entries_; }
    std::optional<std::span<const uint8_t>> Find(const ResType& type, uint32_t id) const;
    std::span<const uint8_t> Data(const ResEntry& e) const;

    // Raw image access (used by tools to inspect code/data sections).
    const std::vector<uint8_t>& Image() const { return image_; }
    uint32_t TimeDateStamp() const { return timestamp_; }

private:
    struct Section { uint32_t va, vsize, rawOff, rawSize; };
    std::optional<uint32_t> RvaToOffset(uint32_t rva) const;
    bool Walk(uint32_t base, uint32_t dirOff, int level, ResEntry cur, std::string* error);

    std::vector<uint8_t> image_;
    std::vector<Section> sections_;
    std::vector<ResEntry> entries_;
    std::map<std::pair<ResType, uint32_t>, size_t> index_;
    uint32_t timestamp_ = 0;
};

} // namespace cosmic::assets
