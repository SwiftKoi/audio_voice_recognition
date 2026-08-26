#include "intent/OrtxTokenizerAdapter.h"

#include <dlfcn.h>
#include <filesystem>
#include <limits>
#include <mutex>
#include <sstream>

namespace voicecore::intent
{

namespace
{

struct OrtxApi
{
    using CreateTokenizerFn = decltype(&OrtxCreateTokenizer);
    using TokenizeFn = decltype(&OrtxTokenize);
    using TokenId2DArrayGetItemFn = decltype(&OrtxTokenId2DArrayGetItem);
    using Detokenize1DFn = decltype(&OrtxDetokenize1D);
    using StringArrayGetItemFn = decltype(&OrtxStringArrayGetItem);
    using ConvertTokenToIdFn = decltype(&OrtxConvertTokenToId);
    using DisposeFn = decltype(&OrtxDispose);
    using GetLastErrorMessageFn = decltype(&OrtxGetLastErrorMessage);

    bool loaded = false;
    void* module = nullptr;
    CreateTokenizerFn create_tokenizer = nullptr;
    TokenizeFn tokenize = nullptr;
    TokenId2DArrayGetItemFn token_id_2d_array_get_item = nullptr;
    Detokenize1DFn detokenize_1d = nullptr;
    StringArrayGetItemFn string_array_get_item = nullptr;
    ConvertTokenToIdFn convert_token_to_id = nullptr;
    DisposeFn dispose = nullptr;
    GetLastErrorMessageFn get_last_error_message = nullptr;
};

OrtxApi& GetOrtxApi()
{
    static OrtxApi api;
    static std::once_flag once;
    std::call_once(
        once,
        []()
        {
            Dl_info info{};
            if (dladdr(reinterpret_cast<void*>(&GetOrtxApi), &info) != 0 && info.dli_fname != nullptr)
            {
                std::filesystem::path module_dir = std::filesystem::path(info.dli_fname).parent_path();
                std::filesystem::path so_path = module_dir / "libortextensions.so";
                if (std::filesystem::exists(so_path))
                {
                    api.module = dlopen(so_path.c_str(), RTLD_LAZY | RTLD_LOCAL);
                }
            }

            if (api.module == nullptr)
            {
                api.module = dlopen("libortextensions.so", RTLD_LAZY | RTLD_LOCAL);
            }

            if (api.module == nullptr)
            {
                return;
            }

            api.create_tokenizer =
                reinterpret_cast<OrtxApi::CreateTokenizerFn>(dlsym(api.module, "OrtxCreateTokenizer"));
            api.tokenize =
                reinterpret_cast<OrtxApi::TokenizeFn>(dlsym(api.module, "OrtxTokenize"));
            api.token_id_2d_array_get_item =
                reinterpret_cast<OrtxApi::TokenId2DArrayGetItemFn>(
                    dlsym(api.module, "OrtxTokenId2DArrayGetItem"));
            api.detokenize_1d =
                reinterpret_cast<OrtxApi::Detokenize1DFn>(dlsym(api.module, "OrtxDetokenize1D"));
            api.string_array_get_item =
                reinterpret_cast<OrtxApi::StringArrayGetItemFn>(dlsym(api.module, "OrtxStringArrayGetItem"));
            api.convert_token_to_id =
                reinterpret_cast<OrtxApi::ConvertTokenToIdFn>(dlsym(api.module, "OrtxConvertTokenToId"));
            api.dispose =
                reinterpret_cast<OrtxApi::DisposeFn>(dlsym(api.module, "OrtxDispose"));
            api.get_last_error_message =
                reinterpret_cast<OrtxApi::GetLastErrorMessageFn>(
                    dlsym(api.module, "OrtxGetLastErrorMessage"));

            api.loaded =
                api.create_tokenizer != nullptr &&
                api.tokenize != nullptr &&
                api.token_id_2d_array_get_item != nullptr &&
                api.detokenize_1d != nullptr &&
                api.string_array_get_item != nullptr &&
                api.convert_token_to_id != nullptr &&
                api.dispose != nullptr;
        });

    return api;
}

std::string BuildOrtxError(const char* operation, const extError_t code)
{
    std::ostringstream stream;
    stream << operation << " failed with code " << static_cast<int>(code);
    const OrtxApi& api = GetOrtxApi();
    if (api.get_last_error_message == nullptr)
    {
        return stream.str();
    }

    const char* last_error = api.get_last_error_message();
    if (last_error != nullptr && last_error[0] != '\0')
    {
        stream << ": " << last_error;
    }
    return stream.str();
}

bool IsOk(const extError_t code)
{
    return code == kOrtxOK;
}

} // namespace

OrtxTokenizerAdapter::~OrtxTokenizerAdapter()
{
    Reset();
}

bool OrtxTokenizerAdapter::Load(const std::filesystem::path& tokenizer_path, std::string& out_error)
{
    out_error.clear();
    Reset();

    const OrtxApi& api = GetOrtxApi();
    if (!api.loaded)
    {
        out_error =
            "ONNX Runtime Extensions tokenizer C API exports were not found in ortextensions.dll. "
            "Rebuild/install extensions with Ortx* tokenizer exports enabled.";
        return false;
    }

    if (tokenizer_path.empty())
    {
        out_error = "Tokenizer path is empty.";
        return false;
    }

    OrtxTokenizer* tokenizer = nullptr;
    const extError_t status = api.create_tokenizer(&tokenizer, tokenizer_path.string().c_str());
    if (!IsOk(status) || tokenizer == nullptr)
    {
        out_error = BuildOrtxError("OrtxCreateTokenizer", status);
        return false;
    }

    tokenizer_ = tokenizer;
    return true;
}

bool OrtxTokenizerAdapter::Tokenize(
    const std::string& text,
    std::vector<std::int64_t>& out_token_ids,
    std::string& out_error) const
{
    out_token_ids.clear();
    out_error.clear();
    if (tokenizer_ == nullptr)
    {
        out_error = "Tokenizer is not initialized.";
        return false;
    }

    const OrtxApi& api = GetOrtxApi();
    if (!api.loaded)
    {
        out_error = "ONNX Runtime Extensions tokenizer C API is unavailable.";
        return false;
    }

    const char* input_text = text.c_str();
    OrtxTokenId2DArray* tokens_2d = nullptr;
    const extError_t tokenize_status = api.tokenize(
        tokenizer_,
        &input_text,
        1U,
        &tokens_2d);
    if (!IsOk(tokenize_status) || tokens_2d == nullptr)
    {
        out_error = BuildOrtxError("OrtxTokenize", tokenize_status);
        return false;
    }

    const extTokenId_t* token_row = nullptr;
    std::size_t token_row_length = 0U;
    const extError_t row_status = api.token_id_2d_array_get_item(tokens_2d, 0U, &token_row, &token_row_length);
    if (!IsOk(row_status) || token_row == nullptr)
    {
        auto* tokens_object = reinterpret_cast<OrtxObject*>(tokens_2d);
        api.dispose(&tokens_object);
        out_error = BuildOrtxError("OrtxTokenId2DArrayGetItem", row_status);
        return false;
    }

    out_token_ids.reserve(token_row_length);
    for (std::size_t index = 0U; index < token_row_length; ++index)
    {
        out_token_ids.push_back(static_cast<std::int64_t>(token_row[index]));
    }

    auto* tokens_object = reinterpret_cast<OrtxObject*>(tokens_2d);
    api.dispose(&tokens_object);
    return true;
}

bool OrtxTokenizerAdapter::Detokenize(
    const std::vector<std::int64_t>& token_ids,
    std::string& out_text,
    std::string& out_error) const
{
    out_text.clear();
    out_error.clear();
    if (tokenizer_ == nullptr)
    {
        out_error = "Tokenizer is not initialized.";
        return false;
    }

    const OrtxApi& api = GetOrtxApi();
    if (!api.loaded)
    {
        out_error = "ONNX Runtime Extensions tokenizer C API is unavailable.";
        return false;
    }
    if (token_ids.empty())
    {
        return true;
    }

    std::vector<extTokenId_t> converted_ids;
    converted_ids.reserve(token_ids.size());
    for (const std::int64_t token_id : token_ids)
    {
        if (token_id < 0 ||
            token_id > static_cast<std::int64_t>((std::numeric_limits<extTokenId_t>::max)()))
        {
            out_error = "Token ID is out of ORT Extensions token range.";
            return false;
        }
        converted_ids.push_back(static_cast<extTokenId_t>(token_id));
    }

    OrtxStringArray* output = nullptr;
    const extError_t detokenize_status = api.detokenize_1d(
        tokenizer_,
        converted_ids.data(),
        converted_ids.size(),
        &output);
    if (!IsOk(detokenize_status) || output == nullptr)
    {
        out_error = BuildOrtxError("OrtxDetokenize1D", detokenize_status);
        return false;
    }

    const char* item = nullptr;
    const extError_t item_status = api.string_array_get_item(output, 0U, &item);
    if (!IsOk(item_status))
    {
        auto* output_object = reinterpret_cast<OrtxObject*>(output);
        api.dispose(&output_object);
        out_error = BuildOrtxError("OrtxStringArrayGetItem", item_status);
        return false;
    }

    if (item != nullptr)
    {
        out_text = item;
    }
    auto* output_object = reinterpret_cast<OrtxObject*>(output);
    api.dispose(&output_object);
    return true;
}

bool OrtxTokenizerAdapter::ConvertTokenToId(
    const std::string& token,
    std::int64_t& out_id,
    std::string& out_error) const
{
    out_error.clear();
    out_id = -1;
    if (tokenizer_ == nullptr)
    {
        out_error = "Tokenizer is not initialized.";
        return false;
    }

    const OrtxApi& api = GetOrtxApi();
    if (!api.loaded)
    {
        out_error = "ONNX Runtime Extensions tokenizer C API is unavailable.";
        return false;
    }

    extTokenId_t token_id = 0U;
    const extError_t status = api.convert_token_to_id(
        tokenizer_,
        token.c_str(),
        &token_id);
    if (!IsOk(status))
    {
        out_error = BuildOrtxError("OrtxConvertTokenToId", status);
        return false;
    }

    out_id = static_cast<std::int64_t>(token_id);
    return true;
}

void OrtxTokenizerAdapter::Reset()
{
    if (tokenizer_ != nullptr)
    {
        OrtxApi& api = GetOrtxApi();
        if (api.dispose != nullptr)
        {
            auto* tokenizer_object = reinterpret_cast<OrtxObject*>(tokenizer_);
            api.dispose(&tokenizer_object);
        }
        tokenizer_ = nullptr;
    }
}

} // namespace voicecore::intent
