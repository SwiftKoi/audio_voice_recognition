#include "asr/CaptureAsrBackendFactory.h"

#include "asr/SherpaStreamingAsrBackend.h"
#include "asr/VoskStreamingAsrBackend.h"

#include <memory>

namespace voicecore::asr
{

std::unique_ptr<CaptureAsrBackend> CreateCaptureAsrBackend(
    const ResolvedAsrProfile& profile)
{
    if (profile.model == nullptr)
    {
        return nullptr;
    }

    switch (profile.model->capture_backend)
    {
    case CaptureAsrBackendKind::SherpaOnlineTransducer:
        return std::make_unique<SherpaStreamingAsrBackend>();
    case CaptureAsrBackendKind::VoskKaldi:
        return std::make_unique<VoskStreamingAsrBackend>();
    default:
        return nullptr;
    }
}

} // namespace voicecore::asr
