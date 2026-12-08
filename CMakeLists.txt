# -----------------------------------------------------------------------------
#  KoToPaint — програма за рисуване (C++17, SDL3 + Dear ImGui)
#  Целева платформа: Raspberry Pi 5 (Linux, Wayland/X11). Работи и на Windows/macOS
#  за разработка.
#
#  Сглобяване с една команда (SDL3 се сваля и компилира автоматично):
#      cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
#      cmake --build build -j
#      ./build/kotopaint
# -----------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.24)
project(KoToPaint VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(FetchContent)

# -----------------------------------------------------------------------------
#  SDL3 — първо опитваме системния пакет; ако го няма (често на Raspberry Pi OS),
#  го сваляме и компилираме през FetchContent.
# -----------------------------------------------------------------------------
find_package(SDL3 QUIET)
if(NOT SDL3_FOUND)
    message(STATUS "SDL3 не е намерен в системата — ще бъде свален и компилиран (FetchContent).")
    set(SDL_SHARED ON  CACHE BOOL "" FORCE)
    set(SDL_STATIC ON  CACHE BOOL "" FORCE)
    set(SDL_TEST   OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG        release-3.2.0
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(SDL3)
endif()

# -----------------------------------------------------------------------------
#  Dear ImGui — сваля се като изходен код и се компилира като статична библиотека
#  заедно с бекендовете SDL3 + OpenGL3.
# -----------------------------------------------------------------------------
#  Репото на ImGui няма CMakeLists.txt, затова MakeAvailable само го сваля
#  (без add_subdirectory) и ние го компилираме сами по-долу.
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.91.5
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(imgui)

# -----------------------------------------------------------------------------
#  LZ4 — компресия на променените плочки в историята (undo/redo).
#  Репото няма root CMakeLists.txt, затова компилираме lib/lz4.c сами.
# -----------------------------------------------------------------------------
FetchContent_Declare(lz4
    GIT_REPOSITORY https://github.com/lz4/lz4.git
    GIT_TAG        v1.10.0
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(lz4)
add_library(lz4 STATIC ${lz4_SOURCE_DIR}/lib/lz4.c)
target_include_directories(lz4 PUBLIC ${lz4_SOURCE_DIR}/lib)

# -----------------------------------------------------------------------------
#  stb — запис на PNG (stb_image_write). Компилираме само имплементацията.
# -----------------------------------------------------------------------------
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        master
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(stb)
add_library(stb STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/third_party/stb_impl.c)
target_include_directories(stb PUBLIC ${stb_SOURCE_DIR})

# -----------------------------------------------------------------------------
#  nlohmann/json — четките се описват като JSON данни (Етап 3).
#  Header-only библиотека; ползваме само интерфейсната цел nlohmann_json.
# -----------------------------------------------------------------------------
set(JSON_BuildTests OFF CACHE INTERNAL "")
FetchContent_Declare(json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(json)

find_package(OpenGL REQUIRED)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC SDL3::SDL3 OpenGL::GL)

# -----------------------------------------------------------------------------
#  KoToPaint изпълним файл
# -----------------------------------------------------------------------------
add_executable(kotopaint
    src/main.cpp
    src/app/application.cpp
    src/tablet/tablet_input.cpp
    src/ui/ui.cpp
    src/canvas/tile_canvas.cpp
    src/canvas/canvas_view.cpp
    src/brush/brush.cpp
    src/brush/brush_library.cpp
    src/layers/layers.cpp
    src/tools/tools.cpp
    src/history/history.cpp
    src/project/png_export.cpp)
target_include_directories(kotopaint PRIVATE src)
target_link_libraries(kotopaint PRIVATE imgui lz4 stb nlohmann_json SDL3::SDL3 OpenGL::GL)

# Копираме JSON пресетите до изпълнимия файл, за да ги намира по време на работа.
add_custom_command(TARGET kotopaint POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:kotopaint>/assets)

if(MSVC)
    target_compile_options(kotopaint PRIVATE /W3)
else()
    target_compile_options(kotopaint PRIVATE -Wall -Wextra)
endif()
