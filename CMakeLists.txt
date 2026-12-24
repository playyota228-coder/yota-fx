cmake_minimum_required(VERSION 3.20)
project(YotaHaze CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# DPF: a local copy in deps/DPF (with the pugl submodule) is used when present, otherwise CMake fetches the
# same pinned commit from GitHub.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/deps/DPF/CMakeLists.txt")
  add_subdirectory(deps/DPF ${CMAKE_BINARY_DIR}/dpf)
else()
  include(FetchContent)
  FetchContent_Declare(DPF
    GIT_REPOSITORY https://github.com/DISTRHO/DPF.git
    GIT_TAG 4238e1c7f0351bbe488d79f0899c540543ac7583
    GIT_SUBMODULES_RECURSE TRUE)
  FetchContent_MakeAvailable(DPF)
endif()

# DPF quirk: dpf_add_plugin passes USE_FILE_BROWSER/USE_WEB_VIEW to dpf__add_dgl_opengl as
# "$<BOOL:...>" strings, which plain if() treats as TRUE, so WebViewWin32.cpp gets compiled
# (and fails with llvm-mingw). Create the dgl-opengl target first with plain flags;
# dpf_add_plugin then reuses it. Args: SHARED_RESOURCES USE_FILE_BROWSER USE_WEB_VIEW.
dpf__add_dgl_opengl(TRUE FALSE FALSE)

dpf_add_plugin(YotaHaze
  TARGETS vst3
  UI_TYPE opengl
  FILES_DSP
    src/PluginHaze.cpp
  FILES_UI
    src/UIHaze.cpp)

target_include_directories(YotaHaze PUBLIC src)
target_compile_options(YotaHaze PUBLIC -ffast-math -fno-finite-math-only)
# DPF itself links MinGW builds with -static, so the module needs only Windows system DLLs.
