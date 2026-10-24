#pragma once
// High-score persistence. The original stored a DWORD at
// HKEY_LOCAL_MACHINE\SOFTWARE\Cube\Cosmic\HiScore (FUN_0040C44E / 0040C517).
// The port keeps it in the user preference directory and, on Windows, imports
// an existing registry value the first time it runs.
#include <string>

namespace cosmic::game {

class HiScore {
public:
    void Init(const std::string& prefDir);
    int Get() const { return value_; }
    void Submit(int score); // keeps the maximum and saves it

private:
    std::string path_;
    int value_ = 0;
};

} // namespace cosmic::game
