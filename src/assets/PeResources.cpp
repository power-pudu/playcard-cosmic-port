#include "assets/PeResources.h"

#include <cstring>
#include <fstream>

namespace cosmic::assets {

namespace {
uint16_t rd16(const std::vector<uint8_t>& d, size_t o) { return uint16_t(d[o] | (d[o + 1] << 8)); }
uint32_t rd32(const std::vector<uint8_t>& d, size_t o) {
    return uint32_t(d[o]) | (uint32_t(d[o + 1]) << 8) | (uint32_t(d[o + 2]) << 16) | (uint32_t(d[o + 3]) << 24);
}
bool fail(std::string* e, const char* msg) { if (e) *e = msg; return false; }
} // namespace

bool PeResources::Open(const std::string& path, std::string* error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return fail(error, "cannot open file");
    std::vector<uint8_t> buf((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return OpenMemory(std::move(buf), error);
}

bool PeResources::OpenMemory(std::vector<uint8_t> image, std::string* error) {
    image_ = std::move(image);
    sections_.clear(); entries_.clear(); index_.clear();
    const auto& d = image_;
    if (d.size() < 0x40 || d[0] != 'M' || d[1] != 'Z') return fail(error, "not an MZ executable");
    uint32_t pe = rd32(d, 0x3c);
    if (pe + 0xf8 > d.size() || std::memcmp(&d[pe], "PE\0\0", 4) != 0) return fail(error, "not a PE image");
    uint16_t nsec = rd16(d, pe + 6);
    timestamp_ = rd32(d, pe + 8);
    uint16_t optSize = rd16(d, pe + 20);
    size_t opt = pe + 24;
    if (rd16(d, opt) != 0x10b) return fail(error, "only PE32 images are supported");
    uint32_t numDirs = rd32(d, opt + 92);
    if (numDirs < 3) return fail(error, "image has no resource directory");
    uint32_t rsrcRva = rd32(d, opt + 96 + 2 * 8);
    size_t sec = opt + optSize;
    for (uint16_t i = 0; i < nsec; ++i, sec += 40) {
        if (sec + 40 > d.size()) return fail(error, "truncated section table");
        sections_.push_back({rd32(d, sec + 12), rd32(d, sec + 8), rd32(d, sec + 20), rd32(d, sec + 16)});
    }
    auto base = RvaToOffset(rsrcRva);
    if (!base) return fail(error, "resource directory outside image");
    if (!Walk(*base, 0, 0, {}, error)) return false;
    for (size_t i = 0; i < entries_.size(); ++i) index_.emplace(std::make_pair(entries_[i].type, entries_[i].id), i);
    return true;
}

std::optional<uint32_t> PeResources::RvaToOffset(uint32_t rva) const {
    for (const auto& s : sections_) {
        uint32_t span = s.vsize > s.rawSize ? s.vsize : s.rawSize;
        if (rva >= s.va && rva < s.va + span) return rva - s.va + s.rawOff;
    }
    return std::nullopt;
}

bool PeResources::Walk(uint32_t base, uint32_t dirOff, int level, ResEntry cur, std::string* error) {
    const auto& d = image_;
    size_t dir = size_t(base) + dirOff;
    if (dir + 16 > d.size() || level > 2) return fail(error, "corrupt resource directory");
    uint32_t count = uint32_t(rd16(d, dir + 12)) + rd16(d, dir + 14);
    for (uint32_t i = 0; i < count; ++i) {
        size_t e = dir + 16 + i * 8;
        if (e + 8 > d.size()) return fail(error, "corrupt resource entry");
        uint32_t nameField = rd32(d, e), offField = rd32(d, e + 4);
        ResEntry next = cur;
        if (level == 0) {
            if (nameField & 0x80000000u) {
                size_t s = size_t(base) + (nameField & 0x7fffffffu);
                uint16_t len = rd16(d, s);
                std::string n;
                for (uint16_t c = 0; c < len; ++c) n.push_back(char(rd16(d, s + 2 + c * 2) & 0x7f));
                next.type = ResType::Named(n);
            } else {
                next.type = ResType::Numeric(nameField);
            }
        } else if (level == 1) {
            next.id = nameField & 0x7fffffffu;
        } else {
            next.language = nameField;
        }
        if (offField & 0x80000000u) {
            if (!Walk(base, offField & 0x7fffffffu, level + 1, next, error)) return false;
        } else {
            size_t de = size_t(base) + offField;
            if (de + 16 > d.size()) return fail(error, "corrupt data entry");
            auto off = RvaToOffset(rd32(d, de));
            uint32_t size = rd32(d, de + 4);
            if (!off || size_t(*off) + size > d.size()) return fail(error, "resource data outside image");
            next.fileOffset = *off;
            next.size = size;
            entries_.push_back(next);
        }
    }
    return true;
}

std::optional<std::span<const uint8_t>> PeResources::Find(const ResType& type, uint32_t id) const {
    auto it = index_.find({type, id});
    if (it == index_.end()) return std::nullopt;
    return Data(entries_[it->second]);
}

std::span<const uint8_t> PeResources::Data(const ResEntry& e) const {
    return {image_.data() + e.fileOffset, e.size};
}

} // namespace cosmic::assets
