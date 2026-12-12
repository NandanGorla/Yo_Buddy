cmake_minimum_required(VERSION 3.26)

project(Buddy VERSION 0.1.0 LANGUAGES CXX)

if(NOT MSVC)
  message(FATAL_ERROR "Buddy targets Windows and builds with MSVC only.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

add_compile_options(/W4 /permissive- /utf-8 /EHsc "$<$<CONFIG:Debug>:/Z7>")
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)

find_package(nlohmann_json CONFIG REQUIRED)
find_package(wil CONFIG REQUIRED)
find_package(unofficial-webview2 CONFIG REQUIRED)

# --- core: protocol, themes, settings. Standard library only, no Windows headers. ---
add_library(buddy_core STATIC
  src/core/caption.cpp
  src/core/hotkey.cpp
  src/core/log.cpp
  src/core/overlay_commands.cpp
  src/core/pointer_lesson.cpp
  src/core/drawing_lesson.cpp
  src/core/canvas_shape.cpp
  src/core/placement.cpp
  src/core/pointing_hint.cpp
  src/core/pointing_select.cpp
  src/core/activity_feed.cpp
  src/core/capture_policy.cpp
  src/core/protocol.cpp
  src/core/settings.cpp
  src/core/text.cpp
  src/core/theme.cpp
  src/core/url.cpp
  src/core/wav.cpp
  # M5a — element grounding + guidance loop (pure logic, no Windows headers)
  src/core/element_grounding.cpp
  src/core/guidance_step.cpp
  src/core/guidance_loop.cpp
)
target_include_directories(buddy_core PUBLIC src)
target_link_libraries(buddy_core PUBLIC nlohmann_json::nlohmann_json)

# --- providers: the chat provider interface and the OpenAI-compatible client. No Windows headers. ---
add_library(buddy_providers STATIC
  src/providers/anthropic.cpp
  src/providers/elevenlabs.cpp
  src/providers/local_endpoint.cpp
  src/providers/openai_compat.cpp
  src/providers/sse_parser.cpp
  src/providers/transcription.cpp
)
target_link_libraries(buddy_providers PUBLIC buddy_core)

# --- platform: WinHTTP transport, Credential Manager, known folders. ---
add_library(buddy_platform STATIC
  src/platform/credential_store.cpp
  src/platform/elevenlabs_player.cpp
  src/platform/capture_target.cpp
  src/platform/paths.cpp
  src/platform/screen_capture.cpp
  src/platform/kokoro_voice.cpp
  src/platform/kokoro_download.cpp
  src/platform/winhttp_transport.cpp
  src/platform/wasapi_recorder.cpp
  # M5a grounding layers
  src/platform/uia_grounder.cpp
  src/platform/ocr_grounder.cpp
  src/platform/element_annotator.cpp
)
target_link_libraries(buddy_platform PUBLIC buddy_providers d3d11 dxgi windowsapp windowscodecs PRIVATE winhttp advapi32 shell32 ole32 bcrypt winmm WIL::WIL uiautomationcore gdiplus)

# --- app logic: the controller behind the UI bridge. No window code, so tests can drive it. ---
add_library(buddy_app_logic STATIC
  src/app/app_controller.cpp
  src/app/voice_session.cpp
)
target_link_libraries(buddy_app_logic PUBLIC buddy_providers buddy_platform)

# --- webhost: the WebView2 control and its lock-down. ---
add_library(buddy_webhost STATIC
  src/webhost/webview_host.cpp
)
target_include_directories(buddy_webhost PUBLIC src)
target_link_libraries(buddy_webhost PRIVATE unofficial::webview2::webview2 WIL::WIL)

# --- the application ---
add_executable(buddy WIN32
  src/app/main.cpp
  src/app/main_window.cpp
  src/app/overlay_window.cpp
  src/app/panel_window.cpp
  src/app/win_util.cpp
  src/app/app.manifest
  src/platform/managed_whisper.cpp
)
target_compile_definitions(buddy PRIVATE BUDDY_VERSION="${PROJECT_VERSION}")
target_link_libraries(buddy PRIVATE buddy_app_logic buddy_platform buddy_webhost d2d1 dwrite d3d11 dxgi windowsapp dwmapi shcore shell32 ws2_32 iphlpapi)

# The web UI and the themes ship as folders next to the exe (virtual host mapping serves a folder).
add_custom_command(TARGET buddy POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E remove_directory "$<TARGET_FILE_DIR:buddy>/ui"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/ui" "$<TARGET_FILE_DIR:buddy>/ui"
  COMMAND ${CMAKE_COMMAND} -E remove_directory "$<TARGET_FILE_DIR:buddy>/themes"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/themes" "$<TARGET_FILE_DIR:buddy>/themes"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/scripts/setup_whisper.ps1" "$<TARGET_FILE_DIR:buddy>/setup_whisper.ps1"
  COMMENT "Copying Buddy UI, themes, and optional voice installer"
  VERBATIM
)
# Re-run the copy when only web assets changed.
file(GLOB_RECURSE BUDDY_ASSET_FILES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/ui/*" "${CMAKE_SOURCE_DIR}/themes/*")
set_property(TARGET buddy APPEND PROPERTY LINK_DEPENDS ${BUDDY_ASSET_FILES} "${CMAKE_SOURCE_DIR}/scripts/setup_whisper.ps1")

include(cmake/Kokoro.cmake)

# --- tests ---
option(BUDDY_BUILD_TESTS "Build the unit tests" ON)
if(BUDDY_BUILD_TESTS)
  find_package(Catch2 3 CONFIG REQUIRED)
  find_package(httplib CONFIG REQUIRED)
  enable_testing()

  add_executable(buddy_tests
    src/app/overlay_window.cpp
    src/app/win_util.cpp
    tests/test_overlay_window.cpp
    tests/fake_transport.h
    src/platform/managed_whisper.cpp
    tests/test_app_controller.cpp
    tests/test_caption.cpp
    tests/test_capture_policy.cpp
    tests/test_capture_target.cpp
    tests/test_screen_capture.cpp
    tests/test_anthropic.cpp
    tests/test_elevenlabs.cpp
    tests/test_credential_store.cpp
    tests/test_hotkey.cpp
    tests/test_local_endpoint.cpp
    tests/test_openai_compat.cpp
    tests/test_overlay_commands.cpp
    tests/test_pointer_lesson.cpp
    tests/test_drawing_lesson.cpp
    tests/test_canvas_shape.cpp
    tests/test_placement.cpp
    tests/test_pointing_hint.cpp
    tests/test_pointing_select.cpp
    tests/test_activity_feed.cpp
    tests/test_protocol.cpp
    tests/test_settings.cpp
    tests/test_sse_parser.cpp
    tests/test_theme.cpp
    tests/test_url.cpp
    tests/test_winhttp_transport.cpp
    tests/test_transcription.cpp
    tests/test_push_to_talk.cpp
    tests/test_kokoro_voice.cpp
    tests/test_voice_session.cpp
    tests/test_wav.cpp
    # M5a tests
    tests/test_guidance_step.cpp
    tests/test_element_grounding.cpp
    tests/test_guidance_loop.cpp
  )
  target_compile_definitions(buddy_tests PRIVATE BUDDY_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  target_link_libraries(buddy_tests PRIVATE
    buddy_app_logic buddy_platform
    Catch2::Catch2WithMain httplib::httplib ws2_32 d2d1 dwrite dwmapi)

  add_dependencies(buddy_tests buddy_kokoro_assets)
  include(Catch)
  catch_discover_tests(buddy_tests)

  # A stand-alone OpenAI-compatible mock server for trying the app by hand without an API key.
  add_executable(buddy_mock_server tests/mock_server/main.cpp)
  target_link_libraries(buddy_mock_server PRIVATE httplib::httplib nlohmann_json::nlohmann_json ws2_32)
endif()

# --- spikes: throw-away experiments, kept for the record. Off by default. ---
option(BUDDY_BUILD_SPIKES "Build the experiments under spikes/" OFF)
if(BUDDY_BUILD_SPIKES)
  # M1.5: transparent, rounded, click-through WebView2 through DirectComposition visual hosting.
  add_executable(buddy_spike_transparent WIN32 spikes/transparent_webview/main.cpp)
  target_link_libraries(buddy_spike_transparent PRIVATE unofficial::webview2::webview2 WIL::WIL dcomp dwmapi)
endif()
