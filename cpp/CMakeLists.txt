cmake_minimum_required(VERSION 4.2)
project(openalive LANGUAGES CXX RC)

if(NOT MSVC_TOOLSET_VERSION EQUAL 145 OR NOT CMAKE_CXX_COMPILER_VERSION MATCHES "^19\\.51\\.")
  message(FATAL_ERROR "The pinned toolset is 14.51 (MSVC 19.51), found ${CMAKE_CXX_COMPILER_VERSION}")
endif()

# Static runtime: users do not need to install the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_CXX_FLAGS_RELEASE "/O1 /DNDEBUG")
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

add_library(options INTERFACE)
# Set by hand: CMake would pass /std:c++latest to this compiler.
target_compile_options(options INTERFACE
  $<$<COMPILE_LANGUAGE:CXX>:/std:c++23preview /W4 /WX /permissive- /utf-8 /EHsc /GR- /MP>)
target_link_options(options INTERFACE $<$<CONFIG:Release>:/OPT:REF /OPT:ICF>)

enable_testing()
add_subdirectory(core)
add_subdirectory(platform)
add_subdirectory(app)
add_subdirectory(tests)
