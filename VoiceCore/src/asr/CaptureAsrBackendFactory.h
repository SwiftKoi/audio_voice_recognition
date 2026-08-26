#ifndef VOICECORE_ASR_CAPTUREASRBACKENDFACTORY_H
#define VOICECORE_ASR_CAPTUREASRBACKENDFACTORY_H

#include "asr/CaptureAsrBackend.h"
#include "asr/ModelRegistry.h"

#include <memory>

namespace voicecore::asr
{

std::unique_ptr<CaptureAsrBackend> CreateCaptureAsrBackend(
    const ResolvedAsrProfile& profile);

} // namespace voicecore::asr

#endif
