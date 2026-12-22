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
  config_test.cpp engine_test.cpp i18n_test.cpp json_test.cpp presentation_test.cpp schedule_test.cpp settings_store_test.cpp
  update_test.cpp)
target_compile_definitions(core_test PRIVATE
  GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
  GO_STRINGS="${PROJECT_SOURCE_DIR}/../internal/i18n/strings.json")
target_link_libraries(core_test PRIVATE core GTest::gtest_main)
add_test(NAME core COMMAND core_test)

# Uses real files, a registry key of its own and real threads. It never sends input.
add_executable(platform_test platform_test.cpp timer_thread_test.cpp)
target_link_libraries(platform_test PRIVATE platform GTest::gtest_main)
add_test(NAME platform COMMAND platform_test)

# Drives the real window, hidden. Message boxes are answered as soon as they appear.
add_executable(window_test window_test.cpp ${PROJECT_SOURCE_DIR}/app/app.manifest)
target_link_libraries(window_test PRIVATE platform GTest::gtest_main)
add_test(NAME window COMMAND window_test)
set_tests_properties(core platform window PROPERTIES TIMEOUT 60)

add_executable(shell WIN32 shell.cpp ${PROJECT_SOURCE_DIR}/app/app.rc ${PROJECT_SOURCE_DIR}/app/app.manifest)
target_link_libraries(shell PRIVATE app)

# Asks GitHub for real, so it is never run by the tests.
add_executable(real_update_check real_update_check.cpp)
target_link_libraries(real_update_check PRIVATE app)

# Sends real input, so it is never run by the tests.
add_executable(real_input_check real_input_check.cpp)
target_link_libraries(real_input_check PRIVATE platform)
