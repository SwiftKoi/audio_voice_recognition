#pragma once

#include "ortx_tokenizer.h"

#include <filesystem>
#include <cstdint>
#include <string>
#include <vector>

namespace voicecore::intent
{

class OrtxTokenizerAdapter
{
public:
    OrtxTokenizerAdapter() = default;
    OrtxTokenizerAdapter(const OrtxTokenizerAdapter&) = delete;
    OrtxTokenizerAdapter& operator=(const OrtxTokenizerAdapter&) = delete;
    OrtxTokenizerAdapter(OrtxTokenizerAdapter&&) = delete;
    OrtxTokenizerAdapter& operator=(OrtxTokenizerAdapter&&) = delete;
    ~OrtxTokenizerAdapter();

    bool Load(const std::filesystem::path& tokenizer_path, std::string& out_error);
    bool Tokenize(const std::string& text, std::vector<std::int64_t>& out_token_ids, std::string& out_error) const;
    bool Detokenize(const std::vector<std::int64_t>& token_ids, std::string& out_text, std::string& out_error) const;
    bool ConvertTokenToId(const std::string& token, std::int64_t& out_id, std::string& out_error) const;

private:
    void Reset();

    OrtxTokenizer* tokenizer_ = nullptr;
};

} // namespace voicecore::intent
