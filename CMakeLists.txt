cmake_minimum_required(VERSION 3.22)
project(YotaFX VERSION 0.1.0 LANGUAGES C CXX RC)
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Yota FX requires 64-bit Windows")
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MINGW)
  add_link_options(-static)
endif()
include(FetchContent)
FetchContent_Declare(dpf
  GIT_REPOSITORY https://github.com/DISTRHO/DPF.git
  GIT_TAG 4238e1c7f0351bbe488d79f0899c540543ac7583
  GIT_SUBMODULES dgl/src/pugl-upstream)
FetchContent_MakeAvailable(dpf)
# The pinned DPF revision tests generator expressions at configure time.
# Build the native window backend explicitly, without WebView or file dialogs.
dpf__add_dgl_external(OFF OFF)

add_library(yota-panel STATIC src/Panel.cpp)
target_include_directories(yota-panel PUBLIC src)
target_link_libraries(yota-panel PUBLIC gdiplus shlwapi ole32 gdi32 user32)

function(yota_effect target index id art display)
  dpf_add_plugin(${target} TARGETS vst3 UI_TYPE external
    FILES_DSP src/Plugin.cpp FILES_UI src/Editor.cpp)
  target_include_directories(${target} PUBLIC src)
  target_compile_definitions(${target} PUBLIC YOTA_INDEX=${index} YOTA_ID=${id}
    YOTA_NAME="${display}" YOTA_KEY="${art}")
  target_link_libraries(${target}-ui PRIVATE yota-panel comctl32 winmm)
  set(artwork "${CMAKE_CURRENT_SOURCE_DIR}/assets/${art}.png")
  set(dial "${CMAKE_CURRENT_SOURCE_DIR}/assets/knob-${art}.png")
  configure_file(src/art.rc.in ${target}.rc @ONLY)
  set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/${target}.rc" PROPERTIES OBJECT_DEPENDS "${artwork};${dial}")
  target_sources(${target}-vst3 PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/${target}.rc")
endfunction()
yota_effect(YotaAero   0 Ya01 aero   "Yota Frutiger Aero")
yota_effect(YotaDream  1 Yd02 dream  "Yota Dreamcore")
yota_effect(YotaWeird  2 Yw03 weird  "Yota Weirdcore")
yota_effect(YotaSynth  3 Ys04 synth  "Yota Synthwave")
yota_effect(YotaBreaks 4 Yb05 breaks "Yota Breakcore")
yota_effect(YotaVapor  5 Yv06 vapor  "Yota Vaporwave")

include(CTest)
if(BUILD_TESTING)
  add_executable(check-engine tests/check.cpp)
  target_include_directories(check-engine PRIVATE src)
  add_test(NAME dsp COMMAND check-engine)
  add_executable(panel-preview tools/preview.cpp)
  target_link_libraries(panel-preview PRIVATE yota-panel)
endif()
