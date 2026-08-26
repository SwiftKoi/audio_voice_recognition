#include "logging/Logger.h"

#include <chrono>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <thread>

namespace voicecore::logging
{

namespace
{

struct LoggerState
{
    std::mutex mutex;
    std::ofstream stream;
    std::string configured_path;
};

LoggerState& State()
{
    static LoggerState state;
    return state;
}

const char* LogLevelLabel(const LogLevel level)
{
    switch (level)
    {
    case LogLevel::Debug:
        return "DEBUG";
    case LogLevel::Info:
        return "INFO";
    case LogLevel::Warn:
        return "WARN";
    case LogLevel::Error:
        return "ERROR";
    default:
        return "INFO";
    }
}

std::string FormatTimestampLocal()
{
    const auto now = std::chrono::system_clock::now();
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
                                  now.time_since_epoch()) %
        1000;
    const std::time_t now_time = std::chrono::system_clock::to_time_t(now);

    std::tm local_tm{};
#if defined(_WIN32)
    localtime_s(&local_tm, &now_time);
#else
    localtime_r(&now_time, &local_tm);
#endif

    std::ostringstream stream;
    stream << std::put_time(&local_tm, "%Y-%m-%d %H:%M:%S")
           << '.'
           << std::setw(3)
           << std::setfill('0')
           << milliseconds.count();
    return stream.str();
}

std::uint64_t ThreadIdTag()
{
    return static_cast<std::uint64_t>(std::hash<std::thread::id>{}(std::this_thread::get_id()));
}

void WriteLineLocked(
    LoggerState& state,
    const LogLevel level,
    const char* component,
    const std::string& message)
{
    if (!state.stream.is_open())
    {
        return;
    }

    state.stream
        << FormatTimestampLocal()
        << " [tid=" << ThreadIdTag() << "]"
        << " [" << LogLevelLabel(level) << "]"
        << " [" << (component == nullptr ? "core" : component) << "] "
        << message
        << '\n';
    state.stream.flush();
}

} // namespace

std::string CurrentTimestampLocal()
{
    return FormatTimestampLocal();
}

void Configure(const std::string& path)
{
    LoggerState& state = State();
    std::lock_guard<std::mutex> lock(state.mutex);

    if (path.empty())
    {
        if (state.stream.is_open())
        {
            state.stream.close();
        }
        state.configured_path.clear();
        return;
    }

    if (state.stream.is_open() && state.configured_path == path)
    {
        return;
    }

    if (state.stream.is_open())
    {
        state.stream.close();
    }

    std::error_code directory_error;
    const std::filesystem::path log_path(path);
    const std::filesystem::path parent = log_path.parent_path();
    if (!parent.empty())
    {
        std::filesystem::create_directories(parent, directory_error);
    }

    state.stream.open(path, std::ios::out | std::ios::app);
    state.configured_path = path;
    if (!state.stream.is_open())
    {
        return;
    }

    WriteLineLocked(state, LogLevel::Info, "logger", "VoiceCore logger configured.");
}

void Shutdown()
{
    LoggerState& state = State();
    std::lock_guard<std::mutex> lock(state.mutex);
    if (state.stream.is_open())
    {
        WriteLineLocked(state, LogLevel::Info, "logger", "VoiceCore logger shutdown.");
        state.stream.close();
    }
    state.configured_path.clear();
}

void Log(const LogLevel level, const char* component, const std::string& message)
{
    LoggerState& state = State();
    std::lock_guard<std::mutex> lock(state.mutex);
    WriteLineLocked(state, level, component, message);
}

std::string TruncateForLog(const std::string_view value, const std::size_t max_chars)
{
    if (value.size() <= max_chars)
    {
        return std::string(value);
    }

    std::string truncated(value.substr(0U, max_chars));
    truncated += "...(truncated)";
    return truncated;
}

} // namespace voicecore::logging
