#pragma once

#include "VoiceCore.h"

#include <string>

struct VoiceCoreApi
{
    void* module = nullptr;
    VoiceCoreHandle* (*initialize)(const VoiceConfig*, const VoiceCallbacks*) = nullptr;
    VoiceStatus (*start_capture)(VoiceCoreHandle*, const VoiceContext*, const VoiceVocabulary*) = nullptr;
    VoiceStatus (*stop_capture)(VoiceCoreHandle*) = nullptr;
    VoiceStatus (*pause_capture)(VoiceCoreHandle*) = nullptr;
    VoiceStatus (*resume_capture)(VoiceCoreHandle*) = nullptr;
    VoiceStatus (*reset_capture_command_boundary)(VoiceCoreHandle*) = nullptr;
    VoiceStatus (*set_asr_profile)(VoiceCoreHandle*, VoiceAsrProfileScope, const VoiceAsrProfile*) = nullptr;
    VoiceStatus (*set_capture_lagged_decoding)(VoiceCoreHandle*, uint8_t) = nullptr;
    VoiceStatus (*reset_capture_lagged_decoding_to_model_default)(VoiceCoreHandle*) = nullptr;
    VoiceStatus (*get_capture_lagged_decoding)(VoiceCoreHandle*, uint8_t*, uint8_t*) = nullptr;
    VoiceStatus (*list_asr_models)(VoiceCoreHandle*, const VoiceAsrModelInfo**, size_t*) = nullptr;
    void (*free_asr_model_list)(const VoiceAsrModelInfo*, size_t) = nullptr;
    VoiceStatus (*validate_asr_model)(VoiceCoreHandle*, const char*) = nullptr;
    const char* (*get_last_error_message)(VoiceCoreHandle*) = nullptr;
    VoiceStatus (*start_ai_session)(VoiceCoreHandle*, const VoiceAiConfig*) = nullptr;
    VoiceStatus (*stop_ai_session)(VoiceCoreHandle*) = nullptr;
    VoiceStatus (*is_ai_session_running)(VoiceCoreHandle*, uint8_t*) = nullptr;
    VoiceStatus (*set_intent_classifier_config)(VoiceCoreHandle*, const VoiceIntentClassifierConfig*) = nullptr;
    VoiceStatus (*process_text_with_intent_classifier)(VoiceCoreHandle*, const char*, const char**) = nullptr;
    VoiceStatus (*get_last_intent_classifier_processing_seconds)(VoiceCoreHandle*, double*) = nullptr;
    void (*free_recognized_text)(const char*) = nullptr;
    void (*shutdown)(VoiceCoreHandle*) = nullptr;
};

struct LoadVoiceCoreApiResult
{
    bool ok = false;
    VoiceCoreApi api;
    std::string dll_path;
    std::string error;
};

LoadVoiceCoreApiResult LoadVoiceCoreApi();
void UnloadVoiceCoreApi(VoiceCoreApi& api);
std::string VoiceStatusLabel(VoiceStatus status);
