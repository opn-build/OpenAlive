include(FetchContent)
FetchContent_Declare(googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.zip
  URL_HASH SHA256=63b9c77751a5b8f492486005f67533fdc58682b67476fcb91650be5958d5195a)
# Keeps GoogleTest from overriding the runtime library chosen above.
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(core_test
  config_test.cpp engine_test.cpp i18n_test.cpp json_test.cpp presentation_test.cpp schedule_test.cpp)
target_compile_definitions(core_test PRIVATE
  GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
  GO_STRINGS="${PROJECT_SOURCE_DIR}/../internal/i18n/strings.json")
target_link_libraries(core_test PRIVATE core GTest::gtest_main)
add_test(NAME core COMMAND core_test)
