cmake_minimum_required(VERSION 3.20)

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

project(VoiceCore VERSION 0.1.0 LANGUAGES CXX)

include(FetchContent)
include(CTest)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

set(FETCHCONTENT_QUIET OFF)

set(SHERPA_ONNX_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sherpa-onnx-linux-x64)
set(SHERPA_ONNX_INCLUDE_DIR ${SHERPA_ONNX_ROOT}/include)
set(SHERPA_ONNX_C_API_LIB ${SHERPA_ONNX_ROOT}/lib/libsherpa-onnx-c-api.so)

set(ONNXRUNTIME_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/third_party/onnxruntime)
set(ONNXRUNTIME_INCLUDE_DIR ${ONNXRUNTIME_ROOT}/include)
set(ONNXRUNTIME_LIB ${ONNXRUNTIME_ROOT}/lib/libonnxruntime.so)
file(GLOB ONNXRUNTIME_RUNTIME_LIBS "${ONNXRUNTIME_ROOT}/lib/libonnxruntime.so*")

set(VOSK_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/third_party/vosk-linux-x64)
set(VOSK_LIB ${VOSK_ROOT}/lib/libvosk.so)

set(ORT_EXTENSIONS_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/third_party/onnxruntime-extensions)
set(ORT_EXTENSIONS_INCLUDE_DIR ${ORT_EXTENSIONS_ROOT}/include)
set(ORT_EXTENSIONS_LIB ${ORT_EXTENSIONS_ROOT}/linux-x64/lib/libortextensions.so)

function(assert_required_file file_path)
    if(NOT EXISTS "${file_path}")
        message(FATAL_ERROR "Missing required file: ${file_path}")
    endif()
endfunction()

assert_required_file("${SHERPA_ONNX_C_API_LIB}")
assert_required_file("${ONNXRUNTIME_LIB}")
assert_required_file("${ORT_EXTENSIONS_LIB}")
assert_required_file("${VOSK_LIB}")

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
)

set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(nlohmann_json googletest)

find_package(ALSA REQUIRED)
find_package(CURL REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PULSE REQUIRED IMPORTED_TARGET libpulse libpulse-simple)

add_library(VoiceCore SHARED
    src/ai/AiClient.cpp
    src/ai/AiSession.cpp
    src/api/VoiceCoreAiApi.cpp
    src/api/VoiceCoreApi.cpp
    src/api/VoiceCoreIntentApi.cpp
    src/api/VoiceCoreModelsApi.cpp
    src/api/VoiceCoreResultApi.cpp
    src/asr/CaptureAsrBackendFactory.cpp
    src/asr/ModelValidator.cpp
    src/asr/ModelRegistry.cpp
    src/asr/PersistentRecognizer.cpp
    src/asr/SherpaStreamingAsrBackend.cpp
    src/asr/StreamingRecognizer.cpp
    src/asr/VoskStreamingAsrBackend.cpp
    src/audio/AudioCapture.cpp
    src/audio/AudioBuffer.cpp
    src/audio/AudioFileSource.cpp
    src/audio/PreparedAudio.cpp
    src/audio/SystemAudioCapture.cpp
    src/core/VoiceCoreState.cpp
    src/core/VoiceCoreImpl.cpp
    src/encoding/AudioEncoder.cpp
    src/intent/IntentClassifier.cpp
    src/intent/IntentLabels.cpp
    src/intent/IntentRuntime.cpp
    src/intent/OrtxTokenizerAdapter.cpp
    src/logging/Logger.cpp
    src/request/RequestBuilder.cpp
    src/response/ResponseParser.cpp
    src/capture/CaptureLoop.cpp
    src/capture/ProcessingLoop.cpp
    src/capture/SegmentProcessor.cpp
    src/transport/MockTransport.cpp
    src/utils/Base64.cpp
    src/vad/VadProcessor.cpp
)

target_compile_features(VoiceCore PUBLIC cxx_std_17)
target_compile_definitions(VoiceCore PRIVATE VOICECORE_BUILD)
target_include_directories(VoiceCore
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${ONNXRUNTIME_INCLUDE_DIR}
        ${SHERPA_ONNX_INCLUDE_DIR}
        ${VOSK_ROOT}/include
        ${VOSK_ROOT}
        ${ORT_EXTENSIONS_INCLUDE_DIR}
        ${ALSA_INCLUDE_DIRS}
        ${CURL_INCLUDE_DIRS}
)
target_link_libraries(VoiceCore
    PUBLIC
        nlohmann_json::nlohmann_json
    PRIVATE
        ${ONNXRUNTIME_LIB}
        ${SHERPA_ONNX_C_API_LIB}
        ${ORT_EXTENSIONS_LIB}
        ${VOSK_LIB}
        ${ALSA_LIBRARIES}
        ${CURL_LIBRARIES}
        ${CMAKE_DL_LIBS}
        PkgConfig::PULSE
        pthread
)

set_target_properties(VoiceCore PROPERTIES
    BUILD_RPATH "\$ORIGIN"
    INSTALL_RPATH "\$ORIGIN"
)

add_custom_command(TARGET VoiceCore POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${SHERPA_ONNX_C_API_LIB}
        ${ONNXRUNTIME_RUNTIME_LIBS}
        ${ORT_EXTENSIONS_LIB}
        ${VOSK_LIB}
        $<TARGET_FILE_DIR:VoiceCore>
)

add_executable(VoiceCoreTests
    src/audio/AudioBuffer.cpp
    src/audio/AudioFileSource.cpp
    src/encoding/AudioEncoder.cpp
    src/request/RequestBuilder.cpp
    src/response/ResponseParser.cpp
    src/transport/MockTransport.cpp
    src/utils/Base64.cpp
    src/vad/VadProcessor.cpp
)

target_compile_features(VoiceCoreTests PRIVATE cxx_std_17)
target_include_directories(VoiceCoreTests
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SHERPA_ONNX_INCLUDE_DIR}
)
target_link_libraries(VoiceCoreTests
    PRIVATE
        VoiceCore
        ${SHERPA_ONNX_C_API_LIB}
        GTest::gtest_main
        pthread
)

include(GoogleTest)
gtest_discover_tests(VoiceCoreTests)

install(TARGETS VoiceCore
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION lib
)

install(FILES
    ${SHERPA_ONNX_C_API_LIB}
    ${ONNXRUNTIME_RUNTIME_LIBS}
    ${ORT_EXTENSIONS_LIB}
    ${VOSK_LIB}
    DESTINATION lib
)

set(VOICECORE_REQUIRED_MODEL_FILES
    models/silero_vad/silero_vad.onnx
    models/intent-classifier-ru/model_int8.onnx
    models/intent-classifier-ru/labels.json
    models/intent-classifier-ru/tokenizer/tokenizer.json
    models/intent-classifier-ru/tokenizer/tokenizer_config.json
    models/vosk-model-small-ru-0.22/am/final.mdl
    models/vosk-model-small-ru-0.22/conf/model.conf
    models/vosk-model-small-ru-0.22/conf/mfcc.conf
    models/vosk-model-small-ru-0.22/graph/HCLr.fst
    models/vosk-model-small-ru-0.22/graph/Gr.fst
    models/vosk-model-small-ru-0.22/graph/disambig_tid.int
    models/vosk-model-small-ru-0.22/graph/phones/word_boundary.int
    models/vosk-model-small-ru-0.22/ivector/final.dubm
    models/vosk-model-small-ru-0.22/ivector/final.ie
    models/vosk-model-small-ru-0.22/ivector/final.mat
    models/vosk-model-small-ru-0.22/ivector/global_cmvn.stats
    models/vosk-model-small-ru-0.22/ivector/online_cmvn.conf
    models/vosk-model-small-ru-0.22/ivector/splice.conf
    models/vosk-model-small-ru-0.22/README
    models/vosk-model-small-en-us-0.15/am/final.mdl
    models/vosk-model-small-en-us-0.15/conf/model.conf
    models/vosk-model-small-en-us-0.15/conf/mfcc.conf
    models/vosk-model-small-en-us-0.15/graph/HCLr.fst
    models/vosk-model-small-en-us-0.15/graph/Gr.fst
    models/vosk-model-small-en-us-0.15/graph/disambig_tid.int
    models/vosk-model-small-en-us-0.15/graph/phones/word_boundary.int
    models/vosk-model-small-en-us-0.15/ivector/final.dubm
    models/vosk-model-small-en-us-0.15/ivector/final.ie
    models/vosk-model-small-en-us-0.15/ivector/final.mat
    models/vosk-model-small-en-us-0.15/ivector/global_cmvn.stats
    models/vosk-model-small-en-us-0.15/ivector/online_cmvn.conf
    models/vosk-model-small-en-us-0.15/ivector/splice.conf
    models/vosk-model-small-en-us-0.15/README
    models/vosk-model-small-pl-0.22/am/final.mdl
    models/vosk-model-small-pl-0.22/conf/model.conf
    models/vosk-model-small-pl-0.22/conf/mfcc.conf
    models/vosk-model-small-pl-0.22/graph/HCLr.fst
    models/vosk-model-small-pl-0.22/graph/Gr.fst
    models/vosk-model-small-pl-0.22/graph/disambig_tid.int
    models/vosk-model-small-pl-0.22/graph/phones/word_boundary.int
    models/vosk-model-small-pl-0.22/ivector/final.dubm
    models/vosk-model-small-pl-0.22/ivector/final.ie
    models/vosk-model-small-pl-0.22/ivector/final.mat
    models/vosk-model-small-pl-0.22/ivector/global_cmvn.stats
    models/vosk-model-small-pl-0.22/ivector/online_cmvn.conf
    models/vosk-model-small-pl-0.22/ivector/splice.conf
    models/vosk-model-small-pl-0.22/README
)

foreach(model_file IN LISTS VOICECORE_REQUIRED_MODEL_FILES)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${model_file}")
        message(FATAL_ERROR "Missing required model asset: ${CMAKE_CURRENT_SOURCE_DIR}/${model_file}")
    endif()
    get_filename_component(model_dir "${model_file}" DIRECTORY)
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/${model_file}" DESTINATION "assets/${model_dir}")
endforeach()
