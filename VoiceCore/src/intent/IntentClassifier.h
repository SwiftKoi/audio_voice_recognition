#pragma once

#include "intent/IntentClassifierTypes.h"
#include "intent/IntentLabels.h"
#include "intent/OrtxTokenizerAdapter.h"

#include <filesystem>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "onnxruntime_cxx_api.h"

namespace voicecore::intent
{

class IntentClassifier
{
public:
    IntentClassifier();

    void SetConfig(const ClassifierConfig& config);
    [[nodiscard]] const ClassifierConfig& GetConfig() const;

    bool Process(const std::string& text, ClassifierResult& out_result, std::string& out_error);

private:
    bool EnsureResources(std::string& out_error);
    bool EnsureSession(std::string& out_error);
    bool EnsureSpecialTokenIds();

    [[nodiscard]] std::filesystem::path ResolveModelRoot() const;
    [[nodiscard]] std::filesystem::path ResolveReadablePath(const std::filesystem::path& path) const;
    [[nodiscard]] std::filesystem::path ResolveModelPath(ModelVariant& out_variant, std::string& out_error) const;

    static std::string Trim(const std::string& value);

    ClassifierConfig config_;
    bool session_dirty_ = true;
    bool labels_loaded_ = false;
    bool tokenizer_loaded_ = false;
    bool special_token_ids_loaded_ = false;
    std::int64_t cls_token_id_ = -1;
    std::int64_t sep_token_id_ = -1;
    std::int64_t pad_token_id_ = -1;
    ModelVariant active_model_variant_ = ModelVariant::Auto;

    std::unique_ptr<Ort::Session> session_;
    Ort::Env ort_env_;
    IntentLabels labels_;
    OrtxTokenizerAdapter tokenizer_;
};

} // namespace voicecore::intent
