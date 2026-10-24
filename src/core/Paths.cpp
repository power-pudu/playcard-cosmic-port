#include "core/Paths.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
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

Paths Paths::Discover(const std::string& configured) {
    Paths p;
    if (const char* b = SDL_GetBasePath()) p.baseDir = b;
    if (char* pref = SDL_GetPrefPath("CosmicPort", "Cosmic")) {
        p.prefDir = pref;
        SDL_free(pref);
    }
    std::vector<std::string> candidates;
    if (!configured.empty()) candidates.push_back(configured);
    if (const char* env = std::getenv("COSMIC_DATA")) candidates.push_back(env);
    candidates.push_back("data");
    candidates.push_back(".");
    if (!p.baseDir.empty()) {
        candidates.push_back(p.baseDir + "data");
        candidates.push_back(p.baseDir);
    }
    if (!p.prefDir.empty()) candidates.push_back(p.prefDir + "data");

    for (const auto& dir : candidates) {
        if (auto exe = FindFileCaseInsensitive(dir, "cosmic.exe")) {
            p.gameExe = *exe;
            p.introAvi = FindFileCaseInsensitive(dir, "intro.avi").value_or("");
            break;
        }
    }
    for (const auto& dir : {std::string("mods"), p.baseDir + "mods", p.prefDir + "mods"}) {
        std::error_code ec;
        if (fs::is_directory(dir, ec)) { p.overrideDir = dir; break; }
    }
    return p;
}

} // namespace cosmic
