#ifndef VOICECORE_ASR_MODELREGISTRY_H
#define VOICECORE_ASR_MODELREGISTRY_H

#include "VoiceCore.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace voicecore::asr
{

enum class AsrModelFamily
{
    RnntOffline,
    OnlineTransducer
};

enum class CaptureAsrBackendKind
{
    SherpaOnlineTransducer,
    VoskKaldi
};

enum class AsrUseCase
{
    CaptureStreaming,
    PersistentRuntime
};

struct AsrModelCapabilities
{
    bool supports_capture_streaming = false;
    bool supports_persistent_runtime = false;
};

struct AsrModelDefaults
{
    VoiceAsrEncoder encoder = VOICE_ASR_ENCODER_AUTO;
    std::uint32_t thread_count = 1U;
    VoiceAsrDecodingMethod decoding_method = VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH;
    std::uint32_t max_active_paths = 8U;
    std::string provider = "cpu";
    bool enable_lagged_streaming = false;
};

struct AsrModelFiles
{
    // Common
    std::string tokens;

    // Online transducer
    std::string transducer_encoder_int8;
    std::string transducer_decoder_int8;
    std::string transducer_joiner_int8;
    std::string transducer_encoder;
    std::string transducer_decoder;
    std::string transducer_joiner;
    std::string transducer_bpe_vocab;

    // RNNT offline
    std::string rnnt_encoder_int8;
    std::string rnnt_encoder_fp32;
    std::string rnnt_decoder;
    std::string rnnt_joiner;
    std::string rnnt_tokens;

    // Vosk Kaldi
    std::string vosk_am_final_mdl;
    std::string vosk_graph_hclr_fst;
    std::string vosk_graph_gr_fst;
    std::string vosk_conf_model_conf;
    std::string vosk_ivector_final_ie;
};

struct AsrModelDescriptor
{
    std::string id;
    std::string display_name;
    std::string model_dir;
    bool is_default = false;
    AsrModelFamily family = AsrModelFamily::RnntOffline;
    CaptureAsrBackendKind capture_backend = CaptureAsrBackendKind::SherpaOnlineTransducer;
    std::uint32_t required_sample_rate_hz = 0U;
    std::uint16_t required_channels = 1U;
    std::uint16_t required_bits_per_sample = 16U;
    std::string preferred_extension = "wav";
    AsrModelCapabilities capabilities;
    AsrModelDefaults defaults;
    AsrModelFiles files;
};

struct AsrProfileOverrides
{
    std::optional<std::string> model_id;
    std::optional<VoiceAsrEncoder> encoder;
    std::optional<std::uint32_t> thread_count;
    std::optional<VoiceAsrDecodingMethod> decoding_method;
    std::optional<std::uint32_t> max_active_paths;
    std::optional<std::string> provider;
};

struct ResolvedAsrProfile
{
    const AsrModelDescriptor* model = nullptr;
    VoiceAsrEncoder encoder = VOICE_ASR_ENCODER_AUTO;
    std::uint32_t thread_count = 1U;
    VoiceAsrDecodingMethod decoding_method = VOICE_ASR_DECODING_METHOD_GREEDY_SEARCH;
    std::uint32_t max_active_paths = 8U;
    std::string provider = "cpu";
};

class ModelRegistry
{
public:
    ModelRegistry();

    const AsrModelDescriptor* FindById(std::string_view id) const;
    const AsrModelDescriptor* DefaultForUseCase(AsrUseCase use_case) const;
    const std::vector<AsrModelDescriptor>& List() const;

    bool ResolveProfile(
        AsrUseCase use_case,
        const AsrProfileOverrides& overrides,
        ResolvedAsrProfile& out_profile,
        std::string& out_error) const;

private:
    static bool SupportsUseCase(const AsrModelDescriptor& model, AsrUseCase use_case);
    std::vector<AsrModelDescriptor> models_;
};

} // namespace voicecore::asr

#endif
