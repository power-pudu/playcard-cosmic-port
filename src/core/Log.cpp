#include "core/Log.h"

#include <cstdio>
#include <mutex>

namespace cosmic {

namespace {
FILE* g_file = nullptr;
std::mutex g_mutex;
const char* Tag(LogLevel l) {
    switch (l) {
    case LogLevel::Debug: return "debug";
    case LogLevel::Info: return "info";
    case LogLevel::Warn: return "warn";
    default: return "error";
    }
}
} // namespace

void LogInit(const char* path) {
    std::lock_guard lock(g_mutex);
    if (path) g_file = std::fopen(path, "w");
}

void LogShutdown() {
    std::lock_guard lock(g_mutex);
    if (g_file) std::fclose(g_file);
    g_file = nullptr;
}

void Logf(LogLevel level, const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    std::lock_guard lock(g_mutex);
    std::fprintf(stderr, "[%s] %s\n", Tag(level), buf);
    if (g_file) {
        std::fprintf(g_file, "[%s] %s\n", Tag(level), buf);
        std::fflush(g_file);
    }
}

} // namespace cosmic
