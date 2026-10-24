#pragma once
#include <optional>
#include <string>

namespace cosmic {

struct Paths {
    std::string baseDir;    // directory of the running executable
    std::string prefDir;    // per-user writable dir (config, saves, log)
    std::string gameExe;    // located COSMIC.EXE
    std::string introAvi;   // located INTRO.AVI (may be empty)
    std::string overrideDir;// mods / high-res texture packs

    // Search order for the original data: explicit setting, $COSMIC_DATA,
    // ./data, the executable's directory, the user dir.
    static Paths Discover(const std::string& configuredDataDir);
};

std::optional<std::string> FindFileCaseInsensitive(const std::string& dir, const std::string& name);

} // namespace cosmic
