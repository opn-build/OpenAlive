# Logic only: no Windows headers and no Win32 libraries.
add_library(core STATIC json.cpp)
target_include_directories(core PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(core PUBLIC options)
