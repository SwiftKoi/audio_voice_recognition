cmake_minimum_required(VERSION 3.20)

project(VoiceWorkspace VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(VOICE1C_BUILD_CLI "Build the optional VoiceCLI executable" OFF)

add_subdirectory(VoiceCore)
add_subdirectory(VoiceDesktopC++)

if(VOICE1C_BUILD_CLI)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/VoiceCLI/CMakeLists.txt")
        add_subdirectory(VoiceCLI)
    else()
        message(FATAL_ERROR "VOICE1C_BUILD_CLI is enabled, but VoiceCLI is not available")
    endif()
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/VoiceUpdater/CMakeLists.txt")
    add_subdirectory(VoiceUpdater)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/1c_component/CMakeLists.txt")
    add_subdirectory(1c_component)
endif()

set(VOICE1C_APP_VERSION "${PROJECT_VERSION}" CACHE STRING "Application version written to voice.version in bundles")
set(VOICE1C_VERSION_FILE "${CMAKE_BINARY_DIR}/generated/voice.version")
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/voice.version.in" "${VOICE1C_VERSION_FILE}" @ONLY)
install(FILES "${VOICE1C_VERSION_FILE}" DESTINATION .)

set(VOICE1C_BUNDLE_RELEASE_DIR "${CMAKE_BINARY_DIR}/bundle/Release")
add_custom_target(bundle_release
    COMMAND ${CMAKE_COMMAND} --install "${CMAKE_BINARY_DIR}" --config Release --prefix "${VOICE1C_BUNDLE_RELEASE_DIR}"
    COMMENT "Creating distributable bundle in ${VOICE1C_BUNDLE_RELEASE_DIR}"
    VERBATIM
)
add_dependencies(bundle_release VoiceCore VoiceDesktop)
if(TARGET VoiceCLI)
    add_dependencies(bundle_release VoiceCLI)
endif()
