#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace voicecore::capture
{

struct LaggedDecodeControllerState
{
    bool initialized = false;
    std::size_t min_batch_samples = 0U;
    std::size_t max_batch_samples = 0U;
    std::size_t adaptive_batch_samples = 0U;
    std::size_t soft_backlog_target_samples = 0U;
    std::size_t hard_backlog_cap_samples = 0U;
    double decode_ema_ms = 0.0;
    double rtf_ema = 0.0;
    std::uint64_t decode_calls = 0U;
    std::uint64_t partial_emit_interval_ms = 80U;
    std::chrono::steady_clock::time_point last_partial_emit_time{};
    bool has_last_partial_emit_time = false;
};

} // namespace voicecore::capture
