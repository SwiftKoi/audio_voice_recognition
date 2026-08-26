#include "asr/ModelValidator.h"

#include <filesystem>

namespace
{

std::filesystem::path ResolveReadablePath(const std::filesystem::path& path)
{
    if (path.empty())
    {
        return {};
    }

    if (std::filesystem::exists(path))
    {
        return path;
    }

    if (path.is_absolute())
    {
        return {};
    }

    std::filesystem::path base = std::filesystem::current_path();
    for (std::size_t depth = 0U; depth < 6U; ++depth)
    {
        const std::filesystem::path candidate = base / path;
        if (std::filesystem::exists(candidate))
        {
            return candidate;
        }
        if (!base.has_parent_path())
        {
            break;
        }
        base = base.parent_path();
    }
    return {};
}

bool FileExistsInModelDir(
    const std::filesystem::path& model_dir,
    const std::string& relative_path)
{
    return !relative_path.empty() && std::filesystem::exists(model_dir / relative_path);
}

bool HasAnyExistingFile(
    const std::filesystem::path& model_dir,
    const std::string& primary,
    const std::string& fallback)
{
    return FileExistsInModelDir(model_dir, primary) ||
           FileExistsInModelDir(model_dir, fallback);
}

} // namespace

namespace voicecore::asr
{

bool ValidateModelFiles(const AsrModelDescriptor& model, std::string& out_error)
{
    out_error.clear();
    const std::filesystem::path model_dir = ResolveReadablePath(model.model_dir);
    if (model_dir.empty() || !std::filesystem::is_directory(model_dir))
    {
        out_error = "Model directory was not found: " + model.model_dir;
        return false;
    }

    switch (model.capture_backend)
    {
    case CaptureAsrBackendKind::SherpaOnlineTransducer:
        if (!FileExistsInModelDir(model_dir, model.files.tokens))
        {
            out_error = "Missing model file: " + model.files.tokens;
            return false;
        }
        if (!HasAnyExistingFile(
                model_dir,
                model.files.transducer_encoder_int8,
                model.files.transducer_encoder))
        {
            out_error = "Missing model encoder file for Sherpa transducer backend.";
            return false;
        }
        if (!HasAnyExistingFile(
                model_dir,
                model.files.transducer_decoder_int8,
                model.files.transducer_decoder))
        {
            out_error = "Missing model decoder file for Sherpa transducer backend.";
            return false;
        }
        if (!HasAnyExistingFile(
                model_dir,
                model.files.transducer_joiner_int8,
                model.files.transducer_joiner))
        {
            out_error = "Missing model joiner file for Sherpa transducer backend.";
            return false;
        }
        return true;
    case CaptureAsrBackendKind::VoskKaldi:
        if (!FileExistsInModelDir(model_dir, model.files.vosk_am_final_mdl))
        {
            out_error = "Missing model file: " + model.files.vosk_am_final_mdl;
            return false;
        }
        if (!FileExistsInModelDir(model_dir, model.files.vosk_graph_hclr_fst))
        {
            out_error = "Missing model file: " + model.files.vosk_graph_hclr_fst;
            return false;
        }
        if (!FileExistsInModelDir(model_dir, model.files.vosk_graph_gr_fst))
        {
            out_error = "Missing model file: " + model.files.vosk_graph_gr_fst;
            return false;
        }
        if (!FileExistsInModelDir(model_dir, model.files.vosk_conf_model_conf))
        {
            out_error = "Missing model file: " + model.files.vosk_conf_model_conf;
            return false;
        }
        return true;
    default:
        out_error = "Unsupported capture backend for model validation.";
        return false;
    }
}

} // namespace voicecore::asr
