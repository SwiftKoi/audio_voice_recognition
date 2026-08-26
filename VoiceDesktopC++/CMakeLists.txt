cmake_minimum_required(VERSION 3.20)

project(VoiceDesktopCpp VERSION 0.1.0 LANGUAGES CXX)

include(FetchContent)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

find_package(OpenGL REQUIRED)
find_package(glfw3 3.3 REQUIRED)

FetchContent_Declare(
    dear_imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.9
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(dear_imgui)

add_library(imgui STATIC
    ${dear_imgui_SOURCE_DIR}/imgui.cpp
    ${dear_imgui_SOURCE_DIR}/imgui_draw.cpp
    ${dear_imgui_SOURCE_DIR}/imgui_tables.cpp
    ${dear_imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${dear_imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${dear_imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(imgui PUBLIC
    ${dear_imgui_SOURCE_DIR}
    ${dear_imgui_SOURCE_DIR}/backends
)

target_link_libraries(imgui PUBLIC
    glfw
    OpenGL::GL
)

target_compile_definitions(imgui PUBLIC
    IMGUI_DISABLE_DEMO_WINDOWS
)

add_executable(VoiceDesktop
    src/main.cpp
    src/app/desktop_app.cpp
    src/config/app_config.cpp
    src/integration/one_c_bridge.cpp
    src/integration/voicecore_api.cpp
    src/localization/language_strings.cpp
    src/pipeline/pipeline_service.cpp
    src/ui/app_theme.cpp
    src/ui/ai_response_window.cpp
    src/ui/main_window_view.cpp
    src/ui/settings_menu_view.cpp
)

target_include_directories(VoiceDesktop PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../VoiceCore/include
)

target_link_libraries(VoiceDesktop PRIVATE
    imgui
    glfw
    OpenGL::GL
    ${CMAKE_DL_LIBS}
    pthread
)

set_target_properties(VoiceDesktop PROPERTIES
    BUILD_RPATH "\$ORIGIN/lib:\$ORIGIN"
    INSTALL_RPATH "\$ORIGIN/lib:\$ORIGIN"
)

add_custom_command(TARGET VoiceDesktop POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/lang
        $<TARGET_FILE_DIR:VoiceDesktop>/lang
    COMMENT "Copying language files near VoiceDesktop"
    VERBATIM
)

if(TARGET VoiceCore)
    add_dependencies(VoiceDesktop VoiceCore)
    add_custom_command(TARGET VoiceDesktop POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:VoiceCore>
            $<TARGET_FILE_DIR:VoiceDesktop>
        COMMENT "Copying libVoiceCore.so near VoiceDesktop"
        VERBATIM
    )
endif()

# Bundle libglfw shared library so the application is completely standalone
file(GLOB GLFW_BUNDLE_LIBS
    "/usr/lib/*-linux-gnu/libglfw.so*"
    "/usr/lib/libglfw.so*"
    "/usr/local/lib/libglfw.so*"
)
if(GLFW_BUNDLE_LIBS)
    add_custom_command(TARGET VoiceDesktop POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:VoiceDesktop>/lib
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${GLFW_BUNDLE_LIBS} $<TARGET_FILE_DIR:VoiceDesktop>/lib/
        COMMENT "Copying libglfw into bundle lib directory"
        VERBATIM
    )
    install(FILES ${GLFW_BUNDLE_LIBS} DESTINATION lib)
endif()

install(TARGETS VoiceDesktop
    RUNTIME DESTINATION .
)

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/lang
    DESTINATION assets
    FILES_MATCHING
    PATTERN "*.json"
)
