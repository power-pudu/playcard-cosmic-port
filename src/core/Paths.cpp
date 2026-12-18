#include "core/Paths.h"

#include "assets/Iso9660.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

namespace cosmic {

std::optional<std::string> FindFileCaseInsensitive(const std::string& dir, const std::string& name) {
    std::error_code ec;
    if (dir.empty() || !fs::is_directory(dir, ec)) return std::nullopt;
    auto lower = [](std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        return s;
    };
    const std::string want = lower(name);
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        if (e.is_regular_file(ec) && lower(e.path().filename().string()) == want) return e.path().string();
    }
    return std::nullopt;
}

std::string Paths::UserDir() {
    if (const char* data = SDL_getenv("RECOMPLAUNCHER_DATA"); data && *data) {
        std::string dir = data;
        if (dir.back() != '/' && dir.back() != '\\') dir += '/';
        std::error_code ec;
        fs::create_directories(dir, ec);
        return dir;
    }
    std::string dir;
    if (char* pref = SDL_GetPrefPath("CosmicPort", "Cosmic")) {
        dir = pref;
        SDL_free(pref);
    }
    return dir;
}

namespace {
// True for the original 32-bit x86 COSMIC.EXE. On Windows this port is also
// called cosmic.exe, so a search of its own folder must not pick itself.
bool IsOriginalExe(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    uint8_t h[0x400] = {};
    f.read(reinterpret_cast<char*>(h), sizeof h);
    if (f.gcount() < 0x40 || h[0] != 'M' || h[1] != 'Z') return false;
    const uint32_t pe = uint32_t(h[0x3c]) | (uint32_t(h[0x3d]) << 8);
    return pe + 6 <= sizeof h && h[pe] == 'P' && h[pe + 1] == 'E' && h[pe + 4] == 0x4c && h[pe + 5] == 0x01;
}
} // namespace

Paths Paths::Discover(const std::string& configured) {
    Paths p;
    if (const char* b = SDL_GetBasePath()) p.baseDir = b;
    p.prefDir = UserDir();
    std::error_code ec;
    if (!configured.empty() && fs::is_regular_file(configured, ec)) p.gameIso = configured;
    std::vector<std::string> candidates;
    if (!configured.empty() && p.gameIso.empty()) candidates.push_back(configured);
    if (const char* env = std::getenv("COSMIC_DATA")) candidates.push_back(env);
    candidates.push_back("data");
    candidates.push_back(".");
    if (!p.baseDir.empty()) {
        candidates.push_back(p.baseDir + "data");
        candidates.push_back(p.baseDir);
    }
    if (!p.prefDir.empty()) candidates.push_back(p.prefDir + "data");

    for (const auto& dir : candidates) {
        if (!p.gameIso.empty()) break;
        if (auto exe = FindFileCaseInsensitive(dir, "cosmic.exe"); exe && IsOriginalExe(*exe)) {
            p.gameExe = *exe;
            p.introAvi = FindFileCaseInsensitive(dir, "intro.avi").value_or("");
            break;
        }
    }
    // Under RecompLauncher every mod lives in {data}/mods; otherwise the first of these.
    const char* launcherData = SDL_getenv("RECOMPLAUNCHER_DATA");
    std::vector<std::string> modDirs = {p.prefDir + "mods"};
    if (!(launcherData && *launcherData)) modDirs = {"mods", p.baseDir + "mods", p.prefDir + "mods"};
    for (const auto& dir : modDirs) {
        std::error_code ec;
        if (fs::is_directory(dir, ec)) { p.overrideDir = dir; break; }
    }
    return p;
}

bool Paths::LoadGameFiles(std::vector<uint8_t>& exe, std::vector<uint8_t>& intro, std::string* error) const {
    if (!gameIso.empty()) {
        auto e = assets::ReadIsoRootFile(gameIso, "COSMIC.EXE", error);
        if (!e) return false;
        exe = std::move(*e);
        intro = assets::ReadIsoRootFile(gameIso, "INTRO.AVI").value_or(std::vector<uint8_t>{});
        return true;
    }
    auto readAll = [](const std::string& path, std::vector<uint8_t>& out) {
        std::ifstream f(path, std::ios::binary);
        if (!f) return false;
        out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
        return true;
    };
    if (gameExe.empty() || !readAll(gameExe, exe)) {
        if (error) *error = "cannot read COSMIC.EXE";
        return false;
    }
    if (!introAvi.empty()) readAll(introAvi, intro);
    return true;
}

} // namespace cosmic
