#ifndef VOICECORE_UTILS_BASE64_H
#define VOICECORE_UTILS_BASE64_H

#include <cstdint>
#include <string>
#include <vector>

namespace voicecore::utils
{

std::string Base64Encode(const std::vector<std::uint8_t>& data);

bool Base64Decode(const std::string& encoded, std::vector<std::uint8_t>& decoded);

} // namespace voicecore::utils

#endif
