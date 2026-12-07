cmake_minimum_required(VERSION 3.20)
project(GlassTide LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# SDL2: window, input, GL context
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
FetchContent_Declare(SDL2
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG release-2.30.9
  GIT_SHALLOW ON)

# Dear ImGui: settings panel
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG v1.91.5
  GIT_SHALLOW ON)

FetchContent_MakeAvailable(SDL2 imgui)

add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl2.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC SDL2::SDL2-static)

find_package(OpenGL REQUIRED)

add_executable(GlassTide
  src/main.cpp
  src/ParticleLife.cpp
  src/App.cpp
  src/Presets.cpp
  src/Shapes.cpp
  src/GLLoader.cpp
  src/Renderer.cpp
  src/Ui.cpp
  src/Png.cpp)
target_include_directories(GlassTide PRIVATE src)
target_link_libraries(GlassTide PRIVATE imgui OpenGL::GL SDL2::SDL2main SDL2::SDL2-static)

find_package(Threads REQUIRED)
target_link_libraries(GlassTide PRIVATE Threads::Threads)

if(MSVC)
  target_compile_options(GlassTide PRIVATE /W4 /utf-8 /fp:fast)
  target_compile_definitions(GlassTide PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
  # GUI subsystem would hide the console; keep console for CLI/diagnostics.
  set_target_properties(GlassTide PROPERTIES WIN32_EXECUTABLE OFF)
else()
  target_compile_options(GlassTide PRIVATE -Wall -Wextra -O3 -ffast-math)
endif()
