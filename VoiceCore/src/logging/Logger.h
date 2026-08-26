#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace voicecore::logging
{

enum class LogLevel
{
    Debug,
    Info,
    Warn,
    Error
};

void Configure(const std::string& path);
void Shutdown();
void Log(LogLevel level, const char* component, const std::string& message);
std::string CurrentTimestampLocal();

std::string TruncateForLog(std::string_view value, std::size_t max_chars = 200U);

inline void Debug(const char* component, const std::string& message)
{
    Log(LogLevel::Debug, component, message);
}

inline void Info(const char* component, const std::string& message)
{
    Log(LogLevel::Info, component, message);
}

inline void Warn(const char* component, const std::string& message)
{
    Log(LogLevel::Warn, component, message);
}

inline void Error(const char* component, const std::string& message)
{
    Log(LogLevel::Error, component, message);
}

} // namespace voicecore::logging
