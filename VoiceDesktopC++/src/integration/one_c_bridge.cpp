#include "integration/one_c_bridge.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

namespace
{
std::string CurrentLocalTimestamp()
{
    struct timeval tv{};
    gettimeofday(&tv, nullptr);
    struct tm tm_info{};
    localtime_r(&tv.tv_sec, &tm_info);
    char buffer[64] = {};
    std::snprintf(
        buffer,
        sizeof(buffer),
        "%04d-%02d-%02d %02d:%02d:%02d.%03d",
        tm_info.tm_year + 1900,
        tm_info.tm_mon + 1,
        tm_info.tm_mday,
        tm_info.tm_hour,
        tm_info.tm_min,
        tm_info.tm_sec,
        static_cast<int>(tv.tv_usec / 1000));
    return buffer;
}

std::string ResolveSharedLogPath()
{
    std::filesystem::create_directories("/tmp/voice1c");
    return "/tmp/voice1c/voice1c_push.log";
}

void AppendSharedLog(const std::string& source, const std::string& message)
{
    const std::string path = ResolveSharedLogPath();
    std::ofstream file(path, std::ios::out | std::ios::app);
    if (file.is_open())
    {
        file << CurrentLocalTimestamp() << " [" << source << "] " << message << "\n";
    }
}

std::string NormalizeSocketPath(const std::string& pipe_name)
{
    std::string clean = pipe_name;
    const std::string prefix = "\\\\.\\pipe\\";
    if (clean.rfind(prefix, 0) == 0)
    {
        clean = clean.substr(prefix.size());
    }
    return "/tmp/" + clean + ".sock";
}

} // namespace

OneCBridge::OneCBridge(std::string pipe_name)
    : pipe_name_(std::move(pipe_name))
{
    AppendSharedLog("VoiceDesktop", "Инициализация канала push. Socket: " + NormalizeSocketPath(pipe_name_));
}

void OneCBridge::PublishLatest(std::string json_payload)
{
    AppendSharedLog(
        "VoiceDesktop",
        "Запрос на отправку в 1С. Размер payload: " + std::to_string(json_payload.size()) + " байт.");
    SendPayload(json_payload);
}

std::string OneCBridge::PipeName() const
{
    return pipe_name_;
}

bool OneCBridge::SendPayload(const std::string& json_payload) const
{
    const std::string sock_path = NormalizeSocketPath(pipe_name_);
    constexpr int max_attempts = 6;

    for (int attempt = 0; attempt < max_attempts; ++attempt)
    {
        AppendSharedLog(
            "VoiceDesktop",
            "Попытка #" + std::to_string(attempt + 1) + ": подключение к сокету 1C " + sock_path);

        const int sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (sock_fd < 0)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
            continue;
        }

        struct sockaddr_un addr{};
        addr.sun_family = AF_UNIX;
        std::strncpy(addr.sun_path, sock_path.c_str(), sizeof(addr.sun_path) - 1);

        if (connect(sock_fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0)
        {
            close(sock_fd);
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
            continue;
        }

        const std::string line = json_payload + "\n";
        const ssize_t written = write(sock_fd, line.data(), line.size());
        close(sock_fd);

        if (written == static_cast<ssize_t>(line.size()))
        {
            AppendSharedLog("VoiceDesktop", "Payload успешно отправлен в 1С сокет.");
            return true;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }

    AppendSharedLog("VoiceDesktop", "Отправка payload в 1С провалена после всех попыток.");
    return false;
}
