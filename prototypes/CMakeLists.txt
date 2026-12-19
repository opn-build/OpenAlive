# Throwaway interface prototypes. Not the application.
cmake_minimum_required(VERSION 4.2)
project(openalive_prototypes LANGUAGES CXX RC)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_CXX_FLAGS_RELEASE "/O1 /DNDEBUG")
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

add_library(options INTERFACE)
# Set by hand: CMake would pass /std:c++latest to this compiler.
target_compile_options(options INTERFACE
  $<$<COMPILE_LANGUAGE:CXX>:/std:c++23preview /W4 /WX /permissive- /utf-8 /EHsc /GR->)
target_compile_definitions(options INTERFACE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(options INTERFACE common)
target_link_options(options INTERFACE $<$<CONFIG:Release>:/OPT:REF /OPT:ICF>)

add_library(shell STATIC
  common/app_window.cpp common/options.cpp common/theme.cpp
  common/timer_thread.cpp common/trace.cpp common/tray.cpp)
target_link_libraries(shell PUBLIC options user32 gdi32 shell32 advapi32 comctl32 dwmapi wtsapi32)

foreach(variant IN ITEMS native d2d)
  add_executable(prototype_${variant} WIN32
    common/main.cpp ${variant}/view.cpp common/app.rc common/app.manifest)
  target_link_libraries(prototype_${variant} PRIVATE shell)
endforeach()
target_link_libraries(prototype_d2d PRIVATE d2d1 dwrite)

enable_testing()
add_executable(timing_test tests/timing_test.cpp)
target_link_libraries(timing_test PRIVATE options)
add_test(NAME timing COMMAND timing_test)
