# Reuse verified downloads across Debug, Release and IDE builds.
set(BUDDY_KOKORO_CACHE "${CMAKE_SOURCE_DIR}/build/kokoro-cache" CACHE PATH "Cache for Buddy's Kokoro build assets")

function(buddy_kokoro_archive name url digest)
  set(archive "${BUDDY_KOKORO_CACHE}/${name}.tar.bz2")
  if(NOT EXISTS "${BUDDY_KOKORO_CACHE}/${digest}.ready" OR NOT IS_DIRECTORY "${BUDDY_KOKORO_CACHE}/${name}")
    file(DOWNLOAD "${url}/${name}.tar.bz2" "${archive}" EXPECTED_HASH "SHA256=${digest}" TLS_VERIFY ON)
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${BUDDY_KOKORO_CACHE}")
    file(WRITE "${BUDDY_KOKORO_CACHE}/${digest}.ready" "")
  endif()
endfunction()

function(buddy_prepare_kokoro)
  file(MAKE_DIRECTORY "${BUDDY_KOKORO_CACHE}")
  file(LOCK "${BUDDY_KOKORO_CACHE}/prepare.lock" GUARD FUNCTION TIMEOUT 1200)
  set(releases "https://github.com/k2-fsa/sherpa-onnx/releases/download")
  buddy_kokoro_archive("${kokoro_runtime}" "${releases}/v1.12.20" "2aa9c11f13d6a20308afedcaa8c04a678a1aaebc206b7609e4df7d7910582f56")
  buddy_kokoro_archive("${kokoro_model}" "${releases}/tts-models" "72c347230107ef8a31098ec4d468a605244beef5f1ed00db97efa13518800653")
  file(SHA256 "${CMAKE_SOURCE_DIR}/scripts/package_kokoro.ps1" script_hash)
  if(NOT EXISTS "${payload}/${script_hash}.ready" OR NOT EXISTS "${payload}/model.int8.onnx" OR NOT EXISTS "${payload}/af_heart.bin")
    execute_process(COMMAND powershell.exe -NoProfile -ExecutionPolicy Bypass -File
      "${CMAKE_SOURCE_DIR}/scripts/package_kokoro.ps1" "${BUDDY_KOKORO_CACHE}/${kokoro_model}" "${payload}"
      COMMAND_ERROR_IS_FATAL ANY)
    file(WRITE "${payload}/${script_hash}.ready" "")
  endif()
endfunction()

set(kokoro_runtime sherpa-onnx-v1.12.20-win-x64-shared)
set(kokoro_model kokoro-int8-multi-lang-v1_0)
set(payload "${BUDDY_KOKORO_CACHE}/single-voice-v1")
set(runtime "${BUDDY_KOKORO_CACHE}/${kokoro_runtime}")
set(model "${BUDDY_KOKORO_CACHE}/${kokoro_model}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/scripts/package_kokoro.ps1")
buddy_prepare_kokoro()

add_executable(buddy_narrator src/narrator/main.cpp src/narrator/narrator.manifest)
target_include_directories(buddy_narrator PRIVATE "${runtime}/include")
target_link_libraries(buddy_narrator PRIVATE buddy_core "${runtime}/lib/sherpa-onnx-c-api.lib")
set_target_properties(buddy_narrator PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/kokoro")
foreach(cfg IN LISTS CMAKE_CONFIGURATION_TYPES)
  string(TOUPPER "${cfg}" upper)
  set_property(TARGET buddy_narrator PROPERTY RUNTIME_OUTPUT_DIRECTORY_${upper} "${CMAKE_BINARY_DIR}/${cfg}/kokoro")
endforeach()
set(dest "$<TARGET_FILE_DIR:buddy_narrator>")
add_custom_target(buddy_kokoro_assets
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${runtime}/lib/sherpa-onnx-c-api.dll" "${runtime}/lib/onnxruntime.dll"
    "${payload}/model.int8.onnx" "${payload}/af_heart.bin" "${model}/tokens.txt"
    "${model}/lexicon-us-en.txt" "${model}/lexicon-gb-en.txt" "${dest}"
  COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${model}/espeak-ng-data" "${dest}/espeak-ng-data"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${dest}/licenses"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${model}/LICENSE" "${dest}/licenses/Kokoro-LICENSE"
  COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${CMAKE_SOURCE_DIR}/licenses/kokoro" "${dest}/licenses"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/THIRD_PARTY_NOTICES.md" "${dest}/licenses/"
  VERBATIM)
add_dependencies(buddy_kokoro_assets buddy_narrator)
add_dependencies(buddy buddy_kokoro_assets)
