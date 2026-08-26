#include "integration/voicecore_api.h"
#include "localization/language_strings.h"

#include <dlfcn.h>
#include <cstring>
#include <filesystem>
#include <vector>

namespace
{
template <typename T>
T LoadSymbol(void* module, const char* name)
{
    void* raw = dlsym(module, name);
    T result = nullptr;
    static_assert(sizeof(result) == sizeof(raw), "Function pointer size mismatch");
    std::memcpy(&result, &raw, sizeof(raw));
    return result;
}

std::vector<std::string> SoCandidates()
{
    std::vector<std::string> candidates{
        "libVoiceCore.so",
        "./lib/libVoiceCore.so",
        "./libVoiceCore.so",
        "../VoiceCore/libVoiceCore.so"};

    std::error_code ec;
    const std::filesystem::path exe_symlink = "/proc/self/exe";
    if (std::filesystem::exists(exe_symlink, ec))
    {
        const std::filesystem::path exe_path = std::filesystem::read_symlink(exe_symlink, ec);
        if (!ec && !exe_path.empty())
        {
            const std::filesystem::path dir = exe_path.parent_path();
            candidates.push_back((dir / "libVoiceCore.so").string());
            candidates.push_back((dir / "lib" / "libVoiceCore.so").string());
            candidates.push_back((dir / ".." / "VoiceCore" / "libVoiceCore.so").string());
        }
    }

    return candidates;
}

bool LoadAllSymbols(VoiceCoreApi& api, std::string& error)
{
    api.initialize = LoadSymbol<decltype(api.initialize)>(api.module, "Initialize");
    api.start_capture = LoadSymbol<decltype(api.start_capture)>(api.module, "StartCapture");
    api.stop_capture = LoadSymbol<decltype(api.stop_capture)>(api.module, "StopCapture");
    api.pause_capture = LoadSymbol<decltype(api.pause_capture)>(api.module, "PauseCapture");
    api.resume_capture = LoadSymbol<decltype(api.resume_capture)>(api.module, "ResumeCapture");
    api.reset_capture_command_boundary =
        LoadSymbol<decltype(api.reset_capture_command_boundary)>(api.module, "ResetCaptureCommandBoundary");
    api.set_asr_profile = LoadSymbol<decltype(api.set_asr_profile)>(api.module, "SetAsrProfile");
    api.set_capture_lagged_decoding =
        LoadSymbol<decltype(api.set_capture_lagged_decoding)>(api.module, "SetCaptureLaggedDecoding");
    api.reset_capture_lagged_decoding_to_model_default =
        LoadSymbol<decltype(api.reset_capture_lagged_decoding_to_model_default)>(
            api.module,
            "ResetCaptureLaggedDecodingToModelDefault");
    api.get_capture_lagged_decoding =
        LoadSymbol<decltype(api.get_capture_lagged_decoding)>(api.module, "GetCaptureLaggedDecoding");
    api.list_asr_models = LoadSymbol<decltype(api.list_asr_models)>(api.module, "ListAsrModels");
    api.free_asr_model_list = LoadSymbol<decltype(api.free_asr_model_list)>(api.module, "FreeAsrModelList");
    api.validate_asr_model = LoadSymbol<decltype(api.validate_asr_model)>(api.module, "ValidateAsrModel");
    api.get_last_error_message =
        LoadSymbol<decltype(api.get_last_error_message)>(api.module, "GetLastErrorMessage");
    api.start_ai_session = LoadSymbol<decltype(api.start_ai_session)>(api.module, "StartAiSession");
    api.stop_ai_session = LoadSymbol<decltype(api.stop_ai_session)>(api.module, "StopAiSession");
    api.is_ai_session_running =
        LoadSymbol<decltype(api.is_ai_session_running)>(api.module, "IsAiSessionRunning");
    api.set_intent_classifier_config =
        LoadSymbol<decltype(api.set_intent_classifier_config)>(api.module, "SetIntentClassifierConfig");
    api.process_text_with_intent_classifier =
        LoadSymbol<decltype(api.process_text_with_intent_classifier)>(api.module, "ProcessTextWithIntentClassifier");
    api.get_last_intent_classifier_processing_seconds =
        LoadSymbol<decltype(api.get_last_intent_classifier_processing_seconds)>(
            api.module,
            "GetLastIntentClassifierProcessingSeconds");
    api.free_recognized_text = LoadSymbol<decltype(api.free_recognized_text)>(api.module, "FreeRecognizedText");
    api.shutdown = LoadSymbol<decltype(api.shutdown)>(api.module, "Shutdown");

    if (api.initialize == nullptr || api.start_capture == nullptr || api.stop_capture == nullptr ||
        api.pause_capture == nullptr || api.resume_capture == nullptr ||
        api.reset_capture_command_boundary == nullptr || api.set_asr_profile == nullptr ||
        api.set_capture_lagged_decoding == nullptr || api.reset_capture_lagged_decoding_to_model_default == nullptr ||
        api.get_capture_lagged_decoding == nullptr || api.list_asr_models == nullptr ||
        api.free_asr_model_list == nullptr || api.validate_asr_model == nullptr ||
        api.get_last_error_message == nullptr || api.start_ai_session == nullptr ||
        api.stop_ai_session == nullptr || api.is_ai_session_running == nullptr ||
        api.set_intent_classifier_config == nullptr || api.process_text_with_intent_classifier == nullptr ||
        api.get_last_intent_classifier_processing_seconds == nullptr || api.free_recognized_text == nullptr ||
        api.shutdown == nullptr)
    {
        error = Lang::Text(Lang::kVoiceCoreMissingExports);
        return false;
    }

    return true;
}
} // namespace

LoadVoiceCoreApiResult LoadVoiceCoreApi()
{
    LoadVoiceCoreApiResult result{};

    for (const std::string& candidate : SoCandidates())
    {
        dlerror();
        void* module = dlopen(candidate.c_str(), RTLD_NOW | RTLD_GLOBAL);
        if (module == nullptr)
        {
            const char* err_str = dlerror();
            result.error = Lang::Text(Lang::kLoadLibraryFailedPrefix) + candidate +
                           Lang::Text(Lang::kLoadLibraryFailedMiddle) + (err_str != nullptr ? err_str : "");
            continue;
        }

        VoiceCoreApi api{};
        api.module = module;
        std::string symbol_error;
        if (!LoadAllSymbols(api, symbol_error))
        {
            result.error = candidate + ": " + symbol_error;
            dlclose(module);
            continue;
        }

        result.ok = true;
        result.api = api;
        result.dll_path = candidate;
        result.error.clear();
        return result;
    }

    if (result.error.empty())
    {
        result.error = Lang::Text(Lang::kUnableToLoadVoiceCore);
    }
    return result;
}

void UnloadVoiceCoreApi(VoiceCoreApi& api)
{
    if (api.module != nullptr)
    {
        dlclose(api.module);
    }
    api = {};
}

std::string VoiceStatusLabel(const VoiceStatus status)
{
    switch (status)
    {
    case VOICE_STATUS_OK:
        return "OK";
    case VOICE_STATUS_INVALID_ARGUMENT:
        return "INVALID_ARGUMENT";
    case VOICE_STATUS_INVALID_STATE:
        return "INVALID_STATE";
    case VOICE_STATUS_NOT_IMPLEMENTED:
        return "NOT_IMPLEMENTED";
    case VOICE_STATUS_RUNTIME_ERROR:
        return "RUNTIME_ERROR";
    default:
        return "UNKNOWN";
    }
}
