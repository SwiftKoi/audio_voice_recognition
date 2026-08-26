#ifndef VOICECORE_ASR_PERSISTENTRECOGNIZER_H
#define VOICECORE_ASR_PERSISTENTRECOGNIZER_H

#include "VoiceCore.h"

#include "asr/ModelRegistry.h"

#include <filesystem>
#include <memory>
#include <mutex>
#include <string>

struct SherpaOnnxOfflineRecognizer;

namespace voicecore::asr
{

struct OfflineRecognizerDeleter
{
    void operator()(const SherpaOnnxOfflineRecognizer* value) const;
};

class PersistentRecognizer
{
public:
    bool Start(
        const ResolvedAsrProfile& profile,
        std::string& out_error);
    void Stop();
    [[nodiscard]] bool IsRunning() const;
    [[nodiscard]] VoiceAsrEncoder Encoder() const;
    [[nodiscard]] std::uint32_t ThreadCount() const;

private:
    void ResetLocked();
    [[nodiscard]] bool IsRunningLocked() const;

    mutable std::mutex mutex_;
    std::filesystem::path resolved_model_dir_;
    AsrModelDescriptor active_model_;
    std::unique_ptr<const SherpaOnnxOfflineRecognizer, OfflineRecognizerDeleter> recognizer_;
    bool is_running_ = false;
    VoiceAsrEncoder encoder_ = VOICE_ASR_ENCODER_AUTO;
    std::uint32_t thread_count_ = 1U;
};

} // namespace voicecore::asr

#endif
