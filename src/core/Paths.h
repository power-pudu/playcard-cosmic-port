#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cosmic {

struct Paths {
    std::string baseDir;    // directory of the running executable
    std::string prefDir;    // per-user writable dir (config, saves, log, mods)
    std::string gameIso;    // the original CD image, when the game was given as one
    std::string gameExe;    // located COSMIC.EXE
    std::string introAvi;   // located INTRO.AVI (may be empty)
    std::string overrideDir;// mods / high-res texture packs

    // `game` is the disc image or the folder holding COSMIC.EXE, from --game or
    // the config. Without it the search order is $COSMIC_DATA, ./data, the
    // current directory, the executable's directory, then the user dir.
    static Paths Discover(const std::string& game);

    // Where everything the game writes goes, with a trailing separator:
    // $RECOMPLAUNCHER_DATA when RecompLauncher starts the game, otherwise the
    // per-user preference folder.
    static std::string UserDir();

    // Reads COSMIC.EXE (required) and INTRO.AVI (optional) from the disc image
    // or the folder found by Discover. Returns false with a reason.
    bool LoadGameFiles(std::vector<uint8_t>& exe, std::vector<uint8_t>& intro, std::string* error) const;
    std::string Describe() const { return gameIso.empty() ? gameExe : gameIso; }
};

std::optional<std::string> FindFileCaseInsensitive(const std::string& dir, const std::string& name);

} // namespace cosmic
