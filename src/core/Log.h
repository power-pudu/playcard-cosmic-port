#pragma once
#include <cstdarg>

namespace cosmic {

enum class LogLevel { Debug, Info, Warn, Error };

void LogInit(const char* filePath);
void LogShutdown();
void Logf(LogLevel level, const char* fmt, ...);

#define LOG_DEBUG(...) ::cosmic::Logf(::cosmic::LogLevel::Debug, __VA_ARGS__)
#define LOG_INFO(...) ::cosmic::Logf(::cosmic::LogLevel::Info, __VA_ARGS__)
#define LOG_WARN(...) ::cosmic::Logf(::cosmic::LogLevel::Warn, __VA_ARGS__)
#define LOG_ERROR(...) ::cosmic::Logf(::cosmic::LogLevel::Error, __VA_ARGS__)

} // namespace cosmic
