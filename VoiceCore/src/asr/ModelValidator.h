#pragma once

#include "asr/ModelRegistry.h"

#include <string>

namespace voicecore::asr
{

[[nodiscard]] bool ValidateModelFiles(
    const AsrModelDescriptor& model,
    std::string& out_error);

} // namespace voicecore::asr
