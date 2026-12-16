enable_language(C)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK REQUIRED IMPORTED_TARGET gtk4 libcurl epoxy x11 xscrnsaver wayland-client)
pkg_get_variable(WAYLAND_PROTOCOLS wayland-protocols pkgdatadir)
find_program(SCANNER wayland-scanner REQUIRED)
set(IDLE_XML "${WAYLAND_PROTOCOLS}/staging/ext-idle-notify/ext-idle-notify-v1.xml")
add_custom_command(OUTPUT idle.h idle.c
    COMMAND ${SCANNER} client-header ${IDLE_XML} idle.h
    COMMAND ${SCANNER} private-code ${IDLE_XML} idle.c VERBATIM)
add_executable(glimlow linux/main.cpp linux/idle.cpp linux/settings.cpp linux/update.cpp linux/xsaver.cpp idle.h idle.c "${CMAKE_CURRENT_BINARY_DIR}/glsl.h")
target_link_libraries(glimlow PRIVATE PkgConfig::GTK)
install(TARGETS glimlow DESTINATION bin)
install(FILES linux/glimlow.desktop DESTINATION share/applications)
install(FILES docs/icon.png DESTINATION share/icons/hicolor/256x256/apps RENAME glimlow.png)
install(FILES LICENSE DESTINATION share/doc/glimlow)

add_executable(SettingsWindowCheck linux/settings_check.cpp linux/settings.cpp)
target_link_libraries(SettingsWindowCheck PRIVATE PkgConfig::GTK)
target_compile_options(SettingsWindowCheck PRIVATE -UNDEBUG)
