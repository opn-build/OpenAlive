add_library(app STATIC app.cpp)
# The number is decided with the first release.
target_compile_definitions(app PUBLIC OPENALIVE_VERSION="dev")
target_link_libraries(app PUBLIC platform)

add_executable(openalive WIN32 main.cpp app.rc app.manifest)
set_target_properties(openalive PROPERTIES OUTPUT_NAME OpenAlive)
target_link_libraries(openalive PRIVATE app)
