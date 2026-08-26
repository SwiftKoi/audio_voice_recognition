#pragma once

#include <string>

class OneCBridge
{
public:
    explicit OneCBridge(std::string pipe_name = R"(\\.\pipe\voice1c.desktop.v1)");
    OneCBridge(const OneCBridge&) = delete;
    OneCBridge& operator=(const OneCBridge&) = delete;

    void PublishLatest(std::string json_payload);
    std::string PipeName() const;

private:
    bool SendPayload(const std::string& json_payload) const;

    std::string pipe_name_;
};
