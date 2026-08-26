#include "asr/ModelRegistry.h"

#include <limits>
#include <utility>

namespace voicecore::asr
{

namespace
{

bool IsValidEncoder(const VoiceAsrEncoder encoder)
{
    return encoder == VOICE_ASR_ENCODER_AUTO ||
           encoder == VOICE_ASR_ENCODER_INT8 ||
           encoder == VOICE_ASR_ENCODER_FP32;
}

bool IsValidDecodingMethod(const VoiceAsrDecodingMethod method)
{
    return method == VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH ||
           method == VOICE_ASR_DECODING_METHOD_MODIFIED_BEAM_SEARCH;
}

} // namespace

ModelRegistry::ModelRegistry()
{
    // Capability flags:
    //  - supports_capture_streaming: can be used by StartCapture realtime path.
    //  - supports_persistent_runtime: can be used by StartAsrRuntime persistent runtime.
    // Default tuning values are used when caller does not override profile fields.

    const AsrModelCapabilities vosk_small_ru_capabilities{
        true,  // capture streaming
        false  // persistent runtime
    };
    const AsrModelDefaults vosk_small_ru_defaults{
        VOICE_ASR_ENCODER_AUTO,                             // default encoder
        2U,                                                 // default threads
        VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH,           // default decoding method
        8U,                                                 // default max active paths
        "cpu",                                              // default provider
        false                                               // lagged streaming decode
    };
    AsrModelFiles vosk_small_ru_files;
    vosk_small_ru_files.vosk_am_final_mdl = "am/final.mdl";
    vosk_small_ru_files.vosk_graph_hclr_fst = "graph/HCLr.fst";
    vosk_small_ru_files.vosk_graph_gr_fst = "graph/Gr.fst";
    vosk_small_ru_files.vosk_conf_model_conf = "conf/model.conf";
    vosk_small_ru_files.vosk_ivector_final_ie = "ivector/final.ie";
    models_.push_back(AsrModelDescriptor{
        "vosk-model-small-ru-0.22",
        "Vosk Model Small RU 0.22",
        "assets/models/vosk-model-small-ru-0.22",
        false,
        AsrModelFamily::RnntOffline,
        CaptureAsrBackendKind::VoskKaldi,
        16000U,
        1U,
        16U,
        "wav",
        vosk_small_ru_capabilities,
        vosk_small_ru_defaults,
        vosk_small_ru_files});

    const AsrModelCapabilities vosk_small_en_us_capabilities{
        true,  // capture streaming
        false  // persistent runtime
    };
    const AsrModelDefaults vosk_small_en_us_defaults{
        VOICE_ASR_ENCODER_AUTO,                             // default encoder
        2U,                                                 // default threads
        VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH,           // default decoding method
        8U,                                                 // default max active paths
        "cpu",                                              // default provider
        false                                               // lagged streaming decode
    };
    AsrModelFiles vosk_small_en_us_files;
    vosk_small_en_us_files.vosk_am_final_mdl = "am/final.mdl";
    vosk_small_en_us_files.vosk_graph_hclr_fst = "graph/HCLr.fst";
    vosk_small_en_us_files.vosk_graph_gr_fst = "graph/Gr.fst";
    vosk_small_en_us_files.vosk_conf_model_conf = "conf/model.conf";
    vosk_small_en_us_files.vosk_ivector_final_ie = "ivector/final.ie";
    models_.push_back(AsrModelDescriptor{
        "vosk-model-small-en-us-0.15",
        "Vosk Model Small EN-US 0.15",
        "assets/models/vosk-model-small-en-us-0.15",
        false,
        AsrModelFamily::RnntOffline,
        CaptureAsrBackendKind::VoskKaldi,
        16000U,
        1U,
        16U,
        "wav",
        vosk_small_en_us_capabilities,
        vosk_small_en_us_defaults,
        vosk_small_en_us_files});

    const AsrModelCapabilities vosk_small_pl_capabilities{
        true,  // capture streaming
        false  // persistent runtime
    };
    const AsrModelDefaults vosk_small_pl_defaults{
        VOICE_ASR_ENCODER_AUTO,                             // default encoder
        2U,                                                 // default threads
        VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH,           // default decoding method
        8U,                                                 // default max active paths
        "cpu",                                              // default provider
        false                                               // lagged streaming decode
    };
    AsrModelFiles vosk_small_pl_files;
    vosk_small_pl_files.vosk_am_final_mdl = "am/final.mdl";
    vosk_small_pl_files.vosk_graph_hclr_fst = "graph/HCLr.fst";
    vosk_small_pl_files.vosk_graph_gr_fst = "graph/Gr.fst";
    vosk_small_pl_files.vosk_conf_model_conf = "conf/model.conf";
    vosk_small_pl_files.vosk_ivector_final_ie = "ivector/final.ie";
    models_.push_back(AsrModelDescriptor{
        "vosk-model-small-pl-0.22",
        "Vosk Model Small PL 0.22",
        "assets/models/vosk-model-small-pl-0.22",
        false,
        AsrModelFamily::RnntOffline,
        CaptureAsrBackendKind::VoskKaldi,
        16000U,
        1U,
        16U,
        "wav",
        vosk_small_pl_capabilities,
        vosk_small_pl_defaults,
        vosk_small_pl_files});
}

const AsrModelDescriptor* ModelRegistry::FindById(const std::string_view id) const
{
    if (id.empty())
    {
        return nullptr;
    }

    for (const AsrModelDescriptor& model : models_)
    {
        if (model.id == id)
        {
            return &model;
        }
    }

    return nullptr;
}

const AsrModelDescriptor* ModelRegistry::DefaultForUseCase(const AsrUseCase use_case) const
{
    for (const AsrModelDescriptor& model : models_)
    {
        if (model.is_default && SupportsUseCase(model, use_case))
        {
            return &model;
        }
    }

    for (const AsrModelDescriptor& model : models_)
    {
        if (SupportsUseCase(model, use_case))
        {
            return &model;
        }
    }

    return nullptr;
}

const std::vector<AsrModelDescriptor>& ModelRegistry::List() const
{
    return models_;
}

bool ModelRegistry::ResolveProfile(
    const AsrUseCase use_case,
    const AsrProfileOverrides& overrides,
    ResolvedAsrProfile& out_profile,
    std::string& out_error) const
{
    out_error.clear();
    out_profile = {};

    const AsrModelDescriptor* model = nullptr;
    if (overrides.model_id.has_value())
    {
        model = FindById(*overrides.model_id);
        if (model == nullptr)
        {
            out_error = "Unknown ASR model id: " + *overrides.model_id;
            return false;
        }
    }
    else
    {
        model = DefaultForUseCase(use_case);
        if (model == nullptr)
        {
            out_error = "No default ASR model is registered for requested use-case.";
            return false;
        }
    }

    if (!SupportsUseCase(*model, use_case))
    {
        out_error = "ASR model is not compatible with requested use-case: " + model->id;
        return false;
    }

    out_profile.model = model;
    out_profile.encoder = overrides.encoder.value_or(model->defaults.encoder);
    out_profile.thread_count = overrides.thread_count.value_or(model->defaults.thread_count);
    out_profile.decoding_method =
        overrides.decoding_method.value_or(model->defaults.decoding_method);
    out_profile.max_active_paths =
        overrides.max_active_paths.value_or(model->defaults.max_active_paths);
    out_profile.provider = overrides.provider.value_or(model->defaults.provider);

    if (!IsValidEncoder(out_profile.encoder))
    {
        out_error = "Invalid ASR encoder value.";
        return false;
    }

    if (out_profile.thread_count == 0U)
    {
        out_error = "ASR thread count must be greater than zero.";
        return false;
    }
    if (out_profile.thread_count > static_cast<std::uint32_t>(std::numeric_limits<int32_t>::max()))
    {
        out_error = "ASR thread count is too large.";
        return false;
    }

    if (!IsValidDecodingMethod(out_profile.decoding_method))
    {
        out_error = "Invalid ASR decoding method.";
        return false;
    }

    if (out_profile.max_active_paths == 0U)
    {
        out_error = "ASR max active paths must be greater than zero.";
        return false;
    }
    if (out_profile.max_active_paths > static_cast<std::uint32_t>(std::numeric_limits<int32_t>::max()))
    {
        out_error = "ASR max active paths is too large.";
        return false;
    }

    if (out_profile.provider.empty())
    {
        out_profile.provider = "cpu";
    }

    return true;
}

bool ModelRegistry::SupportsUseCase(const AsrModelDescriptor& model, const AsrUseCase use_case)
{
    switch (use_case)
    {
    case AsrUseCase::CaptureStreaming:
        return model.capabilities.supports_capture_streaming;
    case AsrUseCase::PersistentRuntime:
        return model.capabilities.supports_persistent_runtime;
    default:
        return false;
    }
}

} // namespace voicecore::asr
