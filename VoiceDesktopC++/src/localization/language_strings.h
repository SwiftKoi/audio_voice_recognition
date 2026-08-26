#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Lang
{
extern const char* const kWindowClassName;
extern const char* const kWindowTitle;
extern const char* const kImGuiWindowTitle;

extern const char* const kStatusIdle;
extern const char* const kStatusListening;
extern const char* const kStatusListeningAsrOnly;
extern const char* const kStatusListeningSystemAudio;
extern const char* const kStatusError;
extern const char* const kStatusStopped;
extern const char* const kStatusPaused;

extern const char* const kUiSubtitle;
extern const char* const kUiConfigLabel;
extern const char* const kUiVoiceCoreDllLabel;
extern const char* const kUiNotLoaded;
extern const char* const kUiStartPipelineButton;
extern const char* const kUiStartRecognitionOnlyButton;
extern const char* const kUiStartAudioRecognitionButton;
extern const char* const kUiHomeTitle;
extern const char* const kUiVoiceRecognitionPageTitle;
extern const char* const kUiAudioRecognitionPageTitle;
extern const char* const kUiPipelinePageTitle;
extern const char* const kUiBackButton;
extern const char* const kUiSendTo1CButton;
extern const char* const kUiConfirmButton;
extern const char* const kUiDiscardButton;
extern const char* const kUiStopButton;
extern const char* const kUiPauseButton;
extern const char* const kUiResumeButton;
extern const char* const kUiSettingsButton;
extern const char* const kUiSettingsWindowTitle;
extern const char* const kUiSettingsStubLabel;
extern const char* const kUiAsrModelLabel;
extern const char* const kUiAsrModelHint;
extern const char* const kUiAsrModelDefaultSuffix;
extern const char* const kUiSwitchingAsrModel;
extern const char* const kUiPauseHotkeyLabel;
extern const char* const kUiPauseHotkeyHint;
extern const char* const kUiSendTo1CHotkeyLabel;
extern const char* const kUiSendTo1CHotkeyHint;
extern const char* const kUiHotkeysMustDifferHint;
extern const char* const kUiVadSectionLabel;
extern const char* const kUiVadStartThresholdLabel;
extern const char* const kUiVadStartThresholdHint;
extern const char* const kUiVadPrerollMsLabel;
extern const char* const kUiVadPrerollMsHint;
extern const char* const kUiVadSilenceMsLabel;
extern const char* const kUiVadSilenceMsHint;
extern const char* const kUiResetDefaultsButton;
extern const char* const kUiStatusLabel;
extern const char* const kUiCollectedTextLabel;
extern const char* const kUiClassifierResultLabel;
extern const char* const kUiIntentLabel;
extern const char* const kUiActionLabel;
extern const char* const kUiConfidenceLabel;
extern const char* const kUiTokenCountLabel;
extern const char* const kUiModelVariantLabel;
extern const char* const kUiClassifierSecondsLabel;
extern const char* const kUiProcessingSecondsLabel;
extern const char* const kUiJsonParseFailedFormat;
extern const char* const kUiSlotsLabel;
extern const char* const kUiNone;
extern const char* const kUiEmpty;
extern const char* const kUiLastErrorLabel;
extern const char* const kUiNotAvailable;
extern const char* const kUiLanguageLabel;
extern const char* const kUiLanguageLoadErrorLabel;
extern const char* const kUiLoadingPleaseWait;
extern const char* const kUiLanguageNamePrefix;

extern const char* const kOperationResetCaptureCommandBoundary;
extern const char* const kOperationSetAsrProfileCapture;
extern const char* const kOperationCaptureLagModeApply;
extern const char* const kOperationSetIntentClassifierConfig;
extern const char* const kOperationClassifierWarmup;
extern const char* const kOperationStartCapture;
extern const char* const kOperationProcessTextWithIntentClassifier;

extern const char* const kStatusErrorCorePrefix;

extern const char* const kErrorVoiceCoreNotLoaded;
extern const char* const kErrorPipelineNotActive;
extern const char* const kErrorInternalSessionStringsMissing;
extern const char* const kErrorInitializeReturnedNull;
extern const char* const kErrorNoDecodedTextAvailable;
extern const char* const kErrorConfirmUnavailableWithoutClassifier;
extern const char* const kErrorAsrModelDiscoveryFailed;
extern const char* const kErrorAsrModelValidationFailed;
extern const char* const kErrorAsrModelNotAvailable;
extern const char* const kErrorAsrModelSwitchFailed;
extern const char* const kErrorAsrModelRollbackFailed;

extern const char* const kClassifierWarmupText;

extern const char* const kParserErrorPayloadNotObject;
extern const char* const kParserErrorKeyParseFailed;
extern const char* const kParserErrorExpectedColon;
extern const char* const kParserErrorIntentNotString;
extern const char* const kParserErrorActionNotString;
extern const char* const kParserErrorModelVariantNotString;
extern const char* const kParserErrorConfidenceNotNumeric;
extern const char* const kParserErrorTokenCountNotUnsignedInteger;
extern const char* const kParserErrorSlotsInvalid;
extern const char* const kParserErrorSkipUnsupportedFieldFailed;
extern const char* const kParserErrorExpectedDelimiter;
extern const char* const kParserErrorUnexpectedEnd;

extern const char* const kConfigFileName;
extern const char* const kConfigCreatedPrefix;
extern const char* const kConfigLoadedPrefix;

extern const char* const kUnknownWindowsError;
extern const char* const kWindowsErrorPrefix;
extern const char* const kVoiceCoreMissingExports;
extern const char* const kLoadLibraryFailedPrefix;
extern const char* const kLoadLibraryFailedMiddle;
extern const char* const kUnableToLoadVoiceCore;

struct VocabularyEntry
{
    std::string phrase;
    std::string action;
    std::string display;
};

bool Initialize(const std::filesystem::path& app_directory, std::string& out_error);
bool SetLanguage(const std::string& language_code, std::string& out_error);
std::string Text(const char* key);
std::string CurrentLanguageCode();
const std::vector<std::string>& AvailableLanguageCodes();
std::vector<VocabularyEntry> DefaultVocabulary();
} // namespace Lang
