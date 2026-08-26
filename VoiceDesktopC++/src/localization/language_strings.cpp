#include "localization/language_strings.h"

#include <cctype>
#include <fstream>
#include <unordered_map>

namespace Lang
{
const char* const kWindowClassName = "window.class_name";
const char* const kWindowTitle = "window.title";
const char* const kImGuiWindowTitle = "window.imgui_title";

const char* const kStatusIdle = "idle";
const char* const kStatusListening = "listening";
const char* const kStatusListeningAsrOnly = "listening_asr_only";
const char* const kStatusListeningSystemAudio = "listening_system_audio";
const char* const kStatusError = "error";
const char* const kStatusStopped = "stopped";
const char* const kStatusPaused = "paused";

const char* const kUiSubtitle = "ui.subtitle";
const char* const kUiConfigLabel = "ui.config_label";
const char* const kUiVoiceCoreDllLabel = "ui.voicecore_dll_label";
const char* const kUiNotLoaded = "ui.not_loaded";
const char* const kUiStartPipelineButton = "ui.start_pipeline_button";
const char* const kUiStartRecognitionOnlyButton = "ui.start_recognition_only_button";
const char* const kUiStartAudioRecognitionButton = "ui.start_audio_recognition_button";
const char* const kUiHomeTitle = "ui.home_title";
const char* const kUiVoiceRecognitionPageTitle = "ui.voice_recognition_page_title";
const char* const kUiAudioRecognitionPageTitle = "ui.audio_recognition_page_title";
const char* const kUiPipelinePageTitle = "ui.pipeline_page_title";
const char* const kUiBackButton = "ui.back_button";
const char* const kUiSendTo1CButton = "ui.send_to_1c_button";
const char* const kUiConfirmButton = "ui.confirm_button";
const char* const kUiDiscardButton = "ui.discard_button";
const char* const kUiStopButton = "ui.stop_button";
const char* const kUiPauseButton = "ui.pause_button";
const char* const kUiResumeButton = "ui.resume_button";
const char* const kUiSettingsButton = "ui.settings_button";
const char* const kUiSettingsWindowTitle = "ui.settings_window_title";
const char* const kUiSettingsStubLabel = "ui.settings_stub_label";
const char* const kUiAsrModelLabel = "ui.asr_model_label";
const char* const kUiAsrModelHint = "ui.asr_model_hint";
const char* const kUiAsrModelDefaultSuffix = "ui.asr_model_default_suffix";
const char* const kUiSwitchingAsrModel = "ui.switching_asr_model";
const char* const kUiPauseHotkeyLabel = "ui.pause_hotkey_label";
const char* const kUiPauseHotkeyHint = "ui.pause_hotkey_hint";
const char* const kUiSendTo1CHotkeyLabel = "ui.send_to_1c_hotkey_label";
const char* const kUiSendTo1CHotkeyHint = "ui.send_to_1c_hotkey_hint";
const char* const kUiHotkeysMustDifferHint = "ui.hotkeys_must_differ_hint";
const char* const kUiVadSectionLabel = "ui.vad_section_label";
const char* const kUiVadStartThresholdLabel = "ui.vad_start_threshold_label";
const char* const kUiVadStartThresholdHint = "ui.vad_start_threshold_hint";
const char* const kUiVadPrerollMsLabel = "ui.vad_preroll_ms_label";
const char* const kUiVadPrerollMsHint = "ui.vad_preroll_ms_hint";
const char* const kUiVadSilenceMsLabel = "ui.vad_silence_ms_label";
const char* const kUiVadSilenceMsHint = "ui.vad_silence_ms_hint";
const char* const kUiResetDefaultsButton = "ui.reset_defaults_button";
const char* const kUiStatusLabel = "ui.status_label";
const char* const kUiCollectedTextLabel = "ui.collected_text_label";
const char* const kUiClassifierResultLabel = "ui.classifier_result_label";
const char* const kUiIntentLabel = "ui.intent_label";
const char* const kUiActionLabel = "ui.action_label";
const char* const kUiConfidenceLabel = "ui.confidence_label";
const char* const kUiTokenCountLabel = "ui.token_count_label";
const char* const kUiModelVariantLabel = "ui.model_variant_label";
const char* const kUiClassifierSecondsLabel = "ui.classifier_seconds_label";
const char* const kUiProcessingSecondsLabel = "ui.processing_seconds_label";
const char* const kUiJsonParseFailedFormat = "ui.json_parse_failed_format";
const char* const kUiSlotsLabel = "ui.slots_label";
const char* const kUiNone = "ui.none";
const char* const kUiEmpty = "ui.empty";
const char* const kUiLastErrorLabel = "ui.last_error_label";
const char* const kUiNotAvailable = "ui.not_available";
const char* const kUiLanguageLabel = "ui.language_label";
const char* const kUiLanguageLoadErrorLabel = "ui.language_load_error_label";
const char* const kUiLoadingPleaseWait = "ui.loading_please_wait";
const char* const kUiLanguageNamePrefix = "ui.language_name_prefix";

const char* const kOperationResetCaptureCommandBoundary = "op.reset_capture_command_boundary";
const char* const kOperationSetAsrProfileCapture = "op.set_asr_profile_capture";
const char* const kOperationCaptureLagModeApply = "op.capture_lag_mode_apply";
const char* const kOperationSetIntentClassifierConfig = "op.set_intent_classifier_config";
const char* const kOperationClassifierWarmup = "op.classifier_warmup";
const char* const kOperationStartCapture = "op.start_capture";
const char* const kOperationProcessTextWithIntentClassifier = "op.process_text_with_intent_classifier";

const char* const kStatusErrorCorePrefix = "error.core_prefix";

const char* const kErrorVoiceCoreNotLoaded = "error.voicecore_not_loaded";
const char* const kErrorPipelineNotActive = "error.pipeline_not_active";
const char* const kErrorInternalSessionStringsMissing = "error.internal_session_strings_missing";
const char* const kErrorInitializeReturnedNull = "error.initialize_returned_null";
const char* const kErrorNoDecodedTextAvailable = "error.no_decoded_text_available";
const char* const kErrorConfirmUnavailableWithoutClassifier = "error.confirm_unavailable_without_classifier";
const char* const kErrorAsrModelDiscoveryFailed = "error.asr_model_discovery_failed";
const char* const kErrorAsrModelValidationFailed = "error.asr_model_validation_failed";
const char* const kErrorAsrModelNotAvailable = "error.asr_model_not_available";
const char* const kErrorAsrModelSwitchFailed = "error.asr_model_switch_failed";
const char* const kErrorAsrModelRollbackFailed = "error.asr_model_rollback_failed";

const char* const kClassifierWarmupText = "classifier.warmup_text";

const char* const kParserErrorPayloadNotObject = "parser.payload_not_object";
const char* const kParserErrorKeyParseFailed = "parser.key_parse_failed";
const char* const kParserErrorExpectedColon = "parser.expected_colon";
const char* const kParserErrorIntentNotString = "parser.intent_not_string";
const char* const kParserErrorActionNotString = "parser.action_not_string";
const char* const kParserErrorModelVariantNotString = "parser.model_variant_not_string";
const char* const kParserErrorConfidenceNotNumeric = "parser.confidence_not_numeric";
const char* const kParserErrorTokenCountNotUnsignedInteger = "parser.token_count_not_unsigned_integer";
const char* const kParserErrorSlotsInvalid = "parser.slots_invalid";
const char* const kParserErrorSkipUnsupportedFieldFailed = "parser.skip_unsupported_field_failed";
const char* const kParserErrorExpectedDelimiter = "parser.expected_delimiter";
const char* const kParserErrorUnexpectedEnd = "parser.unexpected_end";

const char* const kConfigFileName = "config.file_name";
const char* const kConfigCreatedPrefix = "config.created_prefix";
const char* const kConfigLoadedPrefix = "config.loaded_prefix";

const char* const kUnknownWindowsError = "system.unknown_windows_error";
const char* const kWindowsErrorPrefix = "system.windows_error_prefix";
const char* const kVoiceCoreMissingExports = "system.voicecore_missing_exports";
const char* const kLoadLibraryFailedPrefix = "system.load_library_failed_prefix";
const char* const kLoadLibraryFailedMiddle = "system.load_library_failed_middle";
const char* const kUnableToLoadVoiceCore = "system.unable_to_load_voicecore";

namespace
{
struct LanguageState
{
    std::filesystem::path app_directory;
    std::string current_code = "en";
    std::unordered_map<std::string, std::string> active;
    std::unordered_map<std::string, std::string> fallback_en;
};

LanguageState& State()
{
    static LanguageState state;
    return state;
}

const std::vector<std::string> kSupportedLanguageCodes = {"en", "ru"};

void SkipWs(const std::string& text, std::size_t& pos)
{
    while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos])) != 0)
    {
        ++pos;
    }
}

bool ParseJsonString(const std::string& text, std::size_t& pos, std::string& out_value)
{
    if (pos >= text.size() || text[pos] != '"')
    {
        return false;
    }
    ++pos;

    std::string value;
    while (pos < text.size())
    {
        const char ch = text[pos++];
        if (ch == '"')
        {
            out_value = std::move(value);
            return true;
        }
        if (ch == '\\')
        {
            if (pos >= text.size())
            {
                return false;
            }
            const char escaped = text[pos++];
            switch (escaped)
            {
            case '"':
            case '\\':
            case '/':
                value.push_back(escaped);
                break;
            case 'b':
                value.push_back('\b');
                break;
            case 'f':
                value.push_back('\f');
                break;
            case 'n':
                value.push_back('\n');
                break;
            case 'r':
                value.push_back('\r');
                break;
            case 't':
                value.push_back('\t');
                break;
            default:
                return false;
            }
            continue;
        }
        value.push_back(ch);
    }
    return false;
}

bool ParseFlatJsonObject(
    const std::string& json,
    std::unordered_map<std::string, std::string>& out_map,
    std::string& out_error)
{
    out_map.clear();
    std::size_t pos = 0U;
    if (json.size() >= 3U && static_cast<unsigned char>(json[0]) == 0xEFU &&
        static_cast<unsigned char>(json[1]) == 0xBBU && static_cast<unsigned char>(json[2]) == 0xBFU)
    {
        pos = 3U;
    }
    SkipWs(json, pos);
    if (pos >= json.size() || json[pos] != '{')
    {
        out_error = "language file is not a JSON object";
        return false;
    }
    ++pos;
    while (pos < json.size())
    {
        SkipWs(json, pos);
        if (pos < json.size() && json[pos] == '}')
        {
            return true;
        }
        std::string key;
        std::string value;
        if (!ParseJsonString(json, pos, key))
        {
            out_error = "failed to parse JSON key";
            return false;
        }
        SkipWs(json, pos);
        if (pos >= json.size() || json[pos] != ':')
        {
            out_error = "expected ':' after JSON key";
            return false;
        }
        ++pos;
        SkipWs(json, pos);
        if (!ParseJsonString(json, pos, value))
        {
            out_error = "JSON value must be a string";
            return false;
        }
        out_map[key] = value;
        SkipWs(json, pos);
        if (pos < json.size() && json[pos] == ',')
        {
            ++pos;
            continue;
        }
        if (pos < json.size() && json[pos] == '}')
        {
            return true;
        }
        out_error = "expected ',' or '}' after JSON pair";
        return false;
    }
    out_error = "unexpected end of JSON object";
    return false;
}

bool LoadLanguageFile(
    const std::filesystem::path& path,
    std::unordered_map<std::string, std::string>& out_map,
    std::string& out_error)
{
    std::ifstream input(path, std::ios::binary);
    if (!input.is_open())
    {
        out_error = "failed to open language file: " + path.string();
        return false;
    }

    std::string content((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    return ParseFlatJsonObject(content, out_map, out_error);
}

std::filesystem::path ResolveLanguageFilePath(
    const std::filesystem::path& app_directory,
    const std::string& language_code)
{
    const std::filesystem::path assets_path = app_directory / "assets" / "lang" / (language_code + ".json");
    if (std::filesystem::exists(assets_path))
    {
        return assets_path;
    }
    return app_directory / "lang" / (language_code + ".json");
}

std::string LookupWithFallback(const std::string& key)
{
    const LanguageState& state = State();
    const auto active = state.active.find(key);
    if (active != state.active.end())
    {
        return active->second;
    }
    const auto fallback = state.fallback_en.find(key);
    if (fallback != state.fallback_en.end())
    {
        return fallback->second;
    }
    return key;
}
} // namespace

bool Initialize(const std::filesystem::path& app_directory, std::string& out_error)
{
    LanguageState& state = State();
    state.app_directory = app_directory;

    std::unordered_map<std::string, std::string> en_map;
    if (!LoadLanguageFile(ResolveLanguageFilePath(app_directory, "en"), en_map, out_error))
    {
        return false;
    }
    state.fallback_en = en_map;
    std::unordered_map<std::string, std::string> ru_map;
    std::string ru_error;
    if (LoadLanguageFile(ResolveLanguageFilePath(app_directory, "ru"), ru_map, ru_error))
    {
        state.active = std::move(ru_map);
        state.current_code = "ru";
    }
    else
    {
        state.active = std::move(en_map);
        state.current_code = "en";
    }
    out_error.clear();
    return true;
}

bool SetLanguage(const std::string& language_code, std::string& out_error)
{
    LanguageState& state = State();
    std::unordered_map<std::string, std::string> lang_map;
    if (!LoadLanguageFile(ResolveLanguageFilePath(state.app_directory, language_code), lang_map, out_error))
    {
        return false;
    }
    state.active = std::move(lang_map);
    state.current_code = language_code;
    return true;
}

std::string Text(const char* key)
{
    return LookupWithFallback(key == nullptr ? std::string() : std::string(key));
}

std::string CurrentLanguageCode()
{
    return State().current_code;
}

const std::vector<std::string>& AvailableLanguageCodes()
{
    return kSupportedLanguageCodes;
}

std::vector<VocabularyEntry> DefaultVocabulary()
{
    return {
        {Text("vocab.1.phrase"), Text("vocab.1.action"), Text("vocab.1.display")},
        {Text("vocab.2.phrase"), Text("vocab.2.action"), Text("vocab.2.display")},
        {Text("vocab.3.phrase"), Text("vocab.3.action"), Text("vocab.3.display")}};
}
} // namespace Lang

