add_library(app STATIC app.cpp)
target_link_libraries(app PUBLIC platform delayimp)
# Loaded only when the user wants the notice of new versions (ADR 0025).
target_link_options(app PUBLIC /DELAYLOAD:winhttp.dll)

add_executable(openalive WIN32 main.cpp app.rc app.manifest)
set_target_properties(openalive PROPERTIES OUTPUT_NAME OpenAlive)
target_link_libraries(openalive PRIVATE app)
# Used only in the package of the Microsoft Store (ADR 0029).
target_link_options(openalive PRIVATE /DELAYLOAD:api-ms-win-core-winrt-l1-1-0.dll /DELAYLOAD:api-ms-win-core-winrt-string-l1-1-0.dll)
