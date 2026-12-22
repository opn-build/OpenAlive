add_library(platform STATIC
  config_file.cpp host_window.cpp package.cpp run_entry.cpp single_instance.cpp startup_task.cpp system_clock.cpp system_input.cpp
  timer_thread.cpp tray.cpp update_check.cpp windows.cpp
  ui/canvas.cpp ui/dpi.cpp ui/main_window.cpp ui/theme.cpp)
target_compile_definitions(platform PUBLIC UNICODE _UNICODE)
target_link_libraries(platform PUBLIC core user32 gdi32 shell32 advapi32 wtsapi32 mincore comctl32 dwmapi uxtheme winhttp)
