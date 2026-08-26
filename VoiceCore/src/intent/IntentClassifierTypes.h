#pragma once

#include <cstdint>
#include <map>
#include <string>

namespace voicecore::intent
{

enum class ModelVariant : std::uint8_t
{
    Auto = 0U,
    Int8 = 1U,
    Fp32 = 2U
};

enum class ExecutionMode : std::uint8_t
{
    Sequential = 0U,
    Parallel = 1U
};

enum class GraphOptimization : std::uint8_t
{
    Disable = 0U,
    Basic = 1U,
    Extended = 2U,
    All = 3U
};

struct ClassifierConfig
{
    std::uint32_t thread_count = 1U;
    std::uint32_t inter_op_thread_count = 1U;
    std::uint32_t max_length = 256U;
    ModelVariant model_variant = ModelVariant::Auto;
    ExecutionMode execution_mode = ExecutionMode::Sequential;
    bool enable_cpu_mem_arena = true;
    bool enable_mem_pattern = true;
    bool enable_spinning = false;
    GraphOptimization graph_optimization_level = GraphOptimization::All;
    std::string provider = "cpu";
};

struct ClassifierResult
{
    std::string intent;
    double confidence = 0.0;
    std::map<std::string, std::string> slots;
    std::size_t token_count = 0U;
    ModelVariant model_variant = ModelVariant::Auto;
};

} // namespace voicecore::intent
