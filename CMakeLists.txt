cmake_minimum_required(VERSION 3.20)
project(RequiemPad LANGUAGES C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "Target must be Windows (use MSVC or cmake/mingw-i686.cmake).")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "Requiem is a 32-bit game: configure with '-A Win32'.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
# Static runtime: players do not need to install the Visual C++ Redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(REQUIEMPAD_SELFTEST "Use a virtual controller with a fixed script (testing only)" OFF)

if(MINGW)
    # The game (old MSVC) and 32-bit Windows only align the stack to 4 bytes; GCC assumes 16.
    # Without this, SSE instructions can crash the game. This applies to SDL too.
    add_compile_options(-mstackrealign)
endif()

# --- Static SDL2 with only what controllers need ---
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_AUDIO OFF CACHE BOOL "" FORCE)
set(SDL_RENDER OFF CACHE BOOL "" FORCE)
set(SDL_VIDEO OFF CACHE BOOL "" FORCE)
set(SDL_LIBC ON CACHE BOOL "" FORCE)
set(SDL_FORCE_STATIC_VCRT ON CACHE BOOL "" FORCE)
set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)

include(FetchContent)
FetchContent_Declare(SDL2
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-2.32.10
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(SDL2)

# --- Common code ---
add_library(pad_core OBJECT src/config.cpp src/output.cpp src/pad.cpp src/dllmain.cpp)
target_link_libraries(pad_core PUBLIC SDL2::SDL2-static)
target_compile_definitions(pad_core PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS SDL_MAIN_HANDLED
    $<$<BOOL:${REQUIEMPAD_SELFTEST}>:REQUIEMPAD_SELFTEST>)
if(MSVC)
    target_compile_options(pad_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(pad_core PRIVATE -Wall -Wextra)
endif()

# dinput.dll: proxy, loaded directly by the game.
add_library(dinput SHARED src/proxy.cpp src/dinput.def)
# RequiemPad.asi: same thing without the proxy, for those already using an ASI loader.
add_library(RequiemPad SHARED)
set_target_properties(RequiemPad PROPERTIES SUFFIX ".asi")

foreach(t dinput RequiemPad)
    target_link_libraries(${t} PRIVATE pad_core)
    set_target_properties(${t} PROPERTIES PREFIX "")
    if(MINGW)
        target_link_options(${t} PRIVATE -static -s -Wl,--enable-stdcall-fixup)
    endif()
endforeach()

if(REQUIEMPAD_SELFTEST)
    add_executable(host tests/host.cpp)
    target_link_libraries(host PRIVATE user32 dinput8 dxguid ole32)
    if(MINGW)
        target_link_options(host PRIVATE -static)
    endif()
endif()

install(TARGETS dinput RequiemPad RUNTIME DESTINATION . LIBRARY DESTINATION .)
install(FILES RequiemPad.ini LICENSE DESTINATION .)
install(FILES "${sdl2_SOURCE_DIR}/LICENSE.txt" DESTINATION . RENAME SDL2-LICENSE.txt)
