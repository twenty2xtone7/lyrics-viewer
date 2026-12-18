cmake_minimum_required(VERSION 3.24)
project(lyrics_viewer_cpp CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(GL   REQUIRED IMPORTED_TARGET gl)
pkg_check_modules(FRIBIDI REQUIRED IMPORTED_TARGET fribidi)

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
# Dependencies still declare cmake_minimum_required below 3.5, which CMake 4 rejects.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)

FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG        v1.91.5
  GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(imgui)

add_library(imgui_lib STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl2.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui_lib PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui_lib PUBLIC PkgConfig::SDL2 PkgConfig::GL)

add_library(pugixml STATIC third_party/pugixml/pugixml.cpp)
target_include_directories(pugixml PUBLIC third_party/pugixml)

add_library(lvlib STATIC
  src/lyrics/derive_sync.cpp
  src/lyrics/instrumentals.cpp
  src/lyrics/text_out.cpp
  src/lyrics/lrc_syntax.cpp
  src/lyrics/credits.cpp
  src/lyrics/parse_lrc.cpp
  src/lyrics/parse_ttml.cpp
  src/style/preset.cpp
  src/text/galley.cpp
  src/ui/karaoke.cpp)
target_include_directories(lvlib PUBLIC include)
# Vendored single header (see third_party/README), so configure needs no clone.
add_library(nlohmann_json INTERFACE)
target_include_directories(nlohmann_json INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
target_link_libraries(lvlib PUBLIC nlohmann_json pugixml imgui_lib)

add_executable(lyrics-viewer src/app/main.cpp)
target_link_libraries(lyrics-viewer PRIVATE lvlib imgui_lib)
target_compile_definitions(lyrics-viewer PRIVATE LV_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

enable_testing()
add_subdirectory(tests)
