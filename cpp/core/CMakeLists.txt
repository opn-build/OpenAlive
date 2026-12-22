# Built first, because the string generator needs it.
add_library(json STATIC json.cpp utf8.cpp)
target_include_directories(json PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(json PUBLIC options)

add_executable(generate_strings ${PROJECT_SOURCE_DIR}/tools/generate_strings.cpp)
target_link_libraries(generate_strings PRIVATE json)

# The strings of v1.3.0, plus those added or replaced by an approved decision.
set(strings ${PROJECT_SOURCE_DIR}/../internal/i18n/strings.json ${CMAKE_CURRENT_SOURCE_DIR}/strings_added.json)
set(generated ${CMAKE_CURRENT_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${generated})
add_custom_command(
  OUTPUT ${generated}/string_keys.inc ${generated}/string_data.inc
  COMMAND generate_strings ${generated} ${strings}
  DEPENDS generate_strings ${strings}
  VERBATIM)

# Logic only: no Windows headers and no Win32 libraries.
add_library(core STATIC config.cpp engine.cpp i18n.cpp input.cpp presentation.cpp schedule.cpp settings_store.cpp time_of_day.cpp update.cpp
  ${generated}/string_keys.inc ${generated}/string_data.inc)
target_include_directories(core PUBLIC ${generated})
target_link_libraries(core PUBLIC json)
