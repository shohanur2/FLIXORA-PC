cmake_minimum_required(VERSION 3.16)
project(FLIXORA_PC LANGUAGES CXX)

# Statically link the MSVC runtime so the installed app does not need the
# user to download or install the Visual C++ Redistributable separately.
if(MSVC)
  cmake_policy(SET CMP0091 NEW)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(NOT WIN32)
  message(FATAL_ERROR "FLIXORA PC currently targets Windows only.")
endif()

add_executable(FLIXORA-PC WIN32 src/main.cpp src/home_feed.cpp)
target_compile_features(FLIXORA-PC PRIVATE cxx_std_17)
target_compile_definitions(FLIXORA-PC PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(FLIXORA-PC PRIVATE user32 gdi32 msimg32 gdiplus winhttp ole32 shell32 windowsapp)

# Small 32-bit bootstrapper runs on both 32-bit and 64-bit Windows.
# It selects the matching application binary automatically.
add_executable(FLIXORA-Launcher WIN32 src/launcher.cpp)
target_compile_features(FLIXORA-Launcher PRIVATE cxx_std_17)
target_compile_definitions(FLIXORA-Launcher PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(FLIXORA-Launcher PRIVATE shell32)
