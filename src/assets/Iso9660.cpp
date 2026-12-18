#include "assets/Iso9660.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>

namespace cosmic::assets {

namespace {
constexpr uint32_t kSector = 2048;
uint32_t rd32(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }

std::string Upper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::toupper(c)); });
    return s;
}

bool ReadAt(std::ifstream& f, uint64_t offset, uint8_t* dst, size_t size) {
    f.seekg(std::streamoff(offset));
    f.read(reinterpret_cast<char*>(dst), std::streamsize(size));
    return size_t(f.gcount()) == size;
}

std::nullopt_t Fail(std::string* error, const char* msg) {
    if (error) *error = msg;
    return std::nullopt;
}
} // namespace

std::optional<std::vector<uint8_t>> ReadIsoRootFile(const std::string& isoPath, const std::string& name, std::string* error) {
    std::ifstream f(isoPath, std::ios::binary);
    if (!f) return Fail(error, "cannot open the disc image");

    // Primary volume descriptor at sector 16; the root directory record is at offset 156.
    uint8_t pvd[kSector];
    if (!ReadAt(f, 16ull * kSector, pvd, kSector) || pvd[0] != 1 || std::memcmp(pvd + 1, "CD001", 5) != 0)
        return Fail(error, "not an ISO 9660 disc image");
    const uint32_t rootLba = rd32(pvd + 156 + 2);
    const uint32_t rootSize = rd32(pvd + 156 + 10);
    if (rootSize == 0 || rootSize > 16u * 1024 * 1024) return Fail(error, "corrupt root folder");

    std::vector<uint8_t> dir(rootSize);
    if (!ReadAt(f, uint64_t(rootLba) * kSector, dir.data(), dir.size())) return Fail(error, "truncated disc image");

    const std::string want = Upper(name);
    for (size_t pos = 0; pos < dir.size();) {
        const uint8_t len = dir[pos];
        if (len == 0) { // records never cross a sector: skip the padding
            pos = (pos / kSector + 1) * kSector;
            continue;
        }
        if (pos + len > dir.size() || len < 34) break;
        const uint8_t* r = &dir[pos];
        std::string entry(reinterpret_cast<const char*>(r + 33), r[32]);
        if (auto semi = entry.find(';'); semi != std::string::npos) entry.resize(semi);
        if (!(r[25] & 2) && Upper(entry) == want) {
            const uint32_t lba = rd32(r + 2), size = rd32(r + 10);
            std::vector<uint8_t> out(size);
            if (!ReadAt(f, uint64_t(lba) * kSector, out.data(), out.size())) return Fail(error, "truncated disc image");
            return out;
        }
        pos += len;
    }
    if (error) *error = name + " is not on this disc image";
    return std::nullopt;
}

} // namespace cosmic::assets
