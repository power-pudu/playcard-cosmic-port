#include "game/HiScore.h"

#include "core/Log.h"

#include <fstream>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace cosmic::game {

namespace {
int ImportRegistry() {
#ifdef _WIN32
    DWORD value = 0, size = sizeof value;
    for (HKEY root : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER}) {
        if (RegGetValueA(root, "SOFTWARE\\Cube\\Cosmic", "HiScore", RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS)
            return int(value);
    }
#endif
    return 0;
}
} // namespace

void HiScore::Init(const std::string& prefDir) {
    path_ = prefDir + "hiscore.txt";
    std::ifstream f(path_);
    if (f >> value_) return;
    value_ = ImportRegistry();
    if (value_ > 0) {
        LOG_INFO("imported original high score %d from the registry", value_);
        Submit(value_);
    }
}

void HiScore::Submit(int score) {
    if (score < value_) return;
    value_ = score;
    std::ofstream f(path_);
    if (f) f << value_ << "\n";
}

} // namespace cosmic::game
